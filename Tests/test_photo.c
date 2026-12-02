/* Real LVGL + real MEDIA cleanup, simulated delayed storage. No device access. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../Application/Presentation/src/app_ui_media.c"

static uint32_t now, due, generation = 7U;
static bool queued, hang, short_bulk, card_ready = true;
static app_file_request_t saved;
static unsigned directory_index, submits, writes, flushes;
static uint16_t source_w = 240U, source_h = 320U;
static lv_color_t draw_pixels[320U * 16U];
static uint16_t framebuffer[320U * 320U];
static lv_disp_draw_buf_t draw_buffer;
static lv_disp_drv_t display;

uint32_t app_platform_time_ms(void) { return now; }
void osDelay(uint32_t ms) { now += ms; lv_tick_inc(ms); }
void app_display_process(void) { }
void app_runtime_storage_read(app_storage_snapshot_t *out)
{
    memset(out, 0, sizeof(*out));
    out->state = card_ready ? APP_STORAGE_READY : APP_STORAGE_ABSENT;
    out->generation = generation;
}
static uint16_t pixel(unsigned x, unsigned y)
{
    return (uint16_t)(((x & 31U) << 11U) | ((y & 63U) << 5U) | ((x + y) & 31U));
}
static uint8_t file_byte(uint32_t offset)
{
    if (offset < 4U) return (uint8_t)"R565"[offset];
    if (offset < 6U) return (uint8_t)(source_w >> (8U * (offset - 4U)));
    if (offset < 8U) return (uint8_t)(source_h >> (8U * (offset - 6U)));
    if (offset < 12U) return 0;
    return (uint8_t)(pixel(((offset - 12U) / 2U) % source_w,
                          ((offset - 12U) / 2U) / source_w) >> (8U * (offset & 1U)));
}
bool app_storage_submit(app_storage_client_t client, const app_file_request_t *q)
{
    assert(client == APP_STORAGE_MEDIA);
    if (queued) return false;
    saved = *q;
    queued = true;
    due = now + 2U;
    ++submits;
    if (q->operation == APP_FILE_READ_AT_BULK) {
        assert(q->size_bytes && q->size_bytes <= 4096U);
        assert(s_cache && (q->read_buffer == s_cache || q->read_buffer == s_cache + 4096U));
    }
    return true;
}
bool app_storage_take(app_storage_client_t client, app_file_reply_t *a)
{
    unsigned i;
    assert(client == APP_STORAGE_MEDIA);
    if (!queued || hang || (int32_t)(now - due) < 0) return false;
    memset(a, 0, sizeof(*a));
    a->status = APP_FILE_OK;
    a->generation = saved.generation;
    switch (saved.operation) {
    case APP_FILE_DIR_OPEN: directory_index = 0U; break;
    case APP_FILE_DIR_NEXT:
        if (directory_index++ < 2U) {
            strcpy((char *)a->data, directory_index == 1U ? "one.r56" : "two.r56");
            a->size_bytes = 7U;
        }
        break;
    case APP_FILE_OPEN_READ: a->file_size_bytes = 12U + 2U * source_w * source_h; break;
    case APP_FILE_READ:
        a->size_bytes = saved.size_bytes;
        for (i = 0; i < a->size_bytes; ++i) a->data[i] = file_byte(i);
        break;
    case APP_FILE_READ_AT_BULK:
        /* A timed-out/closed viewer must still own this exact allocation when the
         * old write finally completes; release is permitted only after take. */
        assert(s_cache && (saved.read_buffer == s_cache || saved.read_buffer == s_cache + 4096U));
        a->size_bytes = saved.size_bytes - (short_bulk ? 1U : 0U);
        for (i = 0; i < a->size_bytes; ++i) saved.read_buffer[i] = file_byte(saved.offset_bytes + i);
        ++writes;
        break;
    default: break;
    }
    queued = false;
    return true;
}
static void flush(lv_disp_drv_t *driver, const lv_area_t *area, lv_color_t *colors)
{
    int x, y;
    ++flushes;
    for (y = area->y1; y <= area->y2; ++y)
        for (x = area->x1; x <= area->x2; ++x)
            framebuffer[y * 320 + x] = (colors++)->full;
    osDelay(1U); /* One completed LCD block overlaps the next accepted SD batch. */
    lv_disp_flush_ready(driver);
}
static void poll(unsigned n)
{
    while (n--) { osDelay(2U); app_ui_media_poll(); }
}
static void opened(void)
{
    unsigned limit = 40U;
    app_ui_media_open();
    while ((!s_ready || s_show_pending) && limit--) poll(1U);
    assert(s_ready && !s_show_pending && s_cache && s_lease);
}
static void closed(void)
{
    unsigned limit = 20U;
    app_ui_media_close();
    while (!app_ui_media_idle() && limit--) poll(1U);
    assert(app_ui_media_idle() && !queued && !s_cache);
    assert(app_media_acquire(APP_MEDIA_READER));
    app_media_release(APP_MEDIA_READER);
    assert(lv_mem_test() == LV_RES_OK);
}
static void rows(void)
{
    uint16_t row[320];
    unsigned x, y, before = submits;
    lv_img_header_t header_out;
    lv_img_decoder_dsc_t d = {0};
    d.src = s_source;
    assert(image_info(NULL, s_source, &header_out) == LV_RES_OK);
    assert(image_open(NULL, &d) == LV_RES_OK);
    assert(submits == before); /* No file open/read/close from decoder metadata. */
    for (y = 0; y < s_h; ++y) {
        assert(image_line(NULL, &d, 0, y, s_w, (uint8_t *)row) == LV_RES_OK);
        for (x = 0; x < s_w; ++x)
            assert(row[x] == pixel(x * source_w / s_w, y * source_h / s_h));
        osDelay(2U);
    }
    image_close(NULL, &d);
}
int main(void)
{
    unsigned before, i;
    uint8_t *retained;
    lv_mem_monitor_t memory;
    lv_init();
    lv_disp_draw_buf_init(&draw_buffer, draw_pixels, draw_pixels + 320U * 8U, 320U * 8U);
    lv_disp_drv_init(&display);
    display.hor_res = 240; display.ver_res = 320; display.draw_buf = &draw_buffer; display.flush_cb = flush;
    assert(lv_disp_drv_register(&display));
    opened();
    rows();
    assert(s_stats.bulk_requests == 38U && s_stats.bytes_read == 153612U);
    printf("PHOTO portrait: %lu bulk reads vs 320 former row transactions; %lu wait ms in simulated storage\n",
           (unsigned long)s_stats.bulk_requests, (unsigned long)s_stats.wait_ms);
    /* Exercise the actual LVGL decoder/render path after arbitrary cache history. */
    for (i = 0; i < lv_obj_get_child_cnt(s_overlay); ++i) {
        lv_obj_t *child = lv_obj_get_child(s_overlay, i);
        if (child != s_image) lv_obj_add_flag(child, LV_OBJ_FLAG_HIDDEN);
    }
    before = s_stats.bulk_requests;
    lv_obj_invalidate(s_overlay);
    lv_refr_now(NULL);
    assert(flushes && s_stats.bulk_requests - before <= 40U);
    for (i = 0; i < 320U; ++i) assert(framebuffer[i * 320U + 100U] == pixel(100U, i));
    lv_mem_monitor(&memory);
    printf("PHOTO real LVGL32KiB: free=%lu, biggest=%lu, frag=%u%%, flushes=%u\n",
           (unsigned long)memory.free_size, (unsigned long)memory.free_biggest_size, memory.frag_pct, flushes);
    /* Close during accepted prefetch; even a late write must precede free. */
    assert(!s_pending);
    assert(submit_bulk(0U, 0U));
    retained = s_cache; hang = true;
    app_ui_media_close();
    poll(10U);
    assert(!app_ui_media_idle() && s_cache == retained && !app_media_acquire(APP_MEDIA_READER));
    /* Quick reopen retains the old buffer until cleanup, then starts a new viewer. */
    app_ui_media_open();
    assert(s_cache == retained && s_closing);
    hang = false;
    poll(30U);
    assert(s_ready && !s_closing);
    closed();
    /* Rotated layout and a 640-byte source row crossing 4096-byte boundaries. */
    display.hor_res = 320; display.ver_res = 240; lv_disp_drv_update(lv_disp_get_default(), &display);
    source_w = 320; source_h = 240;
    opened(); rows(); assert(s_stats.bulk_requests == 38U); closed();
    /* Timeout quarantines the accepted destination; it cannot be freed on timeout. */
    opened();
    hang = true; retained = s_cache;
    assert(s_pending);
    now += PHOTO_WAIT_MS;
    app_ui_media_poll();
    assert(s_closing && s_cache == retained && s_stats.failures == 1U);
    app_ui_media_poll();
    assert(lv_obj_has_flag(s_image, LV_OBJ_FLAG_HIDDEN));
    assert(!strcmp(lv_label_get_text(s_label), "Photo read failed; retry next/previous"));
    app_ui_media_close();
    assert(!app_ui_media_idle());
    hang = false; closed();
    /* Card change while an old read is pending follows the same drain contract. */
    opened(); hang = true; retained = s_cache;
    ++generation; card_ready = false; app_ui_media_poll();
    assert(s_closing && s_cache == retained);
    hang = false; closed(); card_ready = true;
    /* Short read is an error, not uninitialized pixels. */
    short_bulk = true; app_ui_media_open(); poll(30U);
    assert(!s_ready && s_stats.failures == 1U && !s_cache);
    assert(!strcmp(lv_label_get_text(s_label), "Photo read failed; retry next/previous"));
    short_bulk = false; closed();
    for (i = 0; i < 8U; ++i) { opened(); closed(); }
    puts("PASS photo: exact pixels, real LVGL dual-buffer render, rotated rows, no metadata I/O, prefetch bounds, close/reopen/timeout/card-change/short-read ownership and repeated cleanup");
    return 0;
}
