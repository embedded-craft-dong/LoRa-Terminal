/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_file_radio.c
 * ZH: file_radio 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for file_radio.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_file_radio.h"
#include "app_file_radio_internal.h"
#include "app_storage.h"
#include "app_runtime.h"
#include "cmsis_os2.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static bool locked, pending, hold, opened, renamed, fail_write;
static app_file_request_t q;
#ifndef FILE_TEST_BYTES
#define FILE_TEST_BYTES 1024U
#endif
static uint8_t disk[FILE_TEST_BYTES], sent[55]; /* 双端集成测试可扩展虚拟盘，原单元测试容量保持不变。 */
static unsigned disk_size, send_count, sent_size, writes, closes;
static uint32_t tick;
static app_storage_snapshot_t card = {APP_STORAGE_READY, 1, 0};
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: file_radio 主机测试替身/断言中的辅助函数 osMutexNew；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexNew in Host test fixtures and assertions for file_radio; see calls and return branches for its data flow.
 * 参数 / Parameters: const osMutexAttr_t *a
 * 返回类型 / Return type: osMutexId_t
 */
osMutexId_t osMutexNew(const osMutexAttr_t *a)
{
    (void)a;
    return &locked;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: file_radio 主机测试替身/断言中的辅助函数 osMutexAcquire；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexAcquire in Host test fixtures and assertions for file_radio; see calls and return branches for its data flow.
 * 参数 / Parameters: osMutexId_t a, uint32_t t
 * 返回类型 / Return type: osStatus_t
 * 阅读下游调用 / Follow calls: assert
 */
osStatus_t osMutexAcquire(osMutexId_t a, uint32_t t)
{
    (void)a;
    (void)t;
    assert(!locked);
    locked = true;
    return osOK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: file_radio 主机测试替身/断言中的辅助函数 osMutexRelease；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexRelease in Host test fixtures and assertions for file_radio; see calls and return branches for its data flow.
 * 参数 / Parameters: osMutexId_t a
 * 返回类型 / Return type: osStatus_t
 * 阅读下游调用 / Follow calls: assert
 */
osStatus_t osMutexRelease(osMutexId_t a)
{
    (void)a;
    assert(locked);
    locked = false;
    return osOK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: file_radio 主机测试替身/断言：判断忙状态（app_update_busy）。
 * EN: Host test fixtures and assertions for file_radio: check busy state (app_update_busy).
 * 返回类型 / Return type: bool
 */
bool app_update_busy(void)
{
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: file_radio 主机测试替身/断言：判断忙状态（app_transfer_busy）。
 * EN: Host test fixtures and assertions for file_radio: check busy state (app_transfer_busy).
 * 返回类型 / Return type: bool
 */
bool app_transfer_busy(void)
{
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: file_radio 主机测试替身/断言：读取（app_runtime_storage_read）。
 * EN: Host test fixtures and assertions for file_radio: read (app_runtime_storage_read).
 * 参数 / Parameters: app_storage_snapshot_t *v
 * 返回类型 / Return type: void
 */
void app_runtime_storage_read(app_storage_snapshot_t *v)
{
    *v = card;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: file_radio 主机测试替身/断言：校验有效性（app_storage_path_valid）。
 * EN: Host test fixtures and assertions for file_radio: validate (app_storage_path_valid).
 * 参数 / Parameters: const char *p
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: strstr
 */
bool app_storage_path_valid(const char *p)
{
    return p && *p && !strstr(p, "..");
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 复制文件请求到空闲邮箱；成功仅表示入队，不表示文件操作完成。
 * EN: Copy a request into an idle mailbox; acceptance does not mean file I/O completed.
 * 参数 / Parameters: app_storage_client_t c, const app_file_request_t *r
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert
 */
bool app_storage_submit(app_storage_client_t c, const app_file_request_t *r)
{
    assert(c == APP_STORAGE_RADIO);
    if (pending)
        return false;
    q = *r;
    pending = true;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 只取走已完成邮箱中的回复，随后通道才重新可用。
 * EN: Consume a completed reply before the mailbox can be reused.
 * 参数 / Parameters: app_storage_client_t c, app_file_reply_t *r
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert, memset, strstr, memcpy
 */
bool app_storage_take(app_storage_client_t c, app_file_reply_t *r)
{
    assert(c == APP_STORAGE_RADIO);
    if (!pending || hold)
        return false;
    pending = false;
    memset(r, 0, sizeof(*r));
    if (q.generation != card.generation)
    {
        opened = false;
        r->status = APP_FILE_STALE_MEDIA;
        return true;
    }
    switch (q.operation)
    {
    case APP_FILE_MKDIR:
        r->status = APP_FILE_EXISTS;
        break;
    case APP_FILE_OPEN_READ:
        assert(!opened);
        opened = true;
        r->file_size_bytes = disk_size;
        break;
    case APP_FILE_CREATE_NEW:
        assert(!opened);
        assert(strstr(q.path, ".part"));
        opened = true;
        disk_size = 0;
        renamed = false;
        break;
    case APP_FILE_READ_AT:
        assert(opened);
        assert(q.offset_bytes + q.size_bytes <= disk_size);
        memcpy(r->data, disk + q.offset_bytes, q.size_bytes);
        r->size_bytes = q.size_bytes;
        break;
    case APP_FILE_WRITE:
        assert(opened);
        if (fail_write)
        {
            r->status = APP_FILE_BACKEND_ERROR;
            break;
        }
        assert(disk_size + q.size_bytes <= sizeof(disk));
        memcpy(disk + disk_size, q.data, q.size_bytes);
        disk_size += q.size_bytes;
        r->size_bytes = q.size_bytes;
        ++writes;
        break;
    case APP_FILE_SYNC:
        assert(opened);
        break;
    case APP_FILE_CLOSE:
        opened = false;
        ++closes;
        break;
    case APP_FILE_RENAME:
        assert(!opened);
        assert(strstr(q.path, ".part") && strstr((char *)q.data, ".wav"));
        renamed = true;
        break;
    default:
        assert(0);
    }
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: file_radio 主机测试替身/断言：发送/提交（send）。
 * EN: Host test fixtures and assertions for file_radio: send/submit (send).
 * 参数 / Parameters: void *c, const uint8_t *p, unsigned n
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert, memcpy
 */
static bool send(void *c, const uint8_t *p, unsigned n)
{
    (void)c;
    assert(n <= 55);
    memcpy(sent, p, n);
    sent_size = n;
    ++send_count;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: file_radio 主机测试替身/断言：推进一个状态机步骤（step）。
 * EN: Host test fixtures and assertions for file_radio: advance one state-machine step (step).
 * 参数 / Parameters: unsigned n
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_file_radio_poll
 */
static void step(unsigned n)
{
    while (n--)
    {
        app_file_radio_poll(tick, send, NULL);
        tick += 10;
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: file_radio 主机测试替身/断言：取得（get）。
 * EN: Host test fixtures and assertions for file_radio: get (get).
 * 参数 / Parameters: const uint8_t *p
 * 返回类型 / Return type: uint32_t
 */
static uint32_t get(const uint8_t *p)
{
    return p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: file_radio 主机测试替身/断言中的辅助函数 put；具体数据流见下面的调用和返回分支。
 * EN: Helper put in Host test fixtures and assertions for file_radio; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t *p, uint32_t v
 * 返回类型 / Return type: void
 */
static void put(uint8_t *p, uint32_t v)
{
    unsigned i;
    for (i = 0; i < 4; ++i)
        p[i] = (uint8_t)(v >> (8 * i));
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: file_radio 主机测试替身/断言：计算循环冗余校验（crc）。
 * EN: Host test fixtures and assertions for file_radio: calculate CRC (crc).
 * 参数 / Parameters: uint32_t c, const uint8_t *p, unsigned n
 * 返回类型 / Return type: uint32_t
 */
static uint32_t crc(uint32_t c, const uint8_t *p, unsigned n)
{
    unsigned i;
    while (n--)
    {
        c ^= *p++;
        for (i = 0; i < 8; ++i)
            c = (c >> 1) ^ ((c & 1) ? 0xedb88320U : 0);
    }
    return c;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: file_radio 主机测试替身/断言中的辅助函数 rx；具体数据流见下面的调用和返回分支。
 * EN: Helper rx in Host test fixtures and assertions for file_radio; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t t, uint8_t seq, uint8_t *p, unsigned n
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_file_radio_receive
 */
static void rx(uint8_t t, uint8_t seq, uint8_t *p, unsigned n)
{
    app_file_radio_receive(t, seq, p, n, tick);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: file_radio 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for file_radio: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: assert, app_file_radio_start, put, rx, step, app_file_radio_arm, get, crc, app_file_radio_busy, app_file_radio_send ...
 */
int main(void)
{
    uint8_t p[48], a[9], saved[55];
    unsigned i, before, oldwrites;
    uint32_t checksum = 0xffffffffU;
    app_file_radio_snapshot_t v;
    assert(app_file_radio_start());
    put(p, 123);
    put(p + 4, 84);
    rx(0x10, 1, p, 8);
    step(5);
    assert(!opened);
    assert(app_file_radio_arm());
    step(1);
    rx(0x10, 1, p, 8);
    hold = true;
    step(4);
    assert(!send_count);
    hold = false;
    step(6);
    assert(opened && sent[5] == 0x10);
    for (i = 0; i < 84;)
    {
        unsigned n = 84 - i > 40 ? 40 : 84 - i, j;
        put(p + 4, i);
        for (j = 0; j < n; ++j)
            p[8 + j] = (uint8_t)(i + j);
        before = send_count;
        oldwrites = writes;
        rx(0x11, 2, p, n + 8);
        hold = true;
        step(2);
        assert(send_count == before);
        hold = false;
        step(3);
        assert(writes == oldwrites + 1 && sent[5] == 0x11 && get(sent + 10) == i);
        rx(0x11, 2, p, n + 8);
        step(1);
        assert(writes == oldwrites + 1 && send_count == before + 2);
        p[8] ^= 1;
        before = send_count;
        rx(0x11, 2, p, n + 8);
        step(1);
        assert(send_count == before);
        p[8] ^= 1;
        checksum = crc(checksum, p + 8, n);
        i += n;
    }
    put(p + 4, 84);
    put(p + 8, checksum);
    rx(0x12, 3, p, 12);
    step(3);
    assert(!renamed);
    put(p + 8, checksum ^ 0xffffffffU);
    before = send_count;
    rx(0x12, 3, p, 12);
    hold = true;
    step(2);
    assert(send_count == before);
    hold = false;
    step(8);
    assert(renamed && !opened && disk_size == 84 && sent[5] == 0x12);
    assert(!app_file_radio_busy());
    rx(0x12, 3, p, 12);
    step(1);
    assert(send_count == before + 2);
    assert(app_file_radio_send("voice/test.wav", false));
    step(2);
    assert(sent[2] == 0x10);
    memcpy(saved, sent, sent_size);
    before = send_count;
    tick += 2500;
    step(1);
    assert(send_count == before + 1 && !memcmp(saved, sent, sent_size));
    for (i = 0; i < 40 && app_file_radio_busy(); ++i)
    {
        if (sent[2] >= 0x10 && sent[2] <= 0x12)
        {
            a[0] = sent[2];
            memcpy(a + 1, sent + 5, 8);
            rx(0x13, sent[3], a, 9);
            sent[2] = 0;
        }
        step(3);
    }
    assert(!app_file_radio_busy() && !opened);
    assert(app_file_radio_read(&v) && !v.failed && v.done == 84);
    assert(app_file_radio_send("send_update.ltu", true));
    step(3);
    step(3);
    assert(!app_file_radio_busy()); /* too small */
    assert(app_file_radio_send("voice/test.wav", false));
    step(2);
    for (i = 0; i < 6; ++i)
    {
        tick += 2500;
        step(1);
    }
    step(4);
    assert(!app_file_radio_busy());
    assert(app_file_radio_read(&v) && v.failed);
    assert(app_file_radio_send("voice/test.wav", false));
    hold = true;
    step(1);
    app_file_radio_cancel();
    step(1);
    assert(app_file_radio_busy());
    hold = false;
    step(4);
    assert(!app_file_radio_busy() && !opened);
    assert(app_file_radio_arm());
    step(1);
    put(p, 124);
    put(p + 4, 40);
    rx(0x10, 1, p, 8);
    step(5);
    put(p + 4, 0);
    fail_write = true;
    rx(0x11, 2, p, 48);
    step(6);
    assert(!renamed && !app_file_radio_busy());
    fail_write = false;
    assert(app_file_radio_send("voice/test.wav", false));
    step(1);
    ++card.generation;
    step(3);
    assert(!app_file_radio_busy() && !opened);
    assert(app_file_radio_arm());
    step(1);
    tick += 300000;
    step(1);
    assert(app_file_radio_read(&v) && !v.armed);
    printf("PASS radio files: delayed durable ACK, .part/CRC/sync/close/rename, duplicate "
           "rejection, TX retry exact bytes, ACK progression, timeout, cancellation during open, "
           "write failure, removal, arm expiry; closes=%u\n",
           closes);
    return 0;
}
