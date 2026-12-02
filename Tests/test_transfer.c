/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_transfer.c
 * ZH: transfer 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for transfer.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_transfer.h"
#include "app_transfer_internal.h"
#include "app_update.h"
#include "cmsis_os2.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static bool locked, ready;
static app_update_snapshot_t sink;
static unsigned begins, writes, ends, cancels, acks;
static uint8_t ack_data[16];
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: transfer 主机测试替身/断言中的辅助函数 osMutexNew；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexNew in Host test fixtures and assertions for transfer; see calls and return branches for its data flow.
 * 参数 / Parameters: const osMutexAttr_t *a
 * 返回类型 / Return type: osMutexId_t
 */
osMutexId_t osMutexNew(const osMutexAttr_t *a)
{
    (void)a;
    return &locked;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: transfer 主机测试替身/断言中的辅助函数 osMutexAcquire；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexAcquire in Host test fixtures and assertions for transfer; see calls and return branches for its data flow.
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
 * ZH: transfer 主机测试替身/断言中的辅助函数 osMutexRelease；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexRelease in Host test fixtures and assertions for transfer; see calls and return branches for its data flow.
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
 * ZH: transfer 主机测试替身/断言：判断忙状态（app_update_busy）。
 * EN: Host test fixtures and assertions for transfer: check busy state (app_update_busy).
 * 返回类型 / Return type: bool
 */
bool app_update_busy(void)
{
    return sink.busy;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: transfer 主机测试替身/断言：接收（app_update_receive_begin）。
 * EN: Host test fixtures and assertions for transfer: receive (app_update_receive_begin).
 * 返回类型 / Return type: bool
 */
bool app_update_receive_begin(void)
{
    if (sink.busy)
        return false;
    begins++;
    sink.busy = true;
    sink.state = APP_UPDATE_DOWNLOADING;
    ready = false;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: transfer 主机测试替身/断言：接收（app_update_receive_ready）。
 * EN: Host test fixtures and assertions for transfer: receive (app_update_receive_ready).
 * 返回类型 / Return type: bool
 */
bool app_update_receive_ready(void)
{
    return ready;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: transfer 主机测试替身/断言：写入（app_update_receive_write）。
 * EN: Host test fixtures and assertions for transfer: write (app_update_receive_write).
 * 参数 / Parameters: const uint8_t *p, unsigned n
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert
 */
bool app_update_receive_write(const uint8_t *p, unsigned n)
{
    (void)p;
    assert(n <= 40 && ready);
    writes++;
    ready = false;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: transfer 主机测试替身/断言：接收（app_update_receive_end）。
 * EN: Host test fixtures and assertions for transfer: receive (app_update_receive_end).
 * 返回类型 / Return type: void
 */
void app_update_receive_end(void)
{
    ends++;
    ready = false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: transfer 主机测试替身/断言：请求取消（app_update_cancel）。
 * EN: Host test fixtures and assertions for transfer: request cancellation (app_update_cancel).
 * 返回类型 / Return type: void
 */
void app_update_cancel(void)
{
    cancels++;
    sink.busy = false;
    sink.state = APP_UPDATE_ERROR;
    ready = false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: transfer 主机测试替身/断言：读取（app_update_read）。
 * EN: Host test fixtures and assertions for transfer: read (app_update_read).
 * 参数 / Parameters: app_update_snapshot_t *v
 * 返回类型 / Return type: bool
 */
bool app_update_read(app_update_snapshot_t *v)
{
    *v = sink;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: transfer 主机测试替身/断言：发送/提交（send）。
 * EN: Host test fixtures and assertions for transfer: send/submit (send).
 * 参数 / Parameters: void *ctx, const uint8_t *p, unsigned n
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert, memcpy
 */
static bool send(void *ctx, const uint8_t *p, unsigned n)
{
    (void)ctx;
    assert(n == 16);
    memcpy(ack_data, p, n);
    acks++;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: transfer 主机测试替身/断言中的辅助函数 word；具体数据流见下面的调用和返回分支。
 * EN: Helper word in Host test fixtures and assertions for transfer; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t *p, uint32_t v
 * 返回类型 / Return type: void
 */
static void word(uint8_t *p, uint32_t v)
{
    unsigned i;
    for (i = 0; i < 4; i++)
        p[i] = (uint8_t)(v >> (8 * i));
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: transfer 主机测试替身/断言：计算循环冗余校验（crc）。
 * EN: Host test fixtures and assertions for transfer: calculate CRC (crc).
 * 参数 / Parameters: uint32_t c, uint8_t b
 * 返回类型 / Return type: uint32_t
 */
static uint32_t crc(uint32_t c, uint8_t b)
{
    unsigned i;
    c ^= b;
    for (i = 0; i < 8; i++)
        c = (c >> 1) ^ ((c & 1) ? 0xEDB88320U : 0);
    return c;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: transfer 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for transfer: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: assert, app_transfer_start, app_radio_init, word, app_transfer_receive, app_transfer_arm_update, app_transfer_poll, app_radio_pack, app_radio_receive, app_transfer_busy ...
 */
int main(void)
{
    uint8_t p[48], frame[55];
    app_radio_t radio;
    unsigned i, j, n, old_ack, old_writes;
    uint32_t c = 0xFFFFFFFFU;
    assert(app_transfer_start());
    app_radio_init(&radio);
    radio.payload = app_transfer_receive;
    word(p, 123);
    word(p + 4, 264);
    app_transfer_receive(0x20, 1, p, 8, 0);
    assert(!begins);
    assert(app_transfer_arm_update());
    app_transfer_poll(1, send, NULL);
    n = app_radio_pack(frame, 0x20, 1, p, 8);
    for (i = 0; i < n; i++)
        app_radio_receive(&radio, frame[i], 2);
    app_transfer_poll(2, send, NULL);
    assert(begins == 1 && !acks && app_transfer_busy());
    ready = true;
    app_transfer_poll(3, send, NULL);
    assert(acks == 1 && ack_data[2] == 0x23 && ack_data[5] == 0x20);
    for (i = 0; i < 264; i += 40)
    {
        n = 264 - i;
        if (n > 40)
            n = 40;
        word(p + 4, i);
        for (j = 0; j < n; j++)
        {
            p[8 + j] = (uint8_t)(i + j);
            c = crc(c, p[8 + j]);
        }
        old_ack = acks;
        old_writes = writes;
        app_transfer_receive(0x21, 2, p, n + 8, 4 + i);
        app_transfer_poll(4 + i, send, NULL);
        assert(acks == old_ack && writes == old_writes + 1);
        ready = true;
        app_transfer_poll(5 + i, send, NULL);
        assert(acks == old_ack + 1 && ack_data[5] == 0x21);
        app_transfer_receive(0x21, 2, p, n + 8, 6 + i);
        app_transfer_poll(6 + i, send, NULL);
        assert(writes == old_writes + 1 && acks == old_ack + 2);
        p[8] ^= 1;
        app_transfer_receive(0x21, 2, p, n + 8, 7 + i);
        app_transfer_poll(7 + i, send, NULL);
        assert(acks == old_ack + 2);
    }
    word(p + 4, 264);
    word(p + 8, c);
    old_ack = acks;
    app_transfer_receive(0x22, 3, p, 12, 300);
    app_transfer_poll(300, send, NULL);
    assert(!ends && acks == old_ack);
    word(p + 8, c ^ 0xFFFFFFFFU);
    app_transfer_receive(0x22, 3, p, 12, 301);
    app_transfer_poll(301, send, NULL);
    assert(ends == 1 && acks == old_ack);
    sink.state = APP_UPDATE_DOWNLOADED;
    sink.busy = false;
    app_transfer_poll(302, send, NULL);
    assert(acks == old_ack + 1 && !app_transfer_busy());
    app_transfer_receive(0x22, 3, p, 12, 303);
    app_transfer_poll(303, send, NULL);
    assert(acks == old_ack + 2 && ends == 1);
    assert(app_transfer_arm_update());
    app_transfer_poll(400, send, NULL);
    app_transfer_receive(0x20, 4, p, 8, 401);
    app_transfer_poll(17000, send, NULL);
    assert(cancels == 1 && !app_transfer_busy());
    assert(app_transfer_arm_update());
    app_transfer_poll(20000, send, NULL);
    app_transfer_poll(320001, send, NULL);
    app_transfer_receive(0x20, 4, p, 8, 320002);
    assert(begins == 2);
    puts("PASS LoRa firmware RX: real CRC frame dispatch, explicit arm/expiry, delayed SD ACK, "
         "duplicate DATA/END, conflicting duplicate rejection, CRC32 finish, timeout cancellation");
    return 0;
}
