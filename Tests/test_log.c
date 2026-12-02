/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_log.c
 * ZH: log 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for log.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_log.h"
#include "app_runtime.h"
#include "app_media.h"
#include "app_audio.h"
#include "app_links.h"
#include "app_sensors.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint32_t tick;
static app_storage_snapshot_t sd = {APP_STORAGE_READY, 1, 0};
static app_file_request_t q;
static bool pending, held, opened, hold, fail, stale;
static char disk[4096];
static unsigned used, syncs;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: log 主机测试替身/断言中的辅助函数 app_platform_time_ms；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_time_ms in Host test fixtures and assertions for log; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 */
uint32_t app_platform_time_ms(void)
{
    return tick;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: log 主机测试替身/断言中的辅助函数 app_platform_reset_info；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_reset_info in Host test fixtures and assertions for log; see calls and return branches for its data flow.
 * 参数 / Parameters: uint32_t *flags, uint32_t *fault
 * 返回类型 / Return type: void
 */
void app_platform_reset_info(uint32_t *flags, uint32_t *fault)
{
    *flags = 123;
    *fault = 456;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: log 主机测试替身/断言：读取（app_runtime_storage_read）。
 * EN: Host test fixtures and assertions for log: read (app_runtime_storage_read).
 * 参数 / Parameters: app_storage_snapshot_t *s
 * 返回类型 / Return type: void
 */
void app_runtime_storage_read(app_storage_snapshot_t *s)
{
    *s = sd;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: log 主机测试替身/断言：读取（app_runtime_diagnostics_read）。
 * EN: Host test fixtures and assertions for log: read (app_runtime_diagnostics_read).
 * 参数 / Parameters: app_diagnostics_snapshot_t *s
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memset
 */
void app_runtime_diagnostics_read(app_diagnostics_snapshot_t *s)
{
    memset(s, 0, sizeof(*s));
    s->free_heap_bytes = 1000;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: log 主机测试替身/断言：读取（app_audio_read）。
 * EN: Host test fixtures and assertions for log: read (app_audio_read).
 * 参数 / Parameters: app_audio_snapshot_t *s
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_audio_read(app_audio_snapshot_t *s)
{
    memset(s, 0, sizeof(*s));
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: log 主机测试替身/断言：读取（app_links_read）。
 * EN: Host test fixtures and assertions for log: read (app_links_read).
 * 参数 / Parameters: app_links_snapshot_t *s
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_links_read(app_links_snapshot_t *s)
{
    memset(s, 0, sizeof(*s));
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: log 主机测试替身/断言：读取（app_sensors_read）。
 * EN: Host test fixtures and assertions for log: read (app_sensors_read).
 * 参数 / Parameters: app_sensor_snapshot_t *s
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_sensors_read(app_sensor_snapshot_t *s)
{
    memset(s, 0, sizeof(*s));
    s->measurement_valid = true;
    s->measurement_sample_ms = stale ? tick - 5000 : tick;
    s->bus_microvolts = 5000000;
    s->current_microamps = -1200;
    s->raw_current_microamps=-700; s->zero_microamps=500; s->zero_status=2;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: log 主机测试替身/断言中的辅助函数 app_media_acquire；具体数据流见下面的调用和返回分支。
 * EN: Helper app_media_acquire in Host test fixtures and assertions for log; see calls and return branches for its data flow.
 * 参数 / Parameters: app_media_owner_t o
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert
 */
bool app_media_acquire(app_media_owner_t o)
{
    assert(o == APP_MEDIA_LOG);
    if (held)
        return false;
    held = true;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: log 主机测试替身/断言中的辅助函数 app_media_release；具体数据流见下面的调用和返回分支。
 * EN: Helper app_media_release in Host test fixtures and assertions for log; see calls and return branches for its data flow.
 * 参数 / Parameters: app_media_owner_t o
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: assert
 */
void app_media_release(app_media_owner_t o)
{
    assert(o == APP_MEDIA_LOG && held && !pending && !opened);
    held = false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 复制文件请求到空闲邮箱；成功仅表示入队，不表示文件操作完成。
 * EN: Copy a request into an idle mailbox; acceptance does not mean file I/O completed.
 * 参数 / Parameters: app_storage_client_t c, const app_file_request_t *p
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert
 */
bool app_storage_submit(app_storage_client_t c, const app_file_request_t *p)
{
    assert(c == APP_STORAGE_MEDIA && held && !pending);
    q = *p;
    pending = true;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 只取走已完成邮箱中的回复，随后通道才重新可用。
 * EN: Consume a completed reply before the mailbox can be reused.
 * 参数 / Parameters: app_storage_client_t c, app_file_reply_t *a
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert, memset, memcpy
 */
bool app_storage_take(app_storage_client_t c, app_file_reply_t *a)
{
    assert(c == APP_STORAGE_MEDIA);
    if (!pending || hold)
        return false;
    pending = false;
    memset(a, 0, sizeof(*a));
    a->status = APP_FILE_OK;
    if (q.generation != sd.generation)
    {
        opened = false;
        a->status = APP_FILE_STALE_MEDIA;
        return true;
    }
    switch (q.operation)
    {
    case APP_FILE_MKDIR:
        a->status = APP_FILE_EXISTS;
        break;
    case APP_FILE_CREATE_NEW:
        assert(!opened);
        opened = true;
        used = 0;
        disk[0] = 0;
        break;
    case APP_FILE_WRITE:
        assert(opened && used + q.size_bytes < sizeof(disk));
        if (fail)
            a->status = APP_FILE_BACKEND_ERROR;
        else
        {
            memcpy(disk + used, q.data, q.size_bytes);
            used += q.size_bytes;
            disk[used] = 0;
            a->size_bytes = q.size_bytes;
        }
        break;
    case APP_FILE_SYNC:
        assert(opened);
        ++syncs;
        break;
    case APP_FILE_CLOSE:
        assert(opened);
        opened = false;
        break;
    default:
        assert(0);
    }
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: log 主机测试替身/断言中的辅助函数 steps；具体数据流见下面的调用和返回分支。
 * EN: Helper steps in Host test fixtures and assertions for log; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned n
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_log_step
 */
static void steps(unsigned n)
{
    while (n--)
        app_log_step();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: log 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for log: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: assert, app_log_start, steps, app_log_busy, strstr, app_log_stop, app_log_step, puts
 */
int main(void)
{
    assert(app_log_start(false));
    assert(!app_log_start(true));
    steps(100);
    assert(!app_log_busy() && !held && strstr(disk, ",1,123") && strstr(disk, ",2,456") &&
           strstr(disk, ",10,1000"));
    assert(app_log_start(true));
    steps(30);
    assert(app_log_busy() && syncs && strstr(disk, ",1,5000000,-1200,-700,500,2\r\n"));
    {
        unsigned before = used;
        steps(50);
        assert(used == before);
    }
    tick += 1001;
    stale = true;
    steps(30);
    assert(strstr(disk, ",0,0,0"));
    app_log_stop();
    steps(10);
    assert(!app_log_busy() && !held);
    fail = true;
    assert(app_log_start(true));
    steps(50);
    assert(!app_log_busy() && !held);
    fail = false;
    assert(app_log_start(false));
    app_log_step();
    hold = true;
    app_log_stop();
    steps(5);
    assert(app_log_busy());
    hold = false;
    steps(10);
    assert(!app_log_busy());
    assert(app_log_start(true));
    app_log_step();
    ++sd.generation;
    steps(10);
    assert(!app_log_busy() && !held);
    puts("PASS log: bounded diagnostic snapshot, signed INA CSV, one-second pacing, stale samples, "
         "pending stop, write failure and card change");
    return 0;
}
