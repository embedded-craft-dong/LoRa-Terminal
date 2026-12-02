/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_weather_cache.c
 * ZH: weather_cache 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for weather_cache.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include <assert.h>
#include <stdio.h>
#include "../Application/Services/src/app_weather_cache_service.c"
static bool leased, cloud;
static uint32_t cloud_rev = 1;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: weather_cache 主机测试替身/断言中的辅助函数 app_media_acquire；具体数据流见下面的调用和返回分支。
 * EN: Helper app_media_acquire in Host test fixtures and assertions for weather_cache; see calls and return branches for its data flow.
 * 参数 / Parameters: app_media_owner_t o
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert
 */
bool app_media_acquire(app_media_owner_t o)
{
    assert(o == APP_MEDIA_WEATHER);
    if (leased)
        return false;
    leased = true;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: weather_cache 主机测试替身/断言中的辅助函数 app_media_release；具体数据流见下面的调用和返回分支。
 * EN: Helper app_media_release in Host test fixtures and assertions for weather_cache; see calls and return branches for its data flow.
 * 参数 / Parameters: app_media_owner_t o
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: assert
 */
void app_media_release(app_media_owner_t o)
{
    assert(o == APP_MEDIA_WEATHER && leased);
    leased = false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 只复制成功的天气结果并同时返回revision；不会把AI回复或转写当天气缓存。
 * EN: Atomically copy a completed weather result and its revision, excluding AI or ASR results.
 * 参数 / Parameters: uint32_t *rev, char *out, unsigned cap
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert, strcpy
 */
bool app_cloud_weather_copy(uint32_t *rev, char *out, unsigned cap)
{
    if (!cloud)
        return false;
    assert(cap >= 32);
    strcpy(out, "Beichen\nClear / 21 C");
    *rev = cloud_rev;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: weather_cache 主机测试替身/断言：读取（app_clock_read）。
 * EN: Host test fixtures and assertions for weather_cache: read (app_clock_read).
 * 参数 / Parameters: app_datetime_t *t
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_clock_read(app_datetime_t *t)
{
    memset(t, 0, sizeof(*t));
    t->year = 2026;
    t->month = 10;
    t->day = 7;
    return true;
}
static uint8_t disk[2][sizeof(record_t)];
static unsigned sizes[2], slot, pos;
static bool pending, opened, corrupt, fail_sync;
static uint32_t tick;
static app_file_request_t request;
static app_storage_snapshot_t sd;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: weather_cache 主机测试替身/断言中的辅助函数 app_platform_time_ms；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_time_ms in Host test fixtures and assertions for weather_cache; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 */
uint32_t app_platform_time_ms(void)
{
    return tick;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: weather_cache 主机测试替身/断言：读取（app_runtime_storage_read）。
 * EN: Host test fixtures and assertions for weather_cache: read (app_runtime_storage_read).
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
 * 参数 / Parameters: app_storage_client_t c, const app_file_request_t *q
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert
 */
bool app_storage_submit(app_storage_client_t c, const app_file_request_t *q)
{
    assert(c == APP_STORAGE_MEDIA && !pending);
    request = *q;
    pending = true;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 只取走已完成邮箱中的回复，随后通道才重新可用。
 * EN: Consume a completed reply before the mailbox can be reused.
 * 参数 / Parameters: app_storage_client_t c, app_file_reply_t *a
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert, memset, strstr, memcpy
 */
bool app_storage_take(app_storage_client_t c, app_file_reply_t *a)
{
    unsigned n = request.size_bytes;
    assert(c == APP_STORAGE_MEDIA);
    if (!pending)
        return false;
    pending = false;
    memset(a, 0, sizeof(*a));
    a->status = APP_FILE_OK;
    if (request.generation != sd.generation)
    {
        a->status = APP_FILE_STALE_MEDIA;
        return true;
    }
    switch (request.operation)
    {
    case APP_FILE_OPEN_READ:
    case APP_FILE_REPLACE:
        assert(!opened);
        slot = strstr(request.path, "_b") != NULL;
        pos = 0;
        opened = true;
        if (request.operation == APP_FILE_REPLACE)
            sizes[slot] = 0;
        a->file_size_bytes = sizes[slot];
        break;
    case APP_FILE_READ:
        assert(opened);
        if (n > sizes[slot] - pos)
            n = sizes[slot] - pos;
        memcpy(a->data, disk[slot] + pos, n);
        if (n && corrupt)
            a->data[0] ^= 1;
        pos += n;
        a->size_bytes = n;
        break;
    case APP_FILE_WRITE:
        assert(opened && pos + n <= sizeof(s_value));
        memcpy(disk[slot] + pos, request.data, n);
        pos += n;
        sizes[slot] = pos;
        a->size_bytes = n;
        break;
    case APP_FILE_SYNC:
        assert(opened);
        if (fail_sync)
            a->status = APP_FILE_BACKEND_ERROR;
        break;
    case APP_FILE_CLOSE:
        opened = false;
        break;
    default:
        assert(0);
    }
    return true;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: weather_cache 主机测试替身/断言中的辅助函数 pump；具体数据流见下面的调用和返回分支。
 * EN: Helper pump in Host test fixtures and assertions for weather_cache; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned n
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_weather_cache_step
 */
static void pump(unsigned n)
{
    while (n--)
    {
        tick += 100;
        app_weather_cache_step();
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: weather_cache 主机测试替身/断言中的辅助函数 restart；具体数据流见下面的调用和返回分支。
 * EN: Helper restart in Host test fixtures and assertions for weather_cache; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memset, assert
 */
static void restart(void)
{
    memset(&s_value, 0, sizeof(s_value));
    memset(&s_copy, 0, sizeof(s_copy));
    s_init = false;
    s_owned = false;
    s_cloud_revision = 0;
    cloud = false;
    assert(!opened && !pending && !leased);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: weather_cache 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for weather_cache: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: pump, assert, app_weather_cache_idle, app_weather_cache_read, strstr, restart, puts
 */
int main(void)
{
    char text[384];
    uint32_t saved;
    sd.state = APP_STORAGE_READY;
    sd.generation = 1;
    pump(80);
    assert(app_weather_cache_idle());
    assert(!app_weather_cache_read(text, sizeof(text), &saved));
    cloud = true;
    pump(80);
    assert(app_weather_cache_idle());
    assert(app_weather_cache_read(text, sizeof(text), &saved) && saved && strstr(text, "Beichen"));
    restart();
    pump(80);
    assert(app_weather_cache_read(text, sizeof(text), &saved) && strstr(text, "Clear"));
    cloud = true;
    ++cloud_rev;
    fail_sync = true;
    pump(80);
    assert(s_journal.error && s_journal.dirty);
    fail_sync = false;
    pump(80);
    assert(!s_journal.dirty && app_weather_cache_idle());
    /* Corrupt the newer slot: older CRC-valid forecast remains readable. */
    disk[s_journal.active][20] ^= 1;
    restart();
    pump(80);
    assert(app_weather_cache_read(text, sizeof(text), &saved));
    assert(!app_weather_cache_read(text, 2, &saved));
    sd.state = APP_STORAGE_ABSENT;
    cloud = true;
    ++cloud_rev;
    pump(5);
    assert(app_weather_cache_idle());
    sd.state = APP_STORAGE_READY;
    ++sd.generation;
    pump(80);
    assert(app_weather_cache_idle() && !s_journal.dirty);
    puts("PASS weather cache: actual journal reload, sync failure retry, CRC fallback, offline "
         "RAM, card replacement, bounded copy");
    return 0;
}
