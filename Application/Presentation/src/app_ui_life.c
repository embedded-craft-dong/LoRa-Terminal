/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Presentation/src/app_ui_life.c
 * ZH: LVGL主界面与显示任务。所有控件由UI任务拥有；页面轮询不能越过服务直接控制底层。
 * EN: LVGL main view and display task.
 * 上下文 / Context: 由UI任务创建/修改LVGL对象；异步服务返回快照。 / The UI task owns LVGL objects; asynchronous services return snapshots.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_ui_palette.h"
#include "app_ui_life.h"
#include "app_ui_shell.h"
#include "app_life.h"
#include "app_clock.h"
#include "app_audio.h"
#include "app_cloud.h"
#include "app_note_export.h"
#include "app_personal.h"
#include "app_ui_reader.h"
#include <string.h>
static lv_obj_t *s_root, *s_choice, *s_text, *s_due, *s_status, *s_messages, *s_keyboard;
static lv_obj_t *s_attachment, *s_extra, *s_history;
static char s_draft[641], s_draft_time[64];
static unsigned s_index, s_revision;
static uint32_t s_resolved;
static bool s_export_feedback;
static bool s_preview, s_draft_valid, s_edit_dirty, s_loading;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 now；具体数据流见下面的调用和返回分支。
 * EN: Helper now in LVGL main view and display task; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 * 阅读下游调用 / Follow calls: app_clock_read, LifeCore_Time
 */
static uint32_t now(void)
{
    app_datetime_t t;
    if (!app_clock_read(&t))
        return 0;
    return LifeCore_Time(t.year, t.month, t.day, t.hour, t.minute, t.second);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：关闭/释放（app_ui_life_close）。
 * EN: LVGL main view and display task: close/release (app_ui_life_close).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: LifeCore_Text, lv_textarea_get_text, lv_obj_del
 */
void app_ui_life_close(void)
{
    if (!s_root)
        return;
    LifeCore_Text(s_draft, sizeof(s_draft), lv_textarea_get_text(s_text));
    LifeCore_Text(s_draft_time, sizeof(s_draft_time), lv_textarea_get_text(s_due));
    s_draft_valid = s_edit_dirty;
    lv_obj_del(s_keyboard);
    lv_obj_del(s_root);
    s_root = NULL;
    s_keyboard = NULL;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 editing；具体数据流见下面的调用和返回分支。
 * EN: Helper editing in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_event_t *e
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_keyboard_set_textarea, lv_event_get_target, lv_obj_clear_flag
 */
static void editing(lv_event_t *e)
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
 * ZH: LVGL主界面与显示任务中的辅助函数 text_changed；具体数据流见下面的调用和返回分支。
 * EN: Helper text_changed in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_event_t *e
 * 返回类型 / Return type: void
 */
static void text_changed(lv_event_t *e)
{
    (void)e;
    if (!s_loading)
        s_edit_dirty = true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 time_changed；具体数据流见下面的调用和返回分支。
 * EN: Helper time_changed in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_event_t *e
 * 返回类型 / Return type: void
 */
static void time_changed(lv_event_t *e)
{
    (void)e;
    s_preview = false;
    if (!s_loading)
        s_edit_dirty = true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 selected；具体数据流见下面的调用和返回分支。
 * EN: Helper selected in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_event_t *e
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_dropdown_get_selected, lv_dropdown_set_selected, lv_label_set_text, app_life_note, lv_textarea_set_text, LifeCore_Date
 */
static void selected(lv_event_t *e)
{
    LifeNote note;
    char date[40];
    (void)e;
    unsigned next = lv_dropdown_get_selected(s_choice);
    if (s_edit_dirty && next != s_index)
    {
        lv_dropdown_set_selected(s_choice, s_index);
        lv_label_set_text(s_status,
                          "Save or discard current changes before selecting another note");
        return;
    }
    s_index = next;
    if (!app_life_note(s_index, &note))
    {
        lv_label_set_text(s_status, "Loading notebook; try again");
        return;
    }
    s_loading = true;
    lv_textarea_set_text(s_text, note.used ? note.text : "");
    if (note.due)
    {
        LifeCore_Date(note.due, date, sizeof(date));
        lv_textarea_set_text(s_due, date);
    }
    else
        lv_textarea_set_text(s_due, "");
    s_loading = false;
    s_edit_dirty = false;
    s_resolved = note.due;
    s_preview = true;
    s_draft_valid = false;
    lv_label_set_text(s_attachment, note.path[0] ? note.path : "没有附件");
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 history；具体数据流见下面的调用和返回分支。
 * EN: Helper history in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_event_t *e
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_life_messages, lv_dropdown_get_selected, app_life_message, LifeCore_Date, lv_label_set_text_fmt, lv_label_set_text
 */
static void history(lv_event_t *e)
{
    LifeMessage message;
    char date[40];
    unsigned count = app_life_messages(), index = lv_dropdown_get_selected(s_history);
    (void)e;
    if (index < count && app_life_message(count - 1U - index, &message))
    {
        LifeCore_Date(message.at, date, sizeof(date));
        lv_label_set_text_fmt(s_messages, "%s | %s\n%s", date, message.unread ? "New" : "Read",
                              message.text);
    }
    else
        lv_label_set_text(s_messages, "No notification at this position");
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 extra；具体数据流见下面的调用和返回分支。
 * EN: Helper extra in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_event_t *e
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_dropdown_get_selected, app_note_export_busy, lv_label_set_text, app_audio_record_voice, app_audio_stop, app_cloud_copy, lv_textarea_set_text, app_life_note, app_audio_read, app_life_attach ...
 */
static void extra(lv_event_t *e)
{
    unsigned choice = lv_dropdown_get_selected(s_extra), i;
    LifeNote note;
    app_audio_snapshot_t audio;
    const char *status = "Save a note first";
    (void)e;
    if (app_note_export_busy())
    {
        lv_label_set_text(s_status, "Text export in progress");
        return;
    }
    if (choice == 0)
        status = app_audio_record_voice() ? "Recording; use Stop, then attach" : "Audio busy";
    else if (choice == 1)
    {
        app_audio_stop();
        status = "Stopping audio; wait for save to finish";
    }
    else if (choice == 6)
    {
        uint32_t revision = 0;
        unsigned total;
        bool transcript;
        char text[161];
        if (app_cloud_copy(&revision, 0, text, sizeof(text), &total, &transcript) && transcript &&
            total && total <= 160)
        {
            if (s_edit_dirty)
                status = "Save/discard current edits before importing transcript";
            else
            {
                lv_textarea_set_text(s_text, text);
                status = "Transcript copied; review then Save";
            }
        }
        else
            status = "No completed transcript, or text exceeds 160 bytes";
    }
    else if (s_edit_dirty)
        status = "Save/discard edits before changing attachments";
    else if (app_life_note(s_index, &note) && note.used)
    {
        if (choice == 2)
        {
            if (app_audio_read(&audio) && audio.state == APP_AUDIO_IDLE && !audio.error &&
                audio.recorded_bytes && audio.path[0])
                status = app_life_attach(s_index, audio.path, true)
                             ? "Recording attached; SD save pending"
                             : "Cannot attach recording";
            else
                status = "No completed recording; wait for saving";
        }
        else if (choice == 3)
        {
            if (note.path[0] && note.kind == 1)
                status = app_audio_play(note.path) ? "Playing attachment" : "Audio busy";
            else if (note.path[0])
            {
                app_ui_life_close();
                (void)app_ui_reader_open_path(note.path);
                return;
            }
            else
                status = "没有附件";
        }
        else if (choice == 4)
            status = app_note_export_start(s_index) ? "Export started"
                                                    : "No completed cloud text / SD or reader busy";
        else if (choice == 5)
        {
            char key[129];
            bool ok = false;
            memset(key, 0, sizeof(key));
            if (note.kind == 1 && note.path[0] && app_personal_key_get(1, key))
                ok = app_cloud_transcribe(note.path, key);
            memset(key, 0, sizeof(key));
            status = ok ? "Transcribing; import after Net shows completed text"
                        : "Need voice attachment and saved ASR key; cloud/audio must be idle";
        }
        else if (choice == 7)
        {
            app_todo_t todo;
            status = "Task list full or note exceeds 79 UTF-8 bytes";
            for (i = 0; i < 8; ++i)
                if (app_personal_todo(i, &todo) && !todo.used)
                {
                    if (app_personal_set_todo(i, note.text))
                        status = "Copied to first empty task";
                    break;
                }
        }
    }
    lv_label_set_text(s_status, status);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：分派用户操作（action）。
 * EN: LVGL main view and display task: dispatch a user action (action).
 * 参数 / Parameters: lv_event_t *e
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_event_get_user_data, app_ui_life_close, lv_obj_add_flag, lv_keyboard_set_textarea, lv_textarea_get_text, LifeCore_ParseTime, now, lv_label_set_text, LifeCore_Date, app_life_save ...
 */
static void action(lv_event_t *e)
{
    unsigned id = (unsigned)(uintptr_t)lv_event_get_user_data(e);
    const char *due;
    if (id == 0)
    {
        app_ui_life_close();
        return;
    }
    lv_obj_add_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_keyboard_set_textarea(s_keyboard, NULL);
    if (id == 1)
    {
        char text[48];
        due = lv_textarea_get_text(s_due);
        s_resolved = *due ? LifeCore_ParseTime(due, now()) : 0;
        s_preview = !*due || s_resolved > now();
        if (!s_preview)
            lv_label_set_text(s_status, "Invalid/past time. Use YYYY-MM-DD HH:MM");
        else
        {
            LifeCore_Date(s_resolved, text, sizeof(text));
            lv_label_set_text(s_status, text);
        }
    }
    else if (id == 2)
    {
        due = lv_textarea_get_text(s_due);
        if (*due && (!s_preview || !now() || s_resolved <= now()))
        {
            lv_label_set_text(s_status, "Preview reminder time before Save");
            return;
        }
        if (app_life_save(s_index, lv_textarea_get_text(s_text), *due ? s_resolved : 0))
        {
            s_edit_dirty = false;
            s_draft_valid = false;
            lv_label_set_text(s_status, "Saved in RAM; SD save pending");
        }
        else
            lv_label_set_text(s_status,
                              "Not saved: wait for SD, enter text, limit 160 UTF-8 bytes");
    }
    else if (id == 3)
    {
        if (app_life_delete(s_index))
        {
            lv_textarea_set_text(s_text, "");
            lv_textarea_set_text(s_due, "");
            s_edit_dirty = false;
            lv_label_set_text(s_status, "Deleted; Undo available for 10 seconds");
        }
    }
    else if (id == 7)
    {
        s_edit_dirty = false;
        s_draft_valid = false;
        selected(NULL);
    }
    else if (id == 5)
        lv_label_set_text(s_status,
                          app_life_undo() ? "Deletion undone" : "Undo expired or slot reused");
    else if (id == 6)
    {
        app_life_set_dnd(!app_life_dnd());
        lv_label_set_text(s_status, app_life_dnd() ? "Do not disturb on" : "Do not disturb off");
    }
    else
        app_life_mark_read();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：创建操作按钮（button）。
 * EN: LVGL main view and display task: create an action button (button).
 * 参数 / Parameters: lv_obj_t *parent, const char *text, unsigned id
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_btn_create, lv_label_create, lv_label_set_text, lv_obj_add_event_cb
 */
static void button(lv_obj_t *parent, const char *text, unsigned id)
{
    lv_obj_t *b = lv_btn_create(parent), *l = lv_label_create(b);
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
void app_ui_life_open(void)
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
    s_choice = lv_dropdown_create(s_root);
    lv_dropdown_set_options(s_choice,
                            "Note 1\nNote 2\nNote 3\nNote 4\nNote 5\nNote 6\nNote 7\nNote 8");
    lv_dropdown_set_selected(s_choice, s_index);
    lv_obj_add_event_cb(s_choice, selected, LV_EVENT_VALUE_CHANGED, NULL);
    s_text = lv_textarea_create(s_root);
    lv_obj_set_width(s_text, LV_PCT(100));
    lv_obj_set_height(s_text, 90);
    lv_textarea_set_max_length(s_text, 160);
    lv_textarea_set_placeholder_text(s_text, "笔记，最多 160 字节");
    lv_obj_add_event_cb(s_text, text_changed, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(s_text, editing, LV_EVENT_FOCUSED, NULL);
    s_due = lv_textarea_create(s_root);
    lv_obj_set_width(s_due, LV_PCT(100));
    lv_textarea_set_one_line(s_due, true);
    lv_textarea_set_max_length(s_due, 63);
    lv_textarea_set_placeholder_text(s_due, "提醒: YYYY-MM-DD HH:MM");
    lv_obj_add_event_cb(s_due, editing, LV_EVENT_FOCUSED, NULL);
    lv_obj_add_event_cb(s_due, time_changed, LV_EVENT_VALUE_CHANGED, NULL);
    s_status = lv_label_create(s_root);
    lv_obj_set_width(s_status, LV_PCT(100));
    lv_label_set_text(s_status, "保存时确认所显示的提醒时间");
    s_attachment = lv_label_create(s_root);
    lv_obj_set_width(s_attachment, LV_PCT(100));
    lv_label_set_text(s_attachment, "没有附件");
    s_extra = lv_dropdown_create(s_root);
    lv_obj_set_width(s_extra, LV_PCT(100));
    lv_dropdown_set_options(s_extra,
                            "Record voice\nStop recording/playback\nAttach last recording\nOpen "
                            "attachment\nSave cloud text attachment\nTranscribe voice "
                            "attachment\nImport reviewed transcript\nCopy note to task");
    {
        lv_obj_t *b = lv_btn_create(s_root), *l = lv_label_create(b);
        lv_label_set_text(l, "执行所选操作");
        lv_obj_add_event_cb(b, extra, LV_EVENT_CLICKED, NULL);
    }
    button(s_root, "预览提醒时间", 1);
    button(s_root, "保存笔记", 2);
    button(s_root, "删除所选笔记", 3);
    button(s_root, "撤销删除", 5);
    button(s_root, "放弃编辑", 7);
    button(s_root, "切换免打扰", 6);
    button(s_root, "标记通知已读", 4);
    s_history = lv_dropdown_create(s_root);
    lv_dropdown_set_options(s_history, "Newest\n2\n3\n4\n5\n6\n7\n8\n9\n10\n11\n12");
    lv_obj_add_event_cb(s_history, history, LV_EVENT_VALUE_CHANGED, NULL);
    s_messages = lv_label_create(s_root);
    lv_obj_set_width(s_messages, LV_PCT(100));
    lv_label_set_text(s_messages, "没有通知");
    s_keyboard = lv_keyboard_create(lv_layer_top());
    lv_obj_set_size(s_keyboard, LV_PCT(100), 140);
    lv_obj_align(s_keyboard, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_add_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(s_keyboard, keyboard, LV_EVENT_ALL, NULL);
    if (s_draft_valid)
    {
        s_loading = true;
        lv_textarea_set_text(s_text, s_draft);
        lv_textarea_set_text(s_due, s_draft_time);
        s_loading = false;
        s_preview = false;
    }
    else
        selected(NULL);
    s_revision = UINT32_MAX;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 app_ui_life_create；具体数据流见下面的调用和返回分支。
 * EN: Helper app_ui_life_create in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_obj_t *parent
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_btn_create, lv_label_create, lv_label_set_text, lv_obj_add_event_cb
 */
static void open(lv_event_t *e) { (void)e; app_ui_life_open(); }
void app_ui_life_create(lv_obj_t *parent)
{
    lv_obj_t *b = lv_btn_create(parent), *l = lv_label_create(b);
    lv_label_set_text(l, "Notes and reminders");
    lv_obj_add_event_cb(b, open, LV_EVENT_CLICKED, NULL);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：轮询推进（app_ui_life_poll）。
 * EN: LVGL main view and display task: poll/advance (app_ui_life_poll).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_life_revision, app_note_export_busy, strcmp, lv_label_get_text, app_note_export_status, lv_label_set_text, selected, history
 */
void app_ui_life_poll(void)
{
    unsigned revision = app_life_revision();
    if (s_root && (app_note_export_busy() || s_export_feedback))
    {
        if (strcmp(lv_label_get_text(s_status), app_note_export_status()))
            lv_label_set_text(s_status, app_note_export_status());
        s_export_feedback = app_note_export_busy();
    }
    if (!s_root || revision == s_revision)
        return;
    s_revision = revision;
    if (!s_edit_dirty && !s_draft_valid)
        selected(NULL);
    history(NULL);
}
