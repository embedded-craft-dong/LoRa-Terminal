#include "app_music.h"
#include "app_mp3_decoder.h"
#include "app_audio_port.h"
#include "app_audio_playback.h"
#include "app_storage.h"
#include "app_runtime.h"
#include "app_platform.h"
#include "app_update.h"
#include "cmsis_os2.h"
#include <string.h>
#include <stdio.h>

/* Audio task owns file, decoder and PCM. Commands/snapshots alone cross the mutex.
 * 音频任务唯一拥有文件、解码器和PCM；互斥锁只保护短命令及快照，不包住慢操作。 */
typedef enum { M_IDLE, M_DIRECTORY, M_DIRECTORY_NEXT, M_DIRECTORY_CLOSE,
               M_OPEN, M_STREAM, M_SEEK, M_CLOSE } music_phase_t;
typedef struct { uint32_t offset, sample; } music_anchor_t;
typedef struct { uint32_t rate; uint16_t bytes, samples; uint8_t channels; } music_header_t;
#define MUSIC_INPUT_BYTES 4096U
#define MUSIC_RING_FRAMES 1024U
#define MUSIC_ANCHORS 64U
#define MUSIC_RING ((int16_t *)app_audio_shared_blocks())
static osMutexId_t s_lock;
static app_music_track_t s_tracks[APP_MUSIC_MAX_TRACKS];
static app_music_snapshot_t s_view, s_public;
static app_music_diag_t s_diag, s_diag_public;
static bool s_cmd_scan, s_cmd_stop, s_cmd_pause, s_cmd_seek, s_busy;
static int s_cmd_track = -1;
static uint32_t s_command_serial, s_seek_command_ms, s_seek_command_epoch, s_epoch;
static uint8_t s_volume = 65U;
static music_phase_t s_phase;
static app_file_operation_t s_operation;
static bool s_pending, s_file_open, s_dir_open, s_eof, s_tag_checked;
static bool s_port, s_paused, s_pause_draining, s_eof_draining, s_stopping;
static bool s_pause_timer;
static uint32_t s_pause_since;
static bool s_indexing, s_seek_wait, s_seeking, s_seek_paused;
static uint32_t s_generation, s_file_size, s_read_offset, s_buffer_offset, s_seek_offset;
static uint32_t s_last_io, s_last_progress, s_last_step, s_port_previous, s_bad_bytes, s_underrun_base;
static uint32_t s_played_frames, s_total_samples, s_scan_samples, s_decode_sample, s_target_sample;
static unsigned s_used, s_front, s_pcm_frames, s_pcm_position, s_tags, s_ring_head, s_ring_count;
static music_anchor_t s_anchors[MUSIC_ANCHORS];
static unsigned s_anchor_count;
static uint32_t s_anchor_stride, s_scan_frames;
/* Bulk READ writes only the unused tail. During pending I/O consumed bytes are
 * retained in place; only after take may compact move data or reuse that region.
 * 在途读取只借用尾部；解码推进front但不搬移，take归还拥有权后才能compact。 */
static uint8_t s_input[MUSIC_INPUT_BYTES];

static void publish(void)
{
    osMutexAcquire(s_lock, osWaitForever);
    s_view.volume = s_volume; s_view.indexing = s_indexing; s_view.seeking = s_seeking || s_seek_wait;
    s_view.mode = s_public.mode; /* 锁内保留用户最新模式，工作快照不能覆盖新命令。 */
    s_public = s_view;
    if (s_cmd_seek) { s_public.seeking = true; s_public.seek_target_ms = s_seek_command_ms; }
    s_diag.buffered_frames = s_ring_count + s_pcm_frames - s_pcm_position;
    s_diag.frame_offset = s_buffer_offset + s_front; s_diag.read_offset = s_read_offset;
    s_diag.underruns = app_audio_port_music_underruns() - s_underrun_base; s_diag_public = s_diag;
    s_busy = s_phase != M_IDLE || s_pending || s_cmd_scan || s_cmd_track >= 0;
    osMutexRelease(s_lock);
}
bool app_music_start(void)
{
    const osMutexAttr_t attr = { .name = "music_state", .attr_bits = osMutexPrioInherit };
    if (s_lock) return false;
    s_lock = osMutexNew(&attr);
    if (!s_lock) return false;
    s_view.volume = s_public.volume = s_volume; return true;
}
bool app_music_read(app_music_snapshot_t *out)
{
    if (!out || !s_lock || osMutexAcquire(s_lock, 0U) != osOK) return false;
    *out = s_public; osMutexRelease(s_lock); return true;
}
bool app_music_diag_read(app_music_diag_t *out)
{
    if (!out || !s_lock || osMutexAcquire(s_lock, 0U) != osOK) return false;
    *out = s_diag_public; osMutexRelease(s_lock); return true;
}
bool app_music_library_read(unsigned index, app_music_track_t *out)
{
    bool valid;
    if (!out || !s_lock || osMutexAcquire(s_lock, 0U) != osOK) return false;
    valid = index < s_public.track_count; if (valid) *out = s_tracks[index];
    osMutexRelease(s_lock); return valid;
}
bool app_music_library_refresh(void)
{
    if (!s_lock || app_update_busy() || osMutexAcquire(s_lock, 0U) != osOK) return false;
    s_cmd_scan = true; s_cmd_stop = true; s_cmd_track = -1; s_cmd_pause = s_cmd_seek = false;
    ++s_command_serial; osMutexRelease(s_lock); return true;
}
bool app_music_play(unsigned index)
{
    bool valid;
    if (!s_lock || app_update_busy() || osMutexAcquire(s_lock, 0U) != osOK) return false;
    valid = index < s_public.track_count && s_public.scan_complete;
    if (valid) { s_cmd_track = (int)index; s_cmd_stop = true; s_cmd_pause = s_cmd_scan = s_cmd_seek = false; ++s_command_serial; }
    osMutexRelease(s_lock); return valid;
}
bool app_music_set_mode(unsigned mode)
{
    if (mode >= APP_MUSIC_MODE_COUNT || !s_lock || osMutexAcquire(s_lock, 0U) != osOK)
        return false;
    s_public.mode = (uint8_t)mode; /* 模式不触碰文件、解码器、播放位置。 */
    osMutexRelease(s_lock);
    return true;
}

static void continue_after_eof(uint32_t serial)
{
    unsigned next, count;
    uint32_t random;
    osMutexAcquire(s_lock, osWaitForever);
    count = s_view.track_count;
    if (count && s_public.mode != APP_MUSIC_ONCE && s_command_serial == serial &&
        !s_cmd_stop && !s_cmd_scan && s_cmd_track < 0)
    {
        next = s_view.selected;
        if (s_public.mode == APP_MUSIC_REPEAT_ALL) next = (next + 1U) % count;
        else if (s_public.mode == APP_MUSIC_SHUFFLE && count > 1U)
        {
            random = app_platform_time_ms() ^ (s_epoch * 0x9E3779B9U);
            random ^= random << 13; random ^= random >> 17; random ^= random << 5;
            next = random % (count - 1U);
            if (next >= s_view.selected) ++next; /* 多首时排除刚播完的一首。 */
        }
        s_cmd_track = (int)next; s_cmd_pause = s_cmd_seek = false;
        ++s_command_serial; /* 后到的停止/选曲仍可覆盖此命令。 */
    }
    osMutexRelease(s_lock);
}

bool app_music_pause(bool paused)
{
    bool valid;
    if (!s_lock || osMutexAcquire(s_lock, 0U) != osOK) return false;
    valid = s_public.state == APP_MUSIC_PLAYING || s_public.state == APP_MUSIC_LOADING || s_public.state == APP_MUSIC_PAUSED;
    if (valid) s_cmd_pause = paused;
    osMutexRelease(s_lock); return valid;
}
bool app_music_seek(uint32_t target_ms, uint32_t track_epoch)
{
    bool valid;
    if (!s_lock || app_update_busy() || osMutexAcquire(s_lock, 0U) != osOK) return false;
    valid = track_epoch == s_public.track_epoch && s_public.duration_known && !s_public.indexing &&
            (s_public.state == APP_MUSIC_PLAYING || s_public.state == APP_MUSIC_PAUSED || s_public.state == APP_MUSIC_LOADING) &&
            !s_cmd_stop && s_cmd_track < 0 && !s_cmd_scan;
    if (valid)
    {
        s_seek_command_ms = target_ms > s_public.total_ms ? s_public.total_ms : target_ms;
        s_seek_command_epoch = track_epoch; s_cmd_seek = true;
        s_public.seeking = true; s_public.seek_target_ms = s_seek_command_ms;
    }
    osMutexRelease(s_lock); return valid;
}
bool app_music_next(int direction)
{
    unsigned next;
    if (!direction || !s_lock || app_update_busy() || osMutexAcquire(s_lock, 0U) != osOK) return false;
    if (!s_public.track_count || !s_public.scan_complete) { osMutexRelease(s_lock); return false; }
    next = direction > 0 ? (s_public.selected + 1U) % s_public.track_count :
                          (s_public.selected + s_public.track_count - 1U) % s_public.track_count;
    s_cmd_track = (int)next; s_cmd_stop = true; s_cmd_pause = s_cmd_scan = s_cmd_seek = false;
    ++s_command_serial; osMutexRelease(s_lock); return true;
}
void app_music_stop(void)
{
    if (!s_lock) return;
    osMutexAcquire(s_lock, osWaitForever);
    s_cmd_stop = true; s_cmd_scan = s_cmd_pause = s_cmd_seek = false; s_cmd_track = -1;
    ++s_command_serial; osMutexRelease(s_lock);
}
void app_music_volume(uint8_t percent)
{
    if (!s_lock) return;
    osMutexAcquire(s_lock, osWaitForever); s_volume = percent > 100U ? 100U : percent; osMutexRelease(s_lock);
}
bool app_music_busy(void)
{
    bool busy;
    if (!s_lock) return false;
    if (osMutexAcquire(s_lock, 0U) != osOK) return true;
    busy = s_busy || s_cmd_scan || s_cmd_track >= 0;
    osMutexRelease(s_lock); return busy;
}
static void progress(void)
{
    uint32_t current;
    if (!s_port) return;
    current = app_audio_port_music_played();
    if (current != s_port_previous) s_last_progress = app_platform_time_ms();
    s_played_frames += (uint32_t)(current - s_port_previous); s_port_previous = current;
    if (s_view.sample_rate) s_view.played_ms = (uint32_t)((uint64_t)s_played_frames * 1000U / s_view.sample_rate);
}
static void halt(void)
{ progress(); if (s_port) app_audio_port_stop(); s_port = false; }
static void fail(app_music_error_t error, app_music_stage_t stage)
{
    if (s_view.error == APP_MUSIC_ERROR_NONE) { s_view.error = error; s_diag.error_stage = stage; }
    halt(); s_view.state = APP_MUSIC_ERROR; s_stopping = true; s_indexing = s_seeking = s_seek_wait = false;
    /* Pending borrowed READ must still be consumed before closing/reusing memory. */
}
static bool mp3_name(const char *name, unsigned size)
{
    char path[APP_STORAGE_PATH_BYTES];
    if (size < 5U || size >= APP_MUSIC_NAME_BYTES || name[size] || memchr(name, 0, size)) return false;
    if (name[size-4U] != '.' || (name[size-3U] != 'm' && name[size-3U] != 'M') ||
        (name[size-2U] != 'p' && name[size-2U] != 'P') || name[size-1U] != '3') return false;
    (void)snprintf(path, sizeof(path), "music/%s", name); return app_storage_path_valid(path);
}
/* Length comes from each MPEG header, never guessed WAV offsets or one CBR bitrate.
 * 每帧独立算长度，完整帧才能交解码器，避免同步器吞掉半帧尾部；不支持free-format。 */
static bool header(const uint8_t *p, music_header_t *h)
{
    static const uint16_t high[] = {0,32,40,48,56,64,80,96,112,128,160,192,224,256,320};
    static const uint16_t low[] = {0,8,16,24,32,40,48,56,64,80,96,112,128,144,160};
    static const uint32_t rates[] = {44100U,48000U,32000U};
    unsigned version = (p[1] >> 3U) & 3U, bitrate = p[2] >> 4U, rate = (p[2] >> 2U) & 3U;
    if (p[0] != 255U || (p[1] & 0xE0U) != 0xE0U || version == 1U || ((p[1] >> 1U) & 3U) != 1U ||
        !bitrate || bitrate == 15U || rate == 3U) return false;
    h->rate = rates[rate] >> (version == 3U ? 0U : version == 2U ? 1U : 2U);
    h->bytes = (uint16_t)((version == 3U ? 144000UL : 72000UL) * (version == 3U ? high[bitrate] : low[bitrate]) / h->rate + ((p[2] >> 1U) & 1U));
    h->samples = version == 3U ? 1152U : 576U; h->channels = (p[3] >> 6U) == 3U ? 1U : 2U;
    return h->bytes >= 24U && h->bytes <= 1441U;
}
static void compact(void)
{
    if (!s_pending && s_front) { s_used -= s_front; memmove(s_input, s_input + s_front, s_used); s_buffer_offset += s_front; s_front = 0U; }
}
static void clear_pcm(void)
{ s_ring_head = s_ring_count = s_pcm_frames = s_pcm_position = 0U; }
static void begin_track(unsigned index)
{
    s_view.selected = (uint16_t)index; s_view.track_epoch = ++s_epoch;
    s_view.state = APP_MUSIC_LOADING; s_view.error = APP_MUSIC_ERROR_NONE;
    s_view.played_ms = s_view.total_ms = s_view.sample_rate = s_view.seek_target_ms = 0U;
    s_view.channels = s_view.index_percent = 0U; s_view.duration_known = false;
    memset(&s_diag, 0, sizeof(s_diag)); s_underrun_base = app_audio_port_music_underruns();
    s_used = s_front = s_tags = 0U; clear_pcm();
    s_file_size = s_read_offset = s_buffer_offset = s_bad_bytes = 0U;
    s_played_frames = s_port_previous = s_total_samples = s_scan_samples = s_scan_frames = s_decode_sample = 0U;
    s_anchor_count = 0U; s_anchor_stride = 1U;
    s_eof = s_tag_checked = s_paused = s_pause_draining = s_eof_draining = s_stopping = s_seeking = s_seek_wait = false;
    s_indexing = true; s_last_step = app_platform_time_ms(); app_mp3_decoder_reset(); s_phase = M_OPEN;
}
static void consume_command(uint32_t serial)
{
    osMutexAcquire(s_lock, osWaitForever);
    if (s_command_serial == serial) { s_cmd_scan = false; s_cmd_track = -1; }
    osMutexRelease(s_lock);
}
/* Downsample anchors in place when full. Preserve the initial frame and bound RAM
 * to 512 bytes; a late seek may decode more warm-up, never guess the sample time. */
static void add_anchor(void)
{
    unsigned i;
    if (s_scan_frames % s_anchor_stride) return;
    if (s_anchor_count == MUSIC_ANCHORS)
    {
        for (i = 0U; i < MUSIC_ANCHORS / 2U; ++i) s_anchors[i] = s_anchors[i * 2U];
        s_anchor_count = MUSIC_ANCHORS / 2U; s_anchor_stride *= 2U;
        if (s_scan_frames % s_anchor_stride) return;
    }
    s_anchors[s_anchor_count].offset = s_buffer_offset + s_front; s_anchors[s_anchor_count++].sample = s_scan_samples;
}
static bool start_port(void)
{
    if (s_port) return true;
    if (!app_audio_port_music_begin(s_view.sample_rate)) { fail(APP_MUSIC_ERROR_DEVICE, APP_MUSIC_STAGE_OUTPUT); return false; }
    s_port = true; s_port_previous = 0U; s_last_progress = app_platform_time_ms(); return true;
}
static void request_seek(uint32_t milliseconds, bool paused)
{
    uint64_t target = (uint64_t)milliseconds * s_view.sample_rate / 1000U;
    if (milliseconds >= s_view.total_ms || target > s_total_samples) target = s_total_samples;
    halt(); clear_pcm(); s_pause_draining = s_eof_draining = s_paused = false;
    s_target_sample = (uint32_t)target; s_seek_paused = paused; s_seek_wait = true; s_seeking = false;
    s_view.seek_target_ms = milliseconds > s_view.total_ms ? s_view.total_ms : milliseconds; s_view.state = APP_MUSIC_LOADING;
}
static void seek_ready(void)
{
    uint32_t warm = 10U * (s_view.sample_rate >= 32000U ? 1152U : 576U);
    uint32_t before = s_target_sample > warm ? s_target_sample - warm : 0U;
    unsigned i, selected = 0U;
    for (i = 0U; i < s_anchor_count && s_anchors[i].sample <= before; ++i) selected = i;
    s_seek_offset = s_anchors[selected].offset; s_decode_sample = s_anchors[selected].sample;
    s_seek_wait = false; s_seeking = true; s_tag_checked = true;
    app_mp3_decoder_reset(); s_phase = M_SEEK;
}
static void seek_arrived(void)
{
    s_seeking = false; s_played_frames = s_target_sample; s_port_previous = 0U;
    s_view.played_ms = (uint32_t)((uint64_t)s_played_frames * 1000U / s_view.sample_rate);
    s_paused = s_seek_paused; s_view.state = s_paused ? APP_MUSIC_PAUSED : APP_MUSIC_LOADING;
}
/* Return 1 advanced, 0 needs more input, -1 failed. */
static int tags(void)
{
    const uint8_t *p = s_input + s_front; unsigned available = s_used - s_front; uint32_t size;
    if (s_tag_checked) return 0;
    if (available < 10U) { if (s_eof) fail(APP_MUSIC_ERROR_FORMAT, APP_MUSIC_STAGE_INDEX); return 0; }
    if (memcmp(p, "ID3", 3U)) { s_tag_checked = true; return 1; }
    if (s_pending) return 0;
    if (++s_tags > 8U || p[3] < 2U || p[3] > 4U || p[4] == 255U || ((p[6] | p[7] | p[8] | p[9]) & 128U))
    { fail(APP_MUSIC_ERROR_FORMAT, APP_MUSIC_STAGE_INDEX); return -1; }
    size = ((uint32_t)p[6] << 21U) | ((uint32_t)p[7] << 14U) | ((uint32_t)p[8] << 7U) | p[9];
    size += 10U + (p[3] == 4U && (p[5] & 16U) ? 10U : 0U);
    if (size > s_file_size - s_buffer_offset - s_front) { fail(APP_MUSIC_ERROR_FORMAT, APP_MUSIC_STAGE_INDEX); return -1; }
    s_seek_offset = s_buffer_offset + s_front + size; s_phase = M_SEEK; return 1;
}
static int frame_available(music_header_t *h)
{
    unsigned available = s_used - s_front; const uint8_t *p = s_input + s_front;
    if (!available || (s_eof && available == 128U && !memcmp(p, "TAG", 3U))) return s_eof ? 2 : 0;
    if (available < 4U) { if (s_eof) fail(APP_MUSIC_ERROR_FORMAT, APP_MUSIC_STAGE_DECODE); return 0; }
    if (!header(p, h))
    {
        /* Resynchronize leading junk only. A hole inside an indexed stream cannot
         * silently alter the timeline. / 仅首帧前允许跳杂字节，流中损坏显式报错。 */
        if (s_indexing && !s_scan_frames && ++s_bad_bytes <= 65536U) { ++s_front; return 3; }
        fail(APP_MUSIC_ERROR_FORMAT, s_indexing ? APP_MUSIC_STAGE_INDEX : APP_MUSIC_STAGE_DECODE); return -1;
    }
    if (available < h->bytes) { if (s_eof) fail(APP_MUSIC_ERROR_FORMAT, APP_MUSIC_STAGE_DECODE); return 0; }
    if (s_view.sample_rate && (h->rate != s_view.sample_rate || h->channels != s_view.channels))
    { fail(APP_MUSIC_ERROR_FORMAT, APP_MUSIC_STAGE_INDEX); return -1; }
    return 1;
}
static void scan_input(bool paused)
{
    unsigned budget = 128U;
    while (budget-- && s_phase == M_STREAM && !s_stopping)
    {
        music_header_t h; int ready;
        if (!s_tag_checked) { if (!tags()) break; continue; }
        ready = frame_available(&h); if (ready == 3) continue; if (ready <= 0) break;
        if (ready == 2)
        {
            if (!s_scan_frames) { fail(APP_MUSIC_ERROR_FORMAT, APP_MUSIC_STAGE_INDEX); break; }
            s_total_samples = s_scan_samples;
            s_view.total_ms = (uint32_t)(((uint64_t)s_total_samples * 1000U + s_view.sample_rate - 1U) / s_view.sample_rate);
            s_view.duration_known = true; s_view.index_percent = 100U; s_indexing = false;
            request_seek(0U, paused); break;
        }
        if (!s_scan_frames) { s_view.sample_rate = h.rate; s_view.channels = h.channels; }
        if (UINT32_MAX - s_scan_samples < h.samples) { fail(APP_MUSIC_ERROR_FORMAT, APP_MUSIC_STAGE_INDEX); break; }
        add_anchor(); ++s_scan_frames; s_scan_samples += h.samples; s_front += h.bytes;
    }
    if (s_file_size && s_indexing) s_view.index_percent = (uint8_t)((uint64_t)(s_buffer_offset + s_front) * 100U / s_file_size);
}
/* Fill DMA first, then PCM ring, then decode. Dependent operations finish in one
 * turn instead of inserting 2ms sleeps between decoder and DMA-half refill.
 * 先补DMA再补PCM环再解码，不把必要的连续工作硬拆成多个睡眠周期。 */
static void pump(uint8_t volume)
{
    unsigned budget = 24U;
    while (budget-- && !s_stopping)
    {
        unsigned n, i, tail;
        if (s_ring_count && !s_seeking && !s_paused)
        {
            int wrote;
            if (!start_port()) break;
            n = MUSIC_RING_FRAMES - s_ring_head; if (n > s_ring_count) n = s_ring_count;
            wrote = app_audio_port_music_write(MUSIC_RING + s_ring_head * 2U, n, 2U, volume);
            if (wrote < 0) { fail(APP_MUSIC_ERROR_UNDERRUN, APP_MUSIC_STAGE_OUTPUT); break; }
            if (wrote) { s_ring_head = (s_ring_head + (unsigned)wrote) % MUSIC_RING_FRAMES; s_ring_count -= (unsigned)wrote; s_view.state = APP_MUSIC_PLAYING; continue; }
        }
        if (s_pcm_position < s_pcm_frames)
        {
            const int16_t *pcm = app_mp3_decoder_pcm();
            if (s_ring_count == MUSIC_RING_FRAMES || s_paused) break;
            tail = (s_ring_head + s_ring_count) % MUSIC_RING_FRAMES;
            n = MUSIC_RING_FRAMES - tail;
            if (n > MUSIC_RING_FRAMES - s_ring_count) n = MUSIC_RING_FRAMES - s_ring_count;
            if (n > s_pcm_frames - s_pcm_position) n = s_pcm_frames - s_pcm_position;
            for (i = 0U; i < n; ++i)
            {
                unsigned source = (s_pcm_position + i) * s_view.channels;
                MUSIC_RING[(tail + i) * 2U] = pcm[source]; MUSIC_RING[(tail + i) * 2U + 1U] = pcm[source + (s_view.channels == 2U ? 1U : 0U)];
            }
            s_pcm_position += n; s_ring_count += n; continue;
        }
        if (s_paused || (!s_seeking && s_ring_count == MUSIC_RING_FRAMES)) break;
        {
            music_header_t h; app_mp3_frame_t frame;
            int ready = frame_available(&h), samples; uint32_t begin, elapsed, hz;
            if (ready <= 0) break;
            if (ready == 2)
            {
                if (s_seeking) seek_arrived();
                if (!s_paused && !s_ring_count) s_eof_draining = true;
                break;
            }
            begin = app_audio_port_cycles(); samples = app_mp3_decoder_decode(s_input + s_front, h.bytes, &frame);
            elapsed = app_audio_port_cycles() - begin; hz = app_audio_port_cycle_hz();
            elapsed = hz ? (uint32_t)((uint64_t)elapsed * 1000000U / hz) : 0U;
            if (elapsed > s_diag.decode_peak_us) s_diag.decode_peak_us = elapsed;
            ++s_diag.decoded_frames;
            if (samples < 0 || frame.consumed_bytes != h.bytes || (samples > 0 && ((unsigned)samples != h.samples || frame.sample_rate != h.rate || frame.channels != h.channels)))
            { fail(APP_MUSIC_ERROR_FORMAT, APP_MUSIC_STAGE_DECODE); break; }
            s_front += h.bytes; s_pcm_frames = (unsigned)samples; s_pcm_position = 0U;
            if (s_seeking)
            {
                uint32_t end = s_decode_sample + h.samples;
                if (end <= s_target_sample) s_pcm_position = s_pcm_frames;
                else
                {
                    if (samples <= 0) { fail(APP_MUSIC_ERROR_FORMAT, APP_MUSIC_STAGE_SEEK); break; }
                    s_pcm_position = s_target_sample > s_decode_sample ? s_target_sample - s_decode_sample : 0U; seek_arrived();
                }
            }
            s_decode_sample += h.samples;
        }
    }
}
bool app_music_service_step(bool other_audio_busy)
{
    app_file_request_t q; app_file_reply_t a; app_storage_snapshot_t storage;
    bool stop, pause, scan, seek; int track; uint8_t volume;
    uint32_t now = app_platform_time_ms(), serial, seek_ms, seek_epoch;
    if (!s_lock) return false;
    osMutexAcquire(s_lock, osWaitForever);
    stop = s_cmd_stop; s_cmd_stop = false; pause = s_cmd_pause; scan = s_cmd_scan; track = s_cmd_track; volume = s_volume;
    serial = s_command_serial; seek = s_cmd_seek; s_cmd_seek = false; seek_ms = s_seek_command_ms; seek_epoch = s_seek_command_epoch;
    /* 由音频任务计时，离开音乐页仍生效。暂停定位不重计时；恢复/换歌/停止撤销。 */
    if (!pause || stop || scan || track >= 0 || s_view.error != APP_MUSIC_ERROR_NONE || s_phase == M_IDLE)
        s_pause_timer = false;
    else if (!s_pause_timer && s_view.state == APP_MUSIC_PAUSED)
    { s_pause_since = now; s_pause_timer = true; }
    else if (s_pause_timer && (uint32_t)(now - s_pause_since) >= 60000U)
    { stop = true; s_cmd_pause = false; s_pause_timer = false; }
    osMutexRelease(s_lock);
    if (s_port && now - s_last_step > s_diag.step_gap_peak_ms) s_diag.step_gap_peak_ms = now - s_last_step;
    s_last_step = now; app_runtime_storage_read(&storage);
    if (stop) { halt(); clear_pcm(); s_eof_draining = false; s_stopping = true; s_indexing = s_seeking = s_seek_wait = false; }
    if (s_phase != M_IDLE && (storage.state != APP_STORAGE_READY || storage.generation != s_generation)) fail(APP_MUSIC_ERROR_STORAGE, APP_MUSIC_STAGE_MEDIA);
    if (seek && !stop && seek_epoch == s_view.track_epoch && s_view.duration_known && s_file_open && !s_stopping) request_seek(seek_ms, pause);
    if (s_pending && app_storage_take(APP_STORAGE_AUDIO, &a))
    {
        uint32_t elapsed = now - s_last_io;
        s_pending = false; if (elapsed > s_diag.io_peak_ms) s_diag.io_peak_ms = elapsed;
        if (s_view.error == APP_MUSIC_ERROR_NONE || a.status != APP_FILE_OK) s_diag.backend_status = a.status;
        /* 保留第一个文件系统失败，CLOSE收尾不得覆盖原始FRESULT与操作种类。 */
        if(a.status != APP_FILE_OK && !s_diag.first_file_op) {
            s_diag.first_file_error=a.backend_error;
            s_diag.first_file_op=(uint32_t)s_operation+1U;
            s_diag.first_file_wait_ms=elapsed;
        }
        if (s_operation == APP_FILE_CLOSE)
        {
            s_file_open = false; s_phase = M_IDLE;
            if (a.status != APP_FILE_OK) fail(APP_MUSIC_ERROR_STORAGE, APP_MUSIC_STAGE_CLOSE);
            else if (s_eof_draining && !stop && s_view.error == APP_MUSIC_ERROR_NONE)
                continue_after_eof(serial); /* PCM排空且旧文件成功关闭后才决定下一首。 */
            s_eof_draining = false;
        }
        else if (s_operation == APP_FILE_DIR_CLOSE)
        { s_dir_open = false; s_phase = M_IDLE; s_view.scan_complete = a.status == APP_FILE_OK && !s_stopping; if (a.status != APP_FILE_OK) fail(APP_MUSIC_ERROR_STORAGE, APP_MUSIC_STAGE_CLOSE); }
        else if (a.status != APP_FILE_OK || a.generation != s_generation) fail(APP_MUSIC_ERROR_STORAGE, s_operation == APP_FILE_OPEN_READ ? APP_MUSIC_STAGE_OPEN : APP_MUSIC_STAGE_READ);
        else if (s_operation == APP_FILE_OPEN_READ) { s_file_open = true; s_file_size = a.file_size_bytes; s_phase = M_STREAM; }
        else if (s_operation == APP_FILE_DIR_OPEN) { s_dir_open = true; s_phase = M_DIRECTORY_NEXT; }
        else if (s_operation == APP_FILE_DIR_NEXT)
        {
            if (!a.size_bytes) s_phase = M_DIRECTORY_CLOSE;
            else if (!a.directory && a.size_bytes < sizeof(a.data) && mp3_name((const char *)a.data, a.size_bytes))
            {
                osMutexAcquire(s_lock, osWaitForever);
                if (s_view.track_count < APP_MUSIC_MAX_TRACKS) memcpy(s_tracks[s_view.track_count++].name, a.data, a.size_bytes + 1U);
                else s_view.library_full = true;
                osMutexRelease(s_lock); if (s_view.library_full) s_phase = M_DIRECTORY_CLOSE;
            }
        }
        else if (s_operation == APP_FILE_SEEK)
        { s_used = s_front = 0U; s_buffer_offset = s_read_offset = s_seek_offset; s_eof = s_seek_offset == s_file_size; s_phase = M_STREAM; }
        else if (s_operation == APP_FILE_READ_BULK)
        {
            if (s_read_offset > s_file_size || a.size_bytes > sizeof(s_input) - s_used || a.size_bytes > s_file_size - s_read_offset || (!a.size_bytes && s_read_offset != s_file_size))
                fail(APP_MUSIC_ERROR_STORAGE, APP_MUSIC_STAGE_READ);
            else { s_used += a.size_bytes; s_read_offset += a.size_bytes; s_diag.read_bytes += a.size_bytes; s_eof = s_read_offset == s_file_size; }
        }
    }
    if (s_pending && now - s_last_io > 4000U) fail(APP_MUSIC_ERROR_STORAGE, APP_MUSIC_STAGE_READ);
    if (s_stopping && !s_pending)
    {
        if (s_file_open) s_phase = M_CLOSE;
        else if (s_dir_open) s_phase = M_DIRECTORY_CLOSE;
        else { s_phase = M_IDLE; s_stopping = false; s_paused = false; if (s_view.error == APP_MUSIC_ERROR_NONE) s_view.state = APP_MUSIC_IDLE; }
    }
    if (s_phase == M_IDLE && !s_pending)
    {
        if (other_audio_busy && (scan || track >= 0)) { s_view.error = APP_MUSIC_ERROR_BUSY; s_view.state = APP_MUSIC_ERROR; consume_command(serial); }
        else if (scan || track >= 0)
        {
            s_generation = storage.generation; consume_command(serial);
            if (storage.state != APP_STORAGE_READY) fail(APP_MUSIC_ERROR_STORAGE, APP_MUSIC_STAGE_MEDIA);
            else if (scan) { s_view.track_count = s_view.selected = 0U; s_view.scan_complete = s_view.library_full = false; s_view.error = APP_MUSIC_ERROR_NONE; s_view.state = APP_MUSIC_SCANNING; s_stopping = false; s_phase = M_DIRECTORY; }
            else begin_track((unsigned)track);
        }
        else if (s_view.state == APP_MUSIC_SCANNING || (s_view.state != APP_MUSIC_ERROR && !s_paused)) s_view.state = APP_MUSIC_IDLE;
    }
    if (s_seek_wait && !s_pending && !s_stopping) seek_ready();
    if (s_phase == M_STREAM && !s_stopping)
    {
        compact(); progress();
        if (s_port && app_audio_port_music_write(NULL, 0U, 2U, volume) < 0) fail(APP_MUSIC_ERROR_UNDERRUN, APP_MUSIC_STAGE_OUTPUT);
        /* progress() may cross a tick/preemption boundary. Never subtract its
         * fresh timestamp from the older entry timestamp (unsigned underflow).
         * 进度更新后必须重新取时钟，旧now减新进度时间会下溢并误报欠载。 */
        if (s_port && app_platform_time_ms() - s_last_progress > 500U) fail(APP_MUSIC_ERROR_UNDERRUN, APP_MUSIC_STAGE_OUTPUT);
        if (s_indexing) scan_input(pause);
        else if (!s_seek_wait && !s_stopping)
        {
            if (s_seeking) s_seek_paused = pause;
            if (pause && !s_paused && !s_seeking) s_pause_draining = true;
            if (s_pause_draining || s_eof_draining)
            {
                bool done = !s_port;
                if (s_port && !app_audio_port_music_drain(&done)) fail(APP_MUSIC_ERROR_UNDERRUN, APP_MUSIC_STAGE_OUTPUT);
                if (done && !s_stopping) { halt(); if (s_pause_draining) { s_paused = true; s_pause_draining = false; s_view.state = APP_MUSIC_PAUSED; } else s_stopping = true; }
            }
            if (s_paused && !pause) { s_paused = false; s_view.state = APP_MUSIC_LOADING; }
            if (!s_stopping && !s_paused && !s_pause_draining && !s_eof_draining) pump(volume);
        }
    }
    memset(&q, 0, sizeof(q)); q.generation = s_generation;
    if (!s_pending)
    {
        bool issue = true;
        switch (s_phase)
        {
        case M_DIRECTORY: q.operation = APP_FILE_DIR_OPEN; strcpy(q.path, "music"); break;
        case M_DIRECTORY_NEXT: q.operation = APP_FILE_DIR_NEXT; break;
        case M_DIRECTORY_CLOSE: q.operation = APP_FILE_DIR_CLOSE; break;
        case M_OPEN: q.operation = APP_FILE_OPEN_READ; (void)snprintf(q.path, sizeof(q.path), "music/%s", s_tracks[s_view.selected].name); break;
        case M_SEEK: q.operation = APP_FILE_SEEK; q.offset_bytes = s_seek_offset; break;
        case M_CLOSE: q.operation = APP_FILE_CLOSE; break;
        case M_STREAM:
            if (s_stopping || s_seek_wait || s_paused || s_pause_draining || s_eof_draining || s_eof || s_used - s_front > MUSIC_INPUT_BYTES / 2U) issue = false;
            else { compact(); q.operation = APP_FILE_READ_BULK; q.size_bytes = (uint16_t)(sizeof(s_input) - s_used); q.read_buffer = s_input + s_used; }
            break;
        default: issue = false; break;
        }
        if (issue && app_storage_submit(APP_STORAGE_AUDIO, &q)) { s_pending = true; s_operation = q.operation; s_last_io = app_platform_time_ms(); }
    }
    publish(); return s_phase != M_IDLE || s_pending;
}
