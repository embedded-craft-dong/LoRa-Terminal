/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Presentation/src/app_ui_hid.c
 * ZH: LVGL主界面与显示任务。所有控件由UI任务拥有；页面轮询不能越过服务直接控制底层。
 * EN: LVGL main view and display task.
 * 上下文 / Context: 由UI任务创建/修改LVGL对象；异步服务返回快照。 / The UI task owns LVGL objects; asynchronous services return snapshots.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_ui_palette.h"
#include "app_ui_hid.h"
#include "app_hid.h"
#include "app_usb_storage.h"
#include "app_platform.h"
#include "touchpad.h"
#include "key_mapping.h"
#include <string.h>
static Touchpad s_pad;
static bool s_pad_down;
static app_touch_sample_t s_pad_sample;
static bool s_pad_sample_valid;
static uint8_t s_pad_feedback;
static lv_obj_t *s_hint, *s_storage_hint, *s_matrix;
static unsigned s_storage_state = ~0U;
static uint8_t s_modifiers;
static app_ui_remote_mode_t s_mode;
static int s_ready = -1, s_leds = -2, s_upper = -1;
static bool s_error, s_lock_pending;
static uint32_t s_error_at, s_lock_at;

/* Stable button IDs select protocol keys, never translated display labels.
 * 按钮编号对应固定协议键；中文文案只负责显示，不参与 HID 映射。
 * Keep this order aligned with the non-newline entries of the display map below. */
enum { KEY_CTRL = 27, KEY_SHIFT, KEY_ALT, KEY_WIN, KEY_CAPS };
static const char *const s_keyboard_keys[] = {
    "q","w","e","r","t","y","u","i","o","p",
    "a","s","d","f","g","h","j","k","l",
    "z","x","c","v","b","n","m","Bksp",
    "Ctrl","Shift","Alt","Win","Caps",
    "Space","Tab","Enter","Esc","Left","Down","Up","Right"};
static const char *s_key_map[] = {
    "q","w","e","r","t","y","u","i","o","p","\n",
    "a","s","d","f","g","h","j","k","l","\n",
    "z","x","c","v","b","n","m",LV_SYMBOL_BACKSPACE,"\n",
    "Ctrl","Shift","Alt","Win","Caps","\n",
    "Space","Tab","Enter","\n","Esc",LV_SYMBOL_LEFT,LV_SYMBOL_DOWN,
    LV_SYMBOL_UP,LV_SYMBOL_RIGHT,""};
static const char *s_key_upper_map[] = {
    "Q","W","E","R","T","Y","U","I","O","P","\n",
    "A","S","D","F","G","H","J","K","L","\n",
    "Z","X","C","V","B","N","M",LV_SYMBOL_BACKSPACE,"\n",
    "Ctrl","Shift","Alt","Win","Caps","\n",
    "Space","Tab","Enter","\n","Esc",LV_SYMBOL_LEFT,LV_SYMBOL_DOWN,
    LV_SYMBOL_UP,LV_SYMBOL_RIGHT,""};
static const char *s_num_map[] = {
    "7","8","9","\n","4","5","6","\n","1","2","3","\n",
    "0",".","Enter","\n",LV_SYMBOL_BACKSPACE,"Num","Tab",""};
static const uint8_t s_num_usages[] = {
    0x5F,0x60,0x61,0x5C,0x5D,0x5E,0x59,0x5A,0x5B,0x62,0x63,0x58,0x2A,0x53,0x2B};

static void hint_update(void)
{
    if (!s_hint || s_error) return;
    if (!app_hid_ready()) lv_label_set_text(s_hint, "请连接电脑 USB");
    else if (s_mode == APP_UI_REMOTE_KEYS)
        lv_label_set_text(s_hint, s_lock_pending ? "Caps 同步中" :
            (s_leds < 0 ? "Caps ?  点按功能键锁定" : "点按功能键锁定 / 解除"));
    else if (s_mode == APP_UI_REMOTE_NUM)
        lv_label_set_text(s_hint, s_lock_pending ? "Num 同步中" :
            (s_leds < 0 ? "Num ?  等待电脑状态" :
             (s_leds & 1 ? "Num 已锁定" : "Num 未锁定 / 点按开启")));
    else if (s_mode == APP_UI_REMOTE_PAD) {
        lv_label_set_text(s_hint, s_pad_feedback == 2U ? "已识别双指\n上下滑动滚轮" :
            s_pad_feedback == 1U ? "已识别单指\n双指请拉开距离\n长按拖动" :
            "单指移动 / 轻触点击\n双指上下滑动滚轮\n长按拖动");
        lv_obj_set_style_text_color(s_hint, lv_color_hex(s_pad_feedback == 2U ? UI_ACCENT : UI_MUTED), 0);
    }
    else lv_label_set_text(s_hint, "控制电脑音量");
}
static void send_result(int ok)
{
    s_error = !ok;
    if (s_error) {
        s_error_at = app_platform_time_ms();
        if (s_hint) lv_label_set_text(s_hint, app_hid_ready() ? "USB 忙碌 / 请重试" : "请连接电脑 USB");
    } else hint_update();
}
static void checked(unsigned id, bool on)
{
    if (on) lv_btnmatrix_set_btn_ctrl(s_matrix, id, LV_BTNMATRIX_CTRL_CHECKED);
    else lv_btnmatrix_clear_btn_ctrl(s_matrix, id, LV_BTNMATRIX_CTRL_CHECKED);
}
/* 状态直接画在键帽内，不增加覆盖控件，也不截获相邻按键的触摸。 */
static void keys_update(void)
{
    unsigned i;
    int upper;
    if (!s_matrix) return;
    if (s_mode == APP_UI_REMOTE_NUM) {
        checked(13, s_leds >= 0 && (s_leds & 1));
        return;
    }
    upper = ((s_leds >= 0 && (s_leds & 2)) ? 1 : 0) ^ ((s_modifiers & 2) ? 1 : 0);
    if (upper != s_upper) {
        s_upper = upper;
        lv_btnmatrix_set_map(s_matrix, upper ? s_key_upper_map : s_key_map);
        lv_btnmatrix_set_btn_width(s_matrix, 32, 3); /* Space 占三个单位。 */
        lv_btnmatrix_set_btn_ctrl_all(s_matrix, LV_BTNMATRIX_CTRL_CLICK_TRIG | LV_BTNMATRIX_CTRL_NO_REPEAT);
    }
    for (i = 0; i < 4; ++i) checked(KEY_CTRL + i, (s_modifiers & (1U << i)) != 0);
    checked(KEY_CAPS, s_leds >= 0 && (s_leds & 2));
}
/* Ownership changes are asynchronous: the storage task drains and unmounts
 * before the PC sees media. Eject in the OS before returning to local use. */
static void storage_event(lv_event_t *event)
{
    bool enabled = (uintptr_t)lv_event_get_user_data(event) != 0U;
    if (!app_usb_storage_request(enabled)) {
        if (s_storage_hint) lv_label_set_text(s_storage_hint, "请先停止音乐或传输，再重试");
        return;
    }
    s_storage_state = ~0U;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：请求取消（app_ui_hid_cancel）。
 * EN: LVGL main view and display task: request cancellation (app_ui_hid_cancel).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: Pad_Reset, app_hid_release
 */
void app_ui_hid_cancel(void)
{
    Pad_Reset(&s_pad);
    s_pad_down = false;
    s_modifiers = 0U;
    s_lock_pending = false;
    s_error = false;
    app_hid_release(); /* 离页、休眠、旋转都释放鼠标和键盘；Caps/Num由电脑持有。 */
    keys_update();
    hint_update();
}
static void lock_key(uint8_t usage)
{
    int ok;
    if (s_lock_pending) return; /* 等主机确认，防止触摸重复把刚开启的锁定再关闭。 */
    ok = app_hid_key(usage);
    if (ok) { s_lock_pending = true; s_lock_at = app_platform_time_ms(); }
    send_result(ok);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：响应事件（keyboard_event）。
 * EN: LVGL main view and display task: handle an event (keyboard_event).
 * 参数 / Parameters: lv_event_t *event
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_event_get_target, lv_btnmatrix_get_selected_btn, s_keyboard_keys,
 * strcmp, KeyMapping, app_hid_chord, lv_label_set_text, lv_label_set_text_fmt
 */
static void keyboard_event(lv_event_t *event)
{
    uint16_t id = lv_btnmatrix_get_selected_btn(lv_event_get_target(event));
    uint8_t modifier, usage;
    if (id >= sizeof(s_keyboard_keys) / sizeof(s_keyboard_keys[0])) return;
    if (!app_hid_ready()) { app_ui_hid_cancel(); send_result(0); return; }
    if (id >= KEY_CTRL && id < KEY_CAPS) {
        s_modifiers ^= (uint8_t)(1U << (id - KEY_CTRL));
        keys_update(); send_result(1);
    } else if (id == KEY_CAPS) lock_key(0x39U);
    else if (KeyMapping(s_keyboard_keys[id], &modifier, &usage)) {
        /* 锁定修饰键对每次组合生效；报告仍成对按下/释放，不在电脑上永久压住键。 */
        send_result(app_hid_chord(s_modifiers | modifier, usage));
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：响应事件（key_event）。
 * EN: LVGL main view and display task: handle an event (key_event).
 * 参数 / Parameters: lv_event_t *event
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_event_get_user_data, app_hid_key, lv_label_set_text
 */
static void key_event(lv_event_t *event)
{
    uint16_t id = lv_btnmatrix_get_selected_btn(lv_event_get_target(event));
    if (id >= sizeof(s_num_usages)) return;
    if (id == 13U) lock_key(0x53U);
    else send_result(app_hid_key(s_num_usages[id]));
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：响应事件（media_event）。
 * EN: LVGL main view and display task: handle an event (media_event).
 * 参数 / Parameters: lv_event_t *event
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_hid_consumer, lv_event_get_user_data, lv_label_set_text
 */
static void media_event(lv_event_t *event)
{
    send_result(app_hid_consumer((uint16_t)(uintptr_t)lv_event_get_user_data(event)));
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：响应事件（pad_event）。
 * EN: LVGL main view and display task: handle an event (pad_event).
 * 参数 / Parameters: lv_event_t *event
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_event_get_code, lv_indev_get_act, lv_indev_get_point, Pad_Sample, app_platform_time_ms, Pad_Reset, app_hid_release
 */
void app_ui_hid_touch_sample(const app_touch_sample_t *sample, bool valid)
{
    s_pad_sample = *sample;
    s_pad_sample_valid = valid;
    if (s_pad_feedback != (valid ? sample->count : 0U)) {
        s_pad_feedback = valid ? sample->count : 0U;
        if (s_mode == APP_UI_REMOTE_PAD) hint_update(); /* 原提示位置更新，既不覆盖也不抢触摸。 */
    }
    if (!valid && s_pad_down) {
        s_pad_down = false;
        Pad_Reset(&s_pad);
        app_hid_release(); /* 总线错误不是手指抬起，不能补发一次点击。 */
    }
}
static void pad_event(lv_event_t *event)
{
    lv_event_code_t code = lv_event_get_code(event);
    lv_indev_t *input = lv_indev_get_act();
    int x = s_pad_sample.x, y = s_pad_sample.y;
    if (!input) return;
    if (code == LV_EVENT_PRESSED || code == LV_EVENT_PRESSING) {
        if (!s_pad_sample_valid || !s_pad_sample.pressed ||
            s_pad_sample.count < 1U || s_pad_sample.count > 2U) return;
        if (s_pad_sample.count == 2U) {
            /* 两指重心不依赖控制器的触点排列，增减手指由Pad_Sample重置基线。 */
            x = (x + s_pad_sample.x2) / 2;
            y = (y + s_pad_sample.y2) / 2;
        }
        s_pad_down = true;
        Pad_Sample(&s_pad, app_platform_time_ms(), 1, s_pad_sample.count, x, y, app_hid_mouse);
    } else if (code == LV_EVENT_RELEASED) {
        s_pad_down = false;
        Pad_Sample(&s_pad, app_platform_time_ms(), s_pad_sample_valid, 0U, 0, 0, app_hid_mouse);
    } else if (code == LV_EVENT_PRESS_LOST) {
        s_pad_down = false;
        Pad_Reset(&s_pad);
        app_hid_release();
    }
}

static lv_obj_t *label_new(lv_obj_t *parent, const char *text)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_width(label, LV_PCT(100));
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_label_set_text(label, text);
    lv_obj_clear_flag(label, LV_OBJ_FLAG_CLICKABLE);
    return label;
}
static lv_obj_t *button_new(lv_obj_t *parent, const char *text, lv_event_cb_t cb, uintptr_t data)
{
    lv_obj_t *button = lv_btn_create(parent);
    lv_obj_t *label;
    lv_obj_set_width(button, LV_PCT(100));
    label = label_new(button, text);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(label);
    lv_obj_add_event_cb(button, cb, LV_EVENT_CLICKED, (void *)data);
    return button;
}
void app_ui_hid_create_mode(lv_obj_t *parent, app_ui_remote_mode_t mode)
{
    lv_obj_t *pad, *label;
    s_mode = mode;
    s_ready = -1; s_leds = -2; s_upper = -1;
    s_modifiers = 0; s_lock_pending = s_error = false;
    Pad_Reset(&s_pad); s_pad_down = false;
    if (mode == APP_UI_REMOTE_SD) {
        s_storage_hint = label_new(parent, "SD 卡状态");
        s_storage_state = ~0U;
        lv_obj_set_height(button_new(parent, "连接电脑", storage_event, 1U), 48);
        lv_obj_set_height(button_new(parent, "交回主板", storage_event, 0U), 48);
        label_new(parent, "先在电脑安全弹出 SD 卡，\n再点交回主板。\n电脑访问时暂停音乐和照片。");
    } else if (mode == APP_UI_REMOTE_PAD) {
        pad = lv_obj_create(parent);
        lv_obj_set_width(pad, LV_PCT(100));
        lv_obj_set_flex_grow(pad, 1);
        lv_obj_set_style_radius(pad, 14, 0);
        lv_obj_set_style_bg_color(pad, lv_color_hex(UI_SURFACE), 0);
        lv_obj_set_style_border_color(pad, lv_color_hex(UI_BORDER), 0);
        lv_obj_clear_flag(pad, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_SCROLL_CHAIN_HOR | LV_OBJ_FLAG_SCROLL_CHAIN_VER);
        lv_obj_add_flag(pad, LV_OBJ_FLAG_PRESS_LOCK);
        s_hint = label_new(pad, "");
        lv_obj_set_style_text_color(s_hint, lv_color_hex(UI_MUTED), 0);
        lv_obj_set_style_text_align(s_hint, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(s_hint);
        lv_obj_add_event_cb(pad, pad_event, LV_EVENT_ALL, NULL);
    } else {
        s_hint = label_new(parent, "");
        lv_obj_set_height(s_hint, 18);
        lv_label_set_long_mode(s_hint, LV_LABEL_LONG_CLIP);
        lv_obj_set_style_text_align(s_hint, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_color(s_hint, lv_color_hex(UI_MUTED), 0);
        if (mode == APP_UI_REMOTE_KEYS || mode == APP_UI_REMOTE_NUM) {
            s_matrix = lv_btnmatrix_create(parent);
            lv_obj_set_width(s_matrix, LV_PCT(100));
            lv_obj_set_flex_grow(s_matrix, 1);
            lv_obj_set_style_pad_all(s_matrix, 0, 0);
            lv_obj_set_style_pad_column(s_matrix, 2, 0);
            lv_obj_set_style_pad_row(s_matrix, 4, 0);
            lv_obj_set_style_border_width(s_matrix, 0, 0);
            lv_obj_set_style_bg_opa(s_matrix, LV_OPA_TRANSP, 0);
            lv_obj_set_style_radius(s_matrix, 5, LV_PART_ITEMS);
            lv_obj_set_style_shadow_width(s_matrix, 0, LV_PART_ITEMS);
            lv_obj_set_style_bg_color(s_matrix, lv_color_hex(UI_RAISED), LV_PART_ITEMS);
            lv_obj_set_style_bg_color(s_matrix, lv_color_hex(UI_PRIMARY), LV_PART_ITEMS | LV_STATE_CHECKED);
            lv_obj_set_style_text_color(s_matrix, lv_color_white(), LV_PART_ITEMS | LV_STATE_CHECKED);
            lv_btnmatrix_set_map(s_matrix, mode == APP_UI_REMOTE_KEYS ? s_key_map : s_num_map);
            lv_btnmatrix_set_btn_ctrl_all(s_matrix, LV_BTNMATRIX_CTRL_CLICK_TRIG | LV_BTNMATRIX_CTRL_NO_REPEAT);
            lv_obj_add_event_cb(s_matrix, mode == APP_UI_REMOTE_KEYS ? keyboard_event : key_event, LV_EVENT_VALUE_CHANGED, NULL);
        } else {
            static const char *names[] = {LV_SYMBOL_PLAY "  播放 / 暂停", LV_SYMBOL_MUTE "  静音",
                LV_SYMBOL_VOLUME_MID "  音量减", LV_SYMBOL_VOLUME_MAX "  音量加"};
            static const uint16_t usages[] = {0xCDU,0xE2U,0xEAU,0xE9U};
            unsigned i;
            for (i = 0; i < 4; ++i) {
                label = button_new(parent, names[i], media_event, usages[i]);
                lv_obj_set_height(label, 0); /* flex把四行平均铺满剩余高度。 */
                lv_obj_set_flex_grow(label, 1);
            }
        }
    }
    app_ui_hid_poll();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 app_ui_hid_create；具体数据流见下面的调用和返回分支。
 * EN: Helper app_ui_hid_create in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_obj_t *parent
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_label_create, lv_label_set_text, lv_obj_set_width, LV_PCT, lv_label_set_long_mode, lv_obj_create, lv_obj_set_height, lv_obj_clear_flag, lv_obj_add_flag, lv_obj_center ...
 */
void app_ui_hid_create(lv_obj_t *parent)
{
    app_ui_hid_create_mode(parent, APP_UI_REMOTE_SD);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：轮询推进（app_ui_hid_poll）。
 * EN: LVGL main view and display task: poll/advance (app_ui_hid_poll).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_hid_ready, Pad_Reset, Pad_Sample, app_platform_time_ms
 */
void app_ui_hid_poll(void)
{
    int ready = app_hid_ready(), leds = app_hid_leds();
    uint32_t now = app_platform_time_ms();
    if (s_storage_hint) {
        app_usb_storage_snapshot_t usb;
        static const char *const states[] = {"SD 卡由主板使用", "正在连接电脑...",
            "电脑正在访问 SD 卡", "正在交回主板...", "SD 卡传输错误"};
        app_usb_storage_read(&usb);
        if ((unsigned)usb.state != s_storage_state) {
            s_storage_state = (unsigned)usb.state;
            lv_label_set_text(s_storage_hint, states[s_storage_state < 5U ? s_storage_state : 4U]);
        }
    }
    if (ready != s_ready) {
        s_ready = ready;
        if (!ready) app_ui_hid_cancel();
        hint_update();
    }
    if (leds != s_leds) {
        s_leds = leds;
        s_lock_pending = false;
        keys_update(); hint_update();
    }
    if (s_lock_pending && now - s_lock_at >= 1500U) {
        s_lock_pending = false;
        hint_update(); /* 不猜测Caps/Num状态；保留最近一次主机回报。 */
    }
    if (s_error && now - s_error_at >= 2000U) { s_error = false; hint_update(); }
    if (!ready) { Pad_Reset(&s_pad); s_pad_down = false; return; }
    /* 手指离开后仍重试release，不能等到下一次触摸才松开电脑端按键。 */
    if (s_mode == APP_UI_REMOTE_PAD && !s_pad_down)
        Pad_Sample(&s_pad, now, 1, 0U, 0, 0, app_hid_mouse);
}
void app_ui_hid_close(void)
{
    app_ui_hid_cancel();
    s_hint = s_storage_hint = s_matrix = NULL;
}
