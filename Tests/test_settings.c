/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_settings.c
 * ZH: settings 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for settings.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_settings.h"
#include "app_storage.h"
#include "app_runtime.h"
#include "app_audio.h"
#include "app_music.h"
#include "cmsis_os2.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint32_t now;
static app_storage_snapshot_t sd = {APP_STORAGE_READY, 1U, 0U};
static uint8_t disk[2][APP_PREFERENCES_BYTES];
static unsigned size[2], slot;
static bool pending, opened, fail_write;
static app_file_reply_t reply;
static bool music_busy, audio_readable = true, lock_fail;
static app_audio_state_t audio_state = APP_AUDIO_IDLE;
static unsigned replace_calls, write_calls, sync_calls, close_calls;
bool app_music_busy(void) { return music_busy; }
bool app_audio_read(app_audio_snapshot_t *audio)
{
    if (!audio_readable) return false; /* Includes the real service's nonblocking lock failure. */
    memset(audio, 0, sizeof(*audio)); audio->state = audio_state; return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: settings 主机测试替身/断言中的辅助函数 osMutexNew；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexNew in Host test fixtures and assertions for settings; see calls and return branches for its data flow.
 * 参数 / Parameters: const osMutexAttr_t *a
 * 返回类型 / Return type: osMutexId_t
 */
osMutexId_t osMutexNew(const osMutexAttr_t *a)
{
    (void)a;
    return &now;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: settings 主机测试替身/断言中的辅助函数 osMutexAcquire；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexAcquire in Host test fixtures and assertions for settings; see calls and return branches for its data flow.
 * 参数 / Parameters: osMutexId_t m, uint32_t t
 * 返回类型 / Return type: osStatus_t
 */
osStatus_t osMutexAcquire(osMutexId_t m, uint32_t t)
{
    (void)m;
    if (lock_fail && t == 0U) return osError;
    (void)t;
    return osOK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: settings 主机测试替身/断言中的辅助函数 osMutexRelease；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexRelease in Host test fixtures and assertions for settings; see calls and return branches for its data flow.
 * 参数 / Parameters: osMutexId_t m
 * 返回类型 / Return type: osStatus_t
 */
osStatus_t osMutexRelease(osMutexId_t m)
{
    (void)m;
    return osOK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: settings 主机测试替身/断言中的辅助函数 app_platform_time_ms；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_time_ms in Host test fixtures and assertions for settings; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 */
uint32_t app_platform_time_ms(void)
{
    return now;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: settings 主机测试替身/断言：读取（app_runtime_storage_read）。
 * EN: Host test fixtures and assertions for settings: read (app_runtime_storage_read).
 * 参数 / Parameters: app_storage_snapshot_t *v
 * 返回类型 / Return type: void
 */
void app_runtime_storage_read(app_storage_snapshot_t *v)
{
    *v = sd;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 复制文件请求到空闲邮箱；成功仅表示入队，不表示文件操作完成。
 * EN: Copy a request into an idle mailbox; acceptance does not mean file I/O completed.
 * 参数 / Parameters: app_storage_client_t client, const app_file_request_t *q
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert, memset, strstr, memcpy
 */
bool app_storage_submit(app_storage_client_t client, const app_file_request_t *q)
{
    assert(client == APP_STORAGE_SETTINGS && !pending);
    pending = true;
    memset(&reply, 0, sizeof(reply));
    reply.status = APP_FILE_OK;
    if (q->generation != sd.generation || sd.state != APP_STORAGE_READY)
    {
        reply.status = APP_FILE_STALE_MEDIA;
        return true;
    }
    if (q->operation == APP_FILE_OPEN_READ || q->operation == APP_FILE_REPLACE)
    {
        assert(!opened);
        slot = strstr(q->path, "_b") ? 1U : 0U;
        if (q->operation == APP_FILE_REPLACE)
        {
            ++replace_calls;
            size[slot] = 0U;
        }
        if (q->operation == APP_FILE_OPEN_READ && !size[slot])
            reply.status = APP_FILE_BACKEND_ERROR;
        else
            opened = true;
    }
    else if (q->operation == APP_FILE_CLOSE)
    {
        ++close_calls;
        opened = false;
    }
    else
    {
        assert(opened);
        if (q->operation == APP_FILE_WRITE)
        {
            ++write_calls;
            size[slot] = fail_write ? 11U : APP_PREFERENCES_BYTES;
            memcpy(disk[slot], q->data, size[slot]);
            reply.size_bytes = (uint16_t)size[slot];
        }
        else if (q->operation == APP_FILE_READ)
        {
            memcpy(reply.data, disk[slot], size[slot]);
            reply.size_bytes = (uint16_t)size[slot];
        }
        else if (q->operation == APP_FILE_SYNC)
            ++sync_calls;
    }
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 只取走已完成邮箱中的回复，随后通道才重新可用。
 * EN: Consume a completed reply before the mailbox can be reused.
 * 参数 / Parameters: app_storage_client_t client, app_file_reply_t *a
 * 返回类型 / Return type: bool
 */
bool app_storage_take(app_storage_client_t client, app_file_reply_t *a)
{
    (void)client;
    if (!pending)
        return false;
    *a = reply;
    pending = false;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: settings 主机测试替身/断言中的辅助函数 steps；具体数据流见下面的调用和返回分支。
 * EN: Helper steps in Host test fixtures and assertions for settings; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned count
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_settings_step
 */
static void steps(unsigned count)
{
    while (count--)
    {
        app_settings_step();
        now += 10U;
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: settings 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for settings: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: app_preferences_defaults, assert, app_preferences_encode, app_preferences_decode, memcpy, memset, app_preferences_newer, app_settings_start, app_settings_update, steps ...
 */
int main(void)
{
    app_preferences_t value, decoded;
    app_settings_snapshot_t view;
    uint32_t seq;
    uint8_t raw[APP_PREFERENCES_BYTES];
    unsigned i;
    app_preferences_defaults(&value);
    assert(app_preferences_encode(&value, 0xffffffffU, raw));
    assert(app_preferences_decode(raw, &decoded, &seq) && seq == 0xffffffffU);
    for (i = 0; i < APP_PREFERENCES_BYTES; i++)
    {
        raw[i] ^= 1U;
        assert(!app_preferences_decode(raw, &decoded, &seq));
        raw[i] ^= 1U;
    }
    /* Previous 256-byte LTP1 files remain readable without consulting tail bytes. */
    memcpy(raw, "LTP1", 4);
    {
        uint32_t crc = ~0U;
        unsigned k, b;
        for (k = 0; k < 252; k++)
        {
            crc ^= raw[k];
            for (b = 0; b < 8; b++)
                crc = (crc >> 1) ^ ((0U - (crc & 1U)) & 0xedb88320U);
        }
        crc = ~crc;
        for (k = 0; k < 4; k++)
            raw[252 + k] = (uint8_t)(crc >> (k * 8));
        memset(raw + 256, 0xa5, sizeof(raw) - 256);
        assert(app_preferences_decode(raw, &decoded, &seq) && decoded.city_count == 1);
    }
    for (i = 1; i < APP_CITY_COUNT; i++)
        value.cities[i] = value.cities[0];
    value.city_count = APP_CITY_COUNT;
    value.selected_city = APP_CITY_COUNT - 1;
    assert(app_preferences_encode(&value, 2, raw));
    assert(app_preferences_decode(raw, &decoded, &seq) && decoded.city_count == 8 &&
           decoded.selected_city == 7);
    app_preferences_defaults(&value);
    assert(app_preferences_newer(0U, 0xffffffffU));
    assert(!app_preferences_newer(0xffffffffU, 0U));
    value.brightness = 50U;
    assert(app_preferences_encode(&value, 3U, disk[0]));
    size[0] = APP_PREFERENCES_BYTES;
    value.brightness = 80U;
    assert(app_preferences_encode(&value, 4U, disk[1]));
    size[1] = APP_PREFERENCES_BYTES;
    assert(app_settings_start());
    /* A user change while loading must win over the stored value. */
    value.volume = 22U;
    assert(app_settings_update(&value, APP_SETTING_VOLUME));
    music_busy = true; /* Initial file loading must finish even when music owns the device. */
    steps(30U);
    assert(app_settings_read(&view) && view.loaded && view.value.brightness == 80U &&
           view.value.volume == 22U);
    now += 2000U;
    steps(20U);
    assert(app_settings_read(&view) && view.dirty && view.value.volume == 22U);
    assert(replace_calls == 0U && write_calls == 0U && !opened && !pending);
    music_busy = false;
    steps(20U);
    assert(app_settings_read(&view) && !view.dirty && !view.storage_error);
    assert(app_preferences_decode(disk[0], &decoded, &seq) && seq == 5U && decoded.volume == 22U);
    value = view.value;
    value.brightness = 33U;
    assert(app_settings_update(&value, APP_SETTING_BRIGHTNESS));
    fail_write = true;
    now += 2000U;
    steps(20U);
    assert(app_settings_read(&view) && view.dirty && view.storage_error);
    assert(app_preferences_decode(disk[0], &decoded, &seq) && seq == 5U);
    assert(!app_preferences_decode(disk[1], &decoded, &seq));
    fail_write = false;
    now += 2000U;
    steps(20U);
    assert(app_settings_read(&view) && !view.dirty);
    sd.state = APP_STORAGE_ABSENT;
    steps(2U);
    sd.state = APP_STORAGE_READY;
    ++sd.generation;
    steps(30U);
    assert(app_settings_read(&view) && view.value.brightness == 33U);
    {
        unsigned saved_replace = replace_calls, saved_write = write_calls;
        /* Every edit is held past the old 2-second timer, but remains RAM-only while playing. */
        music_busy = true;
        audio_state = APP_AUDIO_PLAYING;
        for (i = 0U; i < 8U; ++i)
        {
            value.volume = (uint8_t)(30U + i);
            assert(app_settings_update(&value, APP_SETTING_VOLUME));
            now += 2100U;
            steps(20U);
            assert(app_settings_read(&view) && view.dirty && view.value.volume == value.volume);
            assert(replace_calls == saved_replace && write_calls == saved_write && !pending && !opened);
        }
        lock_fail = true;
        value.volume = 99U;
        assert(!app_settings_update(&value, APP_SETTING_VOLUME));
        lock_fail = false;
        assert(app_settings_read(&view) && view.dirty && view.value.volume == 37U);
        music_busy = false;
        audio_state = APP_AUDIO_IDLE;
        audio_readable = false;
        now += 2100U;
        steps(20U);
        assert(app_settings_read(&view) && view.dirty && replace_calls == saved_replace);
        audio_readable = true;
        for (i = APP_AUDIO_PREPARING; i <= APP_AUDIO_PLAYING; ++i)
        {
            if (i == APP_AUDIO_ERROR) continue;
            audio_state = (app_audio_state_t)i;
            steps(20U);
            assert(app_settings_read(&view) && view.dirty && replace_calls == saved_replace);
        }
        audio_state = APP_AUDIO_IDLE;
        steps(20U);
        assert(app_settings_read(&view) && !view.dirty && !view.storage_error);
        assert(replace_calls == saved_replace + 1U && write_calls == saved_write + 1U);
        assert(app_preferences_decode(disk[slot], &decoded, &seq) && decoded.volume == 37U);
        puts("PASS settings audio gate: initial load, eight deferred edits, latest-only save, lock/snapshot failures and busy states");
    }
    {
        unsigned saved_write = write_calls, saved_sync = sync_calls, saved_close = close_calls;
        value = view.value; value.volume = 40U;
        assert(app_settings_update(&value, APP_SETTING_VOLUME));
        now += 2100U;
        steps(1U);
        assert(pending && opened); /* SAVE_OPEN is already in flight when playback starts. */
        music_busy = true; audio_readable = false;
        value.volume = 41U;
        assert(app_settings_update(&value, APP_SETTING_VOLUME));
        steps(20U);
        assert(!pending && !opened); /* Service must consume replies and close, not freeze an existing transaction. */
        assert(write_calls == saved_write + 1U && sync_calls == saved_sync + 1U && close_calls == saved_close + 1U);
        assert(app_settings_read(&view) && view.dirty && view.value.volume == 41U);
        assert(app_preferences_decode(disk[slot], &decoded, &seq) && decoded.volume == 40U);
        music_busy = false; audio_readable = true; audio_state = APP_AUDIO_ERROR;
        now += 2100U; steps(20U);
        assert(app_settings_read(&view) && !view.dirty && !view.storage_error);
        assert(app_preferences_decode(disk[slot], &decoded, &seq) && decoded.volume == 41U);
        puts("PASS settings in-flight cleanup: later requests stay dirty; stopped/error audio permits latest revision save");
    }
    puts("PASS settings: CRC all 512 byte positions, sequence wrap, newest slot, edits during "
         "load, alternating save, torn write/retry, remount");
    return 0;
}
