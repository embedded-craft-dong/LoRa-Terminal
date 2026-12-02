/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_mail.c
 * ZH: mail 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for mail.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_mail.h"
#include "app_mail_internal.h"
#include "app_personal.h"
#include "app_power.h"
#include "cmsis_os2.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static bool locked, dirty, loaded = true, ready = true;
static uint32_t tick, peer = 2, next_id;
static unsigned durable, tx_count, last_bytes, received;
static uint8_t sent[55];
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: mail 主机测试替身/断言中的辅助函数 osMutexNew；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexNew in Host test fixtures and assertions for mail; see calls and return branches for its data flow.
 * 参数 / Parameters: const osMutexAttr_t *a
 * 返回类型 / Return type: osMutexId_t
 */
osMutexId_t osMutexNew(const osMutexAttr_t *a)
{
    (void)a;
    return &locked;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: mail 主机测试替身/断言中的辅助函数 osMutexAcquire；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexAcquire in Host test fixtures and assertions for mail; see calls and return branches for its data flow.
 * 参数 / Parameters: osMutexId_t l, uint32_t t
 * 返回类型 / Return type: osStatus_t
 * 阅读下游调用 / Follow calls: assert
 */
osStatus_t osMutexAcquire(osMutexId_t l, uint32_t t)
{
    (void)l;
    (void)t;
    assert(!locked);
    locked = true;
    return osOK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: mail 主机测试替身/断言中的辅助函数 osMutexRelease；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexRelease in Host test fixtures and assertions for mail; see calls and return branches for its data flow.
 * 参数 / Parameters: osMutexId_t l
 * 返回类型 / Return type: osStatus_t
 * 阅读下游调用 / Follow calls: assert
 */
osStatus_t osMutexRelease(osMutexId_t l)
{
    (void)l;
    assert(locked);
    locked = false;
    return osOK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: mail 主机测试替身/断言中的辅助函数 app_platform_device_id；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_device_id in Host test fixtures and assertions for mail; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 */
uint32_t app_platform_device_id(void)
{
    return 1;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: mail 主机测试替身/断言中的辅助函数 app_platform_time_ms；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_time_ms in Host test fixtures and assertions for mail; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 */
uint32_t app_platform_time_ms(void)
{
    return tick;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: mail 主机测试替身/断言：读取（app_power_read）。
 * EN: Host test fixtures and assertions for mail: read (app_power_read).
 * 参数 / Parameters: app_power_snapshot_t *v
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_power_read(app_power_snapshot_t *v)
{
    memset(v, 0, sizeof(*v));
    v->mode = APP_POWER_ACTIVE;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: mail 主机测试替身/断言中的辅助函数 app_personal_loaded；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_loaded in Host test fixtures and assertions for mail; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_personal_loaded(void)
{
    return loaded;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: mail 主机测试替身/断言中的辅助函数 app_personal_dirty；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_dirty in Host test fixtures and assertions for mail; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_personal_dirty(void)
{
    return dirty;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: mail 主机测试替身/断言：判断空闲状态（app_personal_idle）。
 * EN: Host test fixtures and assertions for mail: check idle state (app_personal_idle).
 * 返回类型 / Return type: bool
 */
bool app_personal_idle(void)
{
    return !dirty;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: mail 主机测试替身/断言中的辅助函数 app_personal_peer；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_peer in Host test fixtures and assertions for mail; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 */
uint32_t app_personal_peer(void)
{
    return peer;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: mail 主机测试替身/断言中的辅助函数 app_personal_next_mail_id；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_next_mail_id in Host test fixtures and assertions for mail; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 */
uint32_t app_personal_next_mail_id(void)
{
    dirty = true;
    return ++next_id;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: mail 主机测试替身/断言：接收（app_personal_receive_mail）。
 * EN: Host test fixtures and assertions for mail: receive (app_personal_receive_mail).
 * 参数 / Parameters: uint32_t p, uint32_t id, const char *text
 * 返回类型 / Return type: unsigned
 * 阅读下游调用 / Follow calls: assert, strcmp
 */
unsigned app_personal_receive_mail(uint32_t p, uint32_t id, const char *text)
{
    assert(p == 2 && id == 7 && !strcmp(text, "hello"));
    received++;
    return durable;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: mail 主机测试替身/断言：发送/提交（send）。
 * EN: Host test fixtures and assertions for mail: send/submit (send).
 * 参数 / Parameters: void *c, const uint8_t *p, unsigned n
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert, memcpy
 */
static bool send(void *c, const uint8_t *p, unsigned n)
{
    (void)c;
    if (!ready)
        return false;
    assert(n <= 55);
    memcpy(sent, p, n);
    last_bytes = n;
    tx_count++;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: mail 主机测试替身/断言中的辅助函数 put；具体数据流见下面的调用和返回分支。
 * EN: Helper put in Host test fixtures and assertions for mail; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t *p, uint32_t v
 * 返回类型 / Return type: void
 */
static void put(uint8_t *p, uint32_t v)
{
    p[0] = v;
    p[1] = v >> 8;
    p[2] = v >> 16;
    p[3] = v >> 24;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: mail 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for mail: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: assert, app_mail_start, app_mail_send, app_mail_busy, app_mail_poll, app_mail_ui_step, memcpy, memcmp, put, app_mail_receive ...
 */
int main(void)
{
    uint8_t p[48] = {0}, first[55];
    unsigned first_n, i;
    app_mail_snapshot_t v;
    assert(app_mail_start());
    assert(!app_mail_start());
    assert(app_mail_send("hello"));
    assert(app_mail_busy());
    app_mail_poll(tick, send, 0);
    assert(tx_count == 0);
    app_mail_ui_step();
    assert(tx_count == 0);
    dirty = false;
    app_mail_ui_step();
    ready = false;
    app_mail_poll(tick, send, 0);
    assert(tx_count == 0);
    ready = true;
    app_mail_poll(tick, send, 0);
    assert(tx_count == 1);
    first_n = last_bytes;
    memcpy(first, sent, first_n);
    peer = 99;
    tick += 2500;
    app_mail_poll(tick, send, 0);
    assert(tx_count == 2 && last_bytes == first_n && !memcmp(sent, first, first_n));
    put(p, 1);
    put(p + 4, 99);
    put(p + 8, 1);
    app_mail_receive(0x31, 0, p, 12, tick);
    assert(app_mail_busy());
    put(p + 4, 2);
    app_mail_receive(0x31, 0, p, 12, tick);
    assert(app_mail_read(&v) && v.state == APP_MAIL_DELIVERED && !app_mail_busy());
    /* Incoming ACK is withheld until UI confirms durable persistence. */
    put(p + 8, 7);
    memcpy(p + 12, "hello", 5);
    durable = 1;
    app_mail_receive(0x30, 9, p, 17, tick);
    app_mail_ui_step();
    app_mail_poll(tick, send, 0);
    assert(tx_count == 2 && received == 1 && app_mail_busy());
    durable = 2;
    app_mail_ui_step();
    app_mail_poll(tick, send, 0);
    assert(tx_count == 3 && !app_mail_busy());
    /* Lost ACK: exact duplicate produces another durable ACK, no new ID. */
    app_mail_receive(0x30, 9, p, 17, tick);
    app_mail_ui_step();
    app_mail_poll(tick, send, 0);
    assert(tx_count == 4);
    put(p, 3);
    app_mail_receive(0x30, 9, p, 17, tick);
    assert(!app_mail_busy());
    put(p, 1);
    p[13] = 0;
    app_mail_receive(0x30, 9, p, 17, tick);
    assert(!app_mail_busy());
    peer = 2;
    assert(app_mail_send("retry"));
    dirty = false;
    app_mail_ui_step();
    for (i = 0; i < 6; i++)
    {
        tick += 2500;
        app_mail_poll(tick, send, 0);
    }
    assert(app_mail_read(&v) && v.state == APP_MAIL_FAILED && !app_mail_busy());
    tick = 0xfffffff0;
    assert(app_mail_send("wrap"));
    tick += 30001;
    app_mail_poll(tick, send, 0);
    assert(app_mail_read(&v) && v.state == APP_MAIL_FAILED);
    dirty = false;
    assert(app_mail_send("cancel"));
    app_mail_cancel();
    assert(!app_mail_busy());
    loaded = false;
    assert(!app_mail_send("no card"));
    puts("PASS mailbox: persisted ID before TX, frozen recipient/retries, matching ACK only, "
         "durable receive/duplicate ACK, timeout/wrap/cancel");
    return 0;
}
