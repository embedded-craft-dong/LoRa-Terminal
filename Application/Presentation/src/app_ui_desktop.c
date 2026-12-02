/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Presentation/src/app_ui_desktop.c
 * ZH: LVGL主界面与显示任务。所有控件由UI任务拥有；页面轮询不能越过服务直接控制底层。
 * EN: LVGL main view and display task.
 * 上下文 / Context: 由UI任务创建/修改LVGL对象；异步服务返回快照。 / The UI task owns LVGL objects; asynchronous services return snapshots.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_ui_palette.h"
#include "app_ui_desktop.h"
#include "app_ui_shell.h"
#include "app_ui_tools.h"
#include "app_clock.h"
#include "app_sensors.h"
#include "app_platform.h"
#include "app_life.h"
#include "app_feedback.h"
#include "app_audio.h"
#include "app_companion.h"
#include "app_personal.h"
#include "app_runtime.h"
#include "tilt_game.h"
#include <stdio.h>
#include <string.h>
static lv_obj_t *s_root, *s_clock, *s_info, *s_board, *s_ball, *s_goal, *s_wall[2];
static unsigned s_mode, s_affection;
static lv_obj_t *s_cards[4], *s_slot_choice, *s_kind_choice;
static uint32_t s_last, s_pet_at;
static TiltGame s_game;
static int s_nudge_x, s_nudge_y;
#include "app_ui_pet.inc"
static lv_obj_t *s_focus_time, *s_focus_choice, *s_focus_controls;
static unsigned s_focus_minutes = 25;
static bool s_focus_stopped;
static bool s_desktop_landscape;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 seconds；具体数据流见下面的调用和返回分支。
 * EN: Helper seconds in LVGL main view and display task; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 * 阅读下游调用 / Follow calls: app_clock_read, LifeCore_Time
 */
static uint32_t seconds(void)
{
    app_datetime_t t;
    if (!app_clock_read(&t))
        return 0;
    return LifeCore_Time(t.year, t.month, t.day, t.hour, t.minute, t.second);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：关闭/释放（app_ui_desktop_close）。
 * EN: LVGL main view and display task: close/release (app_ui_desktop_close).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_obj_del
 */
void app_ui_desktop_close(void)
{
    if (s_root)
        lv_obj_del(s_root);
    if (s_pet_decoded) lv_mem_free(s_pet_decoded);
    s_pet_decoded = NULL;
    s_root = NULL;
    s_pet = s_focus_time = s_focus_choice = s_focus_controls = NULL;
    s_nudge_x = s_nudge_y = 0;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：分派用户操作（action）。
 * EN: LVGL main view and display task: dispatch a user action (action).
 * 参数 / Parameters: lv_event_t *e
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_event_get_user_data, seconds, app_ui_desktop_close, app_platform_time_ms, app_life_dnd, app_feedback_pulse, app_life_loaded, lv_label_set_text, app_life_note, app_life_focus ...
 */
static void action(lv_event_t *e)
{
    unsigned id = (unsigned)(uintptr_t)lv_event_get_user_data(e), i;
    LifeNote n;
    uint32_t now = seconds();
    if (id == 0)
    {
        app_ui_desktop_close();
        return;
    }
    if (id == 1)
    {
        s_pet_human = !s_pet_human;
        if (s_pet_human && !app_life_dnd())
            (void)app_audio_pet_greeting(); /* 仅点击变成人时请求；忙碌则跳过，动画照常。 */
        s_pet_at = app_platform_time_ms();
        s_pet_tick = s_pet_at;
        if (s_pet) lv_obj_invalidate(s_pet);
        if (s_affection < 999)
            ++s_affection;
        if (!app_life_dnd())
            app_feedback_pulse(30);
    }
    else if (id == 2 || id == 3)
    {
        app_storage_snapshot_t sd;
        app_runtime_storage_read(&sd);
        if (!now || !app_life_loaded() || sd.state != APP_STORAGE_READY)
        {
            lv_label_set_text(s_info, now ? "等待SD卡" : "请设置时间");
            return;
        }
        for (i = 0; i < LIFE_NOTES; ++i)
            if (app_life_note(i, &n) && n.used && n.kind == 2 && !n.fired)
                return; /* 专注/休息互斥；连点也不能堆出多个到时提醒。 */
        for (i = 0; i < LIFE_NOTES; ++i)
            if (app_life_note(i, &n) && (!n.used || (n.kind == 2 && n.fired)))
                break;
        if (i == LIFE_NOTES)
        {
            lv_label_set_text(s_info, "笔记已满");
            return;
        }
        if (app_life_focus(i, id == 2 ? s_focus_minutes : 5, now))
            s_focus_stopped = false;
    }
    else if (id == 4)
    {
        for (i = 0; i < LIFE_NOTES; ++i)
            if (app_life_note(i, &n) && n.used && n.kind == 2)
                app_life_delete(i);
        s_focus_stopped = true;
    }
    else if (id == 5)
    {
        Tilt_Reset(&s_game);
        s_nudge_x = s_nudge_y = 0;
        s_last = app_platform_time_ms() - 40U;
        app_ui_desktop_poll();
    }
    if (id >= 2 && id <= 4) {s_last = app_platform_time_ms()-1000U;app_ui_desktop_poll();}
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：创建操作按钮（button）。
 * EN: LVGL main view and display task: create an action button (button).
 * 参数 / Parameters: lv_obj_t *p, const char *t, unsigned id
 * 返回类型 / Return type: lv_obj_t *
 * 阅读下游调用 / Follow calls: lv_btn_create, lv_label_create, lv_label_set_text, lv_obj_set_width, LV_PCT, lv_obj_add_event_cb
 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 shape；具体数据流见下面的调用和返回分支。
 * EN: Helper shape in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_obj_t *p, uint32_t color
 * 返回类型 / Return type: lv_obj_t *
 * 阅读下游调用 / Follow calls: lv_obj_create, lv_obj_clear_flag, lv_obj_set_style_bg_color, lv_color_hex, lv_obj_set_style_border_width, lv_obj_set_style_pad_all
 */
static lv_obj_t *shape(lv_obj_t *p, uint32_t color)
{
    lv_obj_t *o = lv_obj_create(p);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(o, lv_color_hex(color), 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_pad_all(o, 0, 0);
    return o;
}
static void game_direction(lv_event_t *e)
{
    unsigned id = (unsigned)(uintptr_t)lv_event_get_user_data(e);
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED)
    {
        s_nudge_x = id == 10 ? -3500 : id == 11 ? 3500 : 0;
        s_nudge_y = id == 12 ? -3500 : id == 13 ? 3500 : 0;
        s_game.vx = s_game.vy = 0; /* 按键立即接管方向，避免旧惯性使首帧反向。 */
        s_last = app_platform_time_ms() - 40U;
        app_ui_desktop_poll(); /* 短点也移动一步；长按由40ms轮询连续推进。 */
    }
    else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST)
    {
        s_nudge_x = s_nudge_y = 0;
        s_game.vx = s_game.vy = 0; /* 松手或滑出按键即释放，随后恢复倾斜输入。 */
    }
}
static lv_obj_t *game_button(const char *text, unsigned id, int x, int y, int w, int h)
{
    lv_obj_t *b = lv_btn_create(s_root), *l = lv_label_create(b);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
    lv_obj_set_style_pad_all(b, 0, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_radius(b, 10, 0);
    lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLL_ON_FOCUS | LV_OBJ_FLAG_PRESS_LOCK);
    lv_label_set_text(l, text);
    lv_obj_center(l);
    lv_obj_add_event_cb(b, id == 5 ? action : game_direction,
                       id == 5 ? LV_EVENT_CLICKED : LV_EVENT_ALL, (void *)(uintptr_t)id);
    return b;
}
static void game_create(void)
{
    int w, h, size, bx, by, cx, cy, key_w;
    bool landscape = lv_disp_get_hor_res(NULL) > lv_disp_get_ver_res(NULL);
    lv_obj_set_layout(s_root, 0);
    lv_obj_clear_flag(s_root, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_update_layout(s_root); /* 父页隐藏底栏后再量实际内容区，不使用过期尺寸。 */
    w = lv_obj_get_content_width(s_root); h = lv_obj_get_content_height(s_root);
    size = landscape ? w - 128 : h - 92;
    if (size > h) size = h;
    if (size > w) size = w;
    bx = landscape ? 0 : (w - size) / 2;
    by = landscape ? (h - size) / 2 : 0;
    cx = landscape ? size + 4 : 0;
    cy = h - 84;
    key_w = ((w - cx) - 8) / 3;
    s_board = shape(s_root, 0x243448);
    lv_obj_set_pos(s_board, bx, by);
    lv_obj_set_size(s_board, size, size);
    lv_obj_set_style_radius(s_board, 0, 0);
    s_goal = shape(s_board, 0x29B889);
    s_wall[0] = shape(s_board, 0xC4D2E8);
    s_wall[1] = shape(s_board, 0xC4D2E8);
    s_ball = shape(s_board, 0xF5AE42);
    lv_obj_set_style_radius(s_ball, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_pos(s_goal, size * 850 / 1000, size * 850 / 1000);
    lv_obj_set_size(s_goal, size - size * 850 / 1000, size - size * 850 / 1000);
    lv_obj_set_pos(s_wall[0], 0, size * 330 / 1000);
    lv_obj_set_size(s_wall[0], size * 650 / 1000, size * 20 / 1000);
    lv_obj_set_pos(s_wall[1], size * 350 / 1000, size * 650 / 1000);
    lv_obj_set_size(s_wall[1], size - size * 350 / 1000, size * 20 / 1000);
    lv_obj_set_size(s_ball, (size * 70 + 999) / 1000, (size * 70 + 999) / 1000);
    /* 倒T方向区：上在下的正上方，左右分列两侧；场地不与按键重叠。 */
    game_button(LV_SYMBOL_UP, 12, cx + key_w + 4, cy, key_w, 40);
    game_button(LV_SYMBOL_LEFT, 10, cx, cy + 44, key_w, 40);
    game_button(LV_SYMBOL_DOWN, 13, cx + key_w + 4, cy + 44, key_w, 40);
    game_button(LV_SYMBOL_RIGHT, 11, cx + 2 * (key_w + 4), cy + 44, key_w, 40);
    game_button("重来", 5, landscape ? cx : cx + 2 * (key_w + 4),
                landscape ? 48 : cy, landscape ? w - cx : key_w, 36);
    lv_obj_set_pos(s_info, cx, landscape ? 12 : cy + 10);
    lv_obj_set_size(s_info, landscape ? w - cx : key_w, 32);
    lv_obj_set_style_text_align(s_info, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(s_info, LV_LABEL_LONG_CLIP);
    lv_obj_update_layout(s_root); /* 第一次画小球也使用最终场地尺寸，避免首帧位置跳动。 */
    Tilt_Reset(&s_game);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 card_select；具体数据流见下面的调用和返回分支。
 * EN: Helper card_select in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_event_t *e
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_dropdown_set_selected, app_life_card, lv_disp_get_hor_res, lv_disp_get_ver_res, lv_dropdown_get_selected
 */
static void card_select(lv_event_t *e)
{
    (void)e;
    lv_dropdown_set_selected(s_kind_choice,
                             app_life_card(lv_disp_get_hor_res(NULL) > lv_disp_get_ver_res(NULL),
                                           lv_dropdown_get_selected(s_slot_choice)));
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：保存（card_save）。
 * EN: LVGL main view and display task: save (card_save).
 * 参数 / Parameters: lv_event_t *e
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_label_set_text, app_life_set_card, lv_disp_get_hor_res, lv_disp_get_ver_res, lv_dropdown_get_selected
 */
static void card_save(lv_event_t *e)
{
    (void)e;
    lv_label_set_text(s_info,
                      app_life_set_card(lv_disp_get_hor_res(NULL) > lv_disp_get_ver_res(NULL),
                                        lv_dropdown_get_selected(s_slot_choice),
                                        lv_dropdown_get_selected(s_kind_choice))
                          ? "Layout saved for current orientation"
                          : "Insert SD and wait for notebook loading");
}
#include "app_ui_focus.inc"
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：打开（open）。
 * EN: LVGL main view and display task: open (open).
 * 参数 / Parameters: lv_event_t *e
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_event_get_user_data, lv_obj_create, lv_scr_act, lv_obj_set_size, LV_PCT, lv_obj_set_pos, lv_obj_add_flag, lv_obj_set_style_bg_color, lv_color_hex, lv_obj_set_style_text_color ...
 */
void app_ui_desktop_open(unsigned mode)
{
    if (s_root)
        return;
    s_mode = mode;
    s_desktop_landscape = lv_disp_get_hor_res(NULL) > lv_disp_get_ver_res(NULL);
    s_root = lv_obj_create(app_ui_content_parent());
    lv_obj_set_size(s_root, LV_PCT(100), LV_PCT(100));
    lv_obj_set_pos(s_root, 0, 0);
    lv_obj_add_flag(s_root, LV_OBJ_FLAG_FLOATING);
    lv_obj_set_style_border_width(s_root, 0, 0);
    lv_obj_set_style_radius(s_root, 0, 0);
    lv_obj_set_style_pad_all(s_root, 0, 0);
    lv_obj_set_style_bg_opa(s_root, LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_color(s_root, lv_color_hex(UI_BG), 0);
    lv_obj_set_style_text_color(s_root, lv_color_hex(UI_TEXT), 0);
    lv_obj_set_flex_flow(s_root, LV_FLEX_FLOW_COLUMN);
    s_clock = NULL;
    if (!s_mode)
    {
        s_clock = lv_label_create(s_root);
        lv_obj_set_width(s_clock, LV_PCT(100));
    }
    s_info = lv_label_create(s_root);
    lv_obj_set_width(s_info, LV_PCT(100));
    lv_label_set_text(s_info, s_mode ? "倾斜或使用方向键，到达绿色目标。"
                                     : "时钟、专注与随身伙伴");
    if (s_mode)
    {
        game_create();
    }
    else
    {
        unsigned i;
        lv_obj_t *b, *l;
        focus_create();
        for (i = 0; i < 4; i++)
        {
            s_cards[i] = lv_label_create(s_root);
            lv_obj_set_width(s_cards[i], LV_PCT(100));
            lv_obj_set_style_bg_color(s_cards[i], lv_color_hex(UI_SURFACE), 0);
            lv_obj_set_style_bg_opa(s_cards[i], LV_OPA_COVER, 0);
            lv_obj_set_style_radius(s_cards[i], 8, 0);
            lv_obj_set_style_pad_all(s_cards[i], 8, 0);
        }
        s_slot_choice = lv_dropdown_create(s_root);
        lv_dropdown_set_options(s_slot_choice, "Card 1\nCard 2\nCard 3\nCard 4");
        s_kind_choice = lv_dropdown_create(s_root);
        lv_dropdown_set_options(s_kind_choice, "Clock\nFocus\nPet\nTasks\nPC status\nBattery");
        lv_obj_add_event_cb(s_slot_choice, card_select, LV_EVENT_VALUE_CHANGED, NULL);
        card_select(NULL);
        b = lv_btn_create(s_root);
        l = lv_label_create(b);
        lv_label_set_text(l, "保存当前方向卡片");
        lv_obj_add_event_cb(b, card_save, LV_EVENT_CLICKED, NULL);
    }
    s_last = app_platform_time_ms() - 1000U;
    app_ui_desktop_poll();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 app_ui_desktop_create；具体数据流见下面的调用和返回分支。
 * EN: Helper app_ui_desktop_create in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_obj_t *p
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_btn_create, lv_label_create, lv_label_set_text, lv_obj_add_event_cb
 */
static void open(lv_event_t *e) { app_ui_desktop_open((unsigned)(uintptr_t)lv_event_get_user_data(e)); }
void app_ui_desktop_create(lv_obj_t *p)
{
    unsigned i;
    for (i = 0; i < 2; ++i)
    {
        lv_obj_t *b = lv_btn_create(p), *l = lv_label_create(b);
        lv_label_set_text(l, i ? "Tilt maze" : "Desktop / focus / pet");
        lv_obj_add_event_cb(b, open, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：轮询推进（app_ui_desktop_poll）。
 * EN: LVGL main view and display task: poll/advance (app_ui_desktop_poll).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_platform_time_ms, seconds, app_clock_read, lv_label_set_text_fmt, lv_label_set_text, app_sensors_read, lv_disp_get_hor_res, lv_disp_get_ver_res, Tilt_Step, lv_obj_set_pos ...
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
void app_ui_desktop_poll(void)
{
    uint32_t tick = app_platform_time_ms(), now = seconds();
    app_datetime_t t;
    app_sensor_snapshot_t sensors;
    LifeNote n;
    unsigned i;
    uint32_t due = 0;
    if (!s_root) return;
    if(s_desktop_landscape != (lv_disp_get_hor_res(NULL)>lv_disp_get_ver_res(NULL))) {
        TiltGame game=s_game;unsigned mode=s_mode;
        app_ui_desktop_close();app_ui_desktop_open(mode);
        if(mode){s_game=game;s_game.vx=s_game.vy=0;s_last=tick-40U;app_ui_desktop_poll();}
        return; /* 横竖屏只重建布局：专注截止时间在服务层，小球位置单独保留。 */
    }
    if (!s_mode) pet_poll(tick); /* 动画独立于500ms文字轮询；离开页面后对象已释放。 */
    if ((uint32_t)(tick - s_last) < (s_mode ? 40U : 500U))
        return;
    if (s_clock && app_clock_read(&t))
        lv_label_set_text_fmt(s_clock, "%04u-%02u-%02u   %02u:%02u:%02u", t.year, t.month, t.day,
                              t.hour, t.minute, t.second);
    else if (s_clock)
        lv_label_set_text(s_clock, "时钟未设置");
    if (s_mode)
    {
        int ax = s_nudge_x, ay = s_nudge_y;
        unsigned ms = tick - s_last;
        bool sensor = false;
        if (!ax && !ay && app_sensors_read(&sensors) && sensors.acceleration_valid &&
            (uint32_t)(tick - sensors.acceleration_sample_ms) < 500U)
        {
            Tilt_ScreenAxes(sensors.acceleration_x, sensors.acceleration_y,
                            lv_disp_get_hor_res(NULL) > lv_disp_get_ver_res(NULL), &ax, &ay);
            sensor = true;
        }
        Tilt_Step(&s_game, ax, ay, ms);
        lv_obj_set_pos(s_ball, (s_game.x - 35) * lv_obj_get_width(s_board) / 1000,
                              (s_game.y - 35) * lv_obj_get_height(s_board) / 1000);
        {
            const char *text = s_game.won ? "已到达" : sensor ? "倾斜控制" : "方向控制";
            if (strcmp(lv_label_get_text(s_info), text))
                lv_label_set_text(s_info, text); /* 静止文字不在每个游戏步中反复失效重绘。 */
        }
    }
    else
    {
        for (i = 0; i < LIFE_NOTES; ++i)
            if (app_life_note(i, &n) && n.used && n.kind == 2 && !n.fired && n.due &&
                (!due || n.due < due))
                due = n.due;
        focus_refresh(now, due);
        for (i = 0; i < 4; i++)
        {
            unsigned kind = app_life_card(lv_disp_get_hor_res(NULL) > lv_disp_get_ver_res(NULL), i);
            if (kind == 0)
                lv_label_set_text(s_cards[i], lv_label_get_text(s_clock));
            else if (kind == 1)
            {
                if (due)
                    lv_label_set_text_fmt(s_cards[i], "Focus  %02lu:%02lu",
                                          (unsigned long)((due > now ? due - now : 0) / 60),
                                          (unsigned long)((due > now ? due - now : 0) % 60));
                else
                    lv_label_set_text(s_cards[i], "Focus  /  ready for a session");
            }
            else if (kind == 2)
            {
                app_usage_t usage;
                app_personal_usage(&usage);
                lv_label_set_text_fmt(s_cards[i], "桌宠 / %s  Lv.%lu%s\nXP %lu / 互动 %u",
                                      s_pet_human ? "人形" : "猫咪",
                                      (unsigned long)(usage.xp / 10 + 1),
                                      usage.xp >= 100 ? " *" : "", (unsigned long)usage.xp,
                                      s_affection);
            }
            else if (kind == 3)
            {
                app_todo_t task;
                unsigned j;
                lv_label_set_text(s_cards[i], "Tasks  /  all clear");
                for (j = 0; j < 8; j++)
                    if (app_personal_todo(j, &task) && task.used && !task.done)
                    {
                        lv_label_set_text_fmt(s_cards[i], "Next task: %s", task.text);
                        break;
                    }
            }
            else if (kind == 4)
                lv_label_set_text(s_cards[i], app_companion_pc()[0]
                                                  ? app_companion_pc()
                                                  : "PC status  /  connect USB companion");
            else if (app_sensors_read(&sensors) && sensors.battery_valid)
                lv_label_set_text_fmt(s_cards[i], "Battery %u%% / %u mV\n%s",
                                      sensors.state_of_charge_q8 / 256U, sensors.battery_mv,
                                      sensors.charging         ? "Charging"
                                      : sensors.external_power ? "External power"
                                                               : "Battery power");
            else
                lv_label_set_text(s_cards[i], "Battery  /  no fresh sample");
        }
    }
    s_last = tick;
}
