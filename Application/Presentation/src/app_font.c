/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Presentation/src/app_font.c
 * ZH: SD中文字形缓存。字形回调只查缓存/排队，UI循环异步加载，不能在绘制回调中等待SD。
 * EN: SD CJK glyph cache.
 * 上下文 / Context: 由UI任务创建/修改LVGL对象；异步服务返回快照。 / The UI task owns LVGL objects; asynchronous services return snapshots.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_font.h"
#include <string.h>
#include "app_storage.h"
#include "app_runtime.h"
#include "app_ui_cjk16.inc" /* Flash subset keeps core navigation readable without SD. */
/* No filesystem calls in glyph callbacks. The SRAM cache is copied only by the UI owner;
 * storage replies never expose filesystem handles or DMA-owned memory. */
#define FONT_CACHE_GLYPHS 320U
#define FONT_PENDING_GLYPHS 32U
typedef struct
{
    uint32_t codepoint;
    uint8_t pixels[32];
} cached_glyph_t;
static cached_glyph_t s_glyphs[FONT_CACHE_GLYPHS];
static uint32_t s_requests[FONT_PENDING_GLYPHS];
static unsigned s_head, s_count, s_victim;
static uint32_t s_generation, s_pending_generation;
static bool s_seen_generation, s_pending, s_open, s_valid, s_failed, s_suspended;
static app_file_operation_t s_operation;
static lv_font_t s_font;
static const uint8_t s_header[16] = {'L', 'T', '1', '6', 'C',  'J',  'K', '1',
                                     16,  0,   0,   0,   0x30, 0x53, 0,   0};
static const uint8_t s_missing[32] = {0,    0, 0,    0,    0x3F, 0xFC, 0x20, 4, 0x20, 4, 0x20, 4,
                                      0x20, 4, 0x20, 4,    0x20, 4,    0x20, 4, 0x20, 4, 0x20, 4,
                                      0x20, 4, 0x3F, 0xFC, 0,    0,    0,    0};
bool app_font_cache_settled(void)
{
    /* Failed/unavailable font files intentionally display the existing fallback;
     * active asynchronous requests must not freeze that fallback into a PC cache. */
    return !s_count || s_failed || s_suspended;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: SD中文字形缓存中的辅助函数 glyph_index；具体数据流见下面的调用和返回分支。
 * EN: Helper glyph_index in SD CJK glyph cache; see calls and return branches for its data flow.
 * 参数 / Parameters: uint32_t c, uint32_t *index
 * 返回类型 / Return type: bool
 */
static bool glyph_index(uint32_t c, uint32_t *index)
{
    if (c >= 0x4E00U && c <= 0x9FFFU)
        *index = c - 0x4E00U;
    else if (c >= 0x3000U && c <= 0x303FU)
        *index = 20992U + c - 0x3000U;
    else if (c >= 0xFF00U && c <= 0xFFEFU)
        *index = 21056U + c - 0xFF00U;
    else
        return false;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: SD中文字形缓存中的辅助函数 bitmap；具体数据流见下面的调用和返回分支。
 * EN: Helper bitmap in SD CJK glyph cache; see calls and return branches for its data flow.
 * 参数 / Parameters: const lv_font_t *font, uint32_t c
 * 返回类型 / Return type: const uint8_t *
 * 阅读下游调用 / Follow calls: glyph_index, get_glyph_bitmap
 */
static const uint8_t *bitmap(const lv_font_t *font, uint32_t c)
{
    uint32_t index;
    unsigned i;
    (void)font;
    if (!glyph_index(c, &index))
        return lv_font_montserrat_14.get_glyph_bitmap(&lv_font_montserrat_14, c);
    for (i = 0U; i < sizeof(s_ui_fixed_glyphs) / sizeof(s_ui_fixed_glyphs[0]); ++i)
        if (s_ui_fixed_glyphs[i].codepoint == c)
            return s_ui_fixed_glyphs[i].pixels; /* Fixed navigation glyphs are immutable and need no cache request. */
    for (i = 0; i < FONT_CACHE_GLYPHS; ++i)
        if (s_glyphs[i].codepoint == c)
            return s_glyphs[i].pixels;
    if (!s_failed && !s_suspended && s_count < FONT_PENDING_GLYPHS)
    {
        for (i = 0; i < s_count; ++i)
            if (s_requests[(s_head + i) % FONT_PENDING_GLYPHS] == c)
                return s_missing;
        s_requests[(s_head + s_count) % FONT_PENDING_GLYPHS] = c;
        ++s_count;
    }
    return s_missing;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: SD中文字形缓存：轮询推进（app_font_poll）。
 * EN: SD CJK glyph cache: poll/advance (app_font_poll).
 * 参数 / Parameters: bool allow_reads
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_runtime_storage_read, memset, lv_obj_invalidate, lv_scr_act, app_storage_take, memcmp, memcpy, strcpy, glyph_index, app_storage_submit
 * 异步 / Async: 入队成功不是磁盘成功；后续取回复才知道结果。 / Enqueue success is not disk completion; consume the reply.
 */
bool app_font_poll(bool allow_reads)
{
    app_storage_snapshot_t sd;
    app_file_reply_t a;
    app_file_request_t q;
    app_runtime_storage_read(&sd);
    s_suspended = !allow_reads;
    if (!s_seen_generation || sd.generation != s_generation)
    {
        s_seen_generation = true;
        s_generation = sd.generation;
        s_open = s_valid = s_failed = false;
        s_head = s_count = s_victim = 0;
        memset(s_glyphs, 0, sizeof(s_glyphs));
        lv_obj_invalidate(lv_scr_act());
    }
    if (s_pending)
    {
        if (!app_storage_take(APP_STORAGE_FONT, &a))
            return false;
        s_pending = false;
        if (s_pending_generation == s_generation)
        {
            if (s_operation == APP_FILE_CLOSE)
            {
                s_open = false;
                s_valid = false;
            }
            else if (a.status != APP_FILE_OK)
            {
                s_failed = true;
            }
            else if (s_operation == APP_FILE_OPEN_READ)
            {
                s_open = true;
                if (a.file_size_bytes != 681488U)
                    s_failed = true;
            }
            else if (s_operation == APP_FILE_READ)
            {
                s_valid =
                    a.size_bytes == sizeof(s_header) && !memcmp(a.data, s_header, sizeof(s_header));
                if (!s_valid)
                    s_failed = true;
            }
            else if (s_operation == APP_FILE_READ_AT && s_count)
            {
                if (a.size_bytes != 32U)
                    s_failed = true;
                else
                {
                    cached_glyph_t *g = &s_glyphs[s_victim];
                    memcpy(g->pixels, a.data, 32U);
                    g->codepoint = s_requests[s_head];
                    s_victim = (s_victim + 1U) % FONT_CACHE_GLYPHS;
                    s_head = (s_head + 1U) % FONT_PENDING_GLYPHS;
                    --s_count;
                    lv_obj_invalidate(lv_scr_act());
                }
            }
        }
    }
    if (sd.state != APP_STORAGE_READY)
    {
        s_open = s_valid = false;
        return !s_pending;
    }
    memset(&q, 0, sizeof(q));
    q.generation = s_generation;
    if ((!allow_reads || s_failed) && s_open)
        q.operation = APP_FILE_CLOSE;
    else if (!allow_reads || s_failed)
        return true;
    else if (!s_open)
    {
        q.operation = APP_FILE_OPEN_READ;
        strcpy(q.path, "fonts/cjk16.bin");
    }
    else if (!s_valid)
    {
        q.operation = APP_FILE_READ;
        q.size_bytes = 16U;
    }
    else if (s_count)
    {
        uint32_t index;
        if (!glyph_index(s_requests[s_head], &index))
            return false;
        q.operation = APP_FILE_READ_AT;
        q.offset_bytes = 16U + index * 32U;
        q.size_bytes = 32U;
    }
    else
        return false; /* File remains owned until explicit quiescence. */
    if (app_storage_submit(APP_STORAGE_FONT, &q))
    {
        s_pending = true;
        s_operation = q.operation;
        s_pending_generation = s_generation;
    }
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: SD中文字形缓存中的辅助函数 description；具体数据流见下面的调用和返回分支。
 * EN: Helper description in SD CJK glyph cache; see calls and return branches for its data flow.
 * 参数 / Parameters: const lv_font_t *font, lv_font_glyph_dsc_t *d, uint32_t c, uint32_t next
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: glyph_index, get_glyph_dsc, memset
 */
static bool description(const lv_font_t *font, lv_font_glyph_dsc_t *d, uint32_t c, uint32_t next)
{
    uint32_t index;
    (void)font;
    if (!glyph_index(c, &index))
        return lv_font_montserrat_14.get_glyph_dsc(&lv_font_montserrat_14, d, c, next);
    memset(d, 0, sizeof(*d));
    d->adv_w = 16U;
    d->box_w = 16U;
    d->box_h = 16U;
    d->ofs_y = -2;
    d->bpp = 1U;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: SD中文字形缓存中的辅助函数 app_font_ui；具体数据流见下面的调用和返回分支。
 * EN: Helper app_font_ui in SD CJK glyph cache; see calls and return branches for its data flow.
 * 返回类型 / Return type: const lv_font_t *
 */
const lv_font_t *app_font_ui(void)
{
    if (!s_font.get_glyph_dsc)
    {
        s_font = lv_font_montserrat_14;
        s_font.get_glyph_dsc = description;
        s_font.get_glyph_bitmap = bitmap;
        s_font.line_height = 18U;
        s_font.base_line = 3U;
    }
    return &s_font;
}
