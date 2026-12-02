/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Presentation/src/app_ui_personal.c
 * ZH: LVGL主界面与显示任务。所有控件由UI任务拥有；页面轮询不能越过服务直接控制底层。
 * EN: LVGL main view and display task.
 * 上下文 / Context: 由UI任务创建/修改LVGL对象；异步服务返回快照。 / The UI task owns LVGL objects; asynchronous services return snapshots.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_ui_palette.h"
#include "app_ui_personal.h"
#include "app_ui_shell.h"
#include "app_personal.h"
#include "app_settings.h"
#include "app_links.h"
#include "app_life.h"
#include "app_hid.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* This view is allocated only while open; persistence remains in its service. */
static lv_obj_t *s_root, *s_mode, *s_slot, *s_text, *s_extra, *s_status, *s_keyboard;
static unsigned s_revision, s_selected_mode, s_selected_slot;
static bool s_editing, s_loading;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：加载（load）。
 * EN: LVGL main view and display task: load (load).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_dropdown_get_selected, lv_textarea_set_text, app_personal_loaded, lv_label_set_text, app_personal_todo, app_personal_contact, snprintf, app_personal_scene, app_personal_shortcut, lv_textarea_add_text ...
 */
static void load(void)
{
    unsigned mode = lv_dropdown_get_selected(s_mode), i = lv_dropdown_get_selected(s_slot);
    char b[256];
    app_todo_t todo;
    app_contact_t contact;
    app_scene_t scene;
    Shortcut key;
    app_usage_t usage;
    app_mail_t mail;
    s_loading = true;
    lv_textarea_set_text(s_text, "");
    lv_textarea_set_text(s_extra, "");
    if (!app_personal_loaded())
    {
        lv_label_set_text(s_status, "Insert SD; loading personal data");
        s_loading = false;
        return;
    }
    if (mode == 0 && app_personal_todo(i, &todo))
    {
        lv_textarea_set_text(s_text, todo.text);
        lv_label_set_text(s_status, todo.done ? "Completed" : "Task; empty text deletes this slot");
    }
    else if (mode == 1 && app_personal_contact(i, &contact))
    {
        lv_textarea_set_text(s_text, contact.name);
        snprintf(b, sizeof(b), "%08lX", (unsigned long)contact.id);
        lv_textarea_set_text(s_extra, b);
        lv_label_set_text(s_status, "Name + peer ID (8 hexadecimal digits)");
    }
    else if (mode == 2 && app_personal_scene(i, &scene))
    {
        snprintf(b, sizeof(b),
                 "Scene %u: light %u%% / volume %u%%\n%s / %s / Wi-Fi %s / DND %s\nSave captures "
                 "current settings. Apply activates this scene.",
                 i + 1, scene.brightness, scene.volume, scene.landscape ? "Landscape" : "Portrait",
                 scene.idle_mode == 2 ? "STOP" : "AOD", scene.wifi ? "on" : "off",
                 scene.dnd ? "on" : "off");
        lv_label_set_text(s_status, b);
    }
    else if (mode == 3)
    {
        lv_textarea_set_text(s_text, "");
        for (i = 0; i < 6; i++)
            if (app_personal_shortcut(i, &key))
            {
                snprintf(b, sizeof(b), "%s|%u|%u%s", key.label, key.modifiers, key.usage,
                         i == 5 ? "" : "\n");
                lv_textarea_add_text(s_text, b);
            }
        lv_label_set_text(
            s_status,
            "Six lines: label|modifier|HID usage (decimal). Apply sends selected shortcut to USB.");
    }
    else if (mode == 4)
    {
        app_personal_usage(&usage);
        snprintf(
            b, sizeof(b),
            "Awake %lu min\nAudio %lu min\nNetwork %lu min\nFocus %lu min\nCompleted %lu / XP %lu",
            (unsigned long)(usage.awake_s / 60), (unsigned long)(usage.audio_s / 60),
            (unsigned long)(usage.network_s / 60), (unsigned long)(usage.focus_s / 60),
            (unsigned long)usage.completed, (unsigned long)usage.xp);
        lv_label_set_text(s_status, b);
    }
    else if (mode == 5 && app_personal_mail(i, &mail))
    {
        snprintf(b, sizeof(b), "%s from %08lX\n%s", mail.unread ? "Unread" : "Read",
                 (unsigned long)mail.peer, mail.text);
        lv_label_set_text(s_status, b);
    }
    else
        lv_label_set_text(s_status, "Empty or unavailable slot (scenes 1-3; shortcuts 1-6)");
    s_loading = false;
    s_editing = false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 selected；具体数据流见下面的调用和返回分支。
 * EN: Helper selected in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_event_t *e
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_dropdown_set_selected, lv_label_set_text, lv_dropdown_get_selected, load
 */
static void selected(lv_event_t *e)
{
    (void)e;
    if (s_editing)
    {
        lv_dropdown_set_selected(s_mode, s_selected_mode);
        lv_dropdown_set_selected(s_slot, s_selected_slot);
        lv_label_set_text(s_status, "Save or discard changes first");
        return;
    }
    s_selected_mode = lv_dropdown_get_selected(s_mode);
    s_selected_slot = lv_dropdown_get_selected(s_slot);
    load();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 changed；具体数据流见下面的调用和返回分支。
 * EN: Helper changed in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_event_t *e
 * 返回类型 / Return type: void
 */
static void changed(lv_event_t *e)
{
    (void)e;
    if (!s_loading)
        s_editing = true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 focus；具体数据流见下面的调用和返回分支。
 * EN: Helper focus in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_event_t *e
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_keyboard_set_textarea, lv_event_get_target, lv_obj_clear_flag
 */
static void focus(lv_event_t *e)
{
    lv_keyboard_set_textarea(s_keyboard, lv_event_get_target(e));
    lv_obj_clear_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 keyboard；具体数据流见下面的调用和返回分支。
 * EN: Helper keyboard in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_event_t *e
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_event_get_code, lv_keyboard_set_textarea, lv_obj_add_flag
 */
static void keyboard(lv_event_t *e)
{
    if (lv_event_get_code(e) == LV_EVENT_READY || lv_event_get_code(e) == LV_EVENT_CANCEL)
    {
        lv_keyboard_set_textarea(s_keyboard, NULL);
        lv_obj_add_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：关闭/释放（app_ui_personal_close）。
 * EN: LVGL main view and display task: close/release (app_ui_personal_close).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_obj_del
 */
void app_ui_personal_close(void)
{
    if (!s_root)
        return;
    lv_obj_del(s_keyboard);
    lv_obj_del(s_root);
    s_root = NULL;
    s_keyboard = NULL;
    s_editing = false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：分派用户操作（action）。
 * EN: LVGL main view and display task: dispatch a user action (action).
 * 参数 / Parameters: lv_event_t *e
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_event_get_user_data, lv_dropdown_get_selected, lv_label_set_text, app_ui_personal_close, lv_keyboard_set_textarea, lv_obj_add_flag, load, app_personal_set_todo, lv_textarea_get_text, strtoul ...
 */
static void action(lv_event_t *e)
{
    unsigned id = (unsigned)(uintptr_t)lv_event_get_user_data(e),
             mode = lv_dropdown_get_selected(s_mode), i = lv_dropdown_get_selected(s_slot);
    bool ok = false;
    if (id == 0)
    {
        if (s_editing)
        {
            lv_label_set_text(s_status, "Save or discard changes before closing");
            return;
        }
        app_ui_personal_close();
        return;
    }
    lv_keyboard_set_textarea(s_keyboard, NULL);
    lv_obj_add_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
    if (id == 3)
    {
        s_editing = false;
        load();
        return;
    }
    if (id == 1)
    {
        if (mode == 0)
            ok = app_personal_set_todo(i, lv_textarea_get_text(s_text));
        else if (mode == 1)
        {
            const char *p = lv_textarea_get_text(s_extra);
            char *end;
            unsigned long peer = strtoul(p, &end, 16);
            ok = *p && strlen(p) <= 8 && !*end &&
                 app_personal_set_contact(i, (uint32_t)peer, lv_textarea_get_text(s_text));
        }
        else if (mode == 2)
        {
            app_settings_snapshot_t settings;
            app_links_snapshot_t links;
            app_scene_t scene;
            memset(&scene, 0, sizeof(scene));
            if (app_settings_read(&settings) && app_links_read(&links))
            {
                scene.brightness = settings.value.brightness;
                scene.volume = settings.value.volume;
                scene.landscape = settings.value.landscape;
                scene.auto_rotate = settings.value.auto_rotate;
                scene.idle_mode = settings.value.idle_mode;
                scene.wifi = links.wifi_state != APP_WIFI_OFF;
                scene.dnd = app_life_dnd();
                ok = app_personal_set_scene(i, &scene);
            }
        }
        else if (mode == 3)
            ok = app_personal_set_shortcuts(lv_textarea_get_text(s_text));
    }
    else if (id == 2)
    {
        if (s_editing)
        {
            lv_label_set_text(s_status, "请先保存或放弃编辑");
            return;
        }
        if (mode == 0)
            ok = app_personal_toggle_todo(i);
        else if (mode == 1)
            ok = app_personal_select(i);
        else if (mode == 2)
            ok = app_personal_apply(i);
        else if (mode == 3)
        {
            Shortcut key;
            ok = app_personal_shortcut(i, &key) && app_hid_chord(key.modifiers, key.usage);
        }
        else if (mode == 5)
        {
            app_personal_mail_read();
            ok = true;
        }
    }
    if (ok)
    {
        s_editing = false;
        load();
        lv_label_set_text(s_status,
                          app_personal_dirty() ? "Accepted; waiting for SD save" : "完成");
    }
    else
        lv_label_set_text(s_status, "Not accepted: check slot, byte length, format, SD or USB");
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
 * 阅读下游调用 / Follow calls: lv_obj_create, lv_scr_act, lv_obj_set_pos, lv_obj_set_size, LV_PCT, lv_obj_add_flag, lv_obj_set_flex_flow, lv_obj_set_style_text_color, lv_color_hex, button ...
 */
void app_ui_personal_open(void)
{
    if (s_root)
        return;
    s_root = lv_obj_create(app_ui_content_parent());
    lv_obj_set_pos(s_root, 0, 0);
    lv_obj_set_size(s_root, LV_PCT(100), LV_PCT(100));
    lv_obj_add_flag(s_root, LV_OBJ_FLAG_FLOATING);
    lv_obj_set_style_border_width(s_root, 0, 0);
    lv_obj_set_style_radius(s_root, 0, 0);
    lv_obj_set_style_pad_all(s_root, 0, 0);
    lv_obj_set_style_bg_opa(s_root, LV_OPA_TRANSP, 0);
    lv_obj_set_flex_flow(s_root, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_text_color(s_root, lv_color_hex(UI_TEXT), 0);
    s_mode = lv_dropdown_create(s_root);
    lv_dropdown_set_options(s_mode, "Tasks\nContacts\nScenes\nUSB shortcuts\nUsage\nMailbox");
    s_slot = lv_dropdown_create(s_root);
    lv_dropdown_set_options(s_slot,
                            "Slot 1\nSlot 2\nSlot 3\nSlot 4\nSlot 5\nSlot 6\nSlot 7\nSlot 8");
    lv_obj_add_event_cb(s_mode, selected, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(s_slot, selected, LV_EVENT_VALUE_CHANGED, NULL);
    s_text = lv_textarea_create(s_root);
    lv_obj_set_width(s_text, LV_PCT(100));
    lv_obj_set_height(s_text, 90);
    lv_textarea_set_max_length(s_text, 220);
    lv_textarea_set_placeholder_text(s_text, "任务 / 名称 / 六行快捷键");
    s_extra = lv_textarea_create(s_root);
    lv_obj_set_width(s_extra, LV_PCT(100));
    lv_textarea_set_one_line(s_extra, true);
    lv_textarea_set_max_length(s_extra, 8);
    lv_textarea_set_accepted_chars(s_extra, "0123456789abcdefABCDEF");
    lv_textarea_set_placeholder_text(s_extra, "对端 ID (十六进制)");
    lv_obj_add_event_cb(s_text, changed, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(s_extra, changed, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(s_text, focus, LV_EVENT_FOCUSED, NULL);
    lv_obj_add_event_cb(s_extra, focus, LV_EVENT_FOCUSED, NULL);
    s_status = lv_label_create(s_root);
    lv_obj_set_width(s_status, LV_PCT(100));
    button(s_root, "保存 / 记录场景", 1);
    button(s_root, "应用 / 切换 / 发送快捷键", 2);
    button(s_root, "放弃编辑", 3);
    s_keyboard = lv_keyboard_create(lv_layer_top());
    lv_obj_set_size(s_keyboard, LV_PCT(100), 140);
    lv_obj_align(s_keyboard, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_add_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(s_keyboard, keyboard, LV_EVENT_ALL, NULL);
    s_selected_mode = s_selected_slot = 0;
    s_editing = false;
    s_revision = UINT32_MAX;
    load();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 app_ui_personal_create；具体数据流见下面的调用和返回分支。
 * EN: Helper app_ui_personal_create in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_obj_t *p
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_btn_create, lv_label_create, lv_label_set_text, lv_obj_add_event_cb
 */
static void open(lv_event_t *e) { (void)e; app_ui_personal_open(); }
void app_ui_personal_create(lv_obj_t *p)
{
    lv_obj_t *b = lv_btn_create(p), *l = lv_label_create(b);
    lv_label_set_text(l, "Tasks, scenes and shortcuts");
    lv_obj_add_event_cb(b, open, LV_EVENT_CLICKED, NULL);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：轮询推进（app_ui_personal_poll）。
 * EN: LVGL main view and display task: poll/advance (app_ui_personal_poll).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_personal_revision, load
 */
void app_ui_personal_poll(void)
{
    unsigned r = app_personal_revision();
    if (!s_root || r == s_revision)
        return;
    s_revision = r;
    if (!s_editing)
        load();
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：关闭/释放（app_ui_personal_can_close）。
 * EN: LVGL main view and display task: close/release (app_ui_personal_can_close).
 * 返回类型 / Return type: bool
 */
bool app_ui_personal_can_close(void)
{
    return !s_root || !s_editing;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 app_ui_personal_back；具体数据流见下面的调用和返回分支。
 * EN: Helper app_ui_personal_back in LVGL main view and display task; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: lv_label_set_text, app_ui_personal_close
 */
bool app_ui_personal_back(void)
{
    if (s_root && s_editing)
    {
        lv_label_set_text(s_status, "Save or discard changes before leaving");
        return false;
    }
    app_ui_personal_close();
    return true;
}
