/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_audio.c
 * ZH: audio 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for audio.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_audio.h"
#include "app_music.h"
#include "app_audio_port.h"
#include "app_mp3_decoder.h"
#include "app_storage.h"
#include "app_runtime.h"
#include "cmsis_os2.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static bool playing;
static unsigned played;
static bool voice_playback_profile; /* 记录服务选择的档位，检验录音与桌宠不会混用。 */
static bool locked, pending, held, device_ok = true, recording, media = true, fail_write;
static app_file_request_t request;
static unsigned blocks, closes;
static uint32_t now, position, file_size;
static uint8_t file_data[APP_AUDIO_SAMPLE_RATE * 2U * 8U + 512U]; /* 容纳当前采样率的无语音超时测试。 */
static unsigned speech_blocks;
static bool pattern_blocks;
static unsigned pattern_sequence;
static bool speaker_choice, inject_speaker_request;
static unsigned speaker_calls;
#ifndef REAL_MP3_RECORD_WORKSPACE
static int16_t record_loan[APP_MP3_RECORD_SAMPLES];
int16_t *app_mp3_decoder_record_buffer(void) { return record_loan; }
#endif
void app_audio_port_speaker(bool enabled)
{
    assert(!locked); /* The service must release its lock before calling the hardware boundary. */
    speaker_choice = enabled;
    ++speaker_calls;
    if (inject_speaker_request) {
        inject_speaker_request = false;
        assert(app_audio_set_speaker(!enabled)); /* Model a newer UI request before worker publication. */
    }
}
/* Legacy recorder/WAV regression isolates music; its real streaming tests live in diagnostics. */
bool app_music_start(void) { return true; }
static bool mock_music_busy, mock_usb_busy;
bool app_usb_storage_busy(void) { return mock_usb_busy; }
bool app_music_busy(void) { return mock_music_busy; }
bool app_music_service_step(bool other_busy) { (void)other_busy; return false; }
bool app_music_read(app_music_snapshot_t *out) { memset(out, 0, sizeof(*out)); return true; }
void app_music_stop(void) {}
void app_music_volume(uint8_t value) { (void)value; }
void app_audio_service_step(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: audio 主机测试替身/断言中的辅助函数 osMutexNew；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexNew in Host test fixtures and assertions for audio; see calls and return branches for its data flow.
 * 参数 / Parameters: const osMutexAttr_t *attr
 * 返回类型 / Return type: osMutexId_t
 */
osMutexId_t osMutexNew(const osMutexAttr_t *attr)
{
    (void)attr;
    return &locked;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: audio 主机测试替身/断言中的辅助函数 osMutexAcquire；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexAcquire in Host test fixtures and assertions for audio; see calls and return branches for its data flow.
 * 参数 / Parameters: osMutexId_t id, uint32_t ticks
 * 返回类型 / Return type: osStatus_t
 * 阅读下游调用 / Follow calls: assert
 */
osStatus_t osMutexAcquire(osMutexId_t id, uint32_t ticks)
{
    (void)id;
    (void)ticks;
    if (locked) { assert(ticks == 0U); return osError; }
    locked = true;
    return osOK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: audio 主机测试替身/断言中的辅助函数 osMutexRelease；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexRelease in Host test fixtures and assertions for audio; see calls and return branches for its data flow.
 * 参数 / Parameters: osMutexId_t id
 * 返回类型 / Return type: osStatus_t
 * 阅读下游调用 / Follow calls: assert
 */
osStatus_t osMutexRelease(osMutexId_t id)
{
    (void)id;
    assert(locked);
    locked = false;
    return osOK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: audio 主机测试替身/断言中的辅助函数 osDelay；具体数据流见下面的调用和返回分支。
 * EN: Helper osDelay in Host test fixtures and assertions for audio; see calls and return branches for its data flow.
 * 参数 / Parameters: uint32_t ticks
 * 返回类型 / Return type: void
 */
void osDelay(uint32_t ticks)
{
    now += ticks;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: audio 主机测试替身/断言中的辅助函数 app_platform_time_ms；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_time_ms in Host test fixtures and assertions for audio; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 */
uint32_t app_platform_time_ms(void)
{
    return now;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: audio 主机测试替身/断言中的辅助函数 app_runtime_progress；具体数据流见下面的调用和返回分支。
 * EN: Helper app_runtime_progress in Host test fixtures and assertions for audio; see calls and return branches for its data flow.
 * 参数 / Parameters: app_task_id_t task
 * 返回类型 / Return type: void
 */
void app_runtime_progress(app_task_id_t task)
{
    (void)task;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: audio 主机测试替身/断言：读取（app_runtime_storage_read）。
 * EN: Host test fixtures and assertions for audio: read (app_runtime_storage_read).
 * 参数 / Parameters: app_storage_snapshot_t *s
 * 返回类型 / Return type: void
 */
void app_runtime_storage_read(app_storage_snapshot_t *s)
{
    s->state = media ? APP_STORAGE_READY : APP_STORAGE_ABSENT;
    s->generation = 7;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: audio 主机测试替身/断言：启动/初始化（app_audio_port_record_start）。
 * EN: Host test fixtures and assertions for audio: start/initialize (app_audio_port_record_start).
 * 返回类型 / Return type: bool
 */
static unsigned started_probe;
bool app_audio_port_record_start(void)
{
    recording = device_ok;
    return device_ok;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: audio 主机测试替身/断言：请求停止（app_audio_port_stop）。
 * EN: Host test fixtures and assertions for audio: request stop (app_audio_port_stop).
 * 返回类型 / Return type: void
 */
bool app_audio_port_record_start_probe(unsigned profile) { assert(profile <= 14U); started_probe = profile; return app_audio_port_record_start(); }
void app_audio_port_record_wait(uint32_t ticks) { assert(ticks==20U); }
void app_audio_port_stop(void)
{
    recording = false;
    playing = false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: audio 主机测试替身/断言：校验有效性（app_storage_path_valid）。
 * EN: Host test fixtures and assertions for audio: validate (app_storage_path_valid).
 * 参数 / Parameters: const char *p
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: strstr
 */
bool app_storage_path_valid(const char *p)
{
    return p && *p && !strstr(p, "..");
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: audio 主机测试替身/断言：启动/初始化（app_audio_port_play_start）。
 * EN: Host test fixtures and assertions for audio: start/initialize (app_audio_port_play_start).
 * 参数 / Parameters: const int16_t *p, uint8_t v
 * 返回类型 / Return type: bool
 */
bool app_audio_port_play_start(const int16_t *p, uint8_t v)
{
    (void)p;
    (void)v;
    playing = device_ok;
    played = 0;
    return device_ok;
}
bool app_audio_port_play_start_rate(const int16_t *p, uint8_t v, uint32_t rate)
{
    assert(rate == 15997U || rate == 16000U || rate == 47991U || rate == 48000U);
    return app_audio_port_play_start(p, v);
}
bool app_audio_port_play_start_profile(const int16_t *p, uint8_t v, uint32_t rate, bool voice)
{
    voice_playback_profile = voice;
    return app_audio_port_play_start_rate(p, v, rate);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: audio 主机测试替身/断言中的辅助函数 app_audio_port_play_ready；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_port_play_ready in Host test fixtures and assertions for audio; see calls and return branches for its data flow.
 * 返回类型 / Return type: app_capture_result_t
 */
app_capture_result_t app_audio_port_play_ready(void)
{
    return playing ? APP_CAPTURE_BLOCK : APP_CAPTURE_ERROR;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: audio 主机测试替身/断言中的辅助函数 app_audio_port_play_feed；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_port_play_feed in Host test fixtures and assertions for audio; see calls and return branches for its data flow.
 * 参数 / Parameters: const int16_t *p, uint8_t v
 * 返回类型 / Return type: app_capture_result_t
 */
app_capture_result_t app_audio_port_play_feed(const int16_t *p, uint8_t v)
{
    (void)p;
    (void)v;
    played++;
    return APP_CAPTURE_BLOCK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: audio 主机测试替身/断言中的辅助函数 app_audio_port_capture；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_port_capture in Host test fixtures and assertions for audio; see calls and return branches for its data flow.
 * 参数 / Parameters: int16_t *dst
 * 返回类型 / Return type: app_capture_result_t
 * 阅读下游调用 / Follow calls: assert
 */
app_capture_result_t app_audio_port_capture(int16_t *dst)
{
    unsigned i;
    assert(recording);
    if (!blocks)
        return APP_CAPTURE_EMPTY;
    --blocks;
    for (i = 0; i < 256; i++)
        dst[i] = speech_blocks ? (i & 1U ? 2500 : -2500) : (int16_t)i;
    if (speech_blocks)
        --speech_blocks;
    if (pattern_blocks) {
        for (i = 0; i < 256U; ++i) dst[i] = (int16_t)(pattern_sequence * 257U + i);
        ++pattern_sequence;
    }
    return APP_CAPTURE_BLOCK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 复制文件请求到空闲邮箱；成功仅表示入队，不表示文件操作完成。
 * EN: Copy a request into an idle mailbox; acceptance does not mean file I/O completed.
 * 参数 / Parameters: app_storage_client_t client, const app_file_request_t *q
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert
 */
bool app_storage_submit(app_storage_client_t client, const app_file_request_t *q)
{
    assert(client == APP_STORAGE_AUDIO);
    assert(!pending);
    if ((started_probe == 3U || started_probe == 13U || started_probe == 14U) && q->operation == APP_FILE_WRITE_BULK) assert(!recording);
    request = *q;
    pending = true;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 只取走已完成邮箱中的回复，随后通道才重新可用。
 * EN: Consume a completed reply before the mailbox can be reused.
 * 参数 / Parameters: app_storage_client_t client, app_file_reply_t *a
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset, memcpy, assert
 */
bool app_storage_take(app_storage_client_t client, app_file_reply_t *a)
{
    (void)client;
    if (!pending || held)
        return false;
    pending = false;
    memset(a, 0, sizeof(*a));
    a->status = APP_FILE_OK;
    switch (request.operation)
    {
    case APP_FILE_MKDIR:
        a->status = APP_FILE_EXISTS;
        break;
    case APP_FILE_OPEN_READ:
        position = 0;
        break;
    case APP_FILE_READ:
        a->size_bytes = (uint16_t)(request.size_bytes > file_size - position ? file_size - position
                                                                             : request.size_bytes);
        memcpy(a->data, file_data + position, a->size_bytes);
        position += a->size_bytes;
        a->file_size_bytes = file_size;
        break;
    case APP_FILE_CREATE_NEW:
        position = file_size = 0;
        break;
    case APP_FILE_SEEK:
        position = request.offset_bytes;
        break;
    case APP_FILE_WRITE:
    case APP_FILE_WRITE_BULK:
        if (fail_write)
        {
            a->status = APP_FILE_BACKEND_ERROR;
            break;
        }
        assert(position + request.size_bytes <= sizeof(file_data));
        memcpy(file_data + position, request.operation == APP_FILE_WRITE_BULK ? request.write_buffer : request.data, request.size_bytes);
        position += request.size_bytes;
        if (position > file_size)
            file_size = position;
        a->size_bytes = request.size_bytes;
        break;
    case APP_FILE_CLOSE:
        closes++;
        break;
    default:
        break;
    }
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: audio 主机测试替身/断言中的辅助函数 tick；具体数据流见下面的调用和返回分支。
 * EN: Helper tick in Host test fixtures and assertions for audio; see calls and return branches for its data flow.
 * 返回类型 / Return type: app_audio_snapshot_t
 * 阅读下游调用 / Follow calls: app_audio_service_step, assert, app_audio_read
 */
static bool mock_quiet_ui_ack = true;
static app_audio_snapshot_t tick(void)
{
    app_audio_snapshot_t s;
    if (mock_quiet_ui_ack) app_audio_record_ui_ready();
    app_audio_service_step();
    if (mock_quiet_ui_ack) app_audio_record_ui_ready();
    now += 2;
    assert(app_audio_read(&s));
    return s;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: audio 主机测试替身/断言中的辅助函数 begin；具体数据流见下面的调用和返回分支。
 * EN: Helper begin in Host test fixtures and assertions for audio; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: assert, app_audio_record, app_audio_read, tick
 */
static void begin(void)
{
    unsigned i;
    assert(app_audio_record());
    assert(!app_audio_record());
    assert(!app_audio_pet_greeting());
    {
        app_audio_snapshot_t state;
        assert(app_audio_read(&state) && state.state == APP_AUDIO_PREPARING);
    }
    for (i = 0; i < 6; i++)
        tick();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: audio 主机测试替身/断言中的辅助函数 drain；具体数据流见下面的调用和返回分支。
 * EN: Helper drain in Host test fixtures and assertions for audio; see calls and return branches for its data flow.
 * 返回类型 / Return type: app_audio_snapshot_t
 * 阅读下游调用 / Follow calls: tick, assert
 */
static app_audio_snapshot_t drain(void)
{
    unsigned i;
    app_audio_snapshot_t s;
    for (i = 0; i < 80; i++)
    {
        s = tick();
        if (s.state == APP_AUDIO_IDLE || s.state == APP_AUDIO_ERROR)
            return s;
    }
    assert(0);
    return s;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: audio 主机测试替身/断言：取得（get32）。
 * EN: Host test fixtures and assertions for audio: get (get32).
 * 参数 / Parameters: unsigned n
 * 返回类型 / Return type: uint32_t
 */
static uint32_t get32(unsigned n)
{
    return (uint32_t)file_data[n] | ((uint32_t)file_data[n + 1] << 8) |
           ((uint32_t)file_data[n + 2] << 16) | ((uint32_t)file_data[n + 3] << 24);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: audio 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for audio: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: assert, app_audio_start, app_audio_wave_feed, app_audio_wave_read, begin, tick, app_audio_stop, drain, memcmp, get32 ...
 */
int main(void)
{
    app_audio_snapshot_t s;
    unsigned i;
    assert(!app_audio_set_speaker(false)); /* No mutex exists before start. */
    assert(app_audio_start());
    assert(app_audio_read(&s) && s.speaker_enabled && !speaker_calls);
    assert(app_audio_set_speaker(false));
    assert(app_audio_read(&s) && !s.speaker_enabled && !speaker_calls);
    s = tick();
    assert(!s.speaker_enabled && !speaker_choice && speaker_calls == 1U);
    locked = true;
    assert(!app_audio_set_speaker(true)); /* Busy must reject without changing the accepted choice. */
    locked = false;
    assert(app_audio_read(&s) && !s.speaker_enabled);
    inject_speaker_request = true;
    s = tick();
    assert(s.speaker_enabled && !speaker_choice); /* Publication must retain the newer request. */
    s = tick();
    assert(s.speaker_enabled && speaker_choice);
    assert(app_audio_set_speaker(false));
    {
        int16_t pcm[256];
        app_audio_wave_t wave;
        unsigned i;
        extern void app_audio_wave_feed(const int16_t *, unsigned);
        for (i = 0; i < 256; i++)
            pcm[i] = (i & 1) ? 32767 : -32768;
        app_audio_wave_feed(pcm, 256);
        assert(app_audio_wave_read(&wave) && wave.sequence == 1);
        for (i = 0; i < 64; i++)
            assert(wave.low[i] == -32768 && wave.high[i] == 32767);
    }
    begin();
    assert(recording);
    assert(app_audio_read(&s) && !s.speaker_enabled && !speaker_choice); /* Recording clears its own state, not route preference. */
    blocks = 3;
    for (i = 0; i < 4; i++)
        tick();
    app_audio_stop();
    s = drain();
    assert(s.state == APP_AUDIO_IDLE && s.recorded_bytes == 1536 && closes == 1 && !recording);
    assert(!s.speaker_enabled && !speaker_choice);
    assert(!memcmp(file_data, "RIFF", 4) && !memcmp(file_data + 8, "WAVEfmt ", 8));
    assert(get32(24) == APP_AUDIO_SAMPLE_RATE && get32(28) == APP_AUDIO_SAMPLE_RATE * 2U &&
           get32(508) == 1536 && get32(4) == 2040 && file_size == 2048);
    assert(!memcmp(file_data + 36U, "JUNK", 4U) && get32(40) == 460U && !memcmp(file_data + 504U, "data", 4U));
    assert(app_audio_play("voice/REC0001.wav"));
    assert(!app_audio_record());
    s = drain();
    assert(s.state == APP_AUDIO_IDLE && !playing && played >= 2 && voice_playback_profile);
    {
        char last_recording[32];
        uint32_t last_bytes = s.recorded_bytes;
        strcpy(last_recording, s.path);
        media = false; assert(!app_audio_pet_greeting()); media = true;
        mock_usb_busy = true; assert(!app_audio_pet_greeting()); mock_usb_busy = false;
        mock_music_busy = true; assert(!app_audio_pet_greeting()); mock_music_busy = false;
        locked = true; assert(!app_audio_pet_greeting()); locked = false;
        assert(!pending && !playing && !speaker_choice);
        assert(app_audio_pet_greeting());
        assert(!app_audio_pet_greeting() && !app_audio_play("voice/REC0001.wav") && !app_audio_record());
        s = tick();
        assert(speaker_choice && !s.speaker_enabled); /* Temporary route retains preference. */
        assert(!strcmp(request.path, "pet/greeting.wav"));
        s = drain(); tick();
        assert(s.state == APP_AUDIO_IDLE && !playing && !speaker_choice);
        assert(!strcmp(s.path, last_recording) && s.recorded_bytes == last_bytes);
        assert(!voice_playback_profile); /* 桌宠没有继承刚才录音回放的12dB提升。 */
        assert(app_audio_pet_greeting());
        mock_music_busy = true; tick(); mock_music_busy = false; s = tick();
        assert(s.state == APP_AUDIO_IDLE && !playing && !pending && !speaker_choice);
        assert(app_audio_pet_greeting());
        mock_usb_busy = true; s = tick(); mock_usb_busy = false;
        assert(s.state == APP_AUDIO_IDLE && !playing && !pending && !speaker_choice);
        assert(app_audio_pet_greeting());
        media = false; s = tick(); media = true;
        assert(s.state == APP_AUDIO_IDLE && !playing && !pending && !speaker_choice);
        assert(app_audio_pet_greeting()); tick();
        assert(app_audio_set_speaker(true)); /* User changes during cue must survive cleanup. */
        s = drain(); tick();
        assert(s.state == APP_AUDIO_IDLE && speaker_choice);
        assert(app_audio_set_speaker(false));
        assert(app_audio_pet_greeting()); tick(); app_audio_stop();
        s = drain(); tick();
        assert(s.state == APP_AUDIO_IDLE && !playing && !speaker_choice && !pending);
        assert(!strcmp(s.path, last_recording));
        file_data[0] = 'X';
        assert(app_audio_pet_greeting());
        s = drain(); tick();
        assert(s.error == APP_AUDIO_ERROR_FORMAT && !playing && !speaker_choice && !pending);
        file_data[0] = 'R';
        assert(app_audio_pet_greeting()); /* Repairing the optional file must not require a reboot. */
        s = drain(); tick();
        assert(s.state == APP_AUDIO_IDLE && !strcmp(s.path, last_recording));
        puts("PASS pet cue: idle-only, SD/USB/music/recording/WAV exclusion, duplicate/lock rejection, pending race cancellation, temporary speaker, stop cleanup and preserved recording");
    }
    assert(!app_audio_play("../bad.wav"));
    file_data[0] = 'X';
    assert(app_audio_play("voice/bad.wav"));
    s = drain();
    assert(s.error == APP_AUDIO_ERROR_FORMAT && !playing);
    media = false;
    assert(app_audio_record());
    s = tick();
    assert(s.state == APP_AUDIO_ERROR && s.error == APP_AUDIO_ERROR_STORAGE);
    media = true;
    device_ok = false;
    begin();
    s = drain();
    assert(s.state == APP_AUDIO_ERROR && s.error == APP_AUDIO_ERROR_DEVICE && !recording);
    device_ok = true;
    {
        unsigned j;
        mock_quiet_ui_ack=false; blocks=0;
        assert(app_audio_record());
        for(j=0;j<10;++j)tick();
        assert(!recording && app_audio_record_quiet()==18U);
        locked=true; assert(app_audio_record_quiet()==18U); locked=false; /* 短暂锁竞争不能撤销安静模式。 */
        app_audio_record_ui_ready(); tick();
        assert(recording && app_audio_record_quiet()==18U);
        app_audio_stop(); s=drain(); assert(!app_audio_record_quiet() && s.state==APP_AUDIO_IDLE);
        assert(app_audio_record()); for(j=0;j<10;++j)tick();
        assert(!recording); /* 新会话没有继承上一段ready。 */
        now+=2001U; s=drain();
        assert(!recording && s.state==APP_AUDIO_ERROR && s.error==APP_AUDIO_ERROR_DEVICE && !app_audio_record_quiet());
        assert(app_audio_record()); for(j=0;j<10;++j)tick();
        app_audio_stop(); s=drain(); assert(s.state==APP_AUDIO_IDLE && !app_audio_record_quiet());
        mock_quiet_ui_ack=true;
        puts("PASS quiet production: capture waits for UI DMA acknowledgement, fresh handshake each session, bounded timeout, stop-before-ready and cleanup");
    }
    assert(!app_audio_record_probe(15U));
    for (i = 1U; i <= 14U; ++i) {
        unsigned j; app_audio_diag_t diag;
        assert(app_audio_record_probe(i)); assert(!app_audio_record_probe(0U));
        for (j = 0; j < 6U; ++j) tick();
        assert(recording && started_probe == i);
        assert(app_audio_record_quiet() == ((i == 6U || i == 9U || i == 12U || i == 13U || i == 14U) ? 3U : i == 7U ? 2U : i == 8U ? 1U : i == 10U ? 4U : i == 11U ? 8U : 0U));
        assert(app_audio_diag_read(&diag) && diag.probe == i);
        app_audio_stop(); s=drain(); assert(s.state == APP_AUDIO_IDLE && !app_audio_record_quiet());
        begin(); tick(); assert(recording && started_probe == 0U);
        app_audio_stop(); s=drain(); assert(s.state == APP_AUDIO_IDLE);
    }
    /* RAM-only probe must retain raw PCM, stop before ring fills, and drain on early stop. */
    {
        unsigned count, j, sample, profile; app_audio_diag_t diag;
        for(profile=3U;profile<=14U;profile=profile==3U?13U:profile+1U)
        for (count = 12U; count <= 48U; count += 36U) {
            blocks = 0; assert(app_audio_record_probe(profile));
            for (j = 0; j < 6U; ++j) tick();
            assert(recording); pattern_blocks = true; pattern_sequence = 0;
            blocks = count;
            for (j = 0; j < count; ++j) {
                tick();
                if (j + 1U < 48U) assert(recording && !pending && file_size == 512U);
            }
            if (count < 48U) app_audio_stop();
            else assert(!recording);
            s = drain(); assert(s.state == APP_AUDIO_IDLE && !s.error && s.recorded_bytes == count * 512U);
            assert(app_audio_diag_read(&diag) && diag.captured_blocks == count && diag.written_blocks == count);
            assert(diag.queue_peak == count && !diag.overrun_source && get32(508) == count * 512U);
            for (j = 0; j < count; ++j) for (sample = 0; sample < 256U; ++sample) {
                unsigned at = 512U + j * 512U + sample * 2U;
                assert((uint16_t)(file_data[at] | ((uint16_t)file_data[at+1U] << 8)) == (uint16_t)(j * 257U + sample));
            }
            pattern_blocks = false;
        }
        puts("PASS RAM probe: no PCM writes during capture, bounded 48-block auto-stop, early stop, byte-exact drain");
    }
    {
        unsigned j; blocks = 0;
        assert(app_audio_record_probe(6U));
        for (j = 0; j < 6U; ++j) tick();
        assert(app_audio_record_quiet()); blocks = 375U;
        for (j = 0; j < 375U; ++j) tick();
        assert(!recording && !app_audio_record_quiet());
        s = drain(); assert(s.state == APP_AUDIO_IDLE && s.recorded_bytes == 375U*512U);
        assert(app_audio_record_probe(6U));
        for (j = 0; j < 6U; ++j) tick();
        now += 251U; s = tick(); assert(!app_audio_record_quiet());
        s = drain(); assert(s.error == APP_AUDIO_ERROR_DEVICE);
        puts("PASS quiet probe: visible only while capturing, six-second limit, early stop and capture timeout restore other tasks");
    }
    /* Keep an in-flight batch borrowed during 544/800ms stalls; check every PCM sample after wrap/drain. */
    {
        unsigned stall, j, sample;
        for (stall = 34U; stall <= 50U; stall += 16U) {
            begin(); pattern_blocks = true; pattern_sequence = 0;
            held = true; blocks = 8U + stall;
            for (j = 0; j < 8U + stall; ++j) { now += 14U; tick(); }
            assert(recording); /* Old 20-block CCM ring cannot survive either recorded SD latency. */
            held = false; blocks = 100U - (8U + stall);
            while (blocks) { now += 14U; tick(); }
            app_audio_stop(); s = drain();
            assert(s.state == APP_AUDIO_IDLE && !s.error && s.recorded_bytes == 100U * 512U);
            for (j = 0; j < 100U; ++j) for (sample = 0; sample < 256U; ++sample) {
                unsigned at = 512U + j * 512U + sample * 2U;
                uint16_t actual = (uint16_t)(file_data[at] | ((uint16_t)file_data[at+1U] << 8));
                assert(actual == (uint16_t)(j * 257U + sample));
            }
            pattern_blocks = false;
        }
        puts("PASS recording: 544/800ms held write, ring wrap/drain preserves all 100 blocks byte-for-byte");
    }
    begin();
    held = true;
    blocks = 8U + APP_MP3_RECORD_SAMPLES / 256U + 2U;
    for (i = 0; i < 8U + APP_MP3_RECORD_SAMPLES / 256U + 2U; i++)
        tick();
    assert(!recording);
    held = false;
    blocks = 0;
    s = drain();
    assert(s.state == APP_AUDIO_ERROR && s.error == APP_AUDIO_ERROR_OVERRUN &&
           s.recorded_bytes == (8U * 256U + APP_MP3_RECORD_SAMPLES) * 2U && get32(508) == s.recorded_bytes);
    begin();
    now += 251;
    s = tick();
    s = drain();
    assert(s.error == APP_AUDIO_ERROR_DEVICE && !recording);
    begin();
    blocks = 8;
    for (i = 0U; i < 8U; ++i) tick(); /* Produce one complete bulk batch before injecting its write failure. */
    fail_write = true;
    tick();
    fail_write = false;
    s = drain();
    assert(s.state == APP_AUDIO_ERROR && s.error == APP_AUDIO_ERROR_STORAGE && !recording);
    begin();
    app_audio_stop();
    s = drain();
    assert(s.state == APP_AUDIO_IDLE && get32(508) == 0);
    assert(app_audio_record_voice());
    for (i = 0; i < 5U; ++i)
        tick();
    speech_blocks = (APP_AUDIO_SAMPLE_RATE * 384U / 1000U + 255U) / 256U;
    blocks = APP_AUDIO_SAMPLE_RATE * 3U / 256U + 1U;
    for (i = 0; i < APP_AUDIO_SAMPLE_RATE * 3U / 256U + 1U && recording; ++i)
        tick();
    blocks = 0;
    s = drain();
    assert(s.state == APP_AUDIO_IDLE && s.voice_mode && s.speech_seen && s.auto_stopped);
    assert(s.recorded_bytes > APP_AUDIO_SAMPLE_RATE * 3U && s.recorded_bytes < APP_AUDIO_SAMPLE_RATE * 5U);
    assert(app_audio_record_voice());
    for (i = 0; i < 5U; ++i)
        tick();
    speech_blocks = 0;
    blocks = APP_AUDIO_SAMPLE_RATE * 6U / 256U + 1U;
    for (i = 0; i < APP_AUDIO_SAMPLE_RATE * 6U / 256U + 1U && recording; ++i)
        tick();
    blocks = 0;
    s = drain();
    assert(s.state == APP_AUDIO_ERROR && s.error == APP_AUDIO_ERROR_NO_SPEECH && s.auto_stopped);
    assert(get32(508) == s.recorded_bytes && s.recorded_bytes >= APP_AUDIO_SAMPLE_RATE * 10U);
    puts("PASS: voice endpoint/silence timeout, audio WAV capture/stop/finalize, duplicate "
         "command, no card, device failure, queue "
         "overrun, stalled DMA, write failure, restart, playback, invalid WAV");
    return 0;
}

/* Codec/DSP-independent service fixtures; real processing is exercised by test_denoise.c. */
bool app_audio_denoise_begin(uint32_t rate){(void)rate;return false;}
void app_audio_denoise_block(int16_t *p){(void)p;}
void app_audio_denoise_rewind(void){}
void app_audio_denoise_end(void){}
