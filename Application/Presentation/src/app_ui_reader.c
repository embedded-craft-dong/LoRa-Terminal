/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Presentation/src/app_ui_reader.c
 * ZH: LVGL主界面与显示任务。所有控件由UI任务拥有；页面轮询不能越过服务直接控制底层。
 * EN: LVGL main view and display task.
 * 上下文 / Context: 由UI任务创建/修改LVGL对象；异步服务返回快照。 / The UI task owns LVGL objects; asynchronous services return snapshots.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_ui_palette.h"
#include "app_ui_reader.h"
#include "app_ui_shell.h"
#include "app_media.h"
#include "app_runtime.h"
#include "app_text_page.h"
#include <string.h>
#include <stdio.h>
/* UI owner only; file/directory operations remain in the storage task. */
static lv_obj_t *s_root, *s_title, *s_body, *s_position;
static uint32_t s_generation, s_size, s_page;
static unsigned s_scan, s_visited;
static bool s_file, s_dir, s_load;
static char s_path[APP_STORAGE_PATH_BYTES];
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 call；具体数据流见下面的调用和返回分支。
 * EN: Helper call in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: app_file_operation_t op, const char *path, uint32_t offset, unsigned bytes, app_file_reply_t *a
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset, snprintf, app_media_call
 */
static bool call(app_file_operation_t op, const char *path, uint32_t offset, unsigned bytes,
                 app_file_reply_t *a)
{
    app_file_request_t q;
    memset(a, 0, sizeof(*a));
    memset(&q, 0, sizeof(q));
    q.operation = op;
    q.generation = s_generation;
    q.offset_bytes = offset;
    q.size_bytes = (uint16_t)bytes;
    if (path)
        snprintf(q.path, sizeof(q.path), "%s", path);
    return app_media_call(&q, a);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：关闭/释放（close_file）。
 * EN: LVGL main view and display task: close/release (close_file).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: call
 */
static void close_file(void)
{
    app_file_reply_t a;
    if (s_file)
        (void)call(APP_FILE_CLOSE, NULL, 0, 0, &a);
    s_file = false;
    s_load = false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：关闭/释放（app_ui_reader_close）。
 * EN: LVGL main view and display task: close/release (app_ui_reader_close).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: close_file, call, lv_obj_del, app_media_release
 */
void app_ui_reader_close(void)
{
    app_file_reply_t a;
    if (!s_root)
        return;
    close_file();
    if (s_dir)
        (void)call(APP_FILE_DIR_CLOSE, NULL, 0, 0, &a);
    s_dir = false;
    s_scan = 0;
    lv_obj_del(s_root);
    s_root = NULL;
    app_media_release(APP_MEDIA_READER);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：响应事件（event）。
 * EN: LVGL main view and display task: handle an event (event).
 * 参数 / Parameters: lv_event_t *e
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_event_get_user_data, app_ui_reader_close, close_file
 */
static void event(lv_event_t *e)
{
    unsigned id = (unsigned)(uintptr_t)lv_event_get_user_data(e);
    if (id == 0U)
    {
        app_ui_reader_close();
        return;
    }
    if (id == 1U)
    {
        close_file();
        s_scan = s_dir ? 2U : 1U;
        s_visited = 0U;
        return;
    }
    if (!s_file || s_scan)
        return;
    if (id == 2U && s_page)
    {
        --s_page;
        s_load = true;
    }
    if (id == 3U && s_size && s_page < (s_size - 1U) / APP_TEXT_PAGE_BYTES)
    {
        ++s_page;
        s_load = true;
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：打开（open_reader）。
 * EN: LVGL main view and display task: open (open_reader).
 * 参数 / Parameters: lv_event_t *e
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_media_acquire, app_runtime_storage_read, lv_obj_create, lv_scr_act, lv_obj_add_flag, lv_obj_set_pos, lv_obj_set_size, LV_PCT, lv_obj_set_flex_flow, lv_obj_set_style_pad_all ...
 */
void app_ui_reader_open(void)
{
    app_storage_snapshot_t sd;
    lv_obj_t *row;
    unsigned i;
    static const char *const names[] = {"下一本", "<", ">"};
    if (s_root || !app_media_acquire(APP_MEDIA_READER))
        return;
    app_runtime_storage_read(&sd);
    s_generation = sd.generation;
    s_page = 0;
    s_visited = 0;
    s_scan = 1U;
    s_root = lv_obj_create(app_ui_content_parent());
    lv_obj_add_flag(s_root, LV_OBJ_FLAG_FLOATING);
    lv_obj_set_style_border_width(s_root, 0, 0);
    lv_obj_set_style_radius(s_root, 0, 0);
    lv_obj_set_style_pad_all(s_root, 0, 0);
    lv_obj_set_style_bg_opa(s_root, LV_OPA_TRANSP, 0);
    lv_obj_set_pos(s_root, 0, 0);
    lv_obj_set_size(s_root, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_flow(s_root, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(s_root, 0, 0);
    lv_obj_set_style_bg_color(s_root, lv_color_hex(UI_BG), 0);
    lv_obj_set_style_text_color(s_root, lv_color_hex(UI_TEXT), 0);
    s_title = lv_label_create(s_root);
    lv_obj_set_width(s_title, LV_PCT(100));
    lv_label_set_text(s_title, "正在打开 books/");
    row = lv_obj_create(s_root);
    lv_obj_set_width(row, LV_PCT(100));
    lv_obj_set_flex_grow(row, 1);
    lv_obj_set_style_radius(row, 0, 0); /* A rectangular text viewport has no fixed corner pixels over scrolling glyphs. */
    lv_obj_set_style_pad_all(row, 2, 0);
    s_body = lv_label_create(row);
    lv_obj_set_style_text_color(s_body, lv_color_hex(UI_TEXT), 0);
    lv_obj_set_width(s_body, LV_PCT(100));
    lv_label_set_text(s_body, "");
    s_position = lv_label_create(s_root);
    lv_label_set_text(s_position, "UTF-8 文本");
    row = lv_obj_create(s_root);
    lv_obj_set_size(row, LV_PCT(100), 40);
    lv_obj_set_style_pad_all(row, 2, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    for (i = 0; i < 3U; ++i)
    {
        lv_obj_t *b = lv_btn_create(row), *l = lv_label_create(b);
        lv_obj_set_size(b,i==0?80:44,32);
        lv_obj_set_style_pad_all(b, 2, 0);
        lv_label_set_text(l, names[i]);
        lv_obj_add_event_cb(b, event, LV_EVENT_CLICKED, (void *)(uintptr_t)(i+1U));
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：打开（app_ui_reader_open_path）。
 * EN: LVGL main view and display task: open (app_ui_reader_open_path).
 * 参数 / Parameters: const char *path
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: strlen, app_storage_path_valid, open_reader, strcpy
 */
bool app_ui_reader_open_path(const char *path)
{
    if (s_root || !path || strlen(path) >= sizeof(s_path) || !app_storage_path_valid(path))
        return false;
    app_ui_reader_open();
    if (!s_root)
        return false;
    strcpy(s_path, path);
    s_scan = 3U;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 app_ui_reader_create；具体数据流见下面的调用和返回分支。
 * EN: Helper app_ui_reader_create in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_obj_t *parent
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_btn_create, lv_label_create, lv_obj_set_width, LV_PCT, lv_label_set_text, lv_obj_center, lv_obj_add_event_cb
 */
static void open_reader(lv_event_t *e) { (void)e; app_ui_reader_open(); }
void app_ui_reader_create(lv_obj_t *parent)
{
    lv_obj_t *b = lv_btn_create(parent), *l = lv_label_create(b);
    lv_obj_set_width(b, LV_PCT(100));
    lv_label_set_text(l, "SD text reader");
    lv_obj_center(l);
    lv_obj_add_event_cb(b, open_reader, LV_EVENT_CLICKED, NULL);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：轮询推进（app_ui_reader_poll）。
 * EN: LVGL main view and display task: poll/advance (app_ui_reader_poll).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_runtime_storage_read, close_file, lv_label_set_text, call, strcmp, snprintf, app_text_page, lv_obj_scroll_to_y, lv_obj_get_parent, lv_label_set_text_fmt
 */
void app_ui_reader_poll(void)
{
    app_storage_snapshot_t sd;
    app_file_reply_t a;
    if (!s_root)
        return;
    app_runtime_storage_read(&sd);
    if (sd.state != APP_STORAGE_READY || sd.generation != s_generation)
    {
        close_file();
        s_scan = 0;
        lv_label_set_text(s_title, "SD 卡已拔出或更换");
        return;
    }
    if (s_scan == 1U)
    {
        s_dir = call(APP_FILE_DIR_OPEN, "books", 0, 0, &a);
        s_scan = s_dir ? 2U : 0U;
        if (!s_dir)
            lv_label_set_text(s_title, "Create books/ with UTF-8 .txt files");
        return;
    }
    if (s_scan == 2U)
    {
        size_t n;
        bool ok = call(APP_FILE_DIR_NEXT, NULL, 0, 0, &a);
        n = ok ? a.size_bytes : 0U;
        if (!n || ++s_visited > 512U)
        {
            (void)call(APP_FILE_DIR_CLOSE, NULL, 0, 0, &a);
            s_dir = false;
            s_scan = 0;
            lv_label_set_text(s_title, "End of books; Next book restarts");
            return;
        }
        if (!a.directory && n > 4U && n + 7U < sizeof(s_path) &&
            (!strcmp((char *)a.data + n - 4U, ".txt") || !strcmp((char *)a.data + n - 4U, ".TXT")))
        {
            snprintf(s_path, sizeof(s_path), "books/%s", (char *)a.data);
            s_scan = 3U;
        }
        return;
    }
    if (s_scan == 3U)
    {
        s_file = call(APP_FILE_OPEN_READ, s_path, 0, 0, &a);
        s_size = a.file_size_bytes;
        s_page = 0;
        s_scan = 0;
        lv_label_set_text(s_title, s_file ? s_path : "Cannot open book");
        s_load = s_file;
        return;
    }
    if (s_load && s_file)
    {
        char text[APP_TEXT_READ_BYTES + 1U];
        s_load = false;
        if (!call(APP_FILE_READ_AT, NULL, s_page * APP_TEXT_PAGE_BYTES, APP_TEXT_READ_BYTES, &a))
        {
            close_file();
            lv_label_set_text(s_title, "Read failed; reopen book");
            return;
        }
        app_text_page(a.data, a.size_bytes, s_page == 0U, text, sizeof(text));
        lv_label_set_text(s_body, text);
        lv_obj_scroll_to_y(lv_obj_get_parent(s_body), 0, LV_ANIM_OFF);
        lv_label_set_text_fmt(
            s_position, "%lu / %lu", (unsigned long)s_page + 1U,
            (unsigned long)(s_size ? (s_size - 1U) / APP_TEXT_PAGE_BYTES + 1U : 1U));
    }
}
