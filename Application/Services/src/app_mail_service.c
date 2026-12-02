/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_mail_service.c
 * ZH: 可靠邮件收发协调。收到内容并不等于落盘；持久化完成后才向对端确认。
 * EN: Reliable mail coordination.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_mail.h"
#include "app_mail_internal.h"
#include "app_personal.h"
#include "app_platform.h"
#include "app_power.h"
#include "cmsis_os2.h"
#include <string.h>
/* Two copied single-entry mailboxes connect UI persistence and the radio task.
 * A radio ACK certifies SD readback completion, not merely receipt in RAM. */
static osMutexId_t s_lock;
static app_mail_snapshot_t s_view;
static uint8_t s_tx[48], s_rx[48], s_frame[55], s_ack[19];
static unsigned s_tx_bytes, s_rx_bytes;
static uint32_t s_started, s_sent, s_rx_at;
static uint8_t s_rx_seq;
static bool s_ack_ready;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 可靠邮件收发协调：取得（get）。
 * EN: Reliable mail coordination: get (get).
 * 参数 / Parameters: const uint8_t *p
 * 返回类型 / Return type: uint32_t
 */
static uint32_t get(const uint8_t *p)
{
    return p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 可靠邮件收发协调中的辅助函数 put；具体数据流见下面的调用和返回分支。
 * EN: Helper put in Reliable mail coordination; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t *p, uint32_t v
 * 返回类型 / Return type: void
 */
static void put(uint8_t *p, uint32_t v)
{
    unsigned i;
    for (i = 0; i < 4; i++)
        p[i] = (uint8_t)(v >> (8 * i));
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 可靠邮件收发协调：启动/初始化（app_mail_start）。
 * EN: Reliable mail coordination: start/initialize (app_mail_start).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexNew
 */
bool app_mail_start(void)
{
    const osMutexAttr_t a = {.name = "mail", .attr_bits = osMutexPrioInherit};
    if (s_lock)
        return false;
    s_lock = osMutexNew(&a);
    return s_lock != NULL;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 可靠邮件收发协调：读取（app_mail_read）。
 * EN: Reliable mail coordination: read (app_mail_read).
 * 参数 / Parameters: app_mail_snapshot_t *v
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_mail_read(app_mail_snapshot_t *v)
{
    if (!v || !s_lock || osMutexAcquire(s_lock, 0) != osOK)
        return false;
    *v = s_view;
    osMutexRelease(s_lock);
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 可靠邮件收发协调：判断忙状态（app_mail_busy）。
 * EN: Reliable mail coordination: check busy state (app_mail_busy).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_mail_read
 */
bool app_mail_busy(void)
{
    app_mail_snapshot_t v;
    return s_lock && (!app_mail_read(&v) || v.receiving || v.state == APP_MAIL_SAVING_ID ||
                      v.state == APP_MAIL_SENDING);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 可靠邮件收发协调：发送/提交（app_mail_send）。
 * EN: Reliable mail coordination: send/submit (app_mail_send).
 * 参数 / Parameters: const char *text
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: strlen, app_personal_peer, app_personal_loaded, app_platform_device_id, app_power_read, osMutexAcquire, osMutexRelease, app_personal_next_mail_id, put, memcpy ...
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_mail_send(const char *text)
{
    unsigned n;
    uint32_t peer, id;
    app_power_snapshot_t power;
    if (!text)
        return false;
    n = strlen(text);
    peer = app_personal_peer();
    if (!n || n > 36 || !app_personal_loaded() || !peer || peer == app_platform_device_id() ||
        !app_power_read(&power) || power.mode != APP_POWER_ACTIVE || !s_lock ||
        osMutexAcquire(s_lock, 0) != osOK)
        return false;
    if (s_view.state == APP_MAIL_SAVING_ID || s_view.state == APP_MAIL_SENDING)
    {
        osMutexRelease(s_lock);
        return false;
    }
    id = app_personal_next_mail_id();
    if (!id)
    {
        osMutexRelease(s_lock);
        return false;
    }
    put(s_tx, peer);
    put(s_tx + 4, app_platform_device_id());
    put(s_tx + 8, id);
    memcpy(s_tx + 12, text, n);
    s_tx_bytes = n + 12;
    s_view.state = APP_MAIL_SAVING_ID;
    s_view.peer = peer;
    s_view.id = id;
    s_view.attempts = 0;
    s_started = app_platform_time_ms();
    osMutexRelease(s_lock);
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 可靠邮件收发协调：推进一个状态机步骤（app_mail_ui_step）。
 * EN: Reliable mail coordination: advance one state-machine step (app_mail_ui_step).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osMutexAcquire, app_personal_loaded, app_personal_dirty, app_personal_idle, memcpy, app_personal_receive_mail, get, put, app_platform_device_id, app_radio_pack ...
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
void app_mail_ui_step(void)
{
    char text[37];
    unsigned state;
    uint8_t ack[12];
    if (!s_lock || osMutexAcquire(s_lock, 0) != osOK)
        return;
    if (s_view.state == APP_MAIL_SAVING_ID && app_personal_loaded() && !app_personal_dirty() &&
        app_personal_idle())
        s_view.state = APP_MAIL_SENDING;
    if (s_rx_bytes && !s_ack_ready)
    {
        memcpy(text, s_rx + 12, s_rx_bytes - 12);
        text[s_rx_bytes - 12] = 0;
        state = app_personal_receive_mail(get(s_rx + 4), get(s_rx + 8), text);
        if (state == 2)
        {
            put(ack, get(s_rx + 4));
            put(ack + 4, app_platform_device_id());
            put(ack + 8, get(s_rx + 8));
            app_radio_pack(s_ack, 0x31, s_rx_seq, ack, 12);
            s_ack_ready = true;
        }
    }
    osMutexRelease(s_lock);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 可靠邮件收发协调：接收（app_mail_receive）。
 * EN: Reliable mail coordination: receive (app_mail_receive).
 * 参数 / Parameters: uint8_t type, uint8_t seq, const uint8_t *p, unsigned n, uint32_t now
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: get, app_platform_device_id, osMutexAcquire, memchr, memcpy, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
void app_mail_receive(uint8_t type, uint8_t seq, const uint8_t *p, unsigned n, uint32_t now)
{
    if ((type != 0x30 && type != 0x31) || !p || n < 12 || n > 48 ||
        get(p) != app_platform_device_id() || !get(p + 4) || !get(p + 8) || !s_lock ||
        osMutexAcquire(s_lock, 0) != osOK)
        return;
    if (type == 0x31)
    {
        if (n == 12 && s_view.state == APP_MAIL_SENDING && get(p + 4) == s_view.peer &&
            get(p + 8) == s_view.id)
            s_view.state = APP_MAIL_DELIVERED;
    }
    else if (n >= 13 && !memchr(p + 12, 0, n - 12) && !s_rx_bytes)
    {
        memcpy(s_rx, p, n);
        s_rx_bytes = n;
        s_rx_seq = seq;
        s_rx_at = now;
        s_view.receiving = true;
    }
    osMutexRelease(s_lock);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 可靠邮件收发协调：轮询推进（app_mail_poll）。
 * EN: Reliable mail coordination: poll/advance (app_mail_poll).
 * 参数 / Parameters: uint32_t now, app_radio_send_fn send, void *context
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osMutexAcquire, send, app_radio_pack, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
void app_mail_poll(uint32_t now, app_radio_send_fn send, void *context)
{
    unsigned n;
    if (!s_lock || !send || osMutexAcquire(s_lock, 0) != osOK)
        return;
    if (s_view.receiving && (uint32_t)(now - s_rx_at) >= 30000U)
    {
        s_rx_bytes = 0;
        s_ack_ready = false;
        s_view.receiving = false;
    }
    if (s_ack_ready && send(context, s_ack, sizeof(s_ack)))
    {
        s_ack_ready = false;
        s_rx_bytes = 0;
        s_view.receiving = false;
    }
    if ((s_view.state == APP_MAIL_SAVING_ID || s_view.state == APP_MAIL_SENDING) &&
        (uint32_t)(now - s_started) >= 30000U)
        s_view.state = APP_MAIL_FAILED;
    if (s_view.state == APP_MAIL_SENDING && (!s_view.attempts || (uint32_t)(now - s_sent) >= 2500U))
    {
        if (s_view.attempts >= 5)
            s_view.state = APP_MAIL_FAILED;
        else
        {
            n = app_radio_pack(s_frame, 0x30, (uint8_t)s_view.id, s_tx, s_tx_bytes);
            if (send(context, s_frame, n))
            {
                ++s_view.attempts;
                s_sent = now;
            }
        }
    }
    osMutexRelease(s_lock);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 可靠邮件收发协调：请求取消（app_mail_cancel）。
 * EN: Reliable mail coordination: request cancellation (app_mail_cancel).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
void app_mail_cancel(void)
{
    if (!s_lock || osMutexAcquire(s_lock, 0) != osOK)
        return;
    if (s_view.state == APP_MAIL_SAVING_ID || s_view.state == APP_MAIL_SENDING)
        s_view.state = APP_MAIL_FAILED;
    s_view.receiving = false;
    s_rx_bytes = 0;
    s_ack_ready = false;
    osMutexRelease(s_lock);
}
