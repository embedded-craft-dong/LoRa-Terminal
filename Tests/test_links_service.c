/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_links_service.c
 * ZH: links_service 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for links_service.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_radio.h"
#include "app_links.h"
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言：接收（app_transfer_receive）。
 * EN: Host test fixtures and assertions for links_service: receive (app_transfer_receive).
 * 参数 / Parameters: uint8_t t, uint8_t s, const uint8_t *p, unsigned n, uint32_t now
 * 返回类型 / Return type: void
 */
void app_transfer_receive(uint8_t t, uint8_t s, const uint8_t *p, unsigned n, uint32_t now)
{
    (void)t;
    (void)s;
    (void)p;
    (void)n;
    (void)now;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言：请求取消（app_transfer_cancel）。
 * EN: Host test fixtures and assertions for links_service: request cancellation (app_transfer_cancel).
 * 返回类型 / Return type: void
 */
void app_transfer_cancel(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言：判断忙状态（app_transfer_busy）。
 * EN: Host test fixtures and assertions for links_service: check busy state (app_transfer_busy).
 * 返回类型 / Return type: bool
 */
bool app_transfer_busy(void)
{
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言：轮询推进（app_transfer_poll）。
 * EN: Host test fixtures and assertions for links_service: poll/advance (app_transfer_poll).
 * 参数 / Parameters: uint32_t now, bool (*send)(void *, const uint8_t *, unsigned), void *ctx
 * 返回类型 / Return type: void
 */
void app_transfer_poll(uint32_t now, bool (*send)(void *, const uint8_t *, unsigned), void *ctx)
{
    (void)now;
    (void)send;
    (void)ctx;
}
#include "app_cloud_internal.h"
#include "app_serial_port.h"
#include "app_power.h"
#include "app_runtime.h"
#include "app_clock.h"
#include "cmsis_os2.h"
#include <assert.h>
#include <setjmp.h>
#include <stdio.h>
#include <string.h>
static bool locked, enabled, dropped, slept, woke, off, on;
static uint32_t now;
static uint8_t radio_reply[6],radio_params[6]={0xC0,0,0,0x1A,0x17,0x44};
static unsigned radio_bytes,radio_writes;
bool app_serial_radio_aux(void){return true;}
static unsigned joins, clocks, acks, commands, flash_commands;
static bool flashing, flashed;
static unsigned bridge_stage, bridge_commands, bridge_busy, bridge_loss;
static uint32_t bridge_low_at, bridge_high_at;
static bool bridge_strap;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言中的辅助函数 app_power_activity；具体数据流见下面的调用和返回分支。
 * EN: Helper app_power_activity in Host test fixtures and assertions for links_service; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 */
void app_power_activity(void)
{
}
static char rx[1024];
static unsigned head, tail;
static app_power_snapshot_t power;
static jmp_buf done;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言中的辅助函数 enqueue；具体数据流见下面的调用和返回分支。
 * EN: Helper enqueue in Host test fixtures and assertions for links_service; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *s
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: strlen, assert, memcpy
 */
static void enqueue(const char *s)
{
    unsigned n = (unsigned)strlen(s);
    assert(head + n < sizeof(rx));
    memcpy(rx + head, s, n);
    head += n;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言中的辅助函数 osMutexNew；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexNew in Host test fixtures and assertions for links_service; see calls and return branches for its data flow.
 * 参数 / Parameters: const osMutexAttr_t *a
 * 返回类型 / Return type: osMutexId_t
 */
osMutexId_t osMutexNew(const osMutexAttr_t *a)
{
    (void)a;
    return &locked;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言中的辅助函数 osMutexAcquire；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexAcquire in Host test fixtures and assertions for links_service; see calls and return branches for its data flow.
 * 参数 / Parameters: osMutexId_t id, uint32_t t
 * 返回类型 / Return type: osStatus_t
 * 阅读下游调用 / Follow calls: assert
 */
osStatus_t osMutexAcquire(osMutexId_t id, uint32_t t)
{
    (void)id;
    (void)t;
    assert(!locked);
    locked = true;
    return osOK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言中的辅助函数 osMutexRelease；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexRelease in Host test fixtures and assertions for links_service; see calls and return branches for its data flow.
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
 * ZH: links_service 主机测试替身/断言中的辅助函数 app_platform_time_ms；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_time_ms in Host test fixtures and assertions for links_service; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 */
uint32_t app_platform_time_ms(void)
{
    return now;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言中的辅助函数 osDelay；具体数据流见下面的调用和返回分支。
 * EN: Helper osDelay in Host test fixtures and assertions for links_service; see calls and return branches for its data flow.
 * 参数 / Parameters: uint32_t n
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: assert, enqueue, app_links_wifi_power, app_links_wifi_flash, app_links_read, app_links_wifi_join, longjmp
 */
void osDelay(uint32_t n)
{
    app_links_snapshot_t view;
    assert(!locked);
    now += n;
    if (now >= 10000U && !dropped)
    {
        enqueue("WIFI DISCONNECT\r\n");
        dropped = true;
    }
    if (now >= 15000U && !slept)
    {
        assert(joins == 2U);
        power.mode = APP_POWER_STOP;
        power.epoch = 1;
        slept = true;
    }
    if (now >= 15500U && !woke)
    {
        assert(!enabled && acks);
        power.mode = APP_POWER_ACTIVE;
        woke = true;
    }
    if (now >= 23000U && !off)
    {
        assert(joins == 3U);
        assert(app_links_wifi_power(false));
        off = true;
    }
    if (now >= 24000U && !on)
    {
        assert(!enabled);
        assert(app_links_wifi_power(true));
        on = true;
    }
    if (now >= 30000U && !flashing)
    {
        assert(app_links_wifi_flash());
        flashing = true;
        flash_commands = commands;
    }
    if (now >= 32000U && !flashed)
    {
        assert(app_links_read(&view) && view.esp_flashing && enabled);
        assert(commands == flash_commands);
        assert(!app_links_wifi_join("x", "y"));
        now = 640000U;
        flashed = true;
        return;
    }
    if (now >= 640002U)
    {
        char reply[256];
        if (bridge_stage == 7) {
            assert(app_links_read(&view));
            if (view.wifi_state == APP_WIFI_READY) {
                assert(app_links_esp_submit("END")); bridge_stage = 8;
            }
            assert(now < 645000U); return;
        }
        if (!bridge_stage) {
            assert(app_links_read(&view));
            assert(view.wifi_state == APP_WIFI_OFF && !view.esp_flashing && !enabled);
            assert(!app_links_esp_submit("TX C0"));
            assert(!app_links_esp_submit("TX 0"));
            assert(!app_links_esp_submit("TX GG"));
            assert(app_links_esp_submit("ROM"));
            assert(!app_links_esp_submit("RX"));
            bridge_commands = commands; bridge_stage = 1;
        } else if (app_links_esp_reply(reply, sizeof(reply))) {
            if (bridge_stage == 1) {
                assert(!strcmp(reply, "OK ESP DONE\r\n"));
                assert(now - bridge_low_at >= 125U && !bridge_strap && enabled);
                assert(commands == bridge_commands);
                assert(!app_links_wifi_power(true) && !app_links_wifi_flash());
                assert(app_links_esp_submit("TX 00C0DBFF")); bridge_busy = 2;
            } else if (bridge_stage == 2) {
                assert(!strcmp(reply, "OK ESP DONE\r\n"));
                enqueue("hello"); assert(app_links_esp_submit("RX"));
            } else if (bridge_stage == 3) {
                assert(!strcmp(reply, "OK ESP RX 68656C6C6F\r\n"));
                ++bridge_loss; assert(app_links_esp_submit("RX"));
            } else if (bridge_stage == 4) {
                assert(!strcmp(reply, "ERR ESP IO=2\r\n"));
                assert(app_links_esp_submit("RUN"));
            } else if (bridge_stage == 5) {
                assert(!strcmp(reply, "OK ESP DONE\r\n"));
                assert(enabled && !bridge_strap); assert(app_links_esp_submit("END"));
            } else {
                assert(!strcmp(reply, "OK ESP DONE\r\n"));
                assert(!enabled && app_links_read(&view) && !view.esp_flashing);
                assert(view.wifi_state == APP_WIFI_OFF);
                assert(!app_links_esp_submit("RX"));
                if (bridge_stage == 8) longjmp(done, 1);
                assert(app_links_wifi_power(true)); /* END也必须能干净地退出正常AT状态。 */
            }
            ++bridge_stage;
        }
        assert(now < 645000U);
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言中的辅助函数 app_runtime_progress；具体数据流见下面的调用和返回分支。
 * EN: Helper app_runtime_progress in Host test fixtures and assertions for links_service; see calls and return branches for its data flow.
 * 参数 / Parameters: app_task_id_t id
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: assert
 */
void app_runtime_progress(app_task_id_t id)
{
    assert(id == APP_TASK_LINKS);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言：读取（app_power_read）。
 * EN: Host test fixtures and assertions for links_service: read (app_power_read).
 * 参数 / Parameters: app_power_snapshot_t *p
 * 返回类型 / Return type: bool
 */
bool app_power_read(app_power_snapshot_t *p)
{
    *p = power;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 仅接受本轮epoch的任务确认，并把任务编号对应位置1。
 * EN: Accept an acknowledgement only for the current epoch and set the task bit.
 * 参数 / Parameters: app_task_id_t id, uint32_t epoch
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: assert
 */
void app_power_ack(app_task_id_t id, uint32_t epoch)
{
    assert(id == APP_TASK_LINKS && epoch == 1U);
    ++acks;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言中的辅助函数 app_power_port_radio_sleep；具体数据流见下面的调用和返回分支。
 * EN: Helper app_power_port_radio_sleep in Host test fixtures and assertions for links_service; see calls and return branches for its data flow.
 * 参数 / Parameters: bool s
 * 返回类型 / Return type: void
 */
void app_power_port_radio_sleep(bool s)
{
    (void)s;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言：设置（app_clock_set）。
 * EN: Host test fixtures and assertions for links_service: set (app_clock_set).
 * 参数 / Parameters: const app_datetime_t *t
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert
 */
bool app_clock_set(const app_datetime_t *t)
{
    assert(t->year == 2026);
    ++clocks;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言中的辅助函数 app_cloud_active；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_active in Host test fixtures and assertions for links_service; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_cloud_active(void)
{
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言：响应事件（app_cloud_transport_event）。
 * EN: Host test fixtures and assertions for links_service: handle an event (app_cloud_transport_event).
 * 返回类型 / Return type: unsigned
 */
unsigned app_cloud_transport_event(void)
{
    return 0;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言：接收（app_cloud_receive）。
 * EN: Host test fixtures and assertions for links_service: receive (app_cloud_receive).
 * 参数 / Parameters: uint8_t b, uint32_t t
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: assert
 */
void app_cloud_receive(uint8_t b, uint32_t t)
{
    (void)b;
    (void)t;
    assert(0);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言中的辅助函数 app_cloud_transport_lost；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_transport_lost in Host test fixtures and assertions for links_service; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 */
void app_cloud_transport_lost(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言：推进一个状态机步骤（app_cloud_step）。
 * EN: Host test fixtures and assertions for links_service: advance one state-machine step (app_cloud_step).
 * 参数 / Parameters: bool online, bool valid, uint32_t t, app_http_send_fn s
 * 返回类型 / Return type: void
 */
void app_cloud_step(bool online, bool valid, uint32_t t, app_http_send_fn s)
{
    (void)online;
    (void)valid;
    (void)t;
    (void)s;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言中的辅助函数 app_serial_wifi_power；具体数据流见下面的调用和返回分支。
 * EN: Helper app_serial_wifi_power in Host test fixtures and assertions for links_service; see calls and return branches for its data flow.
 * 参数 / Parameters: bool onoff
 * 返回类型 / Return type: void
 */
void app_serial_wifi_power(bool onoff)
{
    enabled = onoff;
}
void app_serial_wifi_pins(bool onoff, bool download)
{
    if (!onoff) bridge_low_at = now;
    else if (!enabled) { assert(now - bridge_low_at >= 25U); bridge_high_at = now; }
    else { assert(now - bridge_high_at >= 100U); assert(!download); }
    enabled = onoff; bridge_strap = download;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言：启动/初始化（app_serial_start）。
 * EN: Host test fixtures and assertions for links_service: start/initialize (app_serial_start).
 * 参数 / Parameters: app_serial_id_t id
 * 返回类型 / Return type: bool
 */
bool app_serial_start(app_serial_id_t id)
{
    if (id == APP_SERIAL_WIFI)
        head = tail = 0;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言：请求停止（app_serial_stop）。
 * EN: Host test fixtures and assertions for links_service: request stop (app_serial_stop).
 * 参数 / Parameters: app_serial_id_t id
 * 返回类型 / Return type: void
 */
void app_serial_stop(app_serial_id_t id)
{
    (void)id;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言：轮询推进（app_serial_poll）。
 * EN: Host test fixtures and assertions for links_service: poll/advance (app_serial_poll).
 * 参数 / Parameters: app_serial_id_t id
 * 返回类型 / Return type: void
 */
void app_serial_poll(app_serial_id_t id)
{
    (void)id;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言中的辅助函数 app_serial_losses；具体数据流见下面的调用和返回分支。
 * EN: Helper app_serial_losses in Host test fixtures and assertions for links_service; see calls and return branches for its data flow.
 * 参数 / Parameters: app_serial_id_t id
 * 返回类型 / Return type: uint32_t
 */
uint32_t app_serial_losses(app_serial_id_t id)
{
    (void)id;
    return bridge_loss;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言：读取（app_serial_read）。
 * EN: Host test fixtures and assertions for links_service: read (app_serial_read).
 * 参数 / Parameters: app_serial_id_t id, uint8_t *out, uint16_t cap
 * 返回类型 / Return type: uint16_t
 * 阅读下游调用 / Follow calls: memcpy
 */
uint16_t app_serial_read(app_serial_id_t id, uint8_t *out, uint16_t cap)
{
    if(id==APP_SERIAL_RADIO){assert(cap>=radio_bytes);unsigned n=radio_bytes;memcpy(out,radio_reply,n);radio_bytes=0;return (uint16_t)n;}
    unsigned n = head - tail;
    if (id != APP_SERIAL_WIFI)
        return 0;
    if (n > cap)
        n = cap;
    memcpy(out, rx + tail, n);
    tail += n;
    if (tail == head)
        head = tail = 0;
    return (uint16_t)n;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言：发送/提交（app_serial_send）。
 * EN: Host test fixtures and assertions for links_service: send/submit (app_serial_send).
 * 参数 / Parameters: app_serial_id_t id, const uint8_t *p, uint16_t n
 * 返回类型 / Return type: app_serial_result_t
 * 阅读下游调用 / Follow calls: assert, memcpy, strstr, enqueue
 */
app_serial_result_t app_serial_send(app_serial_id_t id, const uint8_t *p, uint16_t n)
{
    if(id==APP_SERIAL_RADIO){
        assert(!radio_bytes);
        if(n==6){assert(p[0]==0xC2);memcpy(radio_params,p,6);++radio_writes;}
        else assert(n==3 && !memcmp(p,"\xC1\xC1\xC1",3));
        memcpy(radio_reply,radio_params,6);radio_reply[0]=0xC0;radio_bytes=6;return APP_SERIAL_OK;
    }
    char command[256];
    if (bridge_stage && bridge_stage < 7) {
        assert(id == APP_SERIAL_WIFI && n == 4 && !memcmp(p, "\x00\xc0\xdb\xff", 4));
        if (bridge_busy) { --bridge_busy; return APP_SERIAL_BUSY; }
        return APP_SERIAL_OK;
    }
    ++commands;
    assert(id == APP_SERIAL_WIFI && enabled && n < sizeof(command));
    memcpy(command, p, n);
    command[n] = 0;
    if (strstr(command, "AT+CWJAP="))
        ++joins;
    if (strstr(command, "AT+CIPSNTPTIME?"))
        enqueue("+CIPSNTPTIME:Wed Oct 07 12:00:00 2026\r\nOK\r\n");
    else
        enqueue("OK\r\n");
    return APP_SERIAL_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for links_service: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: assert, app_links_start, app_links_wifi_join, setjmp, app_links_task, puts
 */
int main(void)
{
    assert(app_links_start());
    assert(app_links_wifi_join("known-ap", "secret"));
    if (!setjmp(done))
        app_links_task(NULL);
    assert(joins == 3U && clocks >= 2U && on && off && !locked);
    app_links_snapshot_t radio_view;assert(app_links_read(&radio_view));
    assert(radio_view.radio_config==6 && !radio_view.radio_config_error && radio_writes==2); /* 初始启动和STOP唤醒各完成读写读核验。 */
    puts("PASS actual links task: manual join auto-enables, AT setup/time, disconnect reconnect, "
         "quiesce/wake reconnect, explicit off forgets profile");
    return 0;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言：判断忙状态（app_cloud_busy）。
 * EN: Host test fixtures and assertions for links_service: check busy state (app_cloud_busy).
 * 返回类型 / Return type: bool
 */
bool app_cloud_busy(void)
{
    return false;
}

#include "app_file_radio.h"
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言：读取（app_file_radio_read）。
 * EN: Host test fixtures and assertions for links_service: read (app_file_radio_read).
 * 参数 / Parameters: app_file_radio_snapshot_t *v
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_file_radio_read(app_file_radio_snapshot_t *v)
{
    memset(v, 0, sizeof(*v));
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言：判断忙状态（app_file_radio_busy）。
 * EN: Host test fixtures and assertions for links_service: check busy state (app_file_radio_busy).
 * 返回类型 / Return type: bool
 */
bool app_file_radio_busy(void)
{
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言：发送/提交（app_file_radio_send）。
 * EN: Host test fixtures and assertions for links_service: send/submit (app_file_radio_send).
 * 参数 / Parameters: const char *p, bool f
 * 返回类型 / Return type: bool
 */
bool app_file_radio_send(const char *p, bool f)
{
    (void)p;
    (void)f;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言中的辅助函数 app_file_radio_arm；具体数据流见下面的调用和返回分支。
 * EN: Helper app_file_radio_arm in Host test fixtures and assertions for links_service; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_file_radio_arm(void)
{
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言：请求取消（app_file_radio_cancel）。
 * EN: Host test fixtures and assertions for links_service: request cancellation (app_file_radio_cancel).
 * 返回类型 / Return type: void
 */
void app_file_radio_cancel(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言：轮询推进（app_file_radio_poll）。
 * EN: Host test fixtures and assertions for links_service: poll/advance (app_file_radio_poll).
 * 参数 / Parameters: uint32_t now, app_radio_send_fn send, void *c
 * 返回类型 / Return type: void
 */
void app_file_radio_poll(uint32_t now, app_radio_send_fn send, void *c)
{
    (void)now;
    (void)send;
    (void)c;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言：接收（app_file_radio_receive）。
 * EN: Host test fixtures and assertions for links_service: receive (app_file_radio_receive).
 * 参数 / Parameters: uint8_t t, uint8_t s, const uint8_t *p, unsigned n, uint32_t now
 * 返回类型 / Return type: void
 */
void app_file_radio_receive(uint8_t t, uint8_t s, const uint8_t *p, unsigned n, uint32_t now)
{
    (void)t;
    (void)s;
    (void)p;
    (void)n;
    (void)now;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言：接收（app_mail_receive）。
 * EN: Host test fixtures and assertions for links_service: receive (app_mail_receive).
 * 参数 / Parameters: uint8_t t, uint8_t s, const uint8_t *p, unsigned n, uint32_t now
 * 返回类型 / Return type: void
 */
void app_mail_receive(uint8_t t, uint8_t s, const uint8_t *p, unsigned n, uint32_t now)
{
    (void)t;
    (void)s;
    (void)p;
    (void)n;
    (void)now;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言：轮询推进（app_mail_poll）。
 * EN: Host test fixtures and assertions for links_service: poll/advance (app_mail_poll).
 * 参数 / Parameters: uint32_t n, app_radio_send_fn s, void *c
 * 返回类型 / Return type: void
 */
void app_mail_poll(uint32_t n, app_radio_send_fn s, void *c)
{
    (void)n;
    (void)s;
    (void)c;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言：请求取消（app_mail_cancel）。
 * EN: Host test fixtures and assertions for links_service: request cancellation (app_mail_cancel).
 * 返回类型 / Return type: void
 */
void app_mail_cancel(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links_service 主机测试替身/断言：判断忙状态（app_mail_busy）。
 * EN: Host test fixtures and assertions for links_service: check busy state (app_mail_busy).
 * 返回类型 / Return type: bool
 */
bool app_mail_busy(void)
{
    return false;
}
