/* UI任务独占这些控件。采集仍复用原DMA缓冲；冻结后才能浏览和导出同一帧。 */
static lv_obj_t *s_panels[2], *s_levels, *s_trace, *s_frame, *s_logger, *s_zero,
                *s_zero_confirm, *s_live_label;
static uint32_t s_level_at, s_capture_at;
static uint16_t s_window = 512U, s_offset;
static uint8_t s_rate = 1U, s_scl, s_sda = 1U, s_last_levels = 255U;
static bool s_live, s_logic_page, s_wait_start;
static const uint32_t s_rates[] = {100000U, 1000000U, 2000000U, 4000000U};
static void start_export(void);
static void log_action(lv_event_t *event);

static void label_changed(lv_obj_t *label, const char *text)
{
    if (label && strcmp(lv_label_get_text(label), text)) lv_label_set_text(label, text);
}

typedef struct { char *text; unsigned used, events, starts; bool clipped; } trace_view_t;
static void trace_event(void *user, const app_i2c_trace_event_t *e)
{
    trace_view_t *view = user;
    char token[64];
    const char *ack = e->flags & APP_TRACE_ACK ? "ACK" : "NACK";
    ++view->events;
    switch (e->kind) {
    case APP_TRACE_START: ++view->starts; snprintf(token, sizeof(token), "S "); break;
    case APP_TRACE_RESTART: snprintf(token, sizeof(token), "\nSr "); break;
    case APP_TRACE_STOP: snprintf(token, sizeof(token), "P\n"); break;
    case APP_TRACE_ADDRESS:
        snprintf(token, sizeof(token), "%s%0*X %s %s: ",
                 e->flags & APP_TRACE_UNKNOWN_ADDRESS ? "A10? " : "A=",
                 e->flags & APP_TRACE_TEN_BIT ? 3 : 2, e->value,
                 e->flags & APP_TRACE_READ ? "R" : "W", ack); break;
    case APP_TRACE_HEADER10: snprintf(token, sizeof(token), "H10=%02X %s ", e->value, ack); break;
    case APP_TRACE_DATA: snprintf(token, sizeof(token), "%02X %s ", e->value, ack); break;
    default: snprintf(token, sizeof(token), "[截断 %u bit]\n", e->value); break;
    }
    /* 预留结尾说明；满了仍继续解码计数，不截断UTF-8字符。 */
    if (view->used + strlen(token) < 650U) {
        strcpy(view->text + view->used, token); view->used += (unsigned)strlen(token);
    } else view->clipped = true;
}

static bool decode_frame(void)
{
    app_i2c_trace_t trace;
    char text[768];
    uint8_t samples[128];
    unsigned offset;
    trace_view_t view = {text, 0U, 0U, 0U, false};
    text[0] = 0;
    if (!app_i2c_trace_begin(&trace, s_scl, s_sda)) return false;
    for (offset = 0U; offset < app_logic_count(); offset += sizeof(samples)) {
        if (!app_logic_copy((uint16_t)offset, sizeof(samples), samples)) return false;
        (void)app_i2c_trace_feed(&trace, samples, sizeof(samples), trace_event, &view);
    }
    app_i2c_trace_finish(&trace, trace_event, &view);
    if (!view.starts) strcpy(text, "本帧未捕获 START\n前缀不完整时不推测地址");
    else if (view.clipped) strcpy(text + view.used, "\n...显示已截短，请缩短事务后重采");
    label_changed(s_trace, text);
    return view.starts != 0U;
}

static void plot_frame(void)
{
    unsigned bin, ch, i, stride = s_window / 128U;
    uint8_t samples[32]; /* 最大4096点窗口分成128列，每列保留高/低包络，短脉冲不会被抽点丢掉。 */
    char text[160];
    uint32_t hz = app_logic_sample_hz();
    if (!hz || app_logic_count() != APP_LOGIC_SAMPLES) return;
    if (s_offset > APP_LOGIC_SAMPLES-s_window) s_offset = APP_LOGIC_SAMPLES-s_window;
    for (bin = 0U; bin < 128U; ++bin) {
        uint8_t low = 15U, high = 0U;
        if (!app_logic_copy((uint16_t)(s_offset+bin*stride), (uint16_t)stride, samples)) return;
        for (i = 0U; i < stride; ++i) { low &= samples[i]; high |= samples[i]; }
        for (ch = 0U; ch < 4U; ++ch) {
            lv_coord_t base = (lv_coord_t)((3U-ch)*3U);
            lv_chart_set_value_by_id(s_chart, s_series[ch], bin*2U, base+((low>>ch)&1U));
            lv_chart_set_value_by_id(s_chart, s_series[ch], bin*2U+1U, base+((high>>ch)&1U));
        }
    }
    snprintf(text, sizeof(text), "F%lu  %.2f MSa/s  %s\n%u..%u / 4096 | %.2f..%.2f us\nCH0/1/2/3 上至下 | min/max",
             (unsigned long)app_logic_sequence(), (double)hz/1000000.0, s_live ? "连续" : "冻结",
             s_offset, s_offset+s_window-1U, (double)s_offset*1000000.0/hz,
             (double)(s_offset+s_window)*1000000.0/hz);
    label_changed(s_frame, text);
}

static void set_live(bool live)
{
    s_live = live;
    if (!live) s_wait_start = false;
    label_changed(s_live_label, live ? "冻结" : "连续");
}
static void capture_frame(void)
{
    s_capture_at = app_platform_time_ms();
    if (!app_logic_capture_at(s_rates[s_rate])) {
        set_live(false);
        lv_label_set_text(s_status, "采集失败，请重试");
        lv_label_set_text(s_frame, "本帧无效"); lv_label_set_text(s_trace, "--");
        return;
    }
    plot_frame();
    if (decode_frame() && s_wait_start) {
        set_live(false); plot_frame();
        lv_label_set_text(s_status, "已捕获 I2C 起始并冻结\n请检查解码中的截断提示");
    }
}

static lv_obj_t *measure_label(lv_obj_t *parent, const char *text)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_width(label, LV_PCT(100));
    lv_label_set_text(label, text);
    return label;
}
static lv_obj_t *measure_row(lv_obj_t *parent)
{
    lv_obj_t *row = lv_obj_create(parent);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(row, 5, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    return row;
}
static lv_obj_t *measure_button(lv_obj_t *parent, const char *text, lv_event_cb_t cb, unsigned code)
{
    lv_obj_t *button = lv_btn_create(parent), *label = lv_label_create(button);
    lv_obj_set_height(button, 32); lv_obj_set_width(button, 1); lv_obj_set_flex_grow(button, 1);
    lv_obj_set_style_pad_all(button, 4, 0);
    lv_label_set_text(label, text); lv_obj_center(label);
    lv_obj_add_event_cb(button, cb, LV_EVENT_CLICKED, (void *)(uintptr_t)code);
    return label;
}

static void measure_action(lv_event_t *event)
{
    unsigned code = (unsigned)(uintptr_t)lv_event_get_user_data(event);
    app_power_activity();
    if (code < 2U) {
        s_logic_page = code == 1U;
        lv_obj_add_flag(s_panels[1U-code], LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s_panels[code], LV_OBJ_FLAG_HIDDEN);
        lv_obj_scroll_to_y(lv_obj_get_parent(s_panels[0]), 0, LV_ANIM_OFF);
        lv_obj_add_flag(s_zero_confirm, LV_OBJ_FLAG_HIDDEN);
        if (!s_logic_page) set_live(false);
        return;
    }
    if (s_phase) { lv_label_set_text(s_status, "正在导出，采集已冻结"); return; }
    switch (code) {
    case 2: s_wait_start = false; set_live(!s_live); if (s_live) capture_frame(); else plot_frame(); break;
    case 3: set_live(false); capture_frame(); break;
    case 4: set_live(false); plot_frame(); start_export(); break;
    case 5:
        set_live(false); s_window = s_window == 4096U ? 512U : s_window == 512U ? 128U : 4096U;
        plot_frame(); break;
    case 6: set_live(false); s_offset = s_offset >= s_window ? s_offset-s_window : 0U; plot_frame(); break;
    case 7: set_live(false); if (s_offset+s_window < APP_LOGIC_SAMPLES) s_offset += s_window; plot_frame(); break;
    case 8: lv_obj_clear_flag(s_zero_confirm, LV_OBJ_FLAG_HIDDEN); lv_obj_scroll_to_view(s_zero_confirm, LV_ANIM_OFF); break;
    case 9:
    case 10:
        if (app_sensors_zero_request(code == 10U)) {
            lv_obj_add_flag(s_zero_confirm, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(s_zero, code == 10U ? "正在恢复原值" : "正在采集空载零点...");
        } else lv_label_set_text(s_zero, "测量不可用或忙，请稍后重试");
        break;
    case 11: lv_obj_add_flag(s_zero_confirm, LV_OBJ_FLAG_HIDDEN); break;
    case 12:
        set_live(true); s_wait_start = true;
        lv_label_set_text(s_status, "等待含 START 的短帧...\n帧间有间隙，可点冻结结束");
        capture_frame(); break;
    default: break;
    }
}
static void measure_select(lv_event_t *event)
{
    unsigned code = (unsigned)(uintptr_t)lv_event_get_user_data(event);
    uint16_t selected = lv_dropdown_get_selected(lv_event_get_target(event));
    if (code == 0U) {
        s_rate = (uint8_t)selected;
        lv_label_set_text(s_status, "采样率将在下一帧生效");
    } else {
        uint8_t other = code == 1U ? s_sda : s_scl;
        if (selected == other) {
            lv_dropdown_set_selected(lv_event_get_target(event), code == 1U ? s_scl : s_sda);
            lv_label_set_text(s_status, "SCL 与 SDA 需要不同通道"); return;
        }
        if (code == 1U) s_scl = (uint8_t)selected; else s_sda = (uint8_t)selected;
        if (app_logic_count()) decode_frame();
    }
}
static void measure_dropdown(lv_obj_t *parent, const char *options, unsigned value, unsigned code)
{
    lv_obj_t *drop = lv_dropdown_create(parent);
    lv_obj_set_width(drop, 1); lv_obj_set_flex_grow(drop, 1); lv_obj_set_height(drop, 36);
    lv_obj_set_style_pad_left(drop, 4, 0);
    lv_dropdown_set_options_static(drop, options); lv_dropdown_set_selected(drop, (uint16_t)value);
    lv_obj_add_event_cb(drop, measure_select, LV_EVENT_VALUE_CHANGED, (void *)(uintptr_t)code);
}
static void measure_create_tools(lv_obj_t *parent)
{
    unsigned ch;
    lv_obj_set_style_pad_all(parent, 4, 0); lv_obj_set_style_pad_row(parent, 4, 0);
    lv_obj_t *row = measure_row(parent), *p;
    measure_button(row, "电压电流", measure_action, 0U);
    measure_button(row, "逻辑 / I2C", measure_action, 1U);
    for (ch = 0; ch < 2U; ++ch) {
        p = s_panels[ch] = lv_obj_create(parent);
        lv_obj_remove_style_all(p); lv_obj_set_size(p, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(p, LV_FLEX_FLOW_COLUMN); lv_obj_set_style_pad_row(p, 4, 0);
        lv_obj_clear_flag(p, LV_OBJ_FLAG_SCROLLABLE);
    }
    p = s_panels[0];
    s_meter = measure_label(p, "正在检查测量模块");
    s_zero = measure_label(p, "原始电流 / 未调零");
    row = measure_row(p);
    measure_button(row, "空载调零", measure_action, 8U);
    measure_button(row, "恢复原值", measure_action, 10U);
    s_zero_confirm = lv_obj_create(p);
    lv_obj_set_size(s_zero_confirm, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(s_zero_confirm, LV_FLEX_FLOW_COLUMN);
    measure_label(s_zero_confirm, "请断开 J203 负载，保持电源不变。\n确认空载后采集 8 点平均值。\n仅修正电流零偏，重启后清除。");
    row = measure_row(s_zero_confirm);
    measure_button(row, "确认空载", measure_action, 9U);
    measure_button(row, "取消", measure_action, 11U);
    lv_obj_add_flag(s_zero_confirm, LV_OBJ_FLAG_HIDDEN);
    row = measure_row(p); measure_button(row, "开始 / 停止电流记录", log_action, 0U);
    s_logger = measure_label(p, app_log_status());
    p = s_panels[1];
    s_levels = measure_label(p, "CH0 --   CH1 --   CH2 --   CH3 --");
    row = measure_row(p);
    s_live_label = measure_button(row, "连续", measure_action, 2U);
    measure_button(row, "单次", measure_action, 3U);
    measure_button(row, "I2C", measure_action, 12U);
    measure_button(row, "保存", measure_action, 4U);
    s_chart = lv_chart_create(p);
    lv_obj_set_size(s_chart, LV_PCT(100), 76);
    lv_chart_set_type(s_chart, LV_CHART_TYPE_LINE);
    lv_chart_set_point_count(s_chart, 256U);
    lv_chart_set_range(s_chart, LV_CHART_AXIS_PRIMARY_Y, 0, 10);
    lv_obj_set_style_size(s_chart, 0, LV_PART_INDICATOR);
    lv_obj_set_style_line_width(s_chart, 1, LV_PART_ITEMS);
    for (ch = 0; ch < 4U; ++ch) {
        static const uint32_t colors[] = {0x67CDB5U, 0x64AAEFU, 0xDDBE77U, 0xBA9FE8U};
        s_series[ch] = lv_chart_add_series(s_chart, lv_color_hex(colors[ch]), LV_CHART_AXIS_PRIMARY_Y);
    }
    row = measure_row(p);
    measure_dropdown(row, "100 kSa/s\n1 MSa/s\n2 MSa/s\n4 MSa/s", s_rate, 0U);
    measure_dropdown(row, "SCL 0\nSCL 1\nSCL 2\nSCL 3", s_scl, 1U);
    measure_dropdown(row, "SDA 0\nSDA 1\nSDA 2\nSDA 3", s_sda, 2U);
    row = measure_row(p);
    measure_button(row, "<", measure_action, 6U);
    measure_button(row, "缩放", measure_action, 5U);
    measure_button(row, ">", measure_action, 7U);
    s_frame = measure_label(p, "尚未采集");
    s_status = measure_label(p, "连续采集为短帧，帧间有间隙\n100k I2C 建议 1M；400k 建议 4M");
    measure_label(p, "I2C | 十六进制 | S / Sr / P");
    s_trace = measure_label(p, "等待采集");
    lv_obj_add_flag(s_panels[1], LV_OBJ_FLAG_HIDDEN);
    s_logic_page = false; set_live(false); s_last_levels = 255U;
    s_refresh = app_platform_time_ms()-1000U;
    if (app_logic_count() == APP_LOGIC_SAMPLES) { plot_frame(); decode_frame(); }
}
static void measure_poll_tools(uint32_t now)
{
    if (!s_meter) return;
    if (s_logic_page && (uint32_t)(now-s_level_at) >= 50U) {
        uint8_t levels = app_logic_levels();
        s_level_at = now;
        if (levels != s_last_levels) {
            lv_label_set_text_fmt(s_levels, "CH0 %u   CH1 %u   CH2 %u   CH3 %u",
                                 levels&1U, (levels>>1)&1U, (levels>>2)&1U, (levels>>3)&1U);
            s_last_levels = levels;
        }
    }
    if (s_logic_page && s_live && !s_phase && (uint32_t)(now-s_capture_at) >= 200U) capture_frame();
    if ((uint32_t)(now-s_refresh) >= 250U) {
        app_sensor_snapshot_t sensor;
        char text[192];
        s_refresh = now;
        if (app_sensors_read(&sensor)) {
            if (sensor.measurement_valid && (uint32_t)(now-sensor.measurement_sample_ms) < 3000U) {
                snprintf(text, sizeof(text), "Bus %.3f V\nCurrent %+.3f mA\nRaw %+.3f mA / Zero %+.3f mA",
                         (double)sensor.bus_microvolts/1000000.0, (double)sensor.current_microamps/1000.0,
                         (double)sensor.raw_current_microamps/1000.0, (double)sensor.zero_microamps/1000.0);
                label_changed(s_meter, text);
            } else label_changed(s_meter, "测量模块不可用");
            if (sensor.zero_status == APP_ZERO_SAMPLING) {
                snprintf(text, sizeof(text), "空载调零 %u / 8", sensor.zero_samples);
                label_changed(s_zero, text);
            } else {
                static const char *const messages[] = {"原始电流 / 未调零", "正在调零", "调零已生效",
                    "电压变化，请重新空载调零", "波动过大，调零未生效", "电流过大，请确认空载",
                    "测量中断，零点已撤销", "采样超时，调零未生效"};
                label_changed(s_zero, sensor.zero_status < 8U ? messages[sensor.zero_status] : "调零状态异常");
            }
        }
        snprintf(text, sizeof(text), "%s\n%s", app_log_status(), app_log_path());
        label_changed(s_logger, text); /* 日志消息独立，不覆盖波形捕获与导出的结果。 */
    }
}
