/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Presentation/src/app_ui_monitor.c
 * ZH: LVGL主界面与显示任务。所有控件由UI任务拥有；页面轮询不能越过服务直接控制底层。
 * EN: LVGL main view and display task.
 * 上下文 / Context: 由UI任务创建/修改LVGL对象；异步服务返回快照。 / The UI task owns LVGL objects; asynchronous services return snapshots.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_ui_palette.h"
#include "app_ui_monitor.h"
#include "app_ui_shell.h"
#include "app_audio.h"
#include "app_runtime.h"
#include "app_sensors.h"
#include "app_platform.h"
#include "app_log.h"
#include <stdio.h>
#include <string.h>
static lv_obj_t *s_root, *s_status, *s_chart, *s_ball, *s_board;
static lv_chart_series_t *s_low, *s_high;
static unsigned s_mode;
static uint32_t s_last, s_sequence;
static int s_cal_x, s_cal_y;
/* 复用LVGL已有文字作为比较基线，不另存全局副本。 / Compare against the label-owned text without a second persistent copy. */
static void status_text(const char *text)
{
    if (strcmp(lv_label_get_text(s_status), text) != 0) /* 相同内容不触发重绘或重新布局。 / Unchanged text needs no invalidation or layout. */
        lv_label_set_text(s_status, text); /* LVGL复制新文字，调用者的局部缓冲可立即释放。 / LVGL copies the new text before returning. */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：关闭/释放（app_ui_monitor_close）。
 * EN: LVGL main view and display task: close/release (app_ui_monitor_close).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_obj_del
 */
void app_ui_monitor_close(void)
{
    if (s_root)
        lv_obj_del(s_root);
    s_root = NULL;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：分派用户操作（action）。
 * EN: LVGL main view and display task: dispatch a user action (action).
 * 参数 / Parameters: lv_event_t *e
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_event_get_user_data, app_ui_monitor_close, app_log_start, app_audio_record, app_audio_stop, app_audio_read, app_audio_play, app_sensors_read
 */
static void action(lv_event_t *e)
{
    unsigned id = (unsigned)(uintptr_t)lv_event_get_user_data(e);
    if (id == 0)
    {
        app_ui_monitor_close();
        return;
    }
    if (id == 5)
    {
        (void)app_log_start(false);
        return;
    }
    if (id == 1)
        app_audio_record();
    else if (id == 2)
        app_audio_stop();
    else if (id == 3)
    {
        app_audio_snapshot_t a;
        if (app_audio_read(&a))
            app_audio_play(a.path);
    }
    else if (id == 4)
    {
        app_sensor_snapshot_t s;
        if (app_sensors_read(&s) && s.acceleration_valid)
        {
            s_cal_x = s.acceleration_x;
            s_cal_y = s.acceleration_y;
        }
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：创建操作按钮（button）。
 * EN: LVGL main view and display task: create an action button (button).
 * 参数 / Parameters: lv_obj_t *p, const char *text, unsigned id
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_btn_create, lv_label_create, lv_label_set_text, lv_obj_add_event_cb
 */
static void button(lv_obj_t *p, const char *text, unsigned id)
{
    lv_obj_t *b = lv_btn_create(p), *l = lv_label_create(b);
    lv_label_set_text(l, text);
    lv_obj_add_event_cb(b, action, LV_EVENT_CLICKED, (void *)(uintptr_t)id);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：打开（open）。
 * EN: LVGL main view and display task: open (open).
 * 参数 / Parameters: lv_event_t *e
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_event_get_user_data, lv_obj_create, lv_scr_act, lv_obj_set_size, LV_PCT, lv_obj_set_pos, lv_obj_add_flag, lv_obj_set_flex_flow, lv_obj_set_style_text_color, lv_color_hex ...
 */
void app_ui_monitor_open(unsigned mode)
{
    if (s_root)
        return;
    s_mode = mode;
    s_root = lv_obj_create(app_ui_content_parent());
    lv_obj_set_size(s_root, LV_PCT(100), LV_PCT(100));
    lv_obj_set_pos(s_root, 0, 0);
    lv_obj_add_flag(s_root, LV_OBJ_FLAG_FLOATING);
    lv_obj_set_style_border_width(s_root, 0, 0);
    lv_obj_set_style_radius(s_root, 0, 0);
    lv_obj_set_style_pad_all(s_root, 0, 0);
    lv_obj_set_style_bg_opa(s_root, LV_OPA_TRANSP, 0);
    lv_obj_set_flex_flow(s_root, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_text_color(s_root, lv_color_hex(UI_TEXT), 0);
    s_status = lv_label_create(s_root);
    lv_obj_set_width(s_status, LV_PCT(100));
    lv_label_set_text(s_status, "等待采样");
    s_last = 0;
    s_sequence = UINT32_MAX;
    if (s_mode == 0)
    {
        s_chart = lv_chart_create(s_root);
        lv_obj_set_size(s_chart, LV_PCT(100), 110);
        lv_chart_set_point_count(s_chart, 64);
        lv_chart_set_range(s_chart, LV_CHART_AXIS_PRIMARY_Y, -32768, 32767);
        lv_obj_set_style_size(s_chart, 0, LV_PART_INDICATOR);
        s_low = lv_chart_add_series(s_chart, lv_color_hex(0x23b99a), LV_CHART_AXIS_PRIMARY_Y);
        s_high = lv_chart_add_series(s_chart, lv_color_hex(0x347bed), LV_CHART_AXIS_PRIMARY_Y);
        button(s_root, "录制波形", 1);
        button(s_root, "停止音频", 2);
        button(s_root, "播放上次录音", 3);
    }
    if (s_mode == 1)
        button(s_root, "导出诊断 CSV", 5);
    if (s_mode == 2)
    {
        s_board = lv_obj_create(s_root);
        lv_obj_set_size(s_board, 160, 160);
        lv_obj_clear_flag(s_board, LV_OBJ_FLAG_SCROLLABLE);
        s_ball = lv_obj_create(s_board);
        lv_obj_set_size(s_ball, 18, 18);
        lv_obj_set_style_radius(s_ball, 9, 0);
        lv_obj_set_style_bg_color(s_ball, lv_color_hex(0x23b99a), 0);
        button(s_root, "在此校准水平", 4);
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 app_ui_monitor_create；具体数据流见下面的调用和返回分支。
 * EN: Helper app_ui_monitor_create in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_obj_t *p
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_btn_create, lv_label_create, lv_label_set_text, lv_obj_add_event_cb
 */
static void open(lv_event_t *e) { app_ui_monitor_open((unsigned)(uintptr_t)lv_event_get_user_data(e)); }
void app_ui_monitor_create(lv_obj_t *p)
{
    static const char *names[] = {"Audio waveform", "System diagnostics", "Bubble level"};
    unsigned i;
    for (i = 0; i < 3; i++)
    {
        lv_obj_t *b = lv_btn_create(p), *l = lv_label_create(b);
        lv_label_set_text(l, names[i]);
        lv_obj_add_event_cb(b, open, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：轮询推进（app_ui_monitor_poll）。
 * EN: LVGL main view and display task: poll/advance (app_ui_monitor_poll).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_platform_time_ms, app_audio_wave_read, lv_chart_set_value_by_id, lv_chart_refresh, app_audio_read, lv_label_set_text_fmt, app_platform_reset_info, app_runtime_diagnostics_read, app_log_status, app_sensors_read ...
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
void app_ui_monitor_poll(void)
{
    uint32_t now = app_platform_time_ms();
    if (!s_root || (uint32_t)(now - s_last) < 100)
        return;
    s_last = now;
    if (s_mode == 0)
    {
        app_audio_wave_t w;
        app_audio_snapshot_t a;
        unsigned i;
        if (app_audio_wave_read(&w) && w.sequence != s_sequence)
        {
            s_sequence = w.sequence;
            for (i = 0; i < 64; i++)
            {
                lv_chart_set_value_by_id(s_chart, s_low, i, w.low[i]);
                lv_chart_set_value_by_id(s_chart, s_high, i,
                                         w.high[i] == 32767 ? 32766 : w.high[i]);
            }
            lv_chart_refresh(s_chart);
        }
        if (app_audio_read(&a))
        {
            char text[96]; /* 只保存本轮短状态，波形采样与100ms周期不变。 / Temporary text; keep waveform sampling and its 100 ms cadence. */
            snprintf(text, sizeof(text), "PCM envelope / level %u%s\nRecord or play; not an analog oscilloscope",
                     a.level, a.clip_per_mille >= 10 ? " / CLIP" : "");
            status_text(text); /* 电平或削波提示变化时才更新标签。 / Redraw only when the displayed level or clipping changes. */
        }
    }
    else if (s_mode == 1)
    {
        app_diagnostics_snapshot_t d;
        uint32_t flags, fault;
        char text[512]; /* 覆盖全部32位计数和日志状态，使用UI栈而非紧张的全局RAM。 / Hold all 32-bit counters and log status on the UI stack. */
        int length; /* 检查格式化结果，不能把截断诊断显示成完整快照。 / Reject a truncated diagnostic snapshot. */
        app_platform_reset_info(&flags, &fault);
        app_runtime_diagnostics_read(&d);
        length = snprintf(
            text, sizeof(text),
            "Reset flags %08lX / fault %08lX\n%s\nTasks: %s\nHeap free/min: %lu / %lu\nDropped "
            "events: %lu\nStack minimum free "
            "bytes\nUI %lu / Input %lu\nStorage %lu / Sensors %lu\nAudio %lu / Links "
            "%lu\nSupervisor %lu",
            (unsigned long)flags, (unsigned long)fault, app_log_status(),
            d.task_health_ok ? "Healthy" : "Starting or stalled", (unsigned long)d.free_heap_bytes,
            (unsigned long)d.minimum_heap_bytes, (unsigned long)d.dropped_events,
            (unsigned long)d.stack_free_bytes[0], (unsigned long)d.stack_free_bytes[1],
            (unsigned long)d.stack_free_bytes[2], (unsigned long)d.stack_free_bytes[3],
            (unsigned long)d.stack_free_bytes[4], (unsigned long)d.stack_free_bytes[5],
            (unsigned long)d.stack_free_bytes[6]);
        if (length >= 0 && (unsigned)length < sizeof(text)) /* 只发布完整成功的格式化结果。 / Publish only a complete formatted result. */
            status_text(text);
    }
    else
    {
        app_sensor_snapshot_t s;
        int x, y;
        if (!app_sensors_read(&s) || !s.acceleration_valid ||
            (uint32_t)(now - s.acceleration_sample_ms) > 500)
        {
            status_text("暂无加速度数据"); /* 持续缺样时保留原提示而不重复刷屏。 / Keep the stale-sample warning without repainting it. */
            return;
        }
        x = (s.acceleration_x - s_cal_x) / 256;
        y = (s.acceleration_y - s_cal_y) / 256;
        if (lv_disp_get_hor_res(NULL) > lv_disp_get_ver_res(NULL))
        {
            int t = x;
            x = y;
            y = -t;
        }
        if (x > 55)
            x = 55;
        if (x < -55)
            x = -55;
        if (y > 55)
            y = 55;
        if (y < -55)
            y = -55;
        lv_obj_align(s_ball, LV_ALIGN_CENTER, x, y);
        status_text("Relative level / zero on reference\nNot a calibrated measuring tool"); /* 球仍逐次更新，固定说明只在状态切换时更新。 / Keep moving the ball; update fixed text only on a state change. */
    }
}
