/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_storage.c
 * ZH: storage 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for storage.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_storage.h"
#include "app_usb_storage.h"
#include "app_runtime.h"
#include "cmsis_os2.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned mounts, unmounts, calls;
static bool present, locked;
static uint32_t now, mount_error;
static app_storage_snapshot_t snapshot;
static unsigned order[32];
static bool usb_requested,usb_claimed;
static uint32_t usb_error,share_error;
bool app_usb_storage_busy(void) { return usb_requested || usb_claimed; }
bool app_usb_storage_wants_card(void) { return usb_requested && !usb_claimed; }
void app_usb_storage_claim(uint32_t error) { usb_error=error;usb_claimed=!error;if(error)usb_requested=false; }
void app_usb_storage_worker(bool card) {(void)card;}
bool app_usb_storage_can_release(void) { return !usb_requested; }
void app_usb_storage_released(void) {usb_claimed=false;}
uint32_t app_storage_port_share(void) {assert(!locked);++unmounts;return share_error;}
void app_storage_service_step(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage 主机测试替身/断言：推进一个状态机步骤（app_update_step）。
 * EN: Host test fixtures and assertions for storage: advance one state-machine step (app_update_step).
 * 参数 / Parameters: const app_storage_snapshot_t *s, bool active
 * 返回类型 / Return type: void
 */
void app_update_step(const app_storage_snapshot_t *s, bool active)
{
    (void)s;
    (void)active;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage 主机测试替身/断言中的辅助函数 osMutexNew；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexNew in Host test fixtures and assertions for storage; see calls and return branches for its data flow.
 * 参数 / Parameters: const osMutexAttr_t *attr
 * 返回类型 / Return type: osMutexId_t
 */
osMutexId_t osMutexNew(const osMutexAttr_t *attr)
{
    (void)attr;
    return &locked;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage 主机测试替身/断言中的辅助函数 osMutexAcquire；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexAcquire in Host test fixtures and assertions for storage; see calls and return branches for its data flow.
 * 参数 / Parameters: osMutexId_t id, uint32_t ticks
 * 返回类型 / Return type: osStatus_t
 */
osStatus_t osMutexAcquire(osMutexId_t id, uint32_t ticks)
{
    (void)id;
    (void)ticks;
    if (locked)
        return osError;
    locked = true;
    return osOK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage 主机测试替身/断言中的辅助函数 osMutexRelease；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexRelease in Host test fixtures and assertions for storage; see calls and return branches for its data flow.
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
 * ZH: storage 主机测试替身/断言中的辅助函数 osDelay；具体数据流见下面的调用和返回分支。
 * EN: Helper osDelay in Host test fixtures and assertions for storage; see calls and return branches for its data flow.
 * 参数 / Parameters: uint32_t ticks
 * 返回类型 / Return type: void
 */
void osDelay(uint32_t ticks)
{
    now += ticks;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage 主机测试替身/断言中的辅助函数 app_platform_sd_present；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_sd_present in Host test fixtures and assertions for storage; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_platform_sd_present(void)
{
    return present;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage 主机测试替身/断言中的辅助函数 app_platform_time_ms；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_time_ms in Host test fixtures and assertions for storage; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 */
uint32_t app_platform_time_ms(void)
{
    return now;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage 主机测试替身/断言中的辅助函数 app_runtime_storage_publish；具体数据流见下面的调用和返回分支。
 * EN: Helper app_runtime_storage_publish in Host test fixtures and assertions for storage; see calls and return branches for its data flow.
 * 参数 / Parameters: const app_storage_snapshot_t *s
 * 返回类型 / Return type: void
 */
void app_runtime_storage_publish(const app_storage_snapshot_t *s)
{
    snapshot = *s;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage 主机测试替身/断言中的辅助函数 app_runtime_progress；具体数据流见下面的调用和返回分支。
 * EN: Helper app_runtime_progress in Host test fixtures and assertions for storage; see calls and return branches for its data flow.
 * 参数 / Parameters: app_task_id_t task
 * 返回类型 / Return type: void
 */
void app_runtime_progress(app_task_id_t task)
{
    (void)task;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage 主机测试替身/断言中的辅助函数 app_platform_fault；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_fault in Host test fixtures and assertions for storage; see calls and return branches for its data flow.
 * 参数 / Parameters: uint32_t reason
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: assert
 */
void app_platform_fault(uint32_t reason)
{
    (void)reason;
    assert(0);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage 主机测试替身/断言中的辅助函数 app_storage_port_mount；具体数据流见下面的调用和返回分支。
 * EN: Helper app_storage_port_mount in Host test fixtures and assertions for storage; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 * 阅读下游调用 / Follow calls: assert
 */
uint32_t app_storage_port_mount(void)
{
    assert(!locked);
    ++mounts;
    return mount_error;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage 主机测试替身/断言中的辅助函数 app_storage_port_unmount；具体数据流见下面的调用和返回分支。
 * EN: Helper app_storage_port_unmount in Host test fixtures and assertions for storage; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: assert
 */
void app_storage_port_unmount(void)
{
    assert(!locked);
    ++unmounts;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage 主机测试替身/断言中的辅助函数 app_storage_port_execute；具体数据流见下面的调用和返回分支。
 * EN: Helper app_storage_port_execute in Host test fixtures and assertions for storage; see calls and return branches for its data flow.
 * 参数 / Parameters: app_storage_client_t client, const app_file_request_t *q, app_file_reply_t *a
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: assert, memcpy
 */
void app_storage_port_execute(app_storage_client_t client, const app_file_request_t *q,
                              app_file_reply_t *a)
{
    assert(!locked);
    order[calls++] = (unsigned)client;
    a->status = APP_FILE_OK;
    a->size_bytes = q->size_bytes;
    if (q->operation == APP_FILE_READ_BULK || q->operation == APP_FILE_READ_AT_BULK)
        memset(q->read_buffer, 0x5a, q->size_bytes);
    else memcpy(a->data, q->data, q->size_bytes);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for storage: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: assert, app_storage_start, app_storage_submit, app_storage_service_step, app_storage_take, strcpy, memset, puts
 * 异步 / Async: 入队成功不是磁盘成功；后续取回复才知道结果。 / Enqueue success is not disk completion; consume the reply.
 */
int main(void)
{
    app_file_request_t q = {0};
    app_file_reply_t a;
    unsigned i;
    assert(app_storage_start());
    assert(!app_storage_start());
    q.operation = APP_FILE_WRITE;
    q.size_bytes = 1;
    q.data[0] = 42;
    assert(app_storage_submit(APP_STORAGE_AUDIO, &q));
    assert(!app_storage_submit(APP_STORAGE_AUDIO, &q));
    app_storage_service_step();
    assert(app_storage_take(APP_STORAGE_AUDIO, &a));
    assert(a.status == APP_FILE_NO_MEDIA);
    assert(calls == 0);
    present = true;
    app_storage_service_step();
    assert(mounts == 1 && snapshot.state == APP_STORAGE_READY);
    assert(app_storage_submit(APP_STORAGE_AUDIO, &q));
    app_storage_service_step();
    assert(app_storage_take(APP_STORAGE_AUDIO, &a));
    assert(a.status == APP_FILE_STALE_MEDIA);
    q.generation = snapshot.generation;
    for (i = 0; i < APP_STORAGE_CLIENT_COUNT; i++)
        assert(app_storage_submit((app_storage_client_t)i, &q) == (i != APP_STORAGE_UPDATE));
    q.data[0] = 99;
    for (i = 0; i < APP_STORAGE_CLIENT_COUNT; i++)
        app_storage_service_step();
    for (i = 0; i < APP_STORAGE_CLIENT_COUNT; i++)
    {
        if (i == APP_STORAGE_UPDATE)
        {
            assert(!app_storage_take((app_storage_client_t)i, &a));
            continue;
        }
        assert(app_storage_take((app_storage_client_t)i, &a));
        assert(a.status == APP_FILE_OK && a.data[0] == 42);
        assert(!app_storage_take((app_storage_client_t)i, &a));
    }
    assert(calls == APP_STORAGE_CLIENT_COUNT - 1);
    for (i = 1; i < APP_STORAGE_CLIENT_COUNT - 1; i++)
        assert(order[i] != (order[i - 1]));
    assert(app_storage_submit(APP_STORAGE_AUDIO, &q));
    present = false;
    app_storage_service_step();
    assert(unmounts == 1);
    assert(app_storage_take(APP_STORAGE_AUDIO, &a) && a.status == APP_FILE_NO_MEDIA);
    present = true;
    app_storage_service_step();
    assert(app_storage_submit(APP_STORAGE_AUDIO, &q));
    app_storage_service_step();
    assert(app_storage_take(APP_STORAGE_AUDIO, &a) && a.status == APP_FILE_STALE_MEDIA);
    assert(calls == APP_STORAGE_CLIENT_COUNT - 1);
    q.operation = APP_FILE_OPEN_READ;
    strcpy(q.path, "../secret");
    assert(!app_storage_submit(APP_STORAGE_AUDIO, &q));
    strcpy(q.path, "voice/../../secret");
    assert(!app_storage_submit(APP_STORAGE_AUDIO, &q));
    strcpy(q.path, "1:/secret");
    assert(!app_storage_submit(APP_STORAGE_AUDIO, &q));
    memset(q.path, 'a', sizeof(q.path));
    assert(!app_storage_submit(APP_STORAGE_AUDIO, &q));
    strcpy(q.path, "voice/REC0001.wav");
    q.size_bytes = 513;
    assert(!app_storage_submit(APP_STORAGE_AUDIO, &q));
    q.size_bytes = 0;
    locked = true;
    assert(!app_storage_submit(APP_STORAGE_AUDIO, &q));
    locked = false;
    assert(!app_storage_submit((app_storage_client_t)-1, &q));
    present = false;
    app_storage_service_step();
    mount_error = 1;
    present = true;
    app_storage_service_step();
    assert(snapshot.state == APP_STORAGE_ERROR);
    i = mounts;
    now += 4999;
    app_storage_service_step();
    assert(mounts == i);
    now++;
    mount_error = 0;
    app_storage_service_step();
    assert(mounts == i + 1 && snapshot.state == APP_STORAGE_READY);
    {
        uint8_t destination[APP_STORAGE_BULK_BYTES];
        unsigned first = calls;
        memset(&q, 0, sizeof(q));
        q.operation = APP_FILE_READ_AT_BULK;
        q.generation = snapshot.generation;
        q.size_bytes = sizeof(destination);
        assert(!app_storage_submit(APP_STORAGE_MEDIA, &q));
        q.read_buffer = destination;
        assert(!app_storage_submit(APP_STORAGE_FONT, &q));
        q.size_bytes = APP_STORAGE_BULK_BYTES + 1U;
        assert(!app_storage_submit(APP_STORAGE_MEDIA, &q));
        q.size_bytes = APP_STORAGE_BULK_BYTES;
        q.read_buffer = (uint8_t *)(UINTPTR_MAX - 10U);
        assert(!app_storage_submit(APP_STORAGE_MEDIA, &q));
        q.read_buffer = destination;
        memset(destination, 0, sizeof(destination));
        assert(app_storage_submit(APP_STORAGE_MEDIA, &q));
        q.operation = APP_FILE_READ;
        q.size_bytes = 1U;
        assert(app_storage_submit(APP_STORAGE_AUDIO, &q));
        app_storage_service_step();
        assert(order[first] == APP_STORAGE_AUDIO);
        assert(app_storage_take(APP_STORAGE_AUDIO, &a));
        assert(destination[0] == 0U);
        app_storage_service_step();
        assert(!app_storage_submit(APP_STORAGE_MEDIA, &q)); /* Done still owns mailbox. */
        assert(!app_storage_take(APP_STORAGE_MEDIA, &a)); /* Whole 4 KiB remains borrowed. */
        assert(destination[1023] == 0x5a && destination[1024] == 0U);
        first = calls;
        assert(app_storage_submit(APP_STORAGE_AUDIO, &q));
        app_storage_service_step();
        assert(order[first] == APP_STORAGE_AUDIO); /* Audio arriving AFTER photo starts can run. */
        assert(app_storage_take(APP_STORAGE_AUDIO, &a));
        for (i = 0; i < 3U; ++i) app_storage_service_step();
        assert(app_storage_take(APP_STORAGE_MEDIA, &a));
        assert(a.size_bytes == sizeof(destination) && destination[0] == 0x5a && destination[4095] == 0x5a);
        q.operation = APP_FILE_READ_BULK;
        q.size_bytes = sizeof(destination);
        memset(destination, 0, sizeof(destination));
        assert(app_storage_submit(APP_STORAGE_MEDIA, &q));
        app_storage_service_step();
        assert(!app_storage_take(APP_STORAGE_MEDIA, &a));
        present = false;
        app_storage_service_step();
        assert(app_storage_take(APP_STORAGE_MEDIA, &a) && a.status == APP_FILE_NO_MEDIA);
        assert(a.size_bytes == 1024U && destination[1023] == 0x5a && destination[1024] == 0U);
        /* Removal between quanta never writes the remaining borrowed destination. */
    }
    {
        uint8_t destination[4096];
        unsigned before, gen;
        present=true;app_storage_service_step();
        memset(&q,0,sizeof(q));q.generation=snapshot.generation;
        q.operation=APP_FILE_READ_AT_BULK;q.read_buffer=destination;q.size_bytes=sizeof(destination);
        memset(destination,0,sizeof(destination));assert(app_storage_submit(APP_STORAGE_MEDIA,&q));
        app_storage_service_step();assert(destination[1023]==0x5a && destination[1024]==0);
        gen=snapshot.generation;before=calls;usb_requested=true;
        assert(!app_storage_submit(APP_STORAGE_AUDIO,&q));app_storage_service_step();
        assert(usb_claimed && !usb_error && snapshot.state==APP_STORAGE_ABSENT && snapshot.generation!=gen);
        assert(calls==before && app_storage_take(APP_STORAGE_MEDIA,&a) && a.status==APP_FILE_STALE_MEDIA);
        assert(destination[1024]==0); /* No write after borrower cancellation. */
        app_storage_service_step();assert(calls==before);usb_requested=false;app_storage_service_step();
        assert(!usb_claimed && snapshot.state==APP_STORAGE_READY);
        q.operation=APP_FILE_READ;q.size_bytes=1;assert(app_storage_submit(APP_STORAGE_AUDIO,&q));
        app_storage_service_step();assert(app_storage_take(APP_STORAGE_AUDIO,&a) && a.status==APP_FILE_STALE_MEDIA);
        usb_requested=true;share_error=1;app_storage_service_step();
        assert(usb_error==1 && !usb_claimed && snapshot.state==APP_STORAGE_READY);
    }
    puts("PASS: storage bulk validation/borrowed lifetime/audio priority/removal, copy lifetime, mailbox backpressure, round-robin, removal, stale "
         "generation, retry, path validation");
    return 0;
}
