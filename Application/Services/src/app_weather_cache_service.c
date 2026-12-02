/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_weather_cache_service.c
 * ZH: 最近天气的离线缓存。缓存标记为非实时；双CRC记录用于损坏回退，不保存所有城市历史。
 * EN: Offline cache of the latest forecast.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_weather_cache.h"
#include "app_cloud.h"
#include "app_journal.h"
#include "app_media.h"
#include "app_runtime.h"
#include "app_clock.h"
#include "life_core.h"
#include <stddef.h>
#include <string.h>
typedef struct
{
    uint32_t magic, sequence, saved;
    char text[384];
    uint32_t crc;
} record_t;
static record_t s_value, s_copy;
static app_journal_t s_journal;
static bool s_init, s_owned;
static uint32_t s_cloud_revision;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 最近天气的离线缓存：计算校验值（checksum）。
 * EN: Offline cache of the latest forecast: calculate checksum (checksum).
 * 参数 / Parameters: const record_t *r
 * 返回类型 / Return type: uint32_t
 * 阅读下游调用 / Follow calls: offsetof
 */
static uint32_t checksum(const record_t *r)
{
    const uint8_t *p = (const uint8_t *)r;
    uint32_t c = ~0U;
    unsigned n = offsetof(record_t, crc), i;
    while (n--)
    {
        c ^= *p++;
        for (i = 0; i < 8; i++)
            c = (c >> 1) ^ ((c & 1) ? 0xedb88320U : 0);
    }
    return ~c;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 最近天气的离线缓存：校验有效性（valid）。
 * EN: Offline cache of the latest forecast: validate (valid).
 * 参数 / Parameters: const void *p
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memchr, checksum
 */
static bool valid(const void *p)
{
    const record_t *r = p;
    return r->magic == 0x57434831U && memchr(r->text, 0, sizeof(r->text)) && r->crc == checksum(r);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 最近天气的离线缓存：补齐记录元数据和校验（seal）。
 * EN: Offline cache of the latest forecast: seal record metadata and checksum (seal).
 * 参数 / Parameters: void *p, uint32_t seq
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: checksum
 */
static void seal(void *p, uint32_t seq)
{
    record_t *r = p;
    r->magic = 0x57434831U;
    r->sequence = seq;
    r->crc = checksum(r);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 最近天气的离线缓存：判断空闲状态（app_weather_cache_idle）。
 * EN: Offline cache of the latest forecast: check idle state (app_weather_cache_idle).
 * 返回类型 / Return type: bool
 */
bool app_weather_cache_idle(void)
{
    return !s_owned;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 最近天气的离线缓存：读取（app_weather_cache_read）。
 * EN: Offline cache of the latest forecast: read (app_weather_cache_read).
 * 参数 / Parameters: char *out, unsigned cap, uint32_t *saved
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: strlen, memcpy
 */
bool app_weather_cache_read(char *out, unsigned cap, uint32_t *saved)
{
    unsigned n = (unsigned)strlen(s_value.text);
    if (!out || !saved || !n || cap <= n)
        return false;
    memcpy(out, s_value.text, n + 1);
    *saved = s_value.saved;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 最近天气的离线缓存：推进一个状态机步骤（app_weather_cache_step）。
 * EN: Offline cache of the latest forecast: advance one state-machine step (app_weather_cache_step).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_journal_init, app_runtime_storage_read, app_media_acquire, app_journal_step, app_journal_idle, app_media_release, app_cloud_weather_copy, memcpy, strlen, app_clock_read ...
 */
void app_weather_cache_step(void)
{
    app_storage_snapshot_t sd;
    app_datetime_t time;
    uint32_t rev = 0;
    char text[384];
    if (!s_init)
    {
        app_journal_init(&s_journal, APP_STORAGE_MEDIA, "weather_a.bin", "weather_b.bin", &s_value,
                         &s_copy, sizeof(s_value), valid, seal);
        s_init = true;
    }
    app_runtime_storage_read(&sd);
    if (!s_owned && sd.state == APP_STORAGE_READY &&
        (!s_journal.loaded || !s_journal.seen || s_journal.generation != sd.generation ||
         s_journal.dirty))
        s_owned = app_media_acquire(APP_MEDIA_WEATHER);
    if (s_owned)
    {
        app_journal_step(&s_journal);
        if (app_journal_idle(&s_journal))
        {
            app_media_release(APP_MEDIA_WEATHER);
            s_owned = false;
        }
    }
    /* Finish loading the old record before replacing it with a newer cloud result. */
    if ((s_journal.loaded || sd.state != APP_STORAGE_READY) &&
        app_cloud_weather_copy(&rev, text, sizeof(text)) && rev != s_cloud_revision)
    {
        s_cloud_revision = rev;
        memcpy(s_value.text, text, strlen(text) + 1);
        s_value.saved = 0;
        if (app_clock_read(&time))
            s_value.saved =
                LifeCore_Time(time.year, time.month, time.day, time.hour, time.minute, time.second);
        s_journal.loaded = true;
        app_journal_changed(&s_journal);
    }
}
