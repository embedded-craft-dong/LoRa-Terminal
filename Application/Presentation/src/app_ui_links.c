/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Presentation/src/app_ui_links.c
 * ZH: LVGL主界面与显示任务。所有控件由UI任务拥有；页面轮询不能越过服务直接控制底层。
 * EN: LVGL main view and display task.
 * 上下文 / Context: 由UI任务创建/修改LVGL对象；异步服务返回快照。 / The UI task owns LVGL objects;
 * asynchronous services return snapshots. 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_ui_links.h"
#include "app_links.h"
#include "app_cloud.h"
#include "app_audio.h"
#include "app_file_radio.h"
#include "app_settings.h"
#include "app_personal.h"
#include "app_mail.h"
#include "app_weather_cache.h"
#include "app_platform.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
static lv_obj_t *s_mail_status;
static lv_obj_t *s_ssid, *s_password, *s_message, *s_status, *s_keyboard;
static lv_obj_t *s_question, *s_key, *s_answer, *s_update_url, *s_asr_key, *s_file_status;
static app_cloud_snapshot_t s_cloud_view;
static uint32_t s_cloud_revision;
static bool s_question_edited;
static unsigned s_view_mode;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 question_edited；具体数据流见下面的调用和返回分支。
 * EN: Helper question_edited in LVGL main view and display task; see calls and return branches for
 * its data flow. 参数 / Parameters: lv_event_t *e 返回类型 / Return type: void
 */
static void question_edited(lv_event_t *e)
{
    (void)e;
    s_question_edited = true;
}
static lv_obj_t *s_city_list, *s_city_name, *s_city_lat, *s_city_lon;
static uint32_t s_city_revision = UINT32_MAX;
static lv_obj_t *s_search_results;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 select_city；具体数据流见下面的调用和返回分支。
 * EN: Helper select_city in LVGL main view and display task; see calls and return branches for its
 * data flow. 参数 / Parameters: lv_event_t *event 返回类型 / Return type: void 阅读下游调用 /
 * Follow calls: app_settings_read, lv_dropdown_get_selected, app_settings_update
 */
static void select_city(lv_event_t *event)
{
    app_settings_snapshot_t settings;
    (void)event;
    if (app_settings_read(&settings))
    {
        settings.value.selected_city = (uint8_t)lv_dropdown_get_selected(s_city_list);
        (void)app_settings_update(&settings.value, APP_SETTING_CITIES);
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 edit_city；具体数据流见下面的调用和返回分支。
 * EN: Helper edit_city in LVGL main view and display task; see calls and return branches for its
 * data flow. 参数 / Parameters: bool add 返回类型 / Return type: bool 阅读下游调用 / Follow calls:
 * app_settings_read, lv_textarea_get_text, strtod, strlen, strcpy, app_settings_update
 */
static bool edit_city(bool add)
{
    app_settings_snapshot_t settings;
    app_preferences_t *v = &settings.value;
    if (!app_settings_read(&settings))
        return false;
    if (add)
    {
        const char *name = lv_textarea_get_text(s_city_name),
                   *lat = lv_textarea_get_text(s_city_lat), *lon = lv_textarea_get_text(s_city_lon);
        char *end_lat, *end_lon;
        double a = strtod(lat, &end_lat), b = strtod(lon, &end_lon);
        if (v->city_count >= APP_CITY_COUNT || !*name ||
            strlen(name) >= sizeof(v->cities[0].name) || end_lat == lat || *end_lat ||
            end_lon == lon || *end_lon || !(a >= -90.0 && a <= 90.0 && b >= -180.0 && b <= 180.0))
            return false;
        strcpy(v->cities[v->city_count].name, name);
        v->cities[v->city_count].latitude_e4 = (int32_t)(a * 10000.0);
        v->cities[v->city_count].longitude_e4 = (int32_t)(b * 10000.0);
        v->selected_city = v->city_count++;
    }
    else
    {
        unsigned i;
        if (v->city_count <= 1U)
            return false;
        for (i = v->selected_city; i + 1U < v->city_count; ++i)
            v->cities[i] = v->cities[i + 1U];
        --v->city_count;
        v->selected_city = 0U;
    }
    return app_settings_update(v, APP_SETTING_CITIES);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：响应事件（keyboard_event）。
 * EN: LVGL main view and display task: handle an event (keyboard_event).
 * 参数 / Parameters: lv_event_t *event
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_event_get_code, lv_keyboard_set_textarea, lv_obj_add_flag
 */
static void keyboard_event(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_READY || lv_event_get_code(event) == LV_EVENT_CANCEL)
    {
        lv_keyboard_set_textarea(s_keyboard, NULL);
        lv_obj_add_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：响应事件（text_event）。
 * EN: LVGL main view and display task: handle an event (text_event).
 * 参数 / Parameters: lv_event_t *event
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_event_get_code, lv_keyboard_set_textarea, lv_event_get_target,
 * lv_obj_clear_flag
 */
static void text_event(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_FOCUSED)
    {
        lv_keyboard_set_textarea(s_keyboard, lv_event_get_target(event));
        lv_obj_clear_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 command；具体数据流见下面的调用和返回分支。
 * EN: Helper command in LVGL main view and display task; see calls and return branches for its data
 * flow. 参数 / Parameters: unsigned which 返回类型 / Return type: void 阅读下游调用 / Follow calls:
 * lv_obj_add_flag, lv_keyboard_set_textarea, app_links_wifi_power, app_links_wifi_join,
 * lv_textarea_get_text, lv_textarea_set_text, strlen, lv_label_set_text, app_personal_key_get,
 * app_cloud_question ...
 */
static void command(unsigned which)
{
    bool accepted = false;
    lv_obj_add_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_keyboard_set_textarea(s_keyboard, NULL);
    if (which == 26U)
        accepted = app_links_radio_retry();
    else if (which == 0U)
        accepted = app_links_wifi_power(true);
    else if (which == 1U)
        accepted = app_links_wifi_power(false);
    else if (which == 2U)
    {
        accepted =
            app_links_wifi_join(lv_textarea_get_text(s_ssid), lv_textarea_get_text(s_password));
        if (accepted)
            lv_textarea_set_text(s_password, "");
    }
    else if (which == 4U)
    {
        char key[129] = {0};
        if (strlen(lv_textarea_get_text(s_question)) > 256U)
        {
            lv_label_set_text(s_status,
                              "Question exceeds 256 UTF-8 bytes; shorten it before sending");
            return;
        }
        const char *input = lv_textarea_get_text(s_key);
        if (!*input)
            app_personal_key_get(0, key);
        accepted = app_cloud_question(lv_textarea_get_text(s_question), *input ? input : key);
        memset(key, 0, sizeof(key));
        if (accepted)
            lv_textarea_set_text(s_key, "");
    }
    else if (which == 5U)
    {
        app_settings_snapshot_t settings;
        accepted = app_settings_read(&settings) &&
                   app_cloud_weather_at(&settings.value.cities[settings.value.selected_city]);
    }
    else if (which == 25U)
    {
        char cached[384];
        uint32_t saved;
        if (app_weather_cache_read(cached, sizeof(cached), &saved))
        {
            lv_label_set_text_fmt(s_answer, "Saved forecast (not live), timestamp %lu\n%s",
                                  (unsigned long)saved, cached);
            accepted = true;
        }
    }
    else if (which == 10U)
        accepted = app_audio_record_voice();
    else if (which == 11U)
    {
        app_audio_stop();
        accepted = true;
    }
    else if (which == 12U)
    {
        app_audio_snapshot_t audio;
        char key[129] = {0};
        const char *input = lv_textarea_get_text(s_asr_key);
        if (!*input)
            app_personal_key_get(1, key);
        accepted = app_audio_read(&audio) && app_cloud_transcribe(audio.path, *input ? input : key);
        memset(key, 0, sizeof(key));
        if (accepted)
        {
            lv_textarea_set_text(s_asr_key, "");
            s_question_edited = false;
        }
    }
    else if (which == 23U)
        accepted = app_cloud_search_city(lv_textarea_get_text(s_city_name));
    else if (which == 24U)
    {
        app_city_t city;
        char coord[24];
        accepted = app_cloud_city_result(lv_dropdown_get_selected(s_search_results), &city);
        if (accepted)
        {
            lv_textarea_set_text(s_city_name, city.name);
            snprintf(coord, sizeof(coord), "%.4f", (double)city.latitude_e4 / 10000.0);
            lv_textarea_set_text(s_city_lat, coord);
            snprintf(coord, sizeof(coord), "%.4f", (double)city.longitude_e4 / 10000.0);
            lv_textarea_set_text(s_city_lon, coord);
            lv_label_set_text(s_status, "Review city and coordinates, then Add city");
        }
    }
    else if (which == 21U)
        accepted = app_mail_send(lv_textarea_get_text(s_message));
    else if (which == 22U)
    {
        app_mail_cancel();
        accepted = true;
    }
    else if (which == 19U || which == 20U)
    {
        lv_obj_t *field = which == 19U ? s_key : s_asr_key;
        accepted = app_personal_key_set(which == 19U ? 0U : 1U, lv_textarea_get_text(field));
        if (accepted)
        {
            lv_textarea_set_text(field, "");
            lv_label_set_text(s_status, "Key save pending (plaintext SD); empty input deletes it");
        }
    }
    else if (which == 17U)
        accepted = app_links_wifi_flash();
    else if (which == 13U)
    {
        app_audio_snapshot_t a;
        accepted =
            app_audio_read(&a) && a.state == APP_AUDIO_IDLE && app_file_radio_send(a.path, false);
    }
    else if (which == 14U)
        accepted = app_file_radio_arm();
    else if (which == 15U)
    {
        app_file_radio_cancel();
        accepted = true;
    }
    else if (which == 16U)
    {
        app_file_radio_snapshot_t f;
        accepted = app_file_radio_read(&f) && !f.busy && !f.failed && f.done == f.total &&
                   f.total && app_audio_play(f.path);
    }
    else if (which == 18U)
        accepted = app_cloud_read_web(lv_textarea_get_text(s_update_url));
    else if (which == 9U)
        accepted = app_cloud_download(lv_textarea_get_text(s_update_url));
    else if (which == 7U || which == 8U)
        accepted = edit_city(which == 7U);
    else if (which == 6U)
    {
        app_cloud_cancel();
        accepted = true;
    }
    else
        accepted = app_links_send(lv_textarea_get_text(s_message));
    if (!accepted)
        lv_label_set_text(s_status, "忙碌或输入无效");
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：分派用户操作（action）。
 * EN: LVGL main view and display task: dispatch a user action (action).
 * 参数 / Parameters: lv_event_t *event
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: command, lv_event_get_user_data
 */
static void action(lv_event_t *event)
{
    command((unsigned)(uintptr_t)lv_event_get_user_data(event));
}
typedef struct
{
    lv_obj_t *choice;
    const uint8_t *ids;
    unsigned count;
} action_menu_t;
static action_menu_t s_menus[4];
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 run_menu；具体数据流见下面的调用和返回分支。
 * EN: Helper run_menu in LVGL main view and display task; see calls and return branches for its
 * data flow. 参数 / Parameters: lv_event_t *event 返回类型 / Return type: void 阅读下游调用 /
 * Follow calls: lv_event_get_user_data, lv_dropdown_get_selected, command
 */
static void run_menu(lv_event_t *event)
{
    action_menu_t *menu = lv_event_get_user_data(event);
    unsigned index = lv_dropdown_get_selected(menu->choice);
    if (index < menu->count)
        command(menu->ids[index]);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 menu；具体数据流见下面的调用和返回分支。
 * EN: Helper menu in LVGL main view and display task; see calls and return branches for its data
 * flow. 参数 / Parameters: lv_obj_t *parent, unsigned index, const char *options, const char
 * *title, const uint8_t *ids, unsigned count 返回类型 / Return type: void 阅读下游调用 / Follow
 * calls: lv_dropdown_create, lv_obj_set_width, LV_PCT, lv_dropdown_set_options, lv_btn_create,
 * lv_label_create, lv_label_set_text, lv_obj_center, lv_obj_add_event_cb
 */
static void menu(lv_obj_t *parent, unsigned index, const char *options, const char *title,
                 const uint8_t *ids, unsigned count)
{
    lv_obj_t *b, *label;
    action_menu_t *m = &s_menus[index];
    m->choice = lv_dropdown_create(parent);
    m->ids = ids;
    m->count = count;
    lv_obj_set_width(m->choice, LV_PCT(100));
    lv_dropdown_set_options(m->choice, options);
    b = lv_btn_create(parent);
    label = lv_label_create(b);
    lv_obj_set_width(b, LV_PCT(100));
    lv_label_set_text(label, title);
    lv_obj_center(label);
    lv_obj_add_event_cb(b, run_menu, LV_EVENT_CLICKED, m);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 textbox；具体数据流见下面的调用和返回分支。
 * EN: Helper textbox in LVGL main view and display task; see calls and return branches for its data
 * flow. 参数 / Parameters: lv_obj_t *parent, const char *hint, unsigned max, bool secret 返回类型 /
 * Return type: lv_obj_t * 阅读下游调用 / Follow calls: lv_textarea_create, lv_obj_set_width,
 * LV_PCT, lv_textarea_set_one_line, lv_textarea_set_placeholder_text, lv_textarea_set_max_length,
 * lv_textarea_set_password_mode, lv_obj_add_event_cb
 */
static lv_obj_t *textbox(lv_obj_t *parent, const char *hint, unsigned max, bool secret)
{
    lv_obj_t *obj = lv_textarea_create(parent);
    lv_obj_set_width(obj, LV_PCT(100));
    lv_textarea_set_one_line(obj, true);
    lv_textarea_set_placeholder_text(obj, hint);
    lv_textarea_set_max_length(obj, max);
    lv_textarea_set_password_mode(obj, secret);
    lv_obj_add_event_cb(obj, text_event, LV_EVENT_FOCUSED, NULL);
    return obj;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：创建操作按钮（button）。
 * EN: LVGL main view and display task: create an action button (button).
 * 参数 / Parameters: lv_obj_t *parent, const char *title, unsigned id
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_btn_create, lv_label_create, lv_obj_set_width, LV_PCT,
 * lv_label_set_text, lv_obj_center, lv_obj_add_event_cb
 */
static void button(lv_obj_t *parent, const char *title, unsigned id)
{
    lv_obj_t *obj = lv_btn_create(parent), *label = lv_label_create(obj);
    lv_obj_set_width(obj, LV_PCT(100));
    lv_label_set_text(label, title);
    lv_obj_center(label);
    lv_obj_add_event_cb(obj, action, LV_EVENT_CLICKED, (void *)(uintptr_t)id);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 app_ui_links_create；具体数据流见下面的调用和返回分支。
 * EN: Helper app_ui_links_create in LVGL main view and display task; see calls and return branches
 * for its data flow. 参数 / Parameters: lv_obj_t *parent 返回类型 / Return type: void 阅读下游调用
 * / Follow calls: lv_label_create, lv_label_set_text, lv_obj_set_width, LV_PCT,
 * lv_label_set_long_mode, menu, textbox, button, lv_obj_add_event_cb, lv_textarea_set_one_line ...
 */
void app_ui_links_create_mode(lv_obj_t *parent, unsigned mode)
{
    static const uint8_t wifi_ids[] = {0, 1, 17}, radio_ids[] = {3, 21, 22, 13, 14, 15, 16, 26},
                         audio_ids[] = {10, 11, 12, 20}, weather_ids[] = {5, 23, 24, 7, 8, 25};
    s_view_mode = mode;
    s_status = lv_label_create(parent);
    lv_obj_set_width(s_status, LV_PCT(100));
    lv_label_set_long_mode(s_status, LV_LABEL_LONG_WRAP);
    lv_label_set_text(s_status, "等待连接");
    if (mode == 0U)
    {
        menu(parent, 0, "Wi-Fi on\nWi-Fi off\nESP flashing (10 min)", "Apply Wi-Fi action",
             wifi_ids, 3);
        s_ssid = textbox(parent, "Wi-Fi SSID", 32U, false);
        s_password = textbox(parent, "Wi-Fi 密码", 64U, true);
        button(parent, "连接 Wi-Fi", 2U);
    }
    if (mode == 1U)
    {
        s_message = textbox(parent, "消息内容，最多 48 字节", 48U, false);
        menu(parent, 1,
             "Send short message\nSend saved mail\nCancel mail\nSend last recording\nReceive voice "
             "(5 "
             "min)\nCancel file transfer\nPlay received voice\nReconfigure LoRa module",
             "执行消息操作", radio_ids, 8);
        s_mail_status = lv_label_create(parent);
        lv_obj_set_width(s_mail_status, LV_PCT(100));
        s_file_status = lv_label_create(parent);
        lv_obj_set_width(s_file_status, LV_PCT(100));
    }
    if (mode == 2U)
    {
        s_asr_key = textbox(parent, "SiliconFlow ASR key", 128U, true);
        menu(parent, 2,
             "Record voice question\nFinish recording\nUpload / transcribe\nSave ASR key "
             "(plaintext SD)",
             "执行语音操作", audio_ids, 4);
        s_question = textbox(parent, "Review question (send up to 256 bytes)", 256U, false);
        lv_obj_add_event_cb(s_question, question_edited, LV_EVENT_VALUE_CHANGED, NULL);
        lv_textarea_set_one_line(s_question, false);
        lv_obj_set_height(s_question, 80);
        s_key = textbox(parent, "DeepSeek API key", 128U, true);
        button(parent, "保存 AI 密钥到 SD (明文)", 19U);
        button(parent, "发送提问", 4U);
    }
    if (mode == 3U)
    {
        s_city_list = lv_dropdown_create(parent);
        lv_obj_set_width(s_city_list, LV_PCT(100));
        lv_dropdown_set_options(s_city_list, "天津北辰");
        lv_obj_add_event_cb(s_city_list, select_city, LV_EVENT_VALUE_CHANGED, NULL);
        s_city_name = textbox(parent, "城市名称", 31U, false);
        s_search_results = lv_dropdown_create(parent);
        lv_dropdown_set_options(s_search_results,
                                "Result 1\nResult 2\nResult 3\nResult 4\nResult 5");
        s_city_lat = textbox(parent, "纬度，例如 39.22", 12U, false);
        s_city_lon = textbox(parent, "经度，例如 117.13", 12U, false);
        menu(parent, 3,
             "Refresh selected city\nSearch city name\nUse selected search result\nAdd city (up to "
             "8)\nDelete selected city\nView saved forecast",
             "执行天气操作", weather_ids, 6);
    }
    if (mode == 4U)
    {
        s_update_url = textbox(parent, "HTTPS URL: text page or firmware", 448U, false);
        button(parent, "阅读轻量网页", 18U);
        button(parent, "下载固件到 SD", 9U);
        button(parent, "取消请求", 6U);
    }
    if (mode >= 2U)
    {
        s_answer = lv_label_create(parent);
        lv_obj_set_width(s_answer, LV_PCT(100));
        lv_label_set_long_mode(s_answer, LV_LABEL_LONG_WRAP);
        lv_label_set_text(s_answer, "等待服务回复");
    }
    s_city_revision = s_cloud_revision = UINT32_MAX;
    s_question_edited = false;
    s_keyboard = lv_keyboard_create(lv_layer_top());
    lv_obj_set_size(s_keyboard, LV_PCT(100), 140);
    lv_obj_align(s_keyboard, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_add_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(s_keyboard, keyboard_event, LV_EVENT_ALL, NULL);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：刷新状态（app_ui_links_refresh）。
 * EN: LVGL main view and display task: refresh state (app_ui_links_refresh).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_mail_read, lv_label_set_text_fmt, app_platform_device_id,
 * app_personal_peer, app_file_radio_read, app_settings_read, snprintf, lv_dropdown_set_options,
 * lv_dropdown_set_selected, app_cloud_read ...
 */
void app_ui_links_refresh(void)
{
    app_mail_snapshot_t mail;
    static const char *states[] = {"Idle", "Saving ID", "Sending", "Peer saved", "Failed"};
    if (s_mail_status && app_mail_read(&mail))
        lv_label_set_text_fmt(s_mail_status, "My ID %08lX / peer %08lX\nMail: %s%s",
                              (unsigned long)app_platform_device_id(),
                              (unsigned long)app_personal_peer(),
                              mail.state <= APP_MAIL_FAILED ? states[mail.state] : "Unknown",
                              mail.receiving ? " / saving incoming" : "");
    app_links_snapshot_t view;
    app_file_radio_snapshot_t file;
    if (s_file_status && app_file_radio_read(&file))
        lv_label_set_text_fmt(s_file_status, "File: %s %lu/%lu\n%s",
                              file.busy     ? "Transferring"
                              : file.failed ? "Failed; partial kept"
                              : file.armed  ? "Receive armed"
                                            : "Idle",
                              (unsigned long)file.done, (unsigned long)file.total, file.path);
    app_settings_snapshot_t settings;
    if (s_city_list && app_settings_read(&settings) && settings.revision != s_city_revision)
    {
        char options[APP_CITY_COUNT * 33U];
        unsigned i, used = 0U;
        options[0] = 0;
        for (i = 0U; i < settings.value.city_count; ++i)
        {
            int n = snprintf(options + used, sizeof(options) - used, "%s%s", i ? "\n" : "",
                             settings.value.cities[i].name);
            if (n < 0 || (unsigned)n >= sizeof(options) - used)
                break;
            used += (unsigned)n;
        }
        lv_dropdown_set_options(s_city_list, options);
        lv_dropdown_set_selected(s_city_list, settings.value.selected_city);
        s_city_revision = settings.revision;
    }
    static const char *const names[APP_WIFI_STATE_COUNT] = {"Off",   "Starting",   "Configuring",
                                                            "Ready", "Connecting", "Online",
                                                            "Error", "Sync time",  "Read time"};
    if (s_answer && app_cloud_read(&s_cloud_view) && s_cloud_view.revision != s_cloud_revision)
    {
        s_cloud_revision = s_cloud_view.revision;
        if (s_cloud_view.transcript && s_cloud_view.state == APP_CLOUD_DONE)
        {
            /* Keep the full transcript visible without allocating a duplicate 4 KB label.
             * Never silently truncate an overlong transcript into a sendable question. */
            if (s_question && !s_question_edited)
            {
                if (strlen(s_cloud_view.text) <= 256U)
                    lv_textarea_set_text(s_question, s_cloud_view.text);
                else
                {
                    lv_textarea_set_text(s_question, "");
                    lv_textarea_set_placeholder_text(
                        s_question, "Transcript too long: type a shorter question");
                }
            }
            lv_label_set_text_static(s_answer, s_cloud_view.text);
        }
        else
            lv_label_set_text_static(s_answer, s_cloud_view.text);
    }
    if (!s_status || !app_links_read(&view))
        return;
    if (s_view_mode == 0U)
        lv_label_set_text_fmt(s_status, "Wi-Fi: %s (%u/3)",
                              view.esp_flashing ? "Flashing"
                                                : ((unsigned)view.wifi_state < APP_WIFI_STATE_COUNT
                                                       ? names[view.wifi_state]
                                                       : "Unknown"),
                              (unsigned)view.wifi_retry_attempts);
    else if (s_view_mode == 1U)
        lv_label_set_text_fmt(s_status, "LoRa: %s  ACK %lu  RX %lu\n%s",
                              view.radio_config == 7U ? "Module error; reconfigure"
                              : view.radio_config != 6U ? "Configuring module"
                              : view.radio_waiting ? "Sending"
                              : view.radio_failed ? "No ACK"
                                                  : "Ready",
                              (unsigned long)view.radio_acked, (unsigned long)view.radio_received,
                              view.radio_message);
    else
        lv_label_set_text_fmt(
            s_status, "Wi-Fi: %s",
            (unsigned)view.wifi_state < APP_WIFI_STATE_COUNT ? names[view.wifi_state] : "Unknown");
}

void app_ui_links_close(void)
{
    if (s_keyboard)
    {
        lv_keyboard_set_textarea(s_keyboard, NULL);
        lv_obj_del(s_keyboard);
    }
    s_mail_status = s_ssid = s_password = s_message = s_status = s_keyboard = NULL;
    s_question = s_key = s_answer = s_update_url = s_asr_key = s_file_status = NULL;
    s_city_list = s_city_name = s_city_lat = s_city_lon = s_search_results = NULL;
    memset(s_menus, 0, sizeof(s_menus));
}
void app_ui_links_create(lv_obj_t *parent)
{
    app_ui_links_create_mode(parent, 0U);
}
