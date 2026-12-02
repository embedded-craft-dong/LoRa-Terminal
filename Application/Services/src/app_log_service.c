/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_log_service.c
 * ZH: 诊断和测量日志导出。固定长度环形历史限制内存；导出快照避免边读边改。
 * EN: Diagnostic and measurement log export.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_log.h"
#include "app_runtime.h"
#include "app_platform.h"
#include "app_media.h"
#include "app_audio.h"
#include "app_links.h"
#include "app_sensors.h"
#include <string.h>
#include <stdio.h>

typedef struct
{
    uint32_t at, code, value;
} event_t;
static event_t s_events[24], s_frozen[24];
static unsigned s_head, s_count, s_count_export, s_index, s_phase, s_attempt, s_rows;
static uint32_t s_observe, s_generation, s_sequence, s_due, s_audio_error, s_wifi_error,
    s_card_error;
static bool s_pending, s_open, s_error, s_stop, s_measure;
static uint16_t s_bytes;
static char s_path[40];
static const char *s_status = "Logger idle";
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 诊断和测量日志导出：响应事件（event）。
 * EN: Diagnostic and measurement log export: handle an event (event).
 * 参数 / Parameters: unsigned code, uint32_t value
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_platform_time_ms
 */
static void event(unsigned code, uint32_t value)
{
    s_events[s_head].at = app_platform_time_ms();
    s_events[s_head].code = code;
    s_events[s_head].value = value;
    s_head = (s_head + 1U) % 24U;
    if (s_count < 24)
        ++s_count;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 诊断和测量日志导出中的辅助函数 observe；具体数据流见下面的调用和返回分支。
 * EN: Helper observe in Diagnostic and measurement log export; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_platform_time_ms, app_platform_reset_info, event, app_audio_read, app_links_read, app_runtime_storage_read
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
static void observe(void)
{
    uint32_t now = app_platform_time_ms();
    app_audio_snapshot_t audio;
    app_links_snapshot_t links;
    app_storage_snapshot_t sd;
    if (s_count && (uint32_t)(now - s_observe) < 1000)
        return;
    if (!s_count)
    {
        uint32_t flags, fault;
        app_platform_reset_info(&flags, &fault);
        event(1, flags);
        if (fault)
            event(2, fault);
    }
    s_observe = now;
    if (app_audio_read(&audio) && (uint32_t)audio.error != s_audio_error)
    {
        s_audio_error = audio.error;
        event(3, s_audio_error);
    }
    if (app_links_read(&links) && links.wifi_errors != s_wifi_error)
    {
        s_wifi_error = links.wifi_errors;
        event(4, s_wifi_error);
    }
    app_runtime_storage_read(&sd);
    if (sd.error != s_card_error)
    {
        s_card_error = sd.error;
        event(5, s_card_error);
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 诊断和测量日志导出：判断忙状态（app_log_busy）。
 * EN: Diagnostic and measurement log export: check busy state (app_log_busy).
 * 返回类型 / Return type: bool
 */
bool app_log_busy(void)
{
    return s_phase != 0;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 诊断和测量日志导出中的辅助函数 app_log_status；具体数据流见下面的调用和返回分支。
 * EN: Helper app_log_status in Diagnostic and measurement log export; see calls and return branches for its data flow.
 * 返回类型 / Return type: const char *
 */
const char *app_log_status(void)
{
    return s_status;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 诊断和测量日志导出中的辅助函数 app_log_path；具体数据流见下面的调用和返回分支。
 * EN: Helper app_log_path in Diagnostic and measurement log export; see calls and return branches for its data flow.
 * 返回类型 / Return type: const char *
 */
const char *app_log_path(void)
{
    return s_path;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 诊断和测量日志导出：请求停止（app_log_stop）。
 * EN: Diagnostic and measurement log export: request stop (app_log_stop).
 * 返回类型 / Return type: void
 */
void app_log_stop(void)
{
    s_stop = true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 诊断和测量日志导出中的辅助函数 finish；具体数据流见下面的调用和返回分支。
 * EN: Helper finish in Diagnostic and measurement log export; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *status
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_media_release
 */
static void finish(const char *status)
{
    s_status = status;
    s_phase = 0;
    app_media_release(APP_MEDIA_LOG);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 诊断和测量日志导出：启动/初始化（app_log_start）。
 * EN: Diagnostic and measurement log export: start/initialize (app_log_start).
 * 参数 / Parameters: bool measurement
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_runtime_storage_read, app_media_acquire, observe, app_platform_time_ms
 */
bool app_log_start(bool measurement)
{
    app_storage_snapshot_t sd;
    unsigned i;
    app_runtime_storage_read(&sd);
    if (s_phase || sd.state != APP_STORAGE_READY || !app_media_acquire(APP_MEDIA_LOG))
        return false;
    observe();
    s_count_export = s_count;
    for (i = 0; i < s_count; ++i)
        s_frozen[i] = s_events[(s_head + 24U - s_count + i) % 24U];
    s_generation = sd.generation;
    s_sequence = app_platform_time_ms();
    s_pending = s_open = s_error = s_stop = false;
    s_measure = measurement;
    s_rows = s_attempt = s_index = 0;
    s_phase = 1;
    s_status = measurement ? "Recording measurement: Stop to close" : "Exporting diagnostics";
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 诊断和测量日志导出：推进一个状态机步骤（app_log_step）。
 * EN: Diagnostic and measurement log export: advance one state-machine step (app_log_step).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_platform_time_ms, observe, app_runtime_storage_read, app_storage_take, finish, memset, strcpy, snprintf, app_sensors_read, app_runtime_diagnostics_read ...
 * 异步 / Async: 入队成功不是磁盘成功；后续取回复才知道结果。 / Enqueue success is not disk completion; consume the reply.
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
void app_log_step(void)
{
    app_storage_snapshot_t sd;
    app_file_request_t q;
    app_file_reply_t a;
    unsigned used = 0;
    uint32_t now = app_platform_time_ms();
    observe();
    if (!s_phase)
        return;
    app_runtime_storage_read(&sd);
    if (s_pending)
    {
        if (!app_storage_take(APP_STORAGE_MEDIA, &a))
            return;
        s_pending = false;
        if (s_phase == 2 && a.status == APP_FILE_OK)
            s_open = true;
        if (s_phase == 6)
            s_open = false;
        if (sd.state != APP_STORAGE_READY || sd.generation != s_generation)
        {
            finish("SD changed; partial log retained");
            return;
        }
        if (s_phase == 1)
        {
            if (a.status != APP_FILE_OK && a.status != APP_FILE_EXISTS)
                s_error = true;
            s_phase = 2;
        }
        else if (s_phase == 2)
        {
            if (a.status == APP_FILE_EXISTS && ++s_attempt < 32)
                ++s_sequence;
            else if (a.status != APP_FILE_OK)
                s_error = true;
            else
                s_phase = 3;
        }
        else if (s_phase == 3 || s_phase == 4)
        {
            if (a.status != APP_FILE_OK || a.size_bytes != s_bytes)
                s_error = true;
            if (s_phase == 3)
                s_phase = 4;
            else if (s_measure)
            {
                ++s_rows;
                s_due = now;
                s_phase = 5;
            }
            else if (++s_index >= s_count_export + 2U)
            {
                s_stop = true;
                s_phase = 5;
            }
        }
        else if (s_phase == 5)
        {
            if (a.status != APP_FILE_OK)
                s_error = true;
            s_phase = s_stop ? 6 : 4;
        }
        else if (s_phase == 6)
        {
            finish(a.status == APP_FILE_OK && !s_error ? "Log closed"
                                                       : "Log failed; partial file retained");
            return;
        }
    }
    if (sd.state != APP_STORAGE_READY || sd.generation != s_generation)
    {
        finish("SD changed; partial log retained");
        return;
    }
    if (s_rows >= 86400U)
        s_stop = true;
    if (s_error || s_stop)
    {
        if (!s_open)
        {
            finish(s_error ? "Cannot open log" : "Logger stopped");
            return;
        }
        /* Close performs final FatFs synchronization. Never abandon pending requests. */
        s_phase = 6;
    }
    memset(&q, 0, sizeof(q));
    q.generation = s_generation;
    if (s_phase == 1)
    {
        q.operation = APP_FILE_MKDIR;
        strcpy(q.path, "logs");
    }
    else if (s_phase == 2)
    {
        q.operation = APP_FILE_CREATE_NEW;
        snprintf(s_path, sizeof(s_path), "logs/%s%08lX.csv", s_measure ? "INA" : "DIAG",
                 (unsigned long)s_sequence);
        strcpy(q.path, s_path);
    }
    else if (s_phase == 3)
    {
        q.operation = APP_FILE_WRITE;
        used = (unsigned)snprintf((char *)q.data, sizeof(q.data), "%s",
                                  s_measure ? "uptime_ms,sample_ms,valid,bus_uV,current_uA,raw_current_uA,zero_uA,zero_state\r\n"
                                            : "uptime_ms,code,value\r\n");
    }
    else if (s_phase == 4)
    {
        q.operation = APP_FILE_WRITE;
        if (s_measure)
        {
            app_sensor_snapshot_t s;
            bool valid;
            if (s_rows && (uint32_t)(now - s_due) < 1000U)
                return;
            memset(&s, 0, sizeof(s));
            valid = app_sensors_read(&s) && s.measurement_valid &&
                    (uint32_t)(now - s.measurement_sample_ms) < 3000U;
            used =
                (unsigned)snprintf((char *)q.data, sizeof(q.data), "%lu,%lu,%u,%lu,%ld,%ld,%ld,%u\r\n",
                                   (unsigned long)now, (unsigned long)s.measurement_sample_ms,
                                   valid ? 1U : 0U, (unsigned long)(valid ? s.bus_microvolts : 0U),
                                   (long)(valid ? s.current_microamps : 0),
                                   (long)(valid ? s.raw_current_microamps : 0),
                                   (long)s.zero_microamps, (unsigned)s.zero_status);
        }
        else if (s_index < 2)
        {
            app_diagnostics_snapshot_t d;
            app_runtime_diagnostics_read(&d);
            if (!s_index)
                used = (unsigned)snprintf((char *)q.data, sizeof(q.data),
                                          "%lu,10,%lu\r\n%lu,11,%lu\r\n%lu,12,%lu\r\n",
                                          (unsigned long)now, (unsigned long)d.free_heap_bytes,
                                          (unsigned long)now, (unsigned long)d.minimum_heap_bytes,
                                          (unsigned long)now, (unsigned long)d.dropped_events);
            else
            {
                unsigned i;
                for (i = 0; i < 7; i++)
                    used += (unsigned)snprintf((char *)q.data + used, sizeof(q.data) - used,
                                               "%lu,%u,%lu\r\n", (unsigned long)now, 20 + i,
                                               (unsigned long)d.stack_free_bytes[i]);
            }
        }
        else
        {
            event_t *e = &s_frozen[s_index - 2];
            used = (unsigned)snprintf((char *)q.data, sizeof(q.data), "%lu,%lu,%lu\r\n",
                                      (unsigned long)e->at, (unsigned long)e->code,
                                      (unsigned long)e->value);
        }
    }
    else
        q.operation = s_phase == 5 ? APP_FILE_SYNC : APP_FILE_CLOSE;
    if (used >= sizeof(q.data))
    {
        s_error = true;
        return;
    }
    s_bytes = q.size_bytes = (uint16_t)used;
    s_pending = app_storage_submit(APP_STORAGE_MEDIA, &q);
}
