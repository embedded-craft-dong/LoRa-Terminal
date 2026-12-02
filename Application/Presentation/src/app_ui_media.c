/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Presentation/src/app_ui_media.c
 * ZH: LVGL主界面与显示任务。所有控件由UI任务拥有；页面轮询不能越过服务直接控制底层。
 * EN: LVGL main view and display task.
 * 上下文 / Context: 由UI任务创建/修改LVGL对象；异步服务返回快照。 / The UI task owns LVGL objects; asynchronous services return snapshots.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_ui_media.h"
#include "app_media.h"
#include "app_runtime.h"
#include "app_r565.h"
#include "app_platform.h"
#include "app_display.h"
#include "cmsis_os2.h"
#include <string.h>
#include <stdio.h>
#define PHOTO_COUNT 40U
/* One viewer/decoder owner; no full-frame allocation on the F427. */
static char s_paths[PHOTO_COUNT][APP_STORAGE_PATH_BYTES];
static unsigned s_count, s_index, s_visited, s_scan;
static uint32_t s_generation;
static uint16_t s_sw, s_sh, s_w, s_h;
static bool s_open, s_registered;

static lv_obj_t *s_overlay, *s_image, *s_label;
static char s_source[APP_STORAGE_PATH_BYTES + 2U];
/* Two bounded CPU caches are borrowed from the LVGL pool only while the viewer
 * exists. Storage exclusively owns the pending half until its reply is taken.
 * 文件预读与LCD传输可以并行；任一超时/退出都先排空回复，随后才释放缓存。 */
#define PHOTO_CACHE_BYTES APP_STORAGE_BULK_BYTES
#define PHOTO_WAIT_MS 150U
static uint8_t *s_cache;
static struct
{
    uint32_t offset;
    uint16_t size;
    bool valid;
} s_blocks[2];
static bool s_lease, s_closing, s_pending, s_ready, s_need_load, s_show_pending;
static bool s_fault_visible;
static unsigned s_pending_slot;
static uint16_t s_pending_bytes;
static uint32_t s_file_size, s_pending_at;
static app_ui_media_stats_t s_stats;
static void start_cleanup(void)
{
    if (!s_lease || s_closing)
        return;
    s_ready = s_open = false;
    s_show_pending = false;
    lv_img_cache_invalidate_src(NULL); /* Decoder close never owns the file/cache. */
    app_media_abort(APP_MEDIA_PHOTO, s_generation, s_pending);
    s_pending = false; /* Cleanup now owns that reply and the buffer lifetime. */
    s_closing = true;
    s_blocks[0].valid = s_blocks[1].valid = false;
}
static void cache_fault(void)
{
    ++s_stats.failures;
    s_fault_visible = true;
    s_scan = 0U;
    s_need_load = false;
    start_cleanup();
}
static void pump_cleanup(void)
{
    app_media_poll();
    if (s_closing && app_media_quiescent())
    {
        app_media_release(APP_MEDIA_PHOTO);
        s_lease = s_closing = false;
        if (s_cache)
            lv_mem_free(s_cache);
        s_cache = NULL;
    }
}
static bool collect_bulk(void)
{
    app_file_reply_t reply;
    if (!s_pending)
        return true;
    if (!app_storage_take(APP_STORAGE_MEDIA, &reply))
        return false;
    s_pending = false;
    if (reply.status != APP_FILE_OK || reply.generation != s_generation ||
        reply.size_bytes != s_pending_bytes)
    {
        cache_fault();
        return false;
    }
    s_blocks[s_pending_slot].size = reply.size_bytes;
    s_blocks[s_pending_slot].valid = true;
    s_stats.bytes_read += reply.size_bytes;
    return true;
}
static int cache_slot(uint32_t offset)
{
    unsigned i;
    for (i = 0; i < 2U; ++i)
        if (s_blocks[i].valid && offset >= s_blocks[i].offset &&
            offset - s_blocks[i].offset < s_blocks[i].size)
            return (int)i;
    return -1;
}
static bool submit_bulk(uint32_t offset, unsigned slot)
{
    app_file_request_t request;
    unsigned count;
    if (!s_cache || !s_open || s_pending || s_closing || offset >= s_file_size)
        return false;
    count = s_file_size - offset;
    if (count > PHOTO_CACHE_BYTES)
        count = PHOTO_CACHE_BYTES;
    memset(&request, 0, sizeof(request));
    request.operation = APP_FILE_READ_AT_BULK;
    request.generation = s_generation;
    request.offset_bytes = offset;
    request.size_bytes = (uint16_t)count;
    request.read_buffer = s_cache + slot * PHOTO_CACHE_BYTES;
    if (!app_storage_submit(APP_STORAGE_MEDIA, &request))
        return false;
    s_blocks[slot].valid = false;
    s_blocks[slot].offset = offset;
    s_pending_slot = slot;
    s_pending_bytes = (uint16_t)count;
    s_pending_at = app_platform_time_ms();
    s_pending = true;
    ++s_stats.bulk_requests;
    return true;
}
static bool wait_bulk(void)
{
    uint32_t start = app_platform_time_ms();
    bool waited = false;
    while (s_pending)
    {
        if (collect_bulk())
            break;
        if (!s_pending)
            return false;
        if (!waited)
        {
            ++s_stats.wait_count;
            waited = true;
        }
        if ((uint32_t)(app_platform_time_ms() - s_pending_at) >= PHOTO_WAIT_MS)
        {
            s_stats.wait_ms += app_platform_time_ms() - start;
            cache_fault();
            return false;
        }
        app_display_process(); /* Retire LCD DMA while the next SD batch is produced. */
        osDelay(1U); /* Audio/storage tasks run; this is a bounded miss, not one wait per row. */
    }
    if (waited)
        s_stats.wait_ms += app_platform_time_ms() - start;
    return !s_closing;
}
static int ensure_block(uint32_t offset, int protect)
{
    int slot;
    if (!s_ready || !s_cache)
        return -1;
    (void)collect_bulk();
    slot = cache_slot(offset);
    if (slot >= 0)
    {
        ++s_stats.cache_hits;
        return slot;
    }
    if (s_pending && !wait_bulk())
        return -1;
    slot = cache_slot(offset);
    if (slot >= 0)
        return slot;
    if (s_closing)
        return -1;
    slot = protect == 0 ? 1 : 0;
    if (!submit_bulk(offset / PHOTO_CACHE_BYTES * PHOTO_CACHE_BYTES, (unsigned)slot) ||
        !wait_bulk())
        return -1;
    return cache_slot(offset);
}
static void prefetch_after(unsigned slot)
{
    uint32_t next = s_blocks[slot].offset + PHOTO_CACHE_BYTES;
    (void)collect_bulk();
    if (!s_pending && !s_closing && next < s_file_size && cache_slot(next) < 0)
        (void)submit_bulk(next, slot ^ 1U);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 request；具体数据流见下面的调用和返回分支。
 * EN: Helper request in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: app_file_operation_t op, const char *path, uint32_t offset, unsigned size, app_file_reply_t *reply
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset, snprintf, app_media_call
 */
static bool request(app_file_operation_t op, const char *path, uint32_t offset, unsigned size,
                    app_file_reply_t *reply)
{
    app_file_request_t q;
    memset(&q, 0, sizeof(q));
    q.operation = op;
    q.generation = s_generation;
    q.offset_bytes = offset;
    q.size_bytes = (uint16_t)size;
    if (path)
        snprintf(q.path, sizeof(q.path), "%s", path);
    return app_media_call(&q, reply);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：关闭/释放（close_file）。
 * EN: LVGL main view and display task: close/release (close_file).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: request
 */
static void close_file(void)
{
    start_cleanup(); /* Includes any accepted bulk read before file and directory close. */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 header；具体数据流见下面的调用和返回分支。
 * EN: Helper header in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: const void *src
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: lv_img_src_get_type, strncmp, app_storage_path_valid, request, app_r565_header, close_file, app_r565_fit, lv_disp_get_hor_res, lv_disp_get_ver_res
 */
static bool header(const void *src)
{
    /* Header metadata was obtained in the UI poll before LVGL starts drawing.
     * Decoder callbacks must not reopen/seek/close the file for every image query. */
    return s_overlay && s_ready && !s_closing && s_cache &&
           lv_img_src_get_type(src) == LV_IMG_SRC_FILE && !strcmp(src, s_source);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 image_info；具体数据流见下面的调用和返回分支。
 * EN: Helper image_info in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_img_decoder_t *decoder, const void *src, lv_img_header_t *h
 * 返回类型 / Return type: lv_res_t
 * 阅读下游调用 / Follow calls: header, memset, close_file
 */
static lv_res_t image_info(lv_img_decoder_t *decoder, const void *src, lv_img_header_t *h)
{
    (void)decoder;
    if (!header(src))
        return LV_RES_INV;
    memset(h, 0, sizeof(*h));
    h->w = s_w;
    h->h = s_h;
    h->cf = LV_IMG_CF_TRUE_COLOR;
    return LV_RES_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：打开（image_open）。
 * EN: LVGL main view and display task: open (image_open).
 * 参数 / Parameters: lv_img_decoder_t *decoder, lv_img_decoder_dsc_t *d
 * 返回类型 / Return type: lv_res_t
 * 阅读下游调用 / Follow calls: header
 */
static lv_res_t image_open(lv_img_decoder_t *decoder, lv_img_decoder_dsc_t *d)
{
    (void)decoder;
    if (!header(d->src))
        return LV_RES_INV;
    d->user_data = s_cache;
    d->img_data = NULL;
    return LV_RES_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 image_line；具体数据流见下面的调用和返回分支。
 * EN: Helper image_line in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_img_decoder_t *decoder, lv_img_decoder_dsc_t *d, lv_coord_t x, lv_coord_t y, lv_coord_t len, uint8_t *pixels
 * 返回类型 / Return type: lv_res_t
 * 阅读下游调用 / Follow calls: request, memcpy
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
static lv_res_t image_line(lv_img_decoder_t *decoder, lv_img_decoder_dsc_t *d, lv_coord_t x,
                           lv_coord_t y, lv_coord_t len, uint8_t *pixels)
{
    uint32_t row, first, last;
    unsigned i;
    int a, b;
    (void)decoder;
    if (!s_ready || d->user_data != s_cache || !s_cache || x < 0 || y < 0 || len < 0 ||
        x + len > s_w || y >= s_h)
        return LV_RES_INV;
    if (!len)
        return LV_RES_OK;
    row = 12U + (uint32_t)y * s_sh / s_h * s_sw * 2U;
    first = row + (uint32_t)x * s_sw / s_w * 2U;
    last = row + (uint32_t)(x + len - 1) * s_sw / s_w * 2U + 1U;
    a = ensure_block(first, -1);
    if (a < 0)
        return LV_RES_INV;
    b = ensure_block(last, a);
    if (b < 0)
        return LV_RES_INV;
    for (i = 0; i < (unsigned)len; ++i)
    {
        uint32_t pos = row + (uint32_t)(x + i) * s_sw / s_w * 2U;
        unsigned slot = pos - s_blocks[a].offset < s_blocks[a].size ? (unsigned)a : (unsigned)b;
        const uint8_t *source = s_cache + slot * PHOTO_CACHE_BYTES + pos - s_blocks[slot].offset;
        pixels[2U * i] = source[0];
        pixels[2U * i + 1U] = source[1];
    }
    /* A row may span both halves. Only after copying it may the old half be lent
     * to storage again; the next half can fill while LCD DMA consumes LVGL pixels. */
    if (x + len == s_w)
        prefetch_after((unsigned)b);
    return LV_RES_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：关闭/释放（image_close）。
 * EN: LVGL main view and display task: close/release (image_close).
 * 参数 / Parameters: lv_img_decoder_t *decoder, lv_img_decoder_dsc_t *d
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: close_file
 */
static void image_close(lv_img_decoder_t *decoder, lv_img_decoder_dsc_t *d)
{
    (void)decoder;
    d->user_data = NULL; /* The viewer owns file/cache lifetime, not LVGL's image cache. */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：关闭/释放（app_ui_media_close）。
 * EN: LVGL main view and display task: close/release (app_ui_media_close).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_img_cache_invalidate_src, close_file, request, lv_obj_del, app_media_release
 */
void app_ui_media_close(void)
{
    s_fault_visible = false;
    s_need_load = s_show_pending = false;
    lv_img_cache_invalidate_src(NULL);
    if (s_overlay)
        lv_obj_del(s_overlay);
    s_overlay = s_image = s_label = NULL;
    close_file();
    pump_cleanup(); /* Never free a buffer while storage can still write into it. */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 show；具体数据流见下面的调用和返回分支。
 * EN: Helper show in LVGL main view and display task; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_img_cache_invalidate_src, snprintf, lv_img_set_src, lv_obj_center, lv_label_set_text_fmt
 */
static void show(void)
{
    s_fault_visible = false;
    lv_img_cache_invalidate_src(NULL);
    s_ready = false;
    s_need_load = true;
    s_show_pending = false;
    if (s_image)
        lv_obj_add_flag(s_image, LV_OBJ_FLAG_HIDDEN);
    if (s_label)
        lv_label_set_text(s_label, "Loading photo...");
    if (s_open || s_pending)
        start_cleanup();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：响应事件（viewer_event）。
 * EN: LVGL main view and display task: handle an event (viewer_event).
 * 参数 / Parameters: lv_event_t *e
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_event_get_user_data, app_ui_media_close, show
 */
static void viewer_event(lv_event_t *e)
{
    intptr_t action = (intptr_t)lv_event_get_user_data(e);
    if (!action)
    {
        app_ui_media_close();
        return;
    }
    if (!s_count || s_scan)
        return;
    s_index = action > 0 ? (s_index + 1U) % s_count : (s_index + s_count - 1U) % s_count;
    show();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：打开（open_viewer）。
 * EN: LVGL main view and display task: open (open_viewer).
 * 参数 / Parameters: lv_event_t *event
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_media_acquire, app_runtime_storage_read, lv_obj_create, lv_scr_act, lv_obj_add_flag, lv_obj_clear_flag, lv_obj_set_size, lv_disp_get_hor_res, lv_disp_get_ver_res, lv_obj_set_pos ...
 */
void app_ui_media_open(void);
static void open_viewer(lv_event_t *event)
{
    app_storage_snapshot_t sd;
    lv_obj_t *button, *label;
    const char *names[] = {LV_SYMBOL_CLOSE, LV_SYMBOL_LEFT, LV_SYMBOL_RIGHT};
    intptr_t actions[] = {0, -1, 1};
    unsigned i;
    (void)event;
    if (s_overlay)
        return;
    if (!s_registered)
    {
        lv_img_decoder_t *decoder = lv_img_decoder_create();
        lv_img_decoder_set_info_cb(decoder, image_info);
        lv_img_decoder_set_open_cb(decoder, image_open);
        lv_img_decoder_set_read_line_cb(decoder, image_line);
        lv_img_decoder_set_close_cb(decoder, image_close);
        s_registered = true;
    }

    app_runtime_storage_read(&sd);
    if (!s_closing)
        s_generation = sd.generation;
    s_count = s_index = s_visited = 0U;
    s_overlay = lv_obj_create(lv_scr_act());
    lv_obj_add_flag(s_overlay, LV_OBJ_FLAG_FLOATING);
    lv_obj_clear_flag(s_overlay, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(s_overlay, lv_disp_get_hor_res(NULL), lv_disp_get_ver_res(NULL));
    lv_obj_set_pos(s_overlay, 0, 0);
    lv_obj_set_style_pad_all(s_overlay, 0, 0);
    lv_obj_set_style_border_width(s_overlay, 0, 0);
    lv_obj_set_style_radius(s_overlay, 0, 0);
    lv_obj_set_style_bg_color(s_overlay, lv_color_black(), 0);
    s_image = lv_img_create(s_overlay);
    s_label = lv_label_create(s_overlay);
    lv_obj_set_style_text_color(s_label, lv_color_white(), 0);
    lv_obj_align(s_label, LV_ALIGN_BOTTOM_MID, 0, -6);
    lv_label_set_text(s_label, sd.state == APP_STORAGE_READY ? "正在扫描相册" : "请插入 SD 卡");
    for (i = 0U; i < 3U; ++i)
    {
        button = lv_btn_create(s_overlay);
        lv_obj_set_size(button, 36, 36);
        lv_obj_set_style_bg_opa(button, LV_OPA_20, 0);
        lv_obj_set_style_shadow_width(button, 0, 0);
        lv_obj_align(button,
                     i == 0U ? LV_ALIGN_TOP_RIGHT
                             : (i == 1U ? LV_ALIGN_LEFT_MID : LV_ALIGN_RIGHT_MID),
                     0, 0);
        label = lv_label_create(button);
        lv_label_set_text(label, names[i]);
        lv_obj_center(label);
        lv_obj_add_event_cb(button, viewer_event, LV_EVENT_CLICKED, (void *)actions[i]);
    }
    s_scan = sd.state == APP_STORAGE_READY ? 1U : 0U;
    s_need_load = false;
    memset(&s_stats, 0, sizeof(s_stats));
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 app_ui_media_create；具体数据流见下面的调用和返回分支。
 * EN: Helper app_ui_media_create in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_obj_t *parent
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_btn_create, lv_label_create, lv_img_decoder_create, lv_img_decoder_set_info_cb, lv_img_decoder_set_open_cb, lv_img_decoder_set_read_line_cb, lv_img_decoder_set_close_cb, lv_obj_set_width, LV_PCT, lv_label_set_text ...
 */
void app_ui_media_create(lv_obj_t *parent)
{
    lv_obj_t *button = lv_btn_create(parent), *label = lv_label_create(button);
    lv_obj_set_width(button, LV_PCT(100));
    lv_label_set_text(label, "SD photos");
    lv_obj_center(label);
    lv_obj_add_event_cb(button, open_viewer, LV_EVENT_CLICKED, NULL);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：轮询推进（app_ui_media_poll）。
 * EN: LVGL main view and display task: poll/advance (app_ui_media_poll).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_media_poll, app_runtime_storage_read, lv_img_cache_invalidate_src, close_file, lv_obj_add_flag, lv_label_set_text, request, show, strcmp, snprintf
 */
void app_ui_media_poll(void)
{
    app_file_reply_t a;
    app_storage_snapshot_t sd;
    pump_cleanup();
    if (!s_overlay)
        return;
    app_runtime_storage_read(&sd);
    if (sd.state != APP_STORAGE_READY || (s_lease && sd.generation != s_generation))
    {
        s_scan = s_count = 0U;
        s_need_load = false;
        start_cleanup();
        lv_obj_add_flag(s_image, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(s_label, "SD removed / changed");
        return;
    }
    if (s_fault_visible)
    {
        /* Defer widget changes until outside the LVGL decoder callback. */
        lv_obj_add_flag(s_image, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(s_label, "Photo read failed; retry next/previous");
        return;
    }
    if (s_closing)
        return;
    if (!s_lease)
    {
        if (!s_scan && !s_need_load)
            return; /* Error/empty views keep no idle 8KiB allocation. */
        if (!app_media_acquire(APP_MEDIA_PHOTO))
            return;
        s_lease = true;
        s_generation = sd.generation;
        s_cache = lv_mem_alloc(2U * PHOTO_CACHE_BYTES);
        if (!s_cache)
        {
            s_scan = 0U;
            s_need_load = false;
            lv_label_set_text(s_label, "Not enough image cache");
            start_cleanup();
            return;
        }
        memset(s_blocks, 0, sizeof(s_blocks));
    }
    if (s_pending)
    {
        if (!collect_bulk())
        {
            if (s_pending && (uint32_t)(app_platform_time_ms() - s_pending_at) >= PHOTO_WAIT_MS)
                cache_fault();
            return;
        }
    }
    if (s_scan == 1U)
    {
        s_scan = request(APP_FILE_DIR_OPEN, "photos", 0U, 0U, &a) ? 2U : 0U;
        if (!s_scan)
        {
            lv_label_set_text(s_label, "Create photos/ with .r56 files");
            start_cleanup();
        }
        return;
    }
    if (s_scan == 2U)
    {
        bool ok = request(APP_FILE_DIR_NEXT, NULL, 0U, 0U, &a);
        size_t n = ok ? a.size_bytes : 0U;
        if (!n || ++s_visited >= 512U || s_count == PHOTO_COUNT)
        {
            (void)request(APP_FILE_DIR_CLOSE, NULL, 0U, 0U, &a);
            s_scan = 0U;
            if (s_count)
                show();
            else
            {
                lv_label_set_text(s_label, "No R565 photos");
                start_cleanup();
            }
        }
        else if (!a.directory && n > 4U && n + 8U < APP_STORAGE_PATH_BYTES &&
                 (!strcmp((char *)a.data + n - 4U, ".r56") ||
                  !strcmp((char *)a.data + n - 4U, ".R56")))
        {
            snprintf(s_paths[s_count], APP_STORAGE_PATH_BYTES, "photos/%s", (char *)a.data);
            ++s_count;
        }
        return;
    }
    if (s_need_load)
    {
        s_need_load = false;
        if (!request(APP_FILE_OPEN_READ, s_paths[s_index], 0U, 0U, &a))
        {
            cache_fault();
            return;
        }
        s_open = true;
        s_file_size = a.file_size_bytes;
        if (!request(APP_FILE_READ, NULL, 0U, 12U, &a) || a.size_bytes != 12U ||
            !app_r565_header(a.data, s_file_size, &s_sw, &s_sh))
        {
            cache_fault();
            return;
        }
        app_r565_fit(s_sw, s_sh, (uint16_t)lv_disp_get_hor_res(NULL),
                     (uint16_t)lv_disp_get_ver_res(NULL), &s_w, &s_h);
        snprintf(s_source, sizeof(s_source), "P:%s", s_paths[s_index]);
        s_ready = true;
        s_show_pending = true;
        if (!submit_bulk(0U, 0U))
            cache_fault();
        return;
    }
    if (s_show_pending && s_blocks[0].valid)
    {
        s_show_pending = false;
        lv_img_set_src(s_image, s_source);
        lv_obj_center(s_image);
        lv_obj_clear_flag(s_image, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text_fmt(s_label, "%u / %u", s_index + 1U, s_count);
        prefetch_after(0U);
    }
    if (!s_ready && s_stats.failures)
        lv_label_set_text(s_label, "Photo read failed; retry next/previous");
}
bool app_ui_media_idle(void)
{
    pump_cleanup();
    return !s_overlay && !s_lease && !s_closing && !s_cache;
}
void app_ui_media_stats(app_ui_media_stats_t *out)
{
    if (out)
        *out = s_stats;
}

void app_ui_media_open(void)
{
    open_viewer(NULL);
}
