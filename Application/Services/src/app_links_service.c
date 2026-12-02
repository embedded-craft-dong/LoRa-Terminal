/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_links_service.c
 * ZH: Wi-Fi和LoRa链路任务。串口解析、请求推进和重连由同一任务串行处理。
 * EN: Wi-Fi and LoRa link task.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_links.h"
#include "app_clock.h"
#include "app_cloud_internal.h"
#include "app_cloud.h"
#include "app_radio.h"
#include "LoRa/e32_config.h"
#include "app_wifi_session.h"
#include "app_serial_port.h"
#include "app_platform.h"
#include "app_runtime.h"
#include "app_power.h"
#include "app_transfer.h"
#include "app_file_radio.h"
#include "app_mail.h"
#include "app_mail_internal.h"
#include "app_file_radio_internal.h"
#include "app_transfer_internal.h"
#include "app_power_port.h"
#include "cmsis_os2.h"
#include <string.h>
#include <stdio.h>
static osMutexId_t s_lock;
static app_links_snapshot_t s_public __attribute__((section(".ccm_radio"))); /* CPU快照不供DMA读取。 */
static e32_config_t s_e32 __attribute__((section(".ccm_radio")));
static bool s_radio_retry __attribute__((section(".ccm_radio")));
static app_radio_t s_radio;
static app_wifi_t s_wifi;
static app_wifi_session_t s_session;
static bool s_message_pending, s_power_pending, s_power_target, s_join_pending;
static char s_message[49], s_ssid[33], s_password[65];
static bool s_flash_pending, s_flash_active;
static uint32_t s_flash_at;
/* CPU-only mailbox: UART DMA copies payload into its existing SRAM buffer. */
static struct {
    uint8_t data[96];
    unsigned count, op, phase, result;
    uint32_t at, losses;
    bool active, pending, ready;
} s_esp __attribute__((section(".ccm_esp_bridge")));
enum { ESP_ROM = 1, ESP_RUN, ESP_TX, ESP_RX, ESP_END };

bool app_links_esp_submit(const char *command)
{
    unsigned op = 0, count = 0, i;
    uint8_t bytes[96]; /* 栈上解析完成后才发布，不让无效命令改变下载状态。 */
    if (!strcmp(command, "ROM")) op = ESP_ROM;
    else if (!strcmp(command, "RUN")) op = ESP_RUN;
    else if (!strcmp(command, "RX")) op = ESP_RX;
    else if (!strcmp(command, "END")) op = ESP_END;
    else if (!strncmp(command, "TX ", 3)) {
        unsigned length = (unsigned)strlen(command + 3);
        if (!length || length > sizeof(bytes) * 2U || (length & 1U)) return false;
        op = ESP_TX; count = length / 2U;
        for (i = 0; i < length; ++i) {
            unsigned c = (unsigned char)command[3 + i], digit;
            if (c >= '0' && c <= '9') digit = c - '0';
            else if (c >= 'a' && c <= 'f') digit = c - 'a' + 10U;
            else if (c >= 'A' && c <= 'F') digit = c - 'A' + 10U;
            else return false;
            if (!(i & 1U)) bytes[i / 2U] = (uint8_t)(digit << 4);
            else bytes[i / 2U] |= (uint8_t)digit;
        }
    }
    if (!op || !s_lock || osMutexAcquire(s_lock, 0) != osOK) return false;
    if (s_esp.pending || s_esp.ready || s_power_pending || s_flash_pending ||
        ((op == ESP_TX || op == ESP_RX) && !s_esp.active)) {
        osMutexRelease(s_lock); return false;
    }
    memcpy(s_esp.data, bytes, count);
    s_esp.count = count; s_esp.op = op; s_esp.phase = 0; s_esp.result = 0;
    s_esp.pending = true;
    s_join_pending = false; memset(s_password, 0, sizeof(s_password));
    s_public.esp_flashing = true; /* 提交时即禁止自动休眠，早于owner下一轮接管。 */
    osMutexRelease(s_lock);
    app_power_activity();
    return true;
}

bool app_links_esp_reply(char *reply, unsigned capacity)
{
    static const char hex[] = "0123456789ABCDEF";
    unsigned i, n;
    if (capacity < 224U || !s_lock || osMutexAcquire(s_lock, 0) != osOK) return false;
    if (!s_esp.ready) { osMutexRelease(s_lock); return false; }
    if (s_esp.result) snprintf(reply, capacity, "ERR ESP IO=%u\r\n", s_esp.result);
    else if (s_esp.op == ESP_RX) {
        strcpy(reply, "OK ESP RX "); n = 10;
        for (i = 0; i < s_esp.count; ++i) {
            reply[n++] = hex[s_esp.data[i] >> 4]; reply[n++] = hex[s_esp.data[i] & 15U];
        }
        reply[n++] = '\r'; reply[n++] = '\n'; reply[n] = 0;
    } else strcpy(reply, "OK ESP DONE\r\n");
    s_esp.ready = false;
    osMutexRelease(s_lock);
    return true;
}

/* 每轮只执行有界HAL操作；25ms复位/100ms启动等待期间仍让出CPU、喂任务健康计数。 */
static void esp_step(uint32_t now)
{
    bool done = false;
    osMutexAcquire(s_lock, osWaitForever);
    if (!s_esp.pending) { osMutexRelease(s_lock); return; }
    s_flash_at = now; /* 有效RPC刷新原10分钟无操作超时，允许慢速完整烧录。 */
    if (s_esp.op == ESP_ROM || s_esp.op == ESP_RUN) {
        if (!s_esp.phase) {
            app_cloud_transport_lost(); app_wifi_power(&s_wifi, false, now);
            app_serial_stop(APP_SERIAL_WIFI);
            app_serial_wifi_pins(false, s_esp.op == ESP_ROM);
            s_flash_active = s_esp.active = true; s_esp.phase = 1; s_esp.at = now;
        } else if (s_esp.phase == 1 && (uint32_t)(now - s_esp.at) >= 25U) {
            if (!app_serial_start(APP_SERIAL_WIFI)) { s_esp.result = 1; done = true; }
            else {
                s_esp.losses = app_serial_losses(APP_SERIAL_WIFI);
                app_serial_wifi_pins(true, s_esp.op == ESP_ROM);
                s_esp.phase = 2; s_esp.at = now;
            }
        } else if (s_esp.phase == 2 && (uint32_t)(now - s_esp.at) >= 100U) {
            app_serial_wifi_pins(true, false); done = true; /* strap已锁存，释放BOOT。 */
        }
    } else if (s_esp.op == ESP_END) {
        app_cloud_transport_lost(); app_wifi_power(&s_wifi, false, now);
        app_serial_stop(APP_SERIAL_WIFI); app_serial_wifi_power(false);
        app_wifi_session_forget(&s_session);
        s_esp.active = s_flash_active = s_public.esp_flashing = false;
        done = true;
    } else {
        app_serial_poll(APP_SERIAL_WIFI);
        if (app_serial_losses(APP_SERIAL_WIFI) != s_esp.losses) {
            s_esp.losses = app_serial_losses(APP_SERIAL_WIFI); s_esp.result = 2; done = true;
        } else if (s_esp.op == ESP_RX) {
            s_esp.count = app_serial_read(APP_SERIAL_WIFI, s_esp.data, sizeof(s_esp.data));
            if (app_serial_losses(APP_SERIAL_WIFI) != s_esp.losses) s_esp.result = 2;
            done = true;
        } else {
            app_serial_result_t result = app_serial_send(APP_SERIAL_WIFI, s_esp.data, (uint16_t)s_esp.count);
            if (result != APP_SERIAL_BUSY) { s_esp.result = result == APP_SERIAL_OK ? 0U : 3U; done = true; }
            else if (!s_esp.phase) { s_esp.phase = 1; s_esp.at = now; }
            else if ((uint32_t)(now - s_esp.at) > 250U) { s_esp.result = 4; done = true; }
        }
    }
    if (done) { s_esp.pending = false; s_esp.ready = true; }
    osMutexRelease(s_lock);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: Wi-Fi和LoRa链路任务中的辅助函数 bounded_length；具体数据流见下面的调用和返回分支。
 * EN: Helper bounded_length in Wi-Fi and LoRa link task; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *text, unsigned cap
 * 返回类型 / Return type: unsigned
 */
static unsigned bounded_length(const char *text, unsigned cap)
{
    unsigned n = 0U;
    if (!text)
        return cap;
    while (n < cap && text[n])
        ++n;
    return n;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: Wi-Fi和LoRa链路任务：启动/初始化（app_links_start）。
 * EN: Wi-Fi and LoRa link task: start/initialize (app_links_start).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexNew
 */
bool app_links_start(void)
{
    const osMutexAttr_t attr = {.name = "links_commands", .attr_bits = osMutexPrioInherit};
    if (s_lock)
        return false;
    s_lock = osMutexNew(&attr);
    return s_lock != NULL;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: Wi-Fi和LoRa链路任务：发送/提交（app_links_send）。
 * EN: Wi-Fi and LoRa link task: send/submit (app_links_send).
 * 参数 / Parameters: const char *message
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: bounded_length, osMutexAcquire, memcpy, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_links_radio_retry(void)
{
    bool ok=false;
    if(!s_lock || osMutexAcquire(s_lock,0U)!=osOK)return false;
    if(!s_public.radio_waiting && !s_message_pending && !s_radio_retry) {s_radio_retry=true;ok=true;}
    osMutexRelease(s_lock);
    if(ok)app_power_activity();
    return ok; /* 仅排队，成功配置以快照为准；并发开始传输时owner延后处理。 */
}

bool app_links_send(const char *message)
{
    bool accepted = false;
    unsigned n = bounded_length(message, sizeof(s_message));
    if (!n || n >= sizeof(s_message) || !s_lock || osMutexAcquire(s_lock, 0U) != osOK)
        return false;
    if (!s_message_pending && !s_public.radio_waiting && s_public.radio_config == E32_READY)
    {
        memcpy(s_message, message, n + 1U);
        s_message_pending = true;
        s_public.radio_waiting = true;
        accepted = true;
    }
    osMutexRelease(s_lock);
    return accepted;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: Wi-Fi和LoRa链路任务中的辅助函数 app_links_wifi_flash；具体数据流见下面的调用和返回分支。
 * EN: Helper app_links_wifi_flash in Wi-Fi and LoRa link task; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexAcquire, memset, osMutexRelease, app_power_activity
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_links_wifi_flash(void)
{
    if (!s_lock || osMutexAcquire(s_lock, 0) != osOK)
        return false;
    if (s_esp.active || s_esp.pending) { osMutexRelease(s_lock); return false; }
    s_flash_pending = true;
    s_public.esp_flashing = true;
    s_join_pending = s_power_pending = false;
    memset(s_password, 0, sizeof(s_password));
    osMutexRelease(s_lock);
    app_power_activity();
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: Wi-Fi和LoRa链路任务中的辅助函数 app_links_wifi_power；具体数据流见下面的调用和返回分支。
 * EN: Helper app_links_wifi_power in Wi-Fi and LoRa link task; see calls and return branches for its data flow.
 * 参数 / Parameters: bool enabled
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexAcquire, memset, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_links_wifi_power(bool enabled)
{
    if (!s_lock || osMutexAcquire(s_lock, 0U) != osOK)
        return false;
    if (s_esp.active || s_esp.pending) { osMutexRelease(s_lock); return false; }
    s_power_target = enabled;
    s_power_pending = true;
    if (!enabled)
    {
        s_join_pending = false;
        memset(s_password, 0, sizeof(s_password));
    }
    osMutexRelease(s_lock);
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: Wi-Fi和LoRa链路任务中的辅助函数 app_links_wifi_join；具体数据流见下面的调用和返回分支。
 * EN: Helper app_links_wifi_join in Wi-Fi and LoRa link task; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *ssid, const char *password
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: bounded_length, osMutexAcquire, memcpy, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_links_wifi_join(const char *ssid, const char *password)
{
    unsigned n = bounded_length(ssid, sizeof(s_ssid)),
             p = bounded_length(password, sizeof(s_password));
    bool accepted = false;
    if (!n || n >= sizeof(s_ssid) || p >= sizeof(s_password) || !s_lock ||
        osMutexAcquire(s_lock, 0U) != osOK)
        return false;
    if (!s_join_pending && !s_public.esp_flashing)
    {
        memcpy(s_ssid, ssid, n + 1U);
        memcpy(s_password, password, p + 1U);
        s_join_pending = true;
        if (s_public.wifi_state == APP_WIFI_OFF || s_public.wifi_state == APP_WIFI_ERROR)
        {
            s_power_pending = true;
            s_power_target = true;
        }
        accepted = true;
    }
    osMutexRelease(s_lock);
    return accepted;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: Wi-Fi和LoRa链路任务：读取（app_links_read）。
 * EN: Wi-Fi and LoRa link task: read (app_links_read).
 * 参数 / Parameters: app_links_snapshot_t *snapshot
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_links_read(app_links_snapshot_t *snapshot)
{
    if (!s_lock || !snapshot || osMutexAcquire(s_lock, 0U) != osOK)
        return false;
    *snapshot = s_public;
    osMutexRelease(s_lock);
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: Wi-Fi和LoRa链路任务：发送/提交（send_radio）。
 * EN: Wi-Fi and LoRa link task: send/submit (send_radio).
 * 参数 / Parameters: void *context, const uint8_t *data, unsigned n
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_serial_send
 */
static bool config_send(void *context, const uint8_t *data, unsigned n) { (void)context; return app_serial_send(APP_SERIAL_RADIO,data,(uint16_t)n)==APP_SERIAL_OK; }
static void config_mode(void *context,bool config) { (void)context; app_power_port_radio_sleep(config); }

static bool send_radio(void *context, const uint8_t *data, unsigned n)
{
    (void)context;
    return s_e32.state == E32_READY && app_serial_send(APP_SERIAL_RADIO, data, (uint16_t)n) == APP_SERIAL_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: Wi-Fi和LoRa链路任务：发送/提交（send_wifi）。
 * EN: Wi-Fi and LoRa link task: send/submit (send_wifi).
 * 参数 / Parameters: void *context, const uint8_t *data, unsigned n
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_serial_send
 */
static bool send_wifi(void *context, const uint8_t *data, unsigned n)
{
    (void)context;
    return app_serial_send(APP_SERIAL_WIFI, data, (uint16_t)n) == APP_SERIAL_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: Wi-Fi和LoRa链路任务中的辅助函数 radio_payload；具体数据流见下面的调用和返回分支。
 * EN: Helper radio_payload in Wi-Fi and LoRa link task; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t type, uint8_t seq, const uint8_t *p, unsigned n, uint32_t now
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_mail_receive, app_file_radio_receive, app_file_radio_busy, app_transfer_receive
 */
static void radio_payload(uint8_t type, uint8_t seq, const uint8_t *p, unsigned n, uint32_t now)
{
    app_mail_receive(type, seq, p, n, now);
    app_file_radio_receive(type, seq, p, n, now);
    if (!app_file_radio_busy())
        app_transfer_receive(type, seq, p, n, now);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: Wi-Fi和LoRa链路任务：执行任务循环（app_links_task）。
 * EN: Wi-Fi and LoRa link task: run the task loop (app_links_task).
 * 参数 / Parameters: void *argument
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_radio_init, app_wifi_power, app_platform_time_ms, app_serial_start, app_power_read, app_cloud_transport_lost, app_transfer_cancel, app_file_radio_cancel, app_mail_cancel, app_transfer_poll ...
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
void app_links_task(void *argument)
{
    uint32_t losses[APP_SERIAL_COUNT] = {0U, 0U};
    bool parked = false, restore_wifi = false, restart_low = false;
    uint32_t restart_at = 0U;
    (void)argument;
    app_radio_init(&s_radio);
    s_radio.payload = radio_payload;
    e32_config_init(&s_e32, app_platform_time_ms(), 0x17U, 5U);
    app_wifi_power(&s_wifi, false, app_platform_time_ms());
    (void)app_serial_start(APP_SERIAL_RADIO);
    (void)app_serial_start(APP_SERIAL_WIFI);
    for (;;)
    {
        app_power_snapshot_t power_view;
        if (app_power_read(&power_view) && power_view.mode != APP_POWER_ACTIVE)
        {
            if (!parked)
            {
                restore_wifi = s_wifi.state != APP_WIFI_OFF;
                restart_low = false;
                app_cloud_transport_lost();
                app_transfer_cancel();
                app_file_radio_cancel();
                app_mail_cancel();
                app_transfer_poll(app_platform_time_ms(), send_radio, NULL);
                app_wifi_power(&s_wifi, false, app_platform_time_ms());
                app_serial_wifi_power(false);
                app_serial_stop(APP_SERIAL_WIFI);
                app_serial_stop(APP_SERIAL_RADIO);
                app_power_port_radio_sleep(true);
                parked = true;
                osMutexAcquire(s_lock, osWaitForever);
                s_public.wifi_state = APP_WIFI_OFF;
                s_public.radio_config = E32_BOOT; /* 外设休眠时旧READY快照不再可用于接收发送请求。 */
                s_join_pending = s_power_pending = s_message_pending = false;
                s_flash_pending = s_flash_active = s_public.esp_flashing = false;
                memset(s_password, 0, sizeof(s_password));
                osMutexRelease(s_lock);
            }
            app_cloud_step(false, false, app_platform_time_ms(), send_wifi);
            app_file_radio_poll(app_platform_time_ms(), send_radio, NULL);
            if (!app_cloud_busy() && !app_file_radio_busy())
                app_power_ack(APP_TASK_LINKS, power_view.epoch);
            app_runtime_progress(APP_TASK_LINKS);
            osDelay(40U);
            continue;
        }
        if (parked)
        {
            app_power_port_radio_sleep(false);
            (void)app_serial_start(APP_SERIAL_RADIO);
            app_radio_discontinuity(&s_radio);
            e32_config_init(&s_e32, app_platform_time_ms(), 0x17U, 5U);
            app_serial_wifi_power(restore_wifi);
            (void)app_serial_start(APP_SERIAL_WIFI);
            app_wifi_power(&s_wifi, restore_wifi, app_platform_time_ms());
            app_wifi_session_resume(&s_session);
            parked = false;
        }
        bool power = false, power_target = false, join = false, message = false, flash = false;
        char text[49], ssid[33], password[65];
        unsigned port;
        uint32_t now = app_platform_time_ms();
        osMutexAcquire(s_lock, osWaitForever);
        if (s_radio_retry && !s_radio.waiting && !s_message_pending && !app_file_radio_busy() && !app_transfer_busy() && !app_mail_busy()) {
            s_radio_retry = false;
            app_radio_discontinuity(&s_radio);
            e32_config_init(&s_e32, now, 0x17U, 5U); /* 只在owner内切配置，禁止打断文件发送。 */
        }
        flash = s_flash_pending;
        s_flash_pending = false;
        if (s_power_pending)
        {
            power = true;
            power_target = s_power_target;
            s_power_pending = false;
        }
        if (s_message_pending)
        {
            message = true;
            memcpy(text, s_message, sizeof(text));
            s_message_pending = false;
        }
        if (!power && !app_cloud_active() && s_join_pending &&
            (s_wifi.state == APP_WIFI_READY || s_wifi.state == APP_WIFI_ONLINE))
        {
            join = true;
            memcpy(ssid, s_ssid, sizeof(ssid));
            memcpy(password, s_password, sizeof(password));
            memset(s_password, 0, sizeof(s_password));
            s_join_pending = false;
        }
        osMutexRelease(s_lock);
        if (flash)
        {
            app_cloud_transport_lost();
            restart_low = false;
            app_wifi_power(&s_wifi, false, now);
            app_serial_stop(APP_SERIAL_WIFI);
            app_serial_wifi_power(true);
            s_flash_active = true;
            s_flash_at = now;
        }
        if (s_flash_active && (uint32_t)(now - s_flash_at) >= 600000U)
        {
            power = true;
            power_target = false;
        }
        if (power)
        {
            s_flash_active = false;
            osMutexAcquire(s_lock, osWaitForever);
            s_esp.active = false;
            s_public.esp_flashing = false;
            osMutexRelease(s_lock);
            app_cloud_transport_lost();
            restart_low = false;
            if (!power_target)
                app_wifi_session_forget(&s_session);
            else
                app_wifi_session_resume(&s_session);
            app_serial_wifi_power(power_target);
            (void)app_serial_start(APP_SERIAL_WIFI);
            app_wifi_power(&s_wifi, power_target, now);
        }
        esp_step(now);
        if (s_flash_active) restart_low = false; /* 旧重连复位不能覆盖ROM下载时序。 */
        if (join && !s_flash_active)
        {
            if (!app_wifi_join(&s_wifi, ssid, password, now))
                app_wifi_discontinuity(&s_wifi);
            else
                (void)app_wifi_session_remember(&s_session, ssid, password);
            memset(password, 0, sizeof(password));
        }
        if (message)
            (void)app_radio_message(&s_radio, (const uint8_t *)text, (unsigned)strlen(text), now);
        for (port = 0U; port < APP_SERIAL_COUNT; ++port)
        {
            unsigned budget;
            if (port == APP_SERIAL_WIFI && s_flash_active)
                continue;
            app_serial_poll((app_serial_id_t)port);
            for (budget = 0U; budget < 4U; ++budget)
            {
                uint8_t data[128];
                unsigned i;
                uint16_t bytes = app_serial_read((app_serial_id_t)port, data, sizeof(data));
                uint32_t loss = app_serial_losses((app_serial_id_t)port);
                if (loss != losses[port])
                {
                    losses[port] = loss;
                    if (port == APP_SERIAL_RADIO)
                        app_radio_discontinuity(&s_radio);
                    else
                    {
                        app_cloud_transport_lost();
                        app_wifi_discontinuity(&s_wifi);
                    }
                }
                for (i = 0U; i < bytes; ++i)
                {
                    if (port == APP_SERIAL_RADIO) {
                        if (s_e32.state == E32_READY) app_radio_receive(&s_radio, data[i], now);
                        else e32_config_feed(&s_e32, data[i]);
                    }
                    else if (app_cloud_active())
                    {
                        unsigned event;
                        app_cloud_receive(data[i], now);
                        event = app_cloud_transport_event();
                        if (event)
                        {
                            const char *notice = event == 2U ? "ready\r\n" : "WIFI DISCONNECT\r\n";
                            app_cloud_transport_lost();
                            /* Forward only parsed AT notifications, never JSON/body bytes. */
                            while (*notice)
                                app_wifi_receive(&s_wifi, (uint8_t)*notice++, now);
                        }
                    }
                    else
                        app_wifi_receive(&s_wifi, data[i], now);
                }
                if (bytes < sizeof(data))
                    break;
            }
        }
        e32_config_step(&s_e32, now, app_serial_radio_aux(), config_send, config_mode, NULL);
        app_radio_tick(&s_radio, now, send_radio, NULL);
        app_transfer_poll(now, send_radio, NULL);
        app_file_radio_poll(now, send_radio, NULL);
        app_mail_poll(now, send_radio, NULL);
        if (restart_low && (uint32_t)(now - restart_at) >= 20U)
        {
            app_serial_wifi_power(true);
            restart_low = false;
        }
        {
            app_wifi_retry_t action = app_wifi_session_step(
                &s_session, s_wifi.state, now,
                !s_flash_active && !app_cloud_active() && !join && !power && !restart_low);
            if (action == APP_WIFI_RETRY_JOIN)
            {
                if (!app_wifi_join(&s_wifi, s_session.ssid, s_session.password, now))
                    app_wifi_discontinuity(&s_wifi);
            }
            else if (action == APP_WIFI_RETRY_RESET)
            {
                app_serial_wifi_power(false);
                (void)app_serial_start(APP_SERIAL_WIFI);
                app_wifi_power(&s_wifi, true, now);
                restart_low = true;
                restart_at = now;
            }
        }
        if (!s_flash_active && !app_cloud_active())
            app_wifi_tick(&s_wifi, now, send_wifi, NULL);
        app_cloud_step(s_wifi.state == APP_WIFI_ONLINE, s_wifi.time_valid, now, send_wifi);
        if (s_wifi.time_updated)
        {
            if (!app_clock_set(&s_wifi.time))
                ++s_wifi.errors;
            s_wifi.time_updated = false;
        }
        osMutexAcquire(s_lock, osWaitForever);
        s_public.wifi_state = s_wifi.state;
        s_public.wifi_retry_attempts = (uint8_t)s_session.attempts;
        s_public.wifi_errors = s_wifi.errors;
        s_public.radio_waiting =
            s_radio.waiting || app_transfer_busy() || app_file_radio_busy() || app_mail_busy();
        s_public.radio_config = s_e32.state;
        s_public.radio_config_error = s_e32.error;
        s_public.radio_failed = s_radio.failed || s_e32.state == E32_ERROR;
        s_public.radio_received = s_radio.received;
        s_public.radio_acked = s_radio.acknowledged;
        s_public.radio_crc_errors = s_radio.crc_errors;
        s_public.radio_losses = losses[APP_SERIAL_RADIO];
        s_public.wifi_losses = losses[APP_SERIAL_WIFI];
        memcpy(s_public.radio_message, s_radio.message, sizeof(s_public.radio_message));
        osMutexRelease(s_lock);
        app_runtime_progress(APP_TASK_LINKS);
        osDelay(2U);
    }
}
