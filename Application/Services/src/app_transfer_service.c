/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_transfer_service.c
 * ZH: 升级下载接收缓冲与背压。生产者不能覆盖尚未消费的块；接收结束后仍需等待持久化结果。
 * EN: Update download buffering and backpressure.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_transfer.h"
#include "app_transfer_internal.h"
#include "app_update.h"
#include "app_platform.h"
#include "update_format.h"
#include "cmsis_os2.h"
#include <string.h>
/* Legacy-compatible 0x20 META / 0x21 DATA / 0x22 END / 0x23 ACK.
 * ACK is emitted only after the sink completes that write/close. */
static osMutexId_t s_lock;
static bool s_arm_command, s_cancel_command, s_public_busy, s_public_armed;
static bool s_armed, s_owned, s_ack, s_last_valid;
static unsigned s_wait;
static uint32_t s_armed_at, s_activity, s_session, s_size, s_offset, s_crc;
static uint32_t s_last_offset, s_last_crc, s_end_crc;
static uint8_t s_last_data[40], s_last_size, s_ack_packet[16], s_ack_sequence, s_ack_type;
static uint32_t s_ack_offset;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级下载接收缓冲与背压中的辅助函数 u32；具体数据流见下面的调用和返回分支。
 * EN: Helper u32 in Update download buffering and backpressure; see calls and return branches for its data flow.
 * 参数 / Parameters: const uint8_t *p
 * 返回类型 / Return type: uint32_t
 */
static uint32_t u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级下载接收缓冲与背压中的辅助函数 p32；具体数据流见下面的调用和返回分支。
 * EN: Helper p32 in Update download buffering and backpressure; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t *p, uint32_t v
 * 返回类型 / Return type: void
 */
static void p32(uint8_t *p, uint32_t v)
{
    unsigned i;
    for (i = 0; i < 4; i++)
        p[i] = (uint8_t)(v >> (8 * i));
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级下载接收缓冲与背压：计算循环冗余校验（crc32）。
 * EN: Update download buffering and backpressure: calculate CRC (crc32).
 * 参数 / Parameters: uint32_t crc, const uint8_t *p, unsigned n
 * 返回类型 / Return type: uint32_t
 */
static uint32_t crc32(uint32_t crc, const uint8_t *p, unsigned n)
{
    unsigned i;
    while (n--)
    {
        crc ^= *p++;
        for (i = 0; i < 8; i++)
            crc = (crc >> 1) ^ ((crc & 1U) ? 0xEDB88320U : 0);
    }
    return crc;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级下载接收缓冲与背压：判断忙状态（busy）。
 * EN: Update download buffering and backpressure: check busy state (busy).
 * 参数 / Parameters: bool value
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
static void busy(bool value)
{
    osMutexAcquire(s_lock, osWaitForever);
    s_public_busy = value;
    s_public_armed = s_armed;
    osMutexRelease(s_lock);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级下载接收缓冲与背压中的辅助函数 ack；具体数据流见下面的调用和返回分支。
 * EN: Helper ack in Update download buffering and backpressure; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t type, uint8_t seq, uint32_t offset
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: p32, app_radio_pack
 */
static void ack(uint8_t type, uint8_t seq, uint32_t offset)
{
    uint8_t data[9];
    data[0] = type;
    p32(data + 1, s_session);
    p32(data + 5, offset);
    (void)app_radio_pack(s_ack_packet, 0x23, seq, data, 9);
    s_ack = true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级下载接收缓冲与背压：启动/初始化（app_transfer_start）。
 * EN: Update download buffering and backpressure: start/initialize (app_transfer_start).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexNew
 */
bool app_transfer_start(void)
{
    const osMutexAttr_t a = {.name = "file_transfer", .attr_bits = osMutexPrioInherit};
    if (s_lock)
        return false;
    s_lock = osMutexNew(&a);
    return s_lock != NULL;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级下载接收缓冲与背压：更新（app_transfer_arm_update）。
 * EN: Update download buffering and backpressure: update (app_transfer_arm_update).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_update_busy, osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_transfer_arm_update(void)
{
    bool ok = false;
    if (!s_lock || app_update_busy())
        return false;
    osMutexAcquire(s_lock, osWaitForever);
    if (!s_public_busy)
    {
        s_arm_command = true;
        s_public_armed = true;
        ok = true;
    }
    osMutexRelease(s_lock);
    return ok;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级下载接收缓冲与背压：判断忙状态（app_transfer_busy）。
 * EN: Update download buffering and backpressure: check busy state (app_transfer_busy).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_transfer_busy(void)
{
    bool result = false;
    if (s_lock)
    {
        osMutexAcquire(s_lock, osWaitForever);
        result = s_public_busy;
        osMutexRelease(s_lock);
    }
    return result;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级下载接收缓冲与背压中的辅助函数 app_transfer_armed；具体数据流见下面的调用和返回分支。
 * EN: Helper app_transfer_armed in Update download buffering and backpressure; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_transfer_armed(void)
{
    bool result = false;
    if (s_lock)
    {
        osMutexAcquire(s_lock, osWaitForever);
        result = s_public_armed;
        osMutexRelease(s_lock);
    }
    return result;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级下载接收缓冲与背压：请求取消（app_transfer_cancel）。
 * EN: Update download buffering and backpressure: request cancellation (app_transfer_cancel).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
void app_transfer_cancel(void)
{
    if (s_lock)
    {
        osMutexAcquire(s_lock, osWaitForever);
        s_cancel_command = true;
        s_public_armed = false;
        osMutexRelease(s_lock);
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级下载接收缓冲与背压：请求停止（stop）。
 * EN: Update download buffering and backpressure: request stop (stop).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_update_cancel, busy
 */
static void stop(void)
{
    if (s_owned)
        app_update_cancel();
    s_owned = s_armed = s_ack = s_last_valid = false;
    s_wait = 0;
    busy(false);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级下载接收缓冲与背压：接收（app_transfer_receive）。
 * EN: Update download buffering and backpressure: receive (app_transfer_receive).
 * 参数 / Parameters: uint8_t type, uint8_t seq, const uint8_t *p, unsigned n, uint32_t now
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: u32, app_update_receive_begin, busy, app_update_receive_ready, app_update_receive_write, memcpy, crc32, memcmp, ack, app_update_receive_end
 */
void app_transfer_receive(uint8_t type, uint8_t seq, const uint8_t *p, unsigned n, uint32_t now)
{
    uint32_t id, off;
    if (!s_lock || type < 0x20 || type > 0x22 || n < 8 || n > 48)
        return;
    id = u32(p);
    off = u32(p + 4);
    if (type == 0x20 && n == 8)
    {
        if (!s_owned)
        {
            if (!s_armed || off < 264 || off > UPDATE_MAX_IMAGE + 256 ||
                !app_update_receive_begin())
                return;
            s_owned = true;
            s_armed = false;
            s_last_valid = false;
            s_session = id;
            s_size = off;
            s_offset = 0;
            s_crc = 0xFFFFFFFFU;
            busy(true);
        }
        if (id != s_session || off != s_size)
            return;
        if (s_wait)
            return;
        s_wait = 1;
        s_ack_type = type;
        s_ack_sequence = seq;
        s_ack_offset = off;
        s_activity = now;
    }
    else if (type == 0x21 && n > 8 && s_owned && id == s_session)
    {
        if (s_wait)
            return;
        if (off == s_offset && n - 8 <= s_size - s_offset && app_update_receive_ready())
        {
            if (!app_update_receive_write(p + 8, n - 8))
                return;
            s_last_offset = off;
            s_last_size = (uint8_t)(n - 8);
            memcpy(s_last_data, p + 8, n - 8);
            s_last_crc = crc32(s_crc, p + 8, n - 8);
            s_wait = 2;
            s_ack_type = type;
            s_ack_sequence = seq;
            s_ack_offset = off;
            s_activity = now;
        }
        else if (s_last_valid && off == s_last_offset && n - 8 == s_last_size &&
                 !memcmp(p + 8, s_last_data, n - 8))
        {
            ack(type, seq, off);
            s_activity = now;
        }
    }
    else if (type == 0x22 && n == 12 && id == s_session && off == s_size)
    {
        if (s_owned && !s_wait && s_offset == s_size && u32(p + 8) == (s_crc ^ 0xFFFFFFFFU))
        {
            app_update_receive_end();
            s_end_crc = u32(p + 8);
            s_wait = 3;
            s_ack_type = type;
            s_ack_sequence = seq;
            s_ack_offset = off;
            s_activity = now;
        }
        else if (!s_owned && s_last_valid && u32(p + 8) == s_end_crc)
            ack(type, seq, off);
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级下载接收缓冲与背压：轮询推进（app_transfer_poll）。
 * EN: Update download buffering and backpressure: poll/advance (app_transfer_poll).
 * 参数 / Parameters: uint32_t now, app_radio_send_fn send, void *context
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease, stop, busy, app_update_read, app_update_receive_ready, ack, send
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
void app_transfer_poll(uint32_t now, app_radio_send_fn send, void *context)
{
    bool arm, cancel;
    app_update_snapshot_t v;
    if (!s_lock)
        return;
    osMutexAcquire(s_lock, osWaitForever);
    arm = s_arm_command;
    s_arm_command = false;
    cancel = s_cancel_command;
    s_cancel_command = false;
    osMutexRelease(s_lock);
    if (cancel)
    {
        stop();
        return;
    }
    if (arm)
    {
        s_armed = true;
        s_armed_at = now;
    }
    if (s_armed && (uint32_t)(now - s_armed_at) > 300000U)
        s_armed = false;
    busy(s_owned);
    if (s_owned)
    {
        if (!app_update_read(&v) || v.state == APP_UPDATE_ERROR ||
            (uint32_t)(now - s_activity) > 15000U)
        {
            stop();
            return;
        }
        if ((s_wait == 1 || s_wait == 2) && app_update_receive_ready())
        {
            if (s_wait == 2)
            {
                s_offset += s_last_size;
                s_crc = s_last_crc;
                s_last_valid = true;
            }
            ack(s_ack_type, s_ack_sequence, s_ack_offset);
            s_wait = 0;
        }
        else if (s_wait == 3 && v.state == APP_UPDATE_DOWNLOADED)
        {
            ack(s_ack_type, s_ack_sequence, s_ack_offset);
            s_wait = 0;
            s_owned = false;
            s_last_valid = true;
            busy(false);
        }
    }
    if (s_ack && send(context, s_ack_packet, sizeof(s_ack_packet)))
        s_ack = false;
}
