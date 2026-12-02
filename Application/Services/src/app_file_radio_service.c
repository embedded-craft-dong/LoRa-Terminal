/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_file_radio_service.c
 * ZH: LoRa文件分块传输。接收需显式开启窗口；确认与持久化顺序决定断电后能否声称收到。
 * EN: Chunked LoRa file transfer.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_file_radio.h"
#include "app_file_radio_internal.h"
#include "app_storage.h"
#include "app_runtime.h"
#include "app_update.h"
#include "app_transfer.h"
#include "app_platform.h"
#include "update_format.h"
#include "cmsis_os2.h"
#include <string.h>
#include <stdio.h>
/* One half-duplex file session; 40-byte chunks preserve legacy wire format.
 * RX is .part until CRC32 + sync + close + rename all succeed. */
typedef enum
{
    IDLE,
    TX_OPEN,
    TX_META,
    TX_READ,
    TX_DATA,
    TX_END,
    RX_DIR,
    RX_OPEN,
    RX_READY,
    RX_WRITE,
    RX_SYNC,
    RX_CLOSE,
    RX_RENAME,
    CLEANUP
} phase_t;
static osMutexId_t s_lock;
static app_file_radio_snapshot_t s_view;
static unsigned s_command;
static bool s_cancel, s_command_firmware;
static char s_command_path[64];
static phase_t s_phase;
static bool s_pending, s_waiting, s_frame_ready, s_ack_ready, s_last_valid, s_armed, s_failed,
    s_closing;
static uint32_t s_gen, s_id, s_size, s_offset, s_crc, s_at, s_sent, s_arm_at, s_counter;
static uint32_t s_last_offset, s_last_crc, s_end_crc, s_last_id, s_last_size;
static uint8_t s_base, s_seq, s_type, s_tries, s_data[40], s_data_bytes, s_rx_seq, s_ack[16],
    s_frame[55];
static unsigned s_frame_bytes;
static char s_path[64], s_complete[64];
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa文件分块传输：取得（get）。
 * EN: Chunked LoRa file transfer: get (get).
 * 参数 / Parameters: const uint8_t *p
 * 返回类型 / Return type: uint32_t
 */
static uint32_t get(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa文件分块传输中的辅助函数 put；具体数据流见下面的调用和返回分支。
 * EN: Helper put in Chunked LoRa file transfer; see calls and return branches for its data flow.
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
 * ZH: LoRa文件分块传输：计算循环冗余校验（crc）。
 * EN: Chunked LoRa file transfer: calculate CRC (crc).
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
 * ZH: LoRa文件分块传输中的辅助函数 publish；具体数据流见下面的调用和返回分支。
 * EN: Helper publish in Chunked LoRa file transfer; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osMutexAcquire, strcpy, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
static void publish(void)
{
    osMutexAcquire(s_lock, osWaitForever);
    s_view.busy = s_phase != IDLE || s_command != 0;
    s_view.armed = s_armed;
    s_view.failed = s_failed;
    s_view.done = s_offset;
    s_view.total = s_size;
    strcpy(s_view.path, s_complete[0] ? s_complete : s_path);
    ++s_view.revision;
    osMutexRelease(s_lock);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa文件分块传输：启动/初始化（app_file_radio_start）。
 * EN: Chunked LoRa file transfer: start/initialize (app_file_radio_start).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexNew
 */
bool app_file_radio_start(void)
{
    const osMutexAttr_t a = {.name = "radio_file", .attr_bits = osMutexPrioInherit};
    if (s_lock)
        return false;
    s_lock = osMutexNew(&a);
    return s_lock != NULL;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa文件分块传输：读取（app_file_radio_read）。
 * EN: Chunked LoRa file transfer: read (app_file_radio_read).
 * 参数 / Parameters: app_file_radio_snapshot_t *v
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_file_radio_read(app_file_radio_snapshot_t *v)
{
    if (!v || !s_lock || osMutexAcquire(s_lock, 0) != osOK)
        return false;
    *v = s_view;
    osMutexRelease(s_lock);
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa文件分块传输：判断忙状态（app_file_radio_busy）。
 * EN: Chunked LoRa file transfer: check busy state (app_file_radio_busy).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_file_radio_read
 */
bool app_file_radio_busy(void)
{
    app_file_radio_snapshot_t v;
    return s_lock && (!app_file_radio_read(&v) || v.busy);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa文件分块传输中的辅助函数 command；具体数据流见下面的调用和返回分支。
 * EN: Helper command in Chunked LoRa file transfer; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned cmd, const char *path, bool firmware
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_update_busy, app_transfer_busy, app_storage_path_valid, strlen, osMutexAcquire, strcpy, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
static bool command(unsigned cmd, const char *path, bool firmware)
{
    bool ok = false;
    if (!s_lock || app_update_busy() || app_transfer_busy())
        return false;
    if (path && (!app_storage_path_valid(path) || strlen(path) >= sizeof(s_command_path)))
        return false;
    osMutexAcquire(s_lock, osWaitForever);
    if (!s_view.busy && !s_command)
    {
        s_command = cmd;
        s_command_firmware = firmware;
        if (path)
            strcpy(s_command_path, path);
        s_view.busy = true;
        ok = true;
    }
    osMutexRelease(s_lock);
    return ok;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa文件分块传输：发送/提交（app_file_radio_send）。
 * EN: Chunked LoRa file transfer: send/submit (app_file_radio_send).
 * 参数 / Parameters: const char *p, bool firmware
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: command
 */
bool app_file_radio_send(const char *p, bool firmware)
{
    return p && command(1, p, firmware);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa文件分块传输中的辅助函数 app_file_radio_arm；具体数据流见下面的调用和返回分支。
 * EN: Helper app_file_radio_arm in Chunked LoRa file transfer; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: command
 */
bool app_file_radio_arm(void)
{
    return command(2, NULL, false);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa文件分块传输：请求取消（app_file_radio_cancel）。
 * EN: Chunked LoRa file transfer: request cancellation (app_file_radio_cancel).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
void app_file_radio_cancel(void)
{
    if (s_lock)
    {
        osMutexAcquire(s_lock, osWaitForever);
        s_cancel = true;
        osMutexRelease(s_lock);
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa文件分块传输中的辅助函数 request；具体数据流见下面的调用和返回分支。
 * EN: Helper request in Chunked LoRa file transfer; see calls and return branches for its data flow.
 * 参数 / Parameters: app_file_operation_t op, unsigned n
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset, strcpy, memcpy, strlen, app_storage_submit
 * 异步 / Async: 入队成功不是磁盘成功；后续取回复才知道结果。 / Enqueue success is not disk completion; consume the reply.
 */
static bool request(app_file_operation_t op, unsigned n)
{
    app_file_request_t q;
    memset(&q, 0, sizeof(q));
    q.operation = op;
    q.generation = s_gen;
    q.offset_bytes = s_offset;
    q.size_bytes = (uint16_t)n;
    if (op == APP_FILE_MKDIR)
        strcpy(q.path, "voice");
    else
        strcpy(q.path, s_path);
    if (op == APP_FILE_WRITE)
        memcpy(q.data, s_data, n);
    if (op == APP_FILE_RENAME)
    {
        q.size_bytes = (uint16_t)(strlen(s_complete) + 1);
        memcpy(q.data, s_complete, q.size_bytes);
    }
    s_pending = app_storage_submit(APP_STORAGE_RADIO, &q);
    return s_pending;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa文件分块传输中的辅助函数 finish；具体数据流见下面的调用和返回分支。
 * EN: Helper finish in Chunked LoRa file transfer; see calls and return branches for its data flow.
 * 参数 / Parameters: bool error
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: publish
 */
static void finish(bool error)
{
    s_failed = error;
    s_phase = CLEANUP;
    s_waiting = s_frame_ready = s_ack_ready = false;
    s_armed = false;
    s_closing = false;
    publish();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa文件分块传输中的辅助函数 ack；具体数据流见下面的调用和返回分支。
 * EN: Helper ack in Chunked LoRa file transfer; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t type, uint8_t seq, uint32_t offset
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: put, app_radio_pack
 */
static void ack(uint8_t type, uint8_t seq, uint32_t offset)
{
    uint8_t p[9];
    p[0] = type;
    put(p + 1, s_id);
    put(p + 5, offset);
    app_radio_pack(s_ack, 0x13, seq, p, 9);
    s_ack_ready = true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa文件分块传输中的辅助函数 frame；具体数据流见下面的调用和返回分支。
 * EN: Helper frame in Chunked LoRa file transfer; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t type, const uint8_t *p, unsigned n, uint32_t now
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_radio_pack
 */
static void frame(uint8_t type, const uint8_t *p, unsigned n, uint32_t now)
{
    s_type = type;
    ++s_seq;
    s_frame_bytes = app_radio_pack(s_frame, type, s_seq, p, n);
    s_frame_ready = true;
    s_waiting = false;
    s_tries = 0;
    s_sent = now - 2500U;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa文件分块传输：接收（app_file_radio_receive）。
 * EN: Chunked LoRa file transfer: receive (app_file_radio_receive).
 * 参数 / Parameters: uint8_t type, uint8_t seq, const uint8_t *p, unsigned n, uint32_t now
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: get, crc, finish, publish, app_update_busy, app_transfer_busy, app_runtime_storage_read, snprintf, ack, memcpy ...
 */
void app_file_radio_receive(uint8_t type, uint8_t seq, const uint8_t *p, unsigned n, uint32_t now)
{
    uint32_t id, off;
    if (!s_lock || !p)
        return;
    if ((type == 0x13 || type == 0x23) && s_waiting && n == 9 && seq == s_seq && p[0] == s_type &&
        get(p + 1) == s_id && get(p + 5) == (s_type == s_base + 1 ? s_offset : s_size))
    {
        s_waiting = s_frame_ready = false;
        s_at = now;
        if (s_phase == TX_META)
            s_phase = TX_READ;
        else if (s_phase == TX_DATA)
        {
            s_offset += s_data_bytes;
            s_crc = crc(s_crc, s_data, s_data_bytes);
            s_phase = s_offset == s_size ? TX_END : TX_READ;
        }
        else if (s_phase == TX_END)
        {
            finish(false);
        }
        publish();
        return;
    }
    if (type < 0x10 || type > 0x12 || n < 8 || n > 48)
        return;
    id = get(p);
    off = get(p + 4);
    if (type == 0x10 && n == 8)
    {
        if (s_phase == IDLE && s_armed && off && off <= 2097152U && !app_update_busy() &&
            !app_transfer_busy())
        {
            app_storage_snapshot_t card;
            app_runtime_storage_read(&card);
            if (card.state != APP_STORAGE_READY)
                return;
            s_gen = card.generation;
            s_id = id;
            s_size = off;
            s_offset = 0;
            s_crc = 0xffffffffU;
            s_last_valid = false;
            s_failed = false;
            snprintf(s_path, sizeof(s_path), "voice/RX%08lX.part", (unsigned long)id);
            snprintf(s_complete, sizeof(s_complete), "voice/RX%08lX.wav", (unsigned long)id);
            s_armed = false;
            s_phase = RX_DIR;
            s_rx_seq = seq;
            s_at = now;
            publish();
        }
        else if (s_phase == RX_READY && id == s_id && off == s_size)
        {
            ack(type, seq, off);
            s_at = now;
        }
    }
    else if (type == 0x11 && n > 8 && s_phase == RX_READY && id == s_id)
    {
        if (off == s_offset && n - 8 <= s_size - s_offset)
        {
            s_data_bytes = (uint8_t)(n - 8);
            memcpy(s_data, p + 8, n - 8);
            s_rx_seq = seq;
            s_phase = RX_WRITE;
            s_at = now;
        }
        else if (s_last_valid && off == s_last_offset && n - 8 == s_data_bytes &&
                 !memcmp(s_data, p + 8, n - 8))
        {
            ack(type, seq, off);
            s_at = now;
        }
    }
    else if (type == 0x12 && n == 12)
    {
        if (s_phase == RX_READY && id == s_id && off == s_size && s_offset == s_size &&
            get(p + 8) == (s_crc ^ 0xffffffffU))
        {
            s_rx_seq = seq;
            s_end_crc = get(p + 8);
            s_phase = RX_SYNC;
            s_at = now;
        }
        else if (s_phase == IDLE && s_last_valid && id == s_last_id && off == s_last_size &&
                 get(p + 8) == s_last_crc)
        {
            s_id = id;
            ack(type, seq, off);
        }
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa文件分块传输：轮询推进（app_file_radio_poll）。
 * EN: Chunked LoRa file transfer: poll/advance (app_file_radio_poll).
 * 参数 / Parameters: uint32_t now, app_radio_send_fn send, void *context
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osMutexAcquire, strcpy, osMutexRelease, app_runtime_storage_read, publish, finish, app_storage_take, request, send, memcpy ...
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
void app_file_radio_poll(uint32_t now, app_radio_send_fn send, void *context)
{
    app_storage_snapshot_t card;
    app_file_reply_t reply;
    unsigned cmd;
    bool cancel, firmware;
    uint8_t p[48];
    if (!s_lock)
        return;
    osMutexAcquire(s_lock, osWaitForever);
    cmd = s_command;
    s_command = 0;
    cancel = s_cancel;
    s_cancel = false;
    firmware = s_command_firmware;
    if (cmd == 1)
        strcpy(s_path, s_command_path);
    osMutexRelease(s_lock);
    app_runtime_storage_read(&card);
    if (cmd == 2)
    {
        s_armed = true;
        s_arm_at = now;
        s_failed = false;
        publish();
    }
    if (cmd == 1)
    {
        s_complete[0] = 0;
        s_failed = false;
        s_gen = card.generation;
        s_base = firmware ? 0x20 : 0x10;
        s_id = now ^ (++s_counter * 0x9e3779b9U);
        s_offset = 0;
        s_size = 0;
        s_crc = 0xffffffffU;
        s_phase = TX_OPEN;
        s_at = now;
        s_armed = false;
        publish();
    }
    if (s_armed && (uint32_t)(now - s_arm_at) >= 300000U)
    {
        s_armed = false;
        publish();
    }
    if (cancel)
    {
        finish(true);
    }
    if (s_phase != IDLE && (card.state != APP_STORAGE_READY || card.generation != s_gen))
    {
        if (s_pending && !app_storage_take(APP_STORAGE_RADIO, &reply))
            return;
        s_pending = s_frame_ready = s_waiting = s_ack_ready = false;
        s_failed = true;
        s_phase = IDLE;
        publish();
        return;
    }
    if (s_phase != IDLE && s_phase != CLEANUP && (uint32_t)(now - s_at) > 30000U)
        finish(true);
    if (s_phase == CLEANUP)
    {
        if (s_pending)
        {
            if (!app_storage_take(APP_STORAGE_RADIO, &reply))
                return;
            s_pending = false;
            if (s_closing)
            {
                s_phase = IDLE;
                publish();
                return;
            }
        }
        /* OPEN may have completed while cancellation was queued. CLOSE invalidates either way. */
        if (request(APP_FILE_CLOSE, 0))
            s_closing = true;
        return;
    }
    if (s_ack_ready && send(context, s_ack, sizeof(s_ack)))
        s_ack_ready = false;
    if (s_phase == IDLE)
        return;
    if (s_pending)
    {
        if (!app_storage_take(APP_STORAGE_RADIO, &reply))
            return;
        s_pending = false;
        if (reply.status != APP_FILE_OK && !(s_phase == RX_DIR && reply.status == APP_FILE_EXISTS))
        {
            finish(true);
            return;
        }
        s_at = now;
        switch (s_phase)
        {
        case TX_OPEN:
            s_size = reply.file_size_bytes;
            if (!s_size || s_size > 2097152U ||
                (s_base == 0x20 && (s_size < 264 || s_size > UPDATE_MAX_IMAGE + 256)))
            {
                finish(true);
                return;
            }
            s_phase = TX_META;
            break;
        case TX_READ:
            if (reply.size_bytes != s_data_bytes)
            {
                finish(true);
                return;
            }
            memcpy(s_data, reply.data, s_data_bytes);
            s_phase = TX_DATA;
            break;
        case RX_DIR:
            s_phase = RX_OPEN;
            break;
        case RX_OPEN:
            s_phase = RX_READY;
            ack(0x10, s_rx_seq, s_size);
            break;
        case RX_WRITE:
            if (reply.size_bytes != s_data_bytes)
            {
                finish(true);
                return;
            }
            s_last_offset = s_offset;
            s_offset += s_data_bytes;
            s_crc = crc(s_crc, s_data, s_data_bytes);
            s_last_valid = true;
            s_phase = RX_READY;
            ack(0x11, s_rx_seq, s_last_offset);
            break;
        case RX_SYNC:
            s_phase = RX_CLOSE;
            break;
        case RX_CLOSE:
            s_phase = RX_RENAME;
            break;
        case RX_RENAME:
            s_last_id = s_id;
            s_last_size = s_size;
            s_last_crc = s_end_crc;
            s_last_valid = true;
            s_phase = IDLE;
            ack(0x12, s_rx_seq, s_size);
            break;
        default:
            break;
        }
        publish();
    }
    switch (s_phase)
    {
    case TX_OPEN:
        request(APP_FILE_OPEN_READ, 0);
        break;
    case TX_READ:
        s_data_bytes = (uint8_t)((s_size - s_offset) > 40U ? 40U : s_size - s_offset);
        request(APP_FILE_READ_AT, s_data_bytes);
        break;
    case RX_DIR:
        request(APP_FILE_MKDIR, 0);
        break;
    case RX_OPEN:
        request(APP_FILE_CREATE_NEW, 0);
        break;
    case RX_WRITE:
        request(APP_FILE_WRITE, s_data_bytes);
        break;
    case RX_SYNC:
        request(APP_FILE_SYNC, 0);
        break;
    case RX_CLOSE:
        request(APP_FILE_CLOSE, 0);
        break;
    case RX_RENAME:
        request(APP_FILE_RENAME, 0);
        break;
    case TX_META:
    case TX_DATA:
    case TX_END:
        if (!s_frame_ready)
        {
            put(p, s_id);
            put(p + 4, s_phase == TX_DATA ? s_offset : s_size);
            if (s_phase == TX_DATA)
                memcpy(p + 8, s_data, s_data_bytes);
            if (s_phase == TX_END)
                put(p + 8, s_crc ^ 0xffffffffU);
            frame((uint8_t)(s_base + (s_phase == TX_META   ? 0
                                      : s_phase == TX_DATA ? 1
                                                           : 2)),
                  p,
                  s_phase == TX_DATA  ? 8 + s_data_bytes
                  : s_phase == TX_END ? 12
                                      : 8,
                  now);
        }
        if ((uint32_t)(now - s_sent) >= 2500U)
        {
            if (s_tries >= 5)
            {
                finish(true);
                break;
            }
            if (send(context, s_frame, s_frame_bytes))
            {
                s_waiting = true;
                s_sent = now;
                ++s_tries;
            }
        }
        break;
    default:
        break;
    }
}
