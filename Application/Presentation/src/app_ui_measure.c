/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Presentation/src/app_ui_measure.c
 * ZH: LVGL主界面与显示任务。所有控件由UI任务拥有；页面轮询不能越过服务直接控制底层。
 * EN: LVGL main view and display task.
 * 上下文 / Context: 由UI任务创建/修改LVGL对象；异步服务返回快照。 / The UI task owns LVGL objects; asynchronous services return snapshots.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_ui_measure.h"
#include "app_sensors.h"
#include "app_logic.h"
#include "app_media.h"
#include "app_runtime.h"
#include "app_platform.h"
#include "app_power.h"
#include "app_log.h"
#include "app_i2c_trace.h"
#include "app_measure.h"
#include "app_audio.h"
#include "app_music.h"
#include <stdio.h>
#include <string.h>
static lv_obj_t *s_meter, *s_status, *s_chart;
static lv_chart_series_t *s_series[4];
static unsigned s_phase, s_index, s_sequence;
static bool s_open, s_error;
static uint32_t s_generation, s_refresh;
static app_file_status_t s_file_status;
static char s_path[40];
#include "app_ui_measure_tools.inc"
/* UI-owned MEDIA lease excludes photo decoding during an export. Each poll
 * writes at most one copied block; no FatFs handle leaves the storage task. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 file_request；具体数据流见下面的调用和返回分支。
 * EN: Helper file_request in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: app_file_operation_t operation, const char *path, const void *data, unsigned bytes
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset, snprintf, memcpy, app_media_call
 */
static bool file_request(app_file_operation_t operation, const char *path, const void *data,
                         unsigned bytes)
{
    app_file_request_t q;
    app_file_reply_t a;
    memset(&q, 0, sizeof(q));
    memset(&a, 0, sizeof(a));
    a.status = APP_FILE_BACKEND_ERROR;
    q.operation = operation;
    q.generation = s_generation;
    q.size_bytes = (uint16_t)bytes;
    if (path)
        snprintf(q.path, sizeof(q.path), "%s", path);
    if (data)
        memcpy(q.data, data, bytes);
    if (!app_media_call(&q, &a))
    {
        s_file_status = a.status;
        return false;
    }
    s_file_status = a.status;
    return operation != APP_FILE_WRITE || a.size_bytes == bytes;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：请求取消（app_ui_measure_cancel）。
 * EN: LVGL main view and display task: request cancellation (app_ui_measure_cancel).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: file_request, app_media_release, lv_label_set_text
 */
void app_ui_measure_cancel(void)
{
    set_live(false);
    if (!s_phase)
        return;
    if (s_open)
        (void)file_request(APP_FILE_CLOSE, NULL, NULL, 0U);
    s_open = false;
    s_phase = 0U;
    app_media_release(APP_MEDIA_TOOLS);
    if (s_status) lv_label_set_text(s_status, s_index ? "导出中断，保留部分文件" : "导出未完成，请检查 SD / 停止音频");
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：分派用户操作（action）。
 * EN: LVGL main view and display task: dispatch a user action (action).
 * 参数 / Parameters: lv_event_t *event
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_label_set_text, lv_event_get_user_data, app_power_activity, app_logic_capture, app_logic_copy, lv_chart_set_value_by_id, app_logic_count, app_media_acquire, app_runtime_storage_read, app_media_release
 */
static void start_export(void)
{
    app_storage_snapshot_t sd;
    app_audio_snapshot_t audio;
    app_music_snapshot_t music;
    if (!app_audio_read(&audio) || !app_music_read(&music) ||
        (audio.state != APP_AUDIO_IDLE && audio.state != APP_AUDIO_ERROR) ||
        (music.state != APP_MUSIC_IDLE && music.state != APP_MUSIC_ERROR)) {
        lv_label_set_text(s_status, "请先停止音乐或录音，再保存波形"); return;
    }
    if (app_logic_count() != APP_LOGIC_SAMPLES || !app_media_acquire(APP_MEDIA_TOOLS)) {
        lv_label_set_text(s_status, "请先采集 / 存储正忙"); return;
    }
    app_runtime_storage_read(&sd);
    s_generation = sd.generation;
    if (sd.state != APP_STORAGE_READY) {
        app_media_release(APP_MEDIA_TOOLS);
        lv_label_set_text(s_status, "请插入 SD 卡"); return;
    }
    s_phase = 1U; s_index = 0U; s_error = false;
    lv_label_set_text(s_status, "正在保存当前冻结帧...");
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：分派用户操作（log_action）。
 * EN: LVGL main view and display task: dispatch a user action (log_action).
 * 参数 / Parameters: lv_event_t *e
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_log_busy, app_log_stop, lv_label_set_text, app_log_start
 */
static void log_action(lv_event_t *e)
{
    (void)e;
    if (app_log_busy())
    {
        app_log_stop();
        lv_label_set_text(s_logger, "Stopping logger...");
    }
    else
        lv_label_set_text(s_logger, app_log_start(true)
                                        ? "Measurement logger started; press again to stop"
                                        : "SD/media busy");
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 app_ui_measure_create；具体数据流见下面的调用和返回分支。
 * EN: Helper app_ui_measure_create in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_obj_t *parent
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_btn_create, lv_label_create, lv_label_set_text, lv_obj_add_event_cb, lv_obj_set_width, LV_PCT, lv_chart_create, lv_obj_set_size, lv_chart_set_type, lv_chart_set_point_count ...
 */
void app_ui_measure_create(lv_obj_t *parent)
{
    measure_create_tools(parent);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：推进一个状态机步骤（export_step）。
 * EN: LVGL main view and display task: advance one state-machine step (export_step).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: file_request, app_ui_measure_cancel, snprintf, app_logic_copy, app_media_release, lv_label_set_text_fmt, lv_label_set_text
 */
static void export_step(void)
{
    static const char header[] = "time_ns,CH0,CH1,CH2,CH3\r\n";
    if (s_phase == 1U)
    {
        (void)file_request(APP_FILE_MKDIR, "logic", NULL, 0U);
        s_phase = 2U;
    }
    else if (s_phase == 2U)
    {
        if (s_sequence >= 9999U)
        {
            app_ui_measure_cancel();
            return;
        }
        snprintf(s_path, sizeof(s_path), "logic/LA%04u.csv", ++s_sequence);
        if (file_request(APP_FILE_CREATE_NEW, s_path, NULL, 0U))
        {
            s_open = true;
            s_phase = 3U;
        }
        else if (s_file_status != APP_FILE_EXISTS)
            app_ui_measure_cancel();
    }
    else if (s_phase == 3U)
    {
        if (file_request(APP_FILE_WRITE, NULL, header, sizeof(header) - 1U))
            s_phase = 4U;
        else
        {
            s_error = true;
            s_phase = 6U;
        }
    }
    else if (s_phase == 4U)
    {
        char rows[512];
        uint8_t levels[24];
        unsigned i, n = APP_LOGIC_SAMPLES - s_index, used = 0U;
        if (n > 24U)
            n = 24U;
        if (!app_logic_copy((uint16_t)s_index, (uint16_t)n, levels))
        {
            s_error = true;
            s_phase = 6U;
            return;
        }
        for (i = 0U; i < n; ++i)
        {
            int bytes = snprintf(rows + used, sizeof(rows) - used, "%u,%u,%u,%u,%u\r\n",
                                 (unsigned)((uint64_t)(s_index + i) * 1000000000ULL / app_logic_sample_hz()), levels[i] & 1U, (levels[i] >> 1) & 1U,
                                 (levels[i] >> 2) & 1U, (levels[i] >> 3) & 1U);
            if (bytes < 0 || (unsigned)bytes >= sizeof(rows) - used)
            {
                s_error = true;
                s_phase = 6U;
                return;
            }
            used += (unsigned)bytes;
        }
        if (!file_request(APP_FILE_WRITE, NULL, rows, used))
        {
            s_error = true;
            s_phase = 6U;
            return;
        }
        s_index += n;
        if (s_index == APP_LOGIC_SAMPLES)
            s_phase = 5U;
    }
    else if (s_phase == 5U)
    {
        s_error = !file_request(APP_FILE_SYNC, NULL, NULL, 0U);
        s_phase = 6U;
    }
    else if (s_phase == 6U)
    {
        bool ok = file_request(APP_FILE_CLOSE, NULL, NULL, 0U);
        s_open = false;
        s_phase = 0U;
        app_media_release(APP_MEDIA_TOOLS);
        if (ok && !s_error)
            lv_label_set_text_fmt(s_status, "Saved %s", s_path);
        else
            lv_label_set_text(s_status, "SD export failed");
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：轮询推进（app_ui_measure_poll）。
 * EN: LVGL main view and display task: poll/advance (app_ui_measure_poll).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_platform_time_ms, export_step, app_log_path, lv_label_set_text_fmt, app_log_status, app_sensors_read, snprintf, lv_label_set_text
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
void app_ui_measure_poll(void)
{
    uint32_t now = app_platform_time_ms();
    if (s_phase) export_step();
    measure_poll_tools(now);
}

void app_ui_measure_close(void)
{
    app_ui_measure_cancel();
    s_meter = s_status = s_chart = s_levels = s_trace = s_frame = s_logger = s_zero = s_zero_confirm = s_live_label = NULL;
    s_panels[0] = s_panels[1] = NULL;
}
