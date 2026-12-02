/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_audio_playback.c
 * ZH: WAV分块回放。文件读取与DMA消费分开，缓冲生命周期必须覆盖DMA使用期。
 * EN: Chunked WAV playback.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_audio_playback.h"
#include "app_audio_port.h"
#include "app_storage.h"
#include "app_platform.h"
#include "app_wav.h"
#include "app_audio_denoise.h"
#include <string.h>
#define PLAY_BLOCKS 8U
typedef enum
{
    PLAY_OPEN,
    PLAY_HEADER,
    PLAY_SEEK, /* 头部预读可能越过旧44字节头，必须回到解析出的PCM起点。 */
    PLAY_DATA,
    PLAY_CLOSE,
    PLAY_DONE
} play_phase_t;
static play_phase_t s_phase;
static app_audio_snapshot_t s_view;
static uint32_t s_generation, s_remaining, s_progress_ms, s_data_offset;
static uint32_t s_sample_rate; /* 由当前WAV头确定，不能用录音默认频率解释历史文件。 */
static unsigned s_head, s_count, s_zero_halves;
static bool s_pending, s_open, s_running;
static bool s_denoise, s_denoise_tail;
#define s_queue ((int16_t (*)[APP_AUDIO_BLOCK_SAMPLES])app_audio_shared_blocks()) /* 录放音不能同时使用此池。 / Shared only across exclusive modes. */
static int16_t s_initial[APP_AUDIO_BLOCK_SAMPLES * 2U];
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: WAV分块回放中的辅助函数 end_play；具体数据流见下面的调用和返回分支。
 * EN: Helper end_play in Chunked WAV playback; see calls and return branches for its data flow.
 * 参数 / Parameters: app_audio_error_t error
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_audio_port_stop
 */
static void end_play(app_audio_error_t error)
{
    if (s_running)
    {
        app_audio_port_stop();
        s_running = false;
    }
    app_audio_denoise_end(); s_denoise=false; /* Release CCM only after the current processing call has returned. */
    if (error != APP_AUDIO_ERROR_NONE)
        s_view.error = error;
    s_phase = s_open ? PLAY_CLOSE : PLAY_DONE;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: WAV分块回放中的辅助函数 app_audio_playback_begin；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_playback_begin in Chunked WAV playback; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *path, uint32_t generation
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memset, strncpy
 */
void app_audio_playback_begin(const char *path, uint32_t generation)
{
    app_audio_denoise_end(); s_denoise=s_denoise_tail=false; /* 每段开始重新选择处理模式。 */
    memset(&s_view, 0, sizeof(s_view));
    strncpy(s_view.path, path, sizeof(s_view.path) - 1U);
    s_view.state = APP_AUDIO_PREPARING;
    s_generation = generation;
    s_phase = PLAY_OPEN;
    s_pending = s_open = s_running = false;
    s_head = s_count = s_zero_halves = 0U;
    s_remaining = 0U;
    s_data_offset = 0U;
    s_sample_rate = 0U; /* 新文件重新解析，禁止沿用上一段录音的播放时钟。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: WAV分块回放：推进一个状态机步骤（app_audio_playback_step）。
 * EN: Chunked WAV playback: advance one state-machine step (app_audio_playback_step).
 * 参数 / Parameters: bool stop, uint8_t volume, app_audio_snapshot_t *snapshot
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_storage_take, end_play, app_wav_pcm16_mono, memset, memcpy, app_audio_port_stop, app_audio_wave_feed, app_audio_port_play_start, app_platform_time_ms, app_audio_port_play_ready ...
 * 异步 / Async: 入队成功不是磁盘成功；后续取回复才知道结果。 / Enqueue success is not disk completion; consume the reply.
 */
bool app_audio_playback_step(bool stop, uint8_t volume, app_audio_snapshot_t *snapshot)
{
    app_file_request_t q;
    app_file_reply_t a;
    if (s_pending)
    {
        if (!app_storage_take(APP_STORAGE_AUDIO, &a))
        {
            /* 仍需维护播放DMA，磁盘等待绝不能阻止填充空闲半区。 */
        }
        else
        {
            s_pending = false;
            if (s_phase == PLAY_CLOSE)
            {
                s_open = false;
                s_phase = PLAY_DONE;
                if (a.status != APP_FILE_OK)
                    s_view.error = APP_AUDIO_ERROR_STORAGE;
            }
            else if (a.status != APP_FILE_OK)
                end_play(APP_AUDIO_ERROR_STORAGE);
            else if (s_phase == PLAY_OPEN)
            {
                s_open = true;
                s_phase = PLAY_HEADER;
            }
            else if (s_phase == PLAY_HEADER)
            {
                uint32_t rate;
                if (a.size_bytes > sizeof(a.data) ||
                    !app_wav_parse_pcm16_mono(a.data, a.size_bytes, a.file_size_bytes,
                                             &rate, &s_remaining, &s_data_offset) ||
                    (rate != 15997U && rate != 16000U && rate != 47991U && rate != 48000U))
                    end_play(APP_AUDIO_ERROR_FORMAT);
                else {
                    s_sample_rate = rate; /* 只有文件格式和采样率都通过才允许启动。 */
                    s_denoise = s_remaining && strncmp(s_view.path,"voice/",6U)==0 && app_audio_denoise_begin(rate);
                    s_denoise_tail=s_denoise;
                    s_phase = PLAY_SEEK;
                }
            }
            else if (s_phase == PLAY_SEEK)
                s_phase = PLAY_DATA; /* 固定滤波直接从PCM首样本处理，不再预学习或第二次seek。 */
            else if (s_phase == PLAY_DATA)
            {
                unsigned wanted = s_remaining > APP_STORAGE_BLOCK_BYTES ? APP_STORAGE_BLOCK_BYTES
                                                                        : (unsigned)s_remaining;
                if (a.size_bytes != wanted)
                    end_play(APP_AUDIO_ERROR_STORAGE);
                else
                {
                    int16_t *dst = s_queue[(s_head + s_count) % PLAY_BLOCKS];
                    memset(dst, 0, APP_STORAGE_BLOCK_BYTES);
                    memcpy(dst, a.data, a.size_bytes);
                    if(s_denoise)app_audio_denoise_block(dst); /* 入播放队列前处理CPU副本，原文件不写回。 */
                    s_remaining -= a.size_bytes;
                    ++s_count;
                }
            }
        }
    }
    /* 先取走未完成请求，才可CLOSE；停止DMA可以立即执行。 */
    if (stop)
    {
        if (s_running)
        {
            app_audio_port_stop();
            s_running = false;
        }
        if (!s_pending)
            end_play(APP_AUDIO_ERROR_NONE);
    }
    if(!stop && s_phase==PLAY_DATA && !s_remaining && !s_pending && s_denoise_tail && s_count<PLAY_BLOCKS) {
        int16_t *tail=s_queue[(s_head+s_count)%PLAY_BLOCKS];
        memset(tail,0,APP_STORAGE_BLOCK_BYTES);app_audio_denoise_block(tail);
        ++s_count;s_denoise_tail=false; /* 给窄带滤波短暂零输入收尾，源样本已全部按序处理。 */
    }
    if (!stop && s_view.error == APP_AUDIO_ERROR_NONE && s_phase == PLAY_DATA && !s_running &&
        (s_count == PLAY_BLOCKS || (!s_remaining && !s_pending)))
    {
        unsigned i;
        if (!s_count)
            end_play(APP_AUDIO_ERROR_NONE);
        else
        {
            memset(s_initial, 0, sizeof(s_initial));
            for (i = 0U; i < 2U && s_count; ++i)
            {
                memcpy(s_initial + i * APP_AUDIO_BLOCK_SAMPLES, s_queue[s_head],
                       APP_STORAGE_BLOCK_BYTES);
                s_head = (s_head + 1U) % PLAY_BLOCKS;
                --s_count;
            }
            app_audio_wave_feed(s_initial, APP_AUDIO_BLOCK_SAMPLES * 2U);
            /* 只有录音目录启用人声回放电平；桌宠等普通WAV继续原音量。 */
            if (!app_audio_port_play_start_profile(s_initial, volume, s_sample_rate,
                                                   strncmp(s_view.path, "voice/", 6U) == 0))
                end_play(APP_AUDIO_ERROR_DEVICE);
            else
            {
                s_running = true;
                s_progress_ms = app_platform_time_ms();
                s_view.state = APP_AUDIO_PLAYING;
            }
        }
    }
    if (s_running)
    {
        app_capture_result_t ready = app_audio_port_play_ready();
        if (ready == APP_CAPTURE_EMPTY && (uint32_t)(app_platform_time_ms() - s_progress_ms) > 250U)
            ready = APP_CAPTURE_ERROR;
        if (ready == APP_CAPTURE_BLOCK)
        {
            const int16_t *data = s_count ? s_queue[s_head] : NULL;
            if (data)
                app_audio_wave_feed(data, APP_AUDIO_BLOCK_SAMPLES);
            if (!s_count && (s_remaining || s_pending))
            {
                app_audio_port_stop();
                s_running = false;
                s_view.error = APP_AUDIO_ERROR_OVERRUN;
                /* 保留PLAY_DATA直到在途READ被消费，避免把它当CLOSE回复。 */
                if (!s_pending)
                    end_play(s_view.error);
            }
            else if (app_audio_port_play_feed(data, volume) != APP_CAPTURE_BLOCK)
            {
                app_audio_port_stop();
                s_running = false;
                s_view.error = APP_AUDIO_ERROR_OVERRUN;
                if (!s_pending)
                    end_play(s_view.error);
            }
            else
            {
                s_progress_ms = app_platform_time_ms();
                if (s_count)
                {
                    s_head = (s_head + 1U) % PLAY_BLOCKS;
                    --s_count;
                    s_zero_halves = 0U;
                }
                else if (++s_zero_halves >= 2U)
                    end_play(APP_AUDIO_ERROR_NONE);
            }
        }
        else if (ready == APP_CAPTURE_LOST || ready == APP_CAPTURE_ERROR)
        {
            app_audio_port_stop();
            s_running = false;
            s_view.error =
                ready == APP_CAPTURE_LOST ? APP_AUDIO_ERROR_OVERRUN : APP_AUDIO_ERROR_DEVICE;
            if (!s_pending)
                end_play(s_view.error);
        }
    }
    if (s_view.error != APP_AUDIO_ERROR_NONE && !s_pending)
        end_play(s_view.error);
    memset(&q, 0, sizeof(q));
    q.generation = s_generation;
    if (!s_pending)
    {
        bool issue = true;
        switch (s_phase)
        {
        case PLAY_OPEN:
            q.operation = APP_FILE_OPEN_READ;
            strcpy(q.path, s_view.path);
            break;
        case PLAY_HEADER:
            q.operation = APP_FILE_READ;
            q.size_bytes = APP_STORAGE_BLOCK_BYTES; /* 最多512字节；短旧文件允许实际返回更少。 */
            break;
        case PLAY_SEEK:
            q.operation = APP_FILE_SEEK;
            q.offset_bytes = s_data_offset;
            break;
        case PLAY_DATA:
            if (s_count == PLAY_BLOCKS || !s_remaining || stop)
            {
                issue = false;
                break;
            }
            q.operation = APP_FILE_READ;
            q.size_bytes =
                (uint16_t)(s_remaining > APP_STORAGE_BLOCK_BYTES ? APP_STORAGE_BLOCK_BYTES
                                                                 : s_remaining);
            break;
        case PLAY_CLOSE:
            q.operation = APP_FILE_CLOSE;
            break;
        default:
            issue = false;
            break;
        }
        if (issue)
            s_pending = app_storage_submit(APP_STORAGE_AUDIO, &q);
    }
    if (s_phase == PLAY_DONE)
        s_view.state = s_view.error == APP_AUDIO_ERROR_NONE ? APP_AUDIO_IDLE : APP_AUDIO_ERROR;
    *snapshot = s_view;
    return s_phase == PLAY_DONE;
}
