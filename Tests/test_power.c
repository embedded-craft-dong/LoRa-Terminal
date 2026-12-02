/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_power.c
 * ZH: power 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for power.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_power.h"
#include "app_audio.h"
#include "app_links.h"
#include "app_settings.h"
#include "cmsis_os2.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint32_t now;
static bool external, audio_busy, radio_busy, cloud_busy, wake;
static unsigned stops;
static bool usb_storage_busy;
bool app_usb_storage_busy(void) { return usb_storage_busy; }
static bool locked;
static unsigned idle_mode = 1U;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: power 主机测试替身/断言：判断忙状态（app_update_busy）。
 * EN: Host test fixtures and assertions for power: check busy state (app_update_busy).
 * 返回类型 / Return type: bool
 */
bool app_update_busy(void)
{
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: power 主机测试替身/断言：读取（app_settings_read）。
 * EN: Host test fixtures and assertions for power: read (app_settings_read).
 * 参数 / Parameters: app_settings_snapshot_t *s
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_settings_read(app_settings_snapshot_t *s)
{
    memset(s, 0, sizeof(*s));
    s->value.idle_mode = (uint8_t)idle_mode;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: power 主机测试替身/断言中的辅助函数 osMutexNew；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexNew in Host test fixtures and assertions for power; see calls and return branches for its data flow.
 * 参数 / Parameters: const osMutexAttr_t *a
 * 返回类型 / Return type: osMutexId_t
 */
osMutexId_t osMutexNew(const osMutexAttr_t *a)
{
    (void)a;
    return &now;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: power 主机测试替身/断言中的辅助函数 osMutexAcquire；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexAcquire in Host test fixtures and assertions for power; see calls and return branches for its data flow.
 * 参数 / Parameters: osMutexId_t m, uint32_t t
 * 返回类型 / Return type: osStatus_t
 * 阅读下游调用 / Follow calls: assert
 */
osStatus_t osMutexAcquire(osMutexId_t m, uint32_t t)
{
    (void)m;
    (void)t;
    assert(!locked);
    locked = true;
    return osOK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: power 主机测试替身/断言中的辅助函数 osMutexRelease；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexRelease in Host test fixtures and assertions for power; see calls and return branches for its data flow.
 * 参数 / Parameters: osMutexId_t m
 * 返回类型 / Return type: osStatus_t
 * 阅读下游调用 / Follow calls: assert
 */
osStatus_t osMutexRelease(osMutexId_t m)
{
    (void)m;
    assert(locked);
    locked = false;
    return osOK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: power 主机测试替身/断言中的辅助函数 app_platform_time_ms；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_time_ms in Host test fixtures and assertions for power; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 */
uint32_t app_platform_time_ms(void)
{
    return now;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: power 主机测试替身/断言中的辅助函数 app_platform_external_power；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_external_power in Host test fixtures and assertions for power; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_platform_external_power(void)
{
    return external;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: power 主机测试替身/断言：读取（app_audio_read）。
 * EN: Host test fixtures and assertions for power: read (app_audio_read).
 * 参数 / Parameters: app_audio_snapshot_t *s
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_audio_read(app_audio_snapshot_t *s)
{
    memset(s, 0, sizeof(*s));
    s->state = audio_busy ? APP_AUDIO_RECORDING : APP_AUDIO_IDLE;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: power 主机测试替身/断言：读取（app_links_read）。
 * EN: Host test fixtures and assertions for power: read (app_links_read).
 * 参数 / Parameters: app_links_snapshot_t *s
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_links_read(app_links_snapshot_t *s)
{
    memset(s, 0, sizeof(*s));
    s->radio_waiting = radio_busy;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: power 主机测试替身/断言：判断忙状态（app_cloud_busy）。
 * EN: Host test fixtures and assertions for power: check busy state (app_cloud_busy).
 * 返回类型 / Return type: bool
 */
bool app_cloud_busy(void)
{
    return cloud_busy;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: power 主机测试替身/断言：请求停止（app_power_port_stop）。
 * EN: Host test fixtures and assertions for power: request stop (app_power_port_stop).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert
 */
bool app_power_port_stop(void)
{
    assert(locked); /* Owner resume cannot race with the hardware STOP commit. */
    ++stops;
    return wake;
}
static bool latch = true, key_held;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: power 主机测试替身/断言中的辅助函数 app_power_port_latch；具体数据流见下面的调用和返回分支。
 * EN: Helper app_power_port_latch in Host test fixtures and assertions for power; see calls and return branches for its data flow.
 * 参数 / Parameters: bool on
 * 返回类型 / Return type: void
 */
void app_power_port_latch(bool on)
{
    latch = on;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: power 主机测试替身/断言中的辅助函数 app_platform_key_pressed；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_key_pressed in Host test fixtures and assertions for power; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned key
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert
 */
bool app_platform_key_pressed(unsigned key)
{
    assert(key == 0);
    return key_held;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: power 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for power: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: assert, app_power_start, app_power_supervise, app_power_read, app_power_request, app_power_ack, app_power_wake, app_power_activity, puts
 */
int main(void)
{
    app_power_snapshot_t p;
    unsigned task;
    assert(app_power_start());
    external = true;
    now = 1000000U;
    app_power_supervise();
    assert(app_power_read(&p) && p.mode == APP_POWER_ACTIVE);
    audio_busy = true;
    assert(!app_power_request(APP_POWER_STOP));
    audio_busy = false;
    radio_busy = true;
    assert(!app_power_request(APP_POWER_STOP));
    radio_busy = false;
    cloud_busy = true;
    assert(!app_power_request(APP_POWER_STOP));
    cloud_busy = false;
    usb_storage_busy = true;
    assert(!app_power_request(APP_POWER_STOP));
    assert(!app_power_request(APP_POWER_OFF));
    usb_storage_busy = false;
    assert(app_power_request(APP_POWER_STOP));
    assert(app_power_read(&p));
    app_power_ack(APP_TASK_UI, p.epoch - 1U);
    assert(app_power_read(&p) && p.acknowledged == 0U);
    for (task = 0U; task < APP_TASK_LINKS; ++task)
        app_power_ack((app_task_id_t)task, p.epoch);
    app_power_supervise();
    assert(stops == 0U);
    app_power_ack(APP_TASK_LINKS, p.epoch);
    app_power_supervise();
    assert(stops == 1U);
    wake = true;
    app_power_supervise();
    assert(stops == 2U && app_power_read(&p) && p.mode == APP_POWER_ACTIVE);
    assert(app_power_request(APP_POWER_STOP));
    now += 7001U;
    app_power_supervise();
    assert(app_power_read(&p) && p.mode == APP_POWER_ACTIVE && p.transition_failed && stops == 2U);
    external = false;
    now += 120001U;
    app_power_supervise();
    assert(app_power_read(&p) && p.mode == APP_POWER_AOD);
    external = true;
    app_power_supervise();
    assert(app_power_read(&p) && p.mode == APP_POWER_ACTIVE);
    external = false;
    idle_mode = 2U;
    now += 120001U;
    app_power_supervise();
    assert(app_power_read(&p) && p.mode == APP_POWER_STOP);
    app_power_wake();
    now = 0xfffffff0U;
    app_power_activity();
    now = 30U;
    app_power_supervise();
    assert(app_power_read(&p) && p.mode == APP_POWER_ACTIVE);
    wake = false;
    assert(app_power_request(APP_POWER_OFF));
    assert(app_power_read(&p));
    for (task = 0; task <= APP_TASK_LINKS; task++)
        app_power_ack((app_task_id_t)task, p.epoch);
    key_held = true;
    app_power_supervise();
    assert(latch);
    key_held = false;
    app_power_supervise();
    assert(!latch);
    wake = true;
    app_power_supervise();
    assert(latch && app_power_read(&p) && p.mode == APP_POWER_ACTIVE);
    puts("PASS power coordinator: shutdown latch after all ACKs/key release and USB-powered "
         "fallback; no automatic sleep on external power; busy guards; all six "
         "epoch-matched acknowledgments before STOP; wake, failed transition rollback, unplugged "
         "AOD, tick wrap");
    return 0;
}
