/* This file is included by app_ui.c so all LVGL state remains UI-owner private. */
static const struct
{
    const char *name;
    uint32_t color;
    const char *symbol;
} s_apps[] = {{"音乐", 0x3C687C, LV_SYMBOL_AUDIO},     {"录音", 0x486B70, LV_SYMBOL_VOLUME_MAX},
              {"相册", 0x35766E, LV_SYMBOL_IMAGE},     {"阅读", 0x627177, LV_SYMBOL_FILE},
              {"无线", 0x406889, LV_SYMBOL_WIFI},      {"消息", 0x4A786C, LV_SYMBOL_ENVELOPE},
              {"天气", 0x427C91, LV_SYMBOL_CHARGE},    {"问答", 0x666889, LV_SYMBOL_EDIT},
              {"网页", 0x3D777F, LV_SYMBOL_GPS},       {"SD管理", 0x4C6480, LV_SYMBOL_SD_CARD},
              {"触控板", 0x466F80, LV_SYMBOL_USB},    {"数字键", 0x5B6D86, LV_SYMBOL_KEYBOARD},
              {"字母键", 0x4E7673, LV_SYMBOL_KEYBOARD}, {"电脑音量", 0x686C81, LV_SYMBOL_VOLUME_MAX},
              {"计算", 0x8B6C45, LV_SYMBOL_PLUS},      {"秒表", 0x536E86, LV_SYMBOL_REFRESH},
              {"手写", 0x626881, LV_SYMBOL_EDIT},      {"笔记", 0x7B7356, LV_SYMBOL_LIST},
              {"个人", 0x566E80, LV_SYMBOL_DIRECTORY}, {"桌面", 0x39756A, LV_SYMBOL_HOME},
              {"游戏", 0x69657E, LV_SYMBOL_SHUFFLE},   {"测量", 0x7E6C58, LV_SYMBOL_CHARGE},
              {"更新", 0x3D7776, LV_SYMBOL_DOWNLOAD},  {"诊断", 0x596D7B, LV_SYMBOL_SETTINGS},
              {"水平", 0x50796B, LV_SYMBOL_MINUS},     {"波形", 0x72667D, LV_SYMBOL_AUDIO},
              {"设置", 0x536775, LV_SYMBOL_SETTINGS}};
/* 保留原向量路径供外观/耗时对比；正式构建使用Flash覆盖率图，不增加LVGL对象。 */
#ifndef APP_UI_VECTOR_ICONS
#define APP_UI_VECTOR_ICONS 0
#endif
#if APP_UI_VECTOR_ICONS
/* Draw icons in place: no icon bitmap, image cache, or extra LVGL objects. */
static void icon_line(lv_draw_ctx_t *ctx, int x, int y, int a, int b, int c, int d)
{
    lv_draw_line_dsc_t pen;
    lv_point_t p = {(lv_coord_t)(x + a), (lv_coord_t)(y + b)},
               q = {(lv_coord_t)(x + c), (lv_coord_t)(y + d)};
    lv_draw_line_dsc_init(&pen);
    pen.color = lv_color_white();
    pen.width = 2;
    pen.round_start = pen.round_end = 1;
    lv_draw_line(ctx, &pen, &p, &q);
}
static void icon_box(lv_draw_ctx_t *ctx, int x, int y, int a, int b, int w, int h, int radius,
                     bool fill)
{
    lv_draw_rect_dsc_t pen;
    lv_area_t r = {x + a, y + b, x + a + w - 1, y + b + h - 1};
    lv_draw_rect_dsc_init(&pen);
    pen.radius = radius;
    pen.bg_color = lv_color_white();
    pen.bg_opa = fill ? LV_OPA_COVER : LV_OPA_TRANSP;
    pen.border_color = lv_color_white();
    pen.border_width = fill ? 0 : 2;
    lv_draw_rect(ctx, &pen, &r);
}
static void app_icon_draw(lv_event_t *event)
{
    unsigned id = (unsigned)(uintptr_t)lv_event_get_user_data(event);
    lv_obj_t *obj = lv_event_get_target(event);
    lv_area_t r;
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(event);
    lv_draw_rect_dsc_t bg;
    int x, y;
    lv_obj_get_coords(obj, &r);
    x = r.x1 + (lv_obj_get_width(obj) - 48) / 2;
    y = r.y1 + 2;
    r.x1 = x;
    r.x2 = x + 47;
    r.y1 = y;
    r.y2 = y + 47;
    lv_draw_rect_dsc_init(&bg);
    bg.bg_color = lv_color_hex(s_apps[id - 1].color);
    bg.radius = 13;
    bg.bg_opa = LV_OPA_COVER;
    lv_draw_rect(ctx, &bg, &r);
#define L(a, b, c, d) icon_line(ctx, x, y, a, b, c, d)
#define B(a, b, w, h, r, f) icon_box(ctx, x, y, a, b, w, h, r, f)
    switch (id)
    {
    case UI_MUSIC:
        L(20, 15, 20, 32);
        L(32, 12, 32, 29);
        L(20, 15, 32, 12);
        L(20, 19, 32, 16);
        B(13, 29, 9, 7, 4, true);
        B(25, 26, 9, 7, 4, true);
        break;
    case UI_RECORDER:
        B(20, 10, 8, 20, 4, false);
        L(15, 22, 15, 29);
        L(33, 22, 33, 29);
        L(15, 29, 24, 34);
        L(33, 29, 24, 34);
        L(24, 34, 24, 38);
        L(19, 38, 29, 38);
        break;
    case UI_PHOTOS:
        B(10, 11, 28, 26, 4, false);
        B(28, 16, 5, 5, 3, true);
        L(12, 32, 20, 23);
        L(20, 23, 26, 30);
        L(26, 30, 30, 26);
        L(30, 26, 36, 32);
        break;
    case UI_READER:
        B(10, 12, 28, 25, 2, false);
        L(24, 13, 24, 36);
        L(14, 18, 20, 18);
        L(28, 18, 34, 18);
        L(14, 23, 20, 23);
        L(28, 23, 34, 23);
        break;
    case UI_WIFI:
        L(10, 18, 17, 13);
        L(17, 13, 31, 13);
        L(31, 13, 38, 18);
        L(15, 24, 20, 20);
        L(20, 20, 28, 20);
        L(28, 20, 33, 24);
        L(20, 30, 24, 27);
        L(24, 27, 28, 30);
        B(22, 34, 4, 4, 2, true);
        break;
    case UI_RADIO:
        B(10, 12, 28, 23, 6, false);
        L(15, 35, 15, 40);
        L(15, 40, 23, 35);
        B(16, 22, 3, 3, 2, true);
        B(23, 22, 3, 3, 2, true);
        B(30, 22, 3, 3, 2, true);
        break;
    case UI_WEATHER:
        B(11, 11, 15, 15, 8, false);
        B(14, 25, 24, 12, 6, true);
        B(24, 20, 11, 16, 6, true);
        break;
    case UI_CALCULATOR:
        B(12, 9, 24, 31, 4, false);
        B(17, 14, 14, 5, 1, false);
        L(17, 26, 23, 26);
        L(20, 23, 20, 29);
        L(27, 26, 31, 26);
        L(17, 34, 23, 34);
        L(27, 32, 31, 36);
        L(31, 32, 27, 36);
        break;
    case UI_STOPWATCH:
        B(12, 14, 24, 24, 12, false);
        L(24, 17, 24, 26);
        L(24, 26, 30, 26);
        L(20, 9, 28, 9);
        L(24, 9, 24, 13);
        L(34, 12, 37, 15);
        break;
    case UI_NOTES:
        B(12, 10, 24, 29, 3, false);
        L(18, 17, 30, 17);
        L(18, 23, 30, 23);
        L(18, 29, 27, 29);
        break;
    case UI_AI:
        B(10, 12, 28, 22, 6, false);
        L(15, 34, 15, 40);
        L(15, 40, 22, 34);
        L(21, 18, 21, 28);
        L(16, 23, 26, 23);
        B(30, 18, 3, 3, 2, true);
        break;
    case UI_DIGIT:
        L(14, 34, 30, 14);
        L(30, 14, 35, 18);
        L(35, 18, 19, 38);
        L(19, 38, 14, 38);
        L(14, 38, 14, 34);
        break;
    case UI_LEVEL:
        B(9, 19, 30, 12, 6, false);
        B(22, 21, 5, 8, 3, true);
        L(24, 11, 24, 15);
        L(24, 35, 24, 39);
        break;
    case UI_WAVEFORM:
    case UI_MEASURE:
        L(10, 25, 16, 25);
        L(16, 25, 19, 15);
        L(19, 15, 24, 35);
        L(24, 35, 29, 13);
        L(29, 13, 33, 25);
        L(33, 25, 39, 25);
        break;
    case UI_PERSONAL:
        B(18, 10, 12, 12, 6, false);
        B(12, 27, 24, 12, 6, false);
        break;
    case UI_GAME:
        B(9, 17, 30, 20, 7, false);
        L(16, 22, 16, 30);
        L(12, 26, 20, 26);
        B(29, 23, 3, 3, 2, true);
        B(33, 28, 3, 3, 2, true);
        break;
    case UI_WEB:
        B(10, 10, 28, 28, 14, false);
        B(19, 11, 10, 26, 5, false);
        L(11, 24, 37, 24);
        break;
    case UI_SETTINGS:
    case UI_DIAGNOSTICS:
        B(13, 13, 22, 22, 11, false);
        B(20, 20, 8, 8, 4, false);
        L(24, 8, 24, 13);
        L(24, 35, 24, 40);
        L(8, 24, 13, 24);
        L(35, 24, 40, 24);
        L(13, 13, 17, 17);
        L(31, 31, 35, 35);
        L(13, 35, 17, 31);
        L(31, 17, 35, 13);
        break;
    case UI_UPDATE:
        L(24, 10, 24, 30);
        L(17, 24, 24, 31);
        L(24, 31, 31, 24);
        L(12, 32, 12, 38);
        L(12, 38, 36, 38);
        L(36, 38, 36, 32);
        break;
    case UI_USB:
        B(14, 10, 22, 30, 3, false);
        L(14, 18, 21, 10);
        L(23, 14, 23, 21); L(28, 14, 28, 21); L(32, 14, 32, 21);
        B(19, 27, 12, 8, 1, false);
        break;
    case UI_TOUCHPAD:
        B(8, 12, 32, 26, 5, false);
        L(10, 31, 38, 31); L(24, 32, 24, 37);
        L(19, 25, 26, 18); L(26, 18, 26, 23); L(21, 18, 26, 18);
        break;
    case UI_NUMPAD:
        B(12, 9, 24, 31, 4, false);
        for (int row = 0; row < 3; ++row)
            for (int col = 0; col < 3; ++col) B(16 + col*7, 14 + row*7, 4, 4, 1, true);
        B(23, 35, 4, 2, 1, true);
        break;
    case UI_KEYBOARD:
        B(7, 14, 34, 23, 4, false);
        for (int row = 0; row < 2; ++row)
            for (int col = 0; col < 5; ++col) B(11 + col*6, 19 + row*6, 3, 3, 1, true);
        L(18, 32, 30, 32);
        break;
    case UI_PC_MEDIA:
        B(10, 20, 7, 10, 1, true);
        L(17, 20, 24, 14); L(24, 14, 24, 36); L(24, 36, 17, 30);
        L(29, 19, 32, 24); L(32, 24, 29, 30);
        L(34, 14, 39, 24); L(39, 24, 34, 36);
        break;
    default:
        B(10, 13, 28, 22, 3, false);
        L(17, 39, 31, 39);
        L(24, 35, 24, 39);
        break;
    }
#undef L
#undef B
}
#else
#include "app_ui_launcher_masks.inc"
static void app_icon_draw(lv_event_t *event)
{
    unsigned id = (unsigned)(uintptr_t)lv_event_get_user_data(event);
    lv_obj_t *obj = lv_event_get_target(event);
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(event);
    lv_area_t r;
    lv_draw_rect_dsc_t bg;
    lv_draw_img_dsc_t glyph;
    lv_obj_get_coords(obj, &r);
    r.x1 += (lv_obj_get_width(obj) - 48) / 2;
    r.y1 += 2;
    r.x2 = r.x1 + 47; r.y2 = r.y1 + 47;
    if (r.x2 < ctx->clip_area->x1 || r.x1 > ctx->clip_area->x2 ||
        r.y2 < ctx->clip_area->y1 || r.y1 > ctx->clip_area->y2)
        return; /* 当前小条带只覆盖标题时，连背景/图案描述符也无需创建。 */
    lv_draw_rect_dsc_init(&bg);
    bg.bg_color = lv_color_hex(s_apps[id - 1].color);
    bg.radius = 13; bg.bg_opa = LV_OPA_COVER;
    lv_draw_rect(ctx, &bg, &r); /* 圆角仍透明叠在按钮上，保留焦点高亮边角。 */
    lv_draw_img_dsc_init(&glyph);
    glyph.recolor = lv_color_white();
    lv_draw_img_decoded(ctx, &glyph, &r, s_launcher_alpha[id - 1], LV_IMG_CF_ALPHA_8BIT);
    /* 直接混合静态Flash覆盖率：不分配图像缓存，也不读SD或重复描线。 */
}
#endif
static bool s_music_in_library, s_music_remount;
static void app_ui_save_home_position(void)
{
    if (s_current == UI_HOME && s_body && s_home_layout_landscape == s_landscape)
    {
        lv_coord_t y = lv_obj_get_scroll_y(s_body); /* 只保存首页，应用内部滚动不覆盖它。 */
        lv_coord_t max_y = y + lv_obj_get_scroll_bottom(s_body);
        if (max_y < 0) max_y = 0;
        if (y < 0) y = 0; /* 弹性拖出边缘只是瞬态，返回时不能留下空白间隙。 */
        if (y > max_y) y = max_y;
        s_home_scroll_y[s_home_layout_landscape ? 1 : 0] = y;
    }
}
lv_obj_t *app_ui_content_parent(void)
{
    return s_body ? s_body : lv_scr_act();
}
void app_ui_request_home(void)
{
    s_pending = UI_HOME;
    s_navigation_pending = true;
}
void app_ui_request_back(void)
{
    if (s_current == UI_MUSIC && (s_music_in_library || s_music_in_lyrics))
    {
        s_music_in_library = s_music_in_lyrics = false;
        s_music_remount = true;
        return;
    }
    /* A reader opened from a note is a nested view; its close must preserve the editor. */
    if (s_current == UI_NOTES && s_body && lv_obj_get_child_cnt(s_body) > 1U)
    {
        app_ui_reader_close();
        return;
    }
    app_ui_request_home();
}
static void nav_back(lv_event_t *e)
{
    (void)e;
    app_ui_request_back();
}
static void nav_open(lv_event_t *e)
{
    s_pending = (app_ui_page_t)(uintptr_t)lv_event_get_user_data(e);
    s_navigation_pending = true;
}
static lv_obj_t *shell_button(lv_obj_t *parent, const char *text, lv_event_cb_t cb, uintptr_t arg)
{
    lv_obj_t *b = lv_btn_create(parent), *l = lv_label_create(b);
    lv_obj_set_width(b, LV_PCT(100));
    lv_obj_set_width(l, LV_PCT(100));
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(l, text);
    lv_obj_center(l);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, (void *)arg);
    return b;
}
static void app_ui_mount_home(void)
{
    unsigned i;
    lv_obj_t *grid;
    lv_obj_set_flex_flow(s_body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(s_body, 12, 0);
    s_clock_label = lv_label_create(s_body);
    lv_label_set_text(s_clock_label, "LORA  /  POCKET APPS");
    lv_obj_set_style_text_color(s_clock_label, lv_color_hex(UI_MUTED), 0);
    grid = lv_obj_create(s_body);
    lv_obj_set_size(grid, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_pad_all(grid, 0, 0);
    lv_obj_set_style_pad_column(grid, 8, 0);
    lv_obj_set_style_pad_row(grid, 9, 0);
    lv_obj_set_style_border_width(grid, 0, 0);
    lv_obj_set_style_bg_opa(grid, LV_OPA_TRANSP, 0);
    lv_obj_set_flex_flow(grid, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_clear_flag(grid, LV_OBJ_FLAG_SCROLLABLE);
    for (i = 1; i < UI_APP_COUNT; ++i)
    {
        lv_obj_t *b = lv_btn_create(grid), *l = lv_label_create(b);
        lv_obj_remove_style_all(b);
        lv_obj_set_size(b, s_landscape ? 66 : 66, 76);
        lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_radius(b, 14, 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(UI_RAISED), LV_STATE_FOCUSED);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, LV_STATE_FOCUSED);
        lv_obj_add_event_cb(b, app_icon_draw, LV_EVENT_DRAW_MAIN, (void *)(uintptr_t)i);
        lv_obj_add_event_cb(b, nav_open, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
        lv_obj_set_style_text_color(l, lv_color_hex(UI_TEXT), 0);
        lv_label_set_text(l, s_apps[i - 1].name);
        lv_obj_align(l, LV_ALIGN_BOTTOM_MID, 0, -2);
        if (i == s_selected_app + 1)
            lv_obj_add_state(b, LV_STATE_FOCUSED);
    }
}
/* Music view shares this UI owner and is mounted on demand. / 音乐视图按需创建。 */
#include "app_ui_music.inc"
static void app_ui_unmount(void)
{
    tab_changed(NULL);
    app_ui_media_close();
    app_ui_reader_close();
    app_ui_life_close();
    app_ui_personal_close();
    app_ui_monitor_close();
    app_ui_desktop_close();
    app_ui_links_close();
    app_ui_tools_close();
    app_ui_hid_close();
    app_ui_measure_close();
    app_ui_update_close();
    lyrics_step(false);
    music_view_reset();
    s_brightness_slider = s_brightness_label = s_clock_label = s_audio_label = s_audio_timer = s_audio_mode = s_volume_slider =
        s_auto_rotate = s_idle_mode = NULL;
    if (s_page)
        lv_obj_del(s_page);
    s_page = s_body = s_header = s_page_title = s_status_label = NULL;
}
static void app_ui_settings_create(void)
{
    s_brightness_label = lv_label_create(s_body);
    lv_label_set_text(s_brightness_label, "屏幕亮度");
    s_brightness_slider = lv_slider_create(s_body);
    lv_obj_set_width(s_brightness_slider, LV_PCT(94));
    lv_slider_set_range(s_brightness_slider, 5, 100);
    lv_obj_add_event_cb(s_brightness_slider, app_ui_brightness, LV_EVENT_VALUE_CHANGED, NULL);
    shell_button(s_body, "旋转屏幕", app_ui_rotate, 0);
    s_auto_rotate = lv_checkbox_create(s_body);
    lv_checkbox_set_text(s_auto_rotate, "自动旋转");
    lv_obj_add_event_cb(s_auto_rotate, auto_rotate_changed, LV_EVENT_VALUE_CHANGED, NULL);
    s_idle_mode = lv_dropdown_create(s_body);
    lv_obj_set_width(s_idle_mode, LV_PCT(100));
    lv_dropdown_set_options(s_idle_mode, "空闲: AOD\n空闲: STOP");
    lv_obj_add_event_cb(s_idle_mode, idle_mode_changed, LV_EVENT_VALUE_CHANGED, NULL);
    shell_button(s_body, "进入 AOD", power_action, APP_POWER_AOD);
    shell_button(s_body, "进入 STOP", power_action, APP_POWER_STOP);
    {
        lv_obj_t *hint = lv_label_create(s_body);
        lv_obj_set_width(hint, LV_PCT(94));
        lv_obj_set_style_text_color(hint, lv_color_hex(UI_MUTED), 0);
        lv_label_set_text(hint, "STOP: 短按 SW1 唤醒\nUSB 连接时保持连接，关闭屏幕");
    }
    {
        app_settings_snapshot_t v;
        if (app_settings_read(&v))
        {
            app_ui_restore_brightness(v.value.brightness);
            lv_dropdown_set_selected(s_idle_mode, v.value.idle_mode - 1U);
            if (v.value.auto_rotate)
                lv_obj_add_state(s_auto_rotate, LV_STATE_CHECKED);
        }
    }
}
static void app_ui_navigate(app_ui_page_t page)
{
    if (page >= UI_APP_COUNT)
        return;
    if (!app_ui_personal_can_close())
    {
        app_ui_personal_back();
        return;
    }
    app_ui_save_home_position(); /* 在删除首页对象前采样；旋转已提前保存旧方向。 */
    app_ui_unmount();
    s_current = page;
    s_page = lv_obj_create(lv_scr_act());
    lv_obj_remove_style_all(s_page);
    lv_obj_set_size(s_page, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_flow(s_page, LV_FLEX_FLOW_COLUMN);
    lv_obj_clear_flag(s_page, LV_OBJ_FLAG_SCROLLABLE);
    s_header = lv_obj_create(s_page);
    lv_obj_set_size(s_header, LV_PCT(100), 48);
    lv_obj_set_style_pad_all(s_header, 0, 0);
    lv_obj_set_style_border_width(s_header, 0, 0);
    lv_obj_set_style_radius(s_header, 0, 0);
    lv_obj_set_style_bg_opa(s_header, LV_OPA_TRANSP, 0);
    lv_obj_clear_flag(s_header, LV_OBJ_FLAG_SCROLLABLE);
    if (page)
    {
        lv_obj_t *b = lv_btn_create(s_header), *l = lv_label_create(b);
        lv_obj_set_size(b, 62, 38);
        lv_obj_set_style_pad_all(b, 0, 0);
        lv_obj_align(b, LV_ALIGN_LEFT_MID, 4, 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_TRANSP, 0);
        lv_obj_set_style_text_color(b, lv_color_hex(UI_ACCENT), 0);
        lv_label_set_text(l, LV_SYMBOL_LEFT " 返回");
        lv_obj_center(l);
        lv_obj_add_event_cb(b, nav_back, LV_EVENT_CLICKED, NULL);
    }
    s_page_title = lv_label_create(s_header);
    lv_label_set_text(s_page_title, page ? s_apps[page - 1].name : "应用");
    lv_obj_align(s_page_title, page ? LV_ALIGN_CENTER : LV_ALIGN_LEFT_MID, page ? 0 : 16, 0);
    s_body = lv_obj_create(s_page);
    lv_obj_set_width(s_body, LV_PCT(100));
    lv_obj_set_flex_grow(s_body, 1);
    lv_obj_set_style_pad_all(s_body, 12, 0);
    lv_obj_set_style_pad_row(s_body, 12, 0);
    lv_obj_set_style_border_width(s_body, 0, 0);
    lv_obj_set_style_radius(s_body, 0, 0);
    lv_obj_set_style_bg_opa(s_body, LV_OPA_TRANSP, 0);
    lv_obj_set_flex_flow(s_body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(s_body, LV_DIR_VER);
    s_status_label = lv_label_create(s_page);
    lv_obj_set_size(s_status_label, LV_PCT(100), 18);
    lv_label_set_long_mode(s_status_label, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_color(s_status_label, lv_color_hex(UI_MUTED), 0);
    lv_obj_set_style_text_align(s_status_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(s_status_label, "SD / USB");
    switch (page)
    {
    case UI_HOME:
        app_ui_mount_home();
        break;
    case UI_MUSIC:
        lv_obj_add_flag(s_status_label, LV_OBJ_FLAG_HIDDEN);
        music_create();
        break;
    case UI_PHOTOS:
        app_ui_media_open();
        break;
    case UI_READER:
        app_ui_reader_open();
        break;
    case UI_WIFI:
        app_ui_links_create_mode(s_body, 0);
        break;
    case UI_RADIO:
        app_ui_links_create_mode(s_body, 1);
        break;
    case UI_AI:
        app_ui_links_create_mode(s_body, 2);
        break;
    case UI_WEATHER:
        app_ui_links_create_mode(s_body, 3);
        break;
    case UI_WEB:
        app_ui_links_create_mode(s_body, 4);
        break;
    case UI_USB:
        app_ui_hid_create_mode(s_body, APP_UI_REMOTE_SD);
        break;
    case UI_TOUCHPAD:
    case UI_NUMPAD:
    case UI_KEYBOARD:
    case UI_PC_MEDIA:
        lv_obj_add_flag(s_status_label, LV_OBJ_FLAG_HIDDEN); /* 独立HID页把底栏空间让给操作区。 */
        lv_obj_set_style_pad_all(s_body, 4, 0);
        lv_obj_set_style_pad_row(s_body, 4, 0);
        lv_obj_clear_flag(s_body, LV_OBJ_FLAG_SCROLLABLE);
        app_ui_hid_create_mode(s_body, (app_ui_remote_mode_t)(APP_UI_REMOTE_PAD + page - UI_TOUCHPAD));
        break;
    case UI_CALCULATOR:
        lv_obj_add_flag(s_status_label,LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_height(s_header,32);
        lv_obj_set_height(lv_obj_get_child(s_header,0),30);
        lv_obj_set_style_text_color(s_header,lv_color_hex(0xCCCCCF),0);
        lv_obj_set_style_bg_color(s_page,lv_color_black(),0);
        lv_obj_set_style_bg_opa(s_page,LV_OPA_COVER,0);
        lv_obj_set_style_pad_all(s_body,0,0);
        lv_obj_clear_flag(s_body,LV_OBJ_FLAG_SCROLLABLE);
        app_ui_tools_create_mode(s_body, 0);
        break;
    case UI_STOPWATCH:
        app_ui_tools_create_mode(s_body, 1);
        break;
    case UI_DIGIT:
        lv_obj_add_flag(s_status_label,LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_pad_all(s_body,4,0);
        lv_obj_clear_flag(s_body,LV_OBJ_FLAG_SCROLLABLE);
        app_ui_tools_create_mode(s_body, 2);
        break;
    case UI_NOTES:
        app_ui_life_open();
        break;
    case UI_PERSONAL:
        app_ui_personal_open();
        break;
    case UI_DESKTOP:
        app_ui_desktop_open(0);
        break;
    case UI_GAME:
        lv_obj_add_flag(s_status_label, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_height(s_header, 36);
        lv_obj_set_height(lv_obj_get_child(s_header, 0), 34);
        lv_obj_set_style_pad_all(s_body, 4, 0);
        lv_obj_clear_flag(s_body, LV_OBJ_FLAG_SCROLLABLE);
        app_ui_desktop_open(1);
        break;
    case UI_MEASURE:
        app_ui_measure_create(s_body);
        lv_obj_add_flag(s_status_label, LV_OBJ_FLAG_HIDDEN); /* 将横屏高度留给波形与采集键。 */
        break;
    case UI_UPDATE:
        app_ui_update_create(s_body);
        break;
    case UI_DIAGNOSTICS:
        app_ui_monitor_open(1);
        break;
    case UI_LEVEL:
        app_ui_monitor_open(2);
        break;
    case UI_WAVEFORM:
        app_ui_monitor_open(0);
        break;
    case UI_SETTINGS:
        app_ui_settings_create();
        break;
    case UI_RECORDER:
        s_audio_label = lv_label_create(s_body);
        lv_obj_set_width(s_audio_label, LV_PCT(100));
        lv_label_set_text(s_audio_label, "录音就绪");
        s_audio_timer = lv_label_create(s_body); /* 独立窄区域计时，每秒变化一次，按钮与触摸处理照常。 */
        lv_obj_set_width(s_audio_timer, 64);
        lv_label_set_text(s_audio_timer, "00:00");
        lv_obj_add_flag(s_audio_timer, LV_OBJ_FLAG_HIDDEN); /* 非录音状态不占布局空间。 */
        shell_button(s_body, "录音 / 停止", app_ui_audio, 0);
        shell_button(s_body, "语音备忘录", app_ui_voice, 0);
        { /* 并排选择不额外挤占一整行，保留播放和音量区域。 */
            lv_obj_t *row=lv_obj_create(s_body), *play;
            lv_obj_set_size(row,LV_PCT(100),42); /* 固定行高，纵横屏都参与正常布局。 */
            lv_obj_set_style_pad_all(row,0,0); lv_obj_set_style_border_width(row,0,0);
            lv_obj_set_style_bg_opa(row,LV_OPA_TRANSP,0); lv_obj_set_style_pad_column(row,6,0);
            lv_obj_clear_flag(row,LV_OBJ_FLAG_SCROLLABLE); lv_obj_set_flex_flow(row,LV_FLEX_FLOW_ROW);
            play=shell_button(row,"播放上次录音",app_ui_play,0); lv_obj_set_size(play,LV_PCT(67),40);
            s_audio_mode=shell_button(row,app_audio_denoise_enabled()?"减噪":"原声",app_ui_audio_mode,0);
            lv_obj_set_size(s_audio_mode,LV_PCT(30),40); /* 短标签可直接点击，无需进入更多菜单。 */
        }
        s_volume_slider = lv_slider_create(s_body);
        lv_obj_set_width(s_volume_slider, LV_PCT(94));
        lv_slider_set_range(s_volume_slider, 0, 100);
        lv_obj_add_event_cb(s_volume_slider, app_ui_volume, LV_EVENT_VALUE_CHANGED, NULL);
        break;
    default:
        break;
    }
    s_settings_revision = UINT32_MAX;
    lv_obj_update_layout(s_page);
    if (page == UI_HOME)
    {
        s_home_layout_landscape = s_landscape;
        /* 新布局尺寸已确定，再恢复并裁剪；无滚动动画，不先显示顶部再跳转。 */
        lv_obj_scroll_by_bounded(s_body, 0, -s_home_scroll_y[s_landscape ? 1 : 0], LV_ANIM_OFF);
    }
}
static void app_ui_navigation_poll(void)
{
    if (s_navigation_pending)
    {
        app_ui_page_t page = s_pending;
        s_navigation_pending = false;
        app_ui_navigate(page);
    }
    music_poll();
    if (s_page)
    {
        unsigned i;
        lv_obj_t *keyboard = NULL;
        for (i = 0; i < lv_obj_get_child_cnt(lv_layer_top()); ++i)
        {
            lv_obj_t *child = lv_obj_get_child(lv_layer_top(), i);
            if (lv_obj_check_type(child, &lv_keyboard_class) &&
                !lv_obj_has_flag(child, LV_OBJ_FLAG_HIDDEN))
                keyboard = child;
        }
        if (keyboard)
        {
            lv_coord_t height = s_landscape ? 112 : 140;
            if (lv_obj_get_height(keyboard) != height)
                lv_obj_set_height(keyboard, height);
            if (lv_obj_get_height(s_page) != lv_disp_get_ver_res(NULL) - height)
                lv_obj_set_height(s_page, lv_disp_get_ver_res(NULL) - height);
            if (!lv_obj_has_flag(s_status_label, LV_OBJ_FLAG_HIDDEN))
                lv_obj_add_flag(s_status_label, LV_OBJ_FLAG_HIDDEN);
        }
        else
        {
            if (lv_obj_get_height(s_page) != lv_disp_get_ver_res(NULL))
                lv_obj_set_height(s_page, LV_PCT(100));
            if (s_current != UI_MUSIC && s_current != UI_DIGIT && s_current != UI_CALCULATOR && s_current != UI_GAME && s_current != UI_MEASURE && (s_current < UI_TOUCHPAD || s_current > UI_PC_MEDIA) &&
                lv_obj_has_flag(s_status_label, LV_OBJ_FLAG_HIDDEN))
                lv_obj_clear_flag(s_status_label, LV_OBJ_FLAG_HIDDEN);
        }
    }
    /* Legacy close controls delete their root; finish navigation on the UI loop. */
    if (s_current != UI_HOME && s_body && lv_obj_get_child_cnt(s_body) == 0 && !active_overlay())
        app_ui_request_home();
}
static void app_ui_create(void)
{
    lv_obj_t *screen = lv_scr_act();
    lv_theme_t *base = lv_theme_default_init(NULL, lv_color_hex(UI_PRIMARY),
        lv_color_hex(0x416E9E), true, app_font_ui());
    s_product_theme = *base;
    lv_style_init(&s_flat_button);
    lv_style_set_shadow_width(&s_flat_button, 0);
    lv_style_set_radius(&s_flat_button, 8);
    lv_style_set_bg_color(&s_flat_button, lv_color_hex(UI_SURFACE));
    lv_style_set_pad_ver(&s_flat_button, 10);
    lv_style_set_text_color(&s_flat_button, lv_color_hex(UI_TEXT));
    lv_theme_set_parent(&s_product_theme, base);
    lv_theme_set_apply_cb(&s_product_theme, product_theme_apply);
    lv_disp_set_theme(NULL, &s_product_theme);
    lv_obj_set_style_text_font(screen, app_font_ui(), 0);
    lv_obj_set_style_bg_color(screen, lv_color_hex(UI_BG), 0);
    lv_obj_set_style_text_color(screen, lv_color_hex(UI_TEXT), 0);
    lv_obj_set_style_pad_all(screen, 0, 0);
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    app_ui_navigate(UI_HOME);
}
