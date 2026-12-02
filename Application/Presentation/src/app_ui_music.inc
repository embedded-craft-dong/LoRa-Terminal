/* Playback belongs to the audio service; mounting and destroying views never stops it.
 * 音频任务拥有播放状态和文件；界面只复制快照，换页不会停止播放。 */
static lv_obj_t *s_music_status, *s_music_track, *s_music_position, *s_music_volume;
static lv_obj_t *s_music_toggle, *s_music_progress, *s_music_rows[APP_MUSIC_MAX_TRACKS];
static lv_obj_t *s_music_stop_button;
static lv_obj_t *s_music_output; /* 当前输出选择的标签由页面拥有，换页时撤销引用。 */
static uint32_t s_music_last;
#include "app_ui_music_art.inc"
static lv_obj_t *s_music_seek_touch, *s_music_seek_knob, *s_music_art;
static const lv_img_dsc_t *s_music_cover;
static uint32_t s_music_epoch, s_music_seek_epoch, s_music_preview_ms, s_music_seek_total;
static uint32_t s_music_seek_deadline, s_music_spin_last;
static uint16_t s_music_angle;
static lv_coord_t s_music_seek_start_y;
#define MUSIC_SEEK_CANCEL_UP_PX 80
static bool s_music_dragging, s_music_cancelled, s_music_seek_wait, s_music_seek_seen;
static bool s_music_spinning;
static void music_text(lv_obj_t *label, const char *text);
static void music_create_view(void);
static void music_view_reset(void)
{
    /* The object tree owns all widgets; clear borrowed pointers before deleting it.
     * 先撤销借用指针和手势，再删除整页；离页不提交定位，也不停止后台音乐。 */
    s_lyric_canvas = NULL;
    s_music_status = s_music_track = s_music_position = s_music_volume = s_music_toggle =
        s_music_progress = s_music_seek_touch = s_music_seek_knob = s_music_art = s_music_output = NULL;
    memset(s_music_rows, 0, sizeof(s_music_rows));
    s_music_stop_button = NULL;
    s_music_dragging = s_music_cancelled = s_music_seek_wait = s_music_seek_seen = false;
    s_music_spinning = false;
    s_music_cover = NULL;
    s_music_angle = 0;
}
static bool music_can_seek(const app_music_snapshot_t *v)
{
    return v->duration_known && v->total_ms && !v->indexing && !v->seeking &&
           (v->state == APP_MUSIC_PLAYING || v->state == APP_MUSIC_PAUSED);
}
static void music_progress_set(uint32_t ms, uint32_t total)
{
    int32_t value = total ? (int32_t)((uint64_t)ms * 1000U / total) : 0;
    lv_coord_t width;
    if (!s_music_progress || !s_music_seek_knob)
        return;
    if (value > 1000)
        value = 1000;
    lv_bar_set_value(s_music_progress, value, LV_ANIM_OFF);
    width = lv_obj_get_width(s_music_progress);
    lv_obj_set_x(s_music_seek_knob, 8 + (width - 1) * value / 1000 - 5);
}
static void music_position_set(uint32_t ms, uint32_t total, bool known)
{
    char text[48];
    if (known)
        snprintf(text, sizeof(text), "%lu:%02lu / %lu:%02lu", (unsigned long)(ms / 60000U),
                 (unsigned long)(ms / 1000U % 60U), (unsigned long)(total / 60000U),
                 (unsigned long)(total / 1000U % 60U));
    else
        snprintf(text, sizeof(text), "%lu:%02lu / --:--", (unsigned long)(ms / 60000U),
                 (unsigned long)(ms / 1000U % 60U));
    music_text(s_music_position, text);
    music_progress_set(ms, known ? total : 0U);
}
static void music_seek_preview(lv_indev_t *input)
{
    lv_point_t point;
    lv_area_t bar;
    int32_t x, width;
    if (!input || !s_music_dragging) return;
    if (!s_touch_valid) { s_music_cancelled = true; return; }
    lv_indev_get_point(input, &point);
    lv_obj_get_coords(s_music_progress, &bar);
    /* Cancellation latches until release, even if the finger comes back down.
     * 从实际按下位置明显上移80像素才锁定取消；横拖与自然偏移不取消。 */
    if ((int32_t)s_music_seek_start_y - point.y >= MUSIC_SEEK_CANCEL_UP_PX)
        s_music_cancelled = true;
    if (s_music_cancelled)
    {
        music_text(s_music_status, "已取消 / 松开返回");
        return;
    }
    width = bar.x2 - bar.x1;
    x = point.x - bar.x1;
    if (x < 0)
        x = 0;
    if (x > width)
        x = width;
    if (width > 0)
        s_music_preview_ms = (uint32_t)((uint64_t)s_music_seek_total * (uint32_t)x /
                                      (uint32_t)width);
    music_position_set(s_music_preview_ms, s_music_seek_total, true);
    music_text(s_music_status, "松开跳转 / 上滑取消");
}
static void music_seek_event(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    app_music_snapshot_t v;
    if (code == LV_EVENT_PRESSED)
    {
        lv_point_t down;
        lv_indev_t *input = lv_indev_get_act();
        if (!input || !s_touch_valid || !app_music_read(&v) || !music_can_seek(&v) || s_music_seek_wait)
            return;
        lv_indev_get_point(input, &down);
        s_music_seek_start_y = down.y;
        s_music_dragging = true;
        s_music_cancelled = false;
        s_music_seek_epoch = v.track_epoch;
        s_music_seek_total = v.total_ms;
        s_music_preview_ms = v.played_ms;
        music_seek_preview(lv_indev_get_act());
    }
    else if (code == LV_EVENT_PRESSING)
        music_seek_preview(lv_indev_get_act());
    else if ((code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) && s_music_dragging)
    {
        bool commit;
        /* 释放提交最后按住时的预览；抬手没有新的位置，不能据此重新计算取消。 */
        commit = code == LV_EVENT_RELEASED && s_touch_valid && !s_music_cancelled && app_music_read(&v) &&
                 music_can_seek(&v) && v.track_epoch == s_music_seek_epoch;
        s_music_dragging = false;
        s_music_cancelled = false;
        if (commit && app_music_seek(s_music_preview_ms, s_music_seek_epoch))
        {
            s_music_seek_wait = true;
            s_music_seek_seen = false;
            s_music_seek_deadline = app_platform_time_ms() + 3000U;
            music_text(s_music_status, "正在跳转");
        }
        s_music_last = app_platform_time_ms() - 100U;
    }
}
static const lv_img_dsc_t *music_cover_for(const char *name)
{
    return name && *name ? &generic_disc : NULL;
}
static void music_spin(void)
{
    uint32_t now = app_platform_time_ms(), elapsed = now - s_music_spin_last;
    if (!s_music_spinning || !s_music_art || !s_music_cover)
    {
        s_music_spin_last = now;
        return;
    }
    if (elapsed < 50U)
        return;
    s_music_spin_last = now;
    s_music_angle = (uint16_t)((s_music_angle + elapsed * 3U / 10U) % 3600U);
    lv_img_set_angle(s_music_art, s_music_angle); /* One turn / 12 s; only the small disc invalidates. */
}
static void music_action(lv_event_t *e)
{
    unsigned action = (unsigned)(uintptr_t)lv_event_get_user_data(e);
    app_music_snapshot_t v;
    if (action == 0)
        app_music_library_refresh();
    else if (action == 1 && app_music_read(&v))
    {
        /* A second tap while indexing/seeking must not restart the same track.
         * 读取索引或定位期间先等待，重复点击不能悄悄重播当前歌曲。 */
        if (v.state == APP_MUSIC_LOADING || v.state == APP_MUSIC_SCANNING)
            return;
        if (v.state == APP_MUSIC_PLAYING)
            app_music_pause(true);
        else if (v.state == APP_MUSIC_PAUSED)
            app_music_pause(false);
        else if (v.track_count)
            app_music_play(v.selected < v.track_count ? v.selected : 0);
    }
    else if (action == 2)
        app_music_next(-1);
    else if (action == 3)
        app_music_next(1);
    else if (action == 4)
        app_music_stop();
    else if (action == 5)
        app_ui_volume(e);
    else if (action == 7)
    {
        s_music_in_lyrics = false;
        s_music_in_library = !s_music_in_library;
        s_music_remount = true;
    }
    else if (action == 8)
    {
        app_audio_snapshot_t output;
        /* 只提交选择；标签由下一次服务快照确认，忙时拒绝不会显示虚假的切换。 */
        if (app_audio_read(&output) && app_audio_set_speaker(!output.speaker_enabled))
            s_music_last = app_platform_time_ms() - 100U;
    }
    else if (action == 9)
    {
        app_music_snapshot_t mode;
        if (app_music_read(&mode) && app_music_set_mode((mode.mode + 1U) % APP_MUSIC_MODE_COUNT))
            s_music_last = app_platform_time_ms() - 100U;
    }
    else if (action >= 16 && app_music_play(action - 16))
    {
        s_music_in_library = false;
        s_music_remount = true;
    }
}
static void music_disc(lv_event_t *e)
{
    lv_area_t a;
    lv_draw_rect_dsc_t d;
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    lv_obj_get_coords(lv_event_get_target(e), &a);
    lv_draw_rect_dsc_init(&d);
    d.radius = LV_RADIUS_CIRCLE;
    d.bg_color = lv_color_hex(0x303744);
    d.bg_opa = LV_OPA_COVER;
    lv_draw_rect(ctx, &d, &a);
    a.x1 += 9;
    a.x2 -= 9;
    a.y1 += 9;
    a.y2 -= 9;
    d.bg_color = lv_color_hex(0x515963);
    lv_draw_rect(ctx, &d, &a);
    a.x1 += 12;
    a.x2 -= 12;
    a.y1 += 12;
    a.y2 -= 12;
    d.bg_color = lv_color_hex(0xF9F0F3);
    lv_draw_rect(ctx, &d, &a);
}
static void music_text(lv_obj_t *label, const char *text)
{
    if (label && strcmp(lv_label_get_text(label), text))
        lv_label_set_text(label, text);
}
static void music_poll(void)
{
    app_music_snapshot_t v;
    app_audio_snapshot_t output;
    app_music_track_t track;
    char text[128];
    unsigned i;
    lyrics_step(s_current == UI_MUSIC && !s_music_in_library);
    if (s_current != UI_MUSIC)
        return;
    if (s_music_remount)
    {
        s_music_remount = false;
        music_create_view();
    }
    music_spin();
    if (!s_music_status || !app_music_read(&v) ||
        (uint32_t)(app_platform_time_ms() - s_music_last) < 100U)
        return;
    s_music_last = app_platform_time_ms();
    if (s_music_output && app_audio_read(&output))
        music_text(s_music_output, output.speaker_enabled ? "扬声器" : "耳机");
    if (s_music_epoch != v.track_epoch || v.state == APP_MUSIC_ERROR || v.indexing ||
        v.state == APP_MUSIC_IDLE || v.state == APP_MUSIC_SCANNING)
    {
        s_music_dragging = s_music_cancelled = s_music_seek_wait = false;
        s_music_epoch = v.track_epoch;
    }
    if (s_lyrics && s_lyric_state == 2U) {
        int current = app_lrc_current(s_lyrics, v.played_ms);
        bool fresh = s_lyric_current == -2 || (s_lyric_canvas && s_lyric_width != lv_obj_get_content_width(s_body));
        if (fresh) lyrics_layout();
        if (current != s_lyric_current || fresh) {
            s_lyric_current = current;
            if (s_lyric_canvas) { lv_obj_invalidate(s_lyric_canvas); lyrics_follow(false); }
        }
        if (s_lyric_manual_until && (int32_t)(app_platform_time_ms()-s_lyric_manual_until)>=0) lyrics_follow(true);
    }
    {
        static const char *const state[] = {"空闲",     "正在扫描", "正在加载",
                                            "正在播放", "已暂停",   "播放错误"};
        snprintf(text, sizeof(text), "%s | %u 首%s",
                 v.state <= APP_MUSIC_ERROR ? state[v.state] : "未知", v.track_count,
                 v.library_full ? " +" : "");
        if (v.indexing)
            snprintf(text, sizeof(text), "正在读取音乐 %u%%", (unsigned)v.index_percent);
        else if (v.state == APP_MUSIC_ERROR)
        {
            static const char *const errors[] = {"播放错误", "SD 读取失败", "音乐格式不支持",
                                                "音频设备错误", "音频缓冲不足", "音频正在使用"};
            snprintf(text, sizeof(text), "%s", v.error <= APP_MUSIC_ERROR_BUSY ?
                     errors[v.error] : "播放错误");
        }
        else if (v.seeking || s_music_seek_wait)
            snprintf(text, sizeof(text), "正在跳转");
        if (s_music_in_lyrics)
            music_text(s_music_status, s_lyric_state == 2U ? "滑动查看 / 5秒后跟随" : lyrics_message());
        else if (!s_music_dragging) {
            const char *caption = text;
            if (!s_music_in_library && (v.state == APP_MUSIC_PLAYING || v.state == APP_MUSIC_PAUSED) && !v.seeking && !s_music_seek_wait) {
                caption = lyrics_message();
                if (s_lyrics && s_lyric_state == 2U && s_lyric_current >= 0 && s_lyrics->text[s_lyrics->line[s_lyric_current].offset])
                    caption = s_lyrics->text+s_lyrics->line[s_lyric_current].offset;
            }
            music_text(s_music_status, caption);
        }
    }
    if (s_music_position) {
        static const char *const modes[] = {"单曲播放", "单曲循环", "列表循环", "随机播放"};
        lv_obj_t *mode = lv_obj_get_child(lv_obj_get_parent(s_music_position), 1);
        music_text(lv_obj_get_child(mode, 0), modes[v.mode < APP_MUSIC_MODE_COUNT ? v.mode : 0]);
    }
    if (s_music_in_lyrics) return;
    if (s_music_in_library)
    {
        /* 曲库作为连续滚动列表。索引直接对应歌曲，不再藏到第二页。 */
        for (i = 0; i < APP_MUSIC_MAX_TRACKS; ++i)
            if (s_music_rows[i])
            {
                if (app_music_library_read(i, &track))
                {
                    music_text(lv_obj_get_child(s_music_rows[i], 0), track.name);
                    if (lv_obj_has_flag(s_music_rows[i], LV_OBJ_FLAG_HIDDEN))
                        lv_obj_clear_flag(s_music_rows[i], LV_OBJ_FLAG_HIDDEN);
                }
                else if (!lv_obj_has_flag(s_music_rows[i], LV_OBJ_FLAG_HIDDEN))
                    lv_obj_add_flag(s_music_rows[i], LV_OBJ_FLAG_HIDDEN);
            }
        return;
    }
    if (v.track_count && app_music_library_read(v.selected, &track))
    {
        const lv_img_dsc_t *cover = music_cover_for(track.name);
        music_text(s_music_track, track.name);
        if (cover != s_music_cover)
        {
            s_music_cover = cover;
            s_music_angle = 0;
            lv_img_set_angle(s_music_art, 0);
            if (cover)
            {
                lv_img_set_src(s_music_art, cover);
                lv_obj_center(s_music_art);
                lv_obj_clear_flag(s_music_art, LV_OBJ_FLAG_HIDDEN);
            }
            else
                lv_obj_add_flag(s_music_art, LV_OBJ_FLAG_HIDDEN);
        }
    }
    else
        music_text(s_music_track, "将 MP3 放入 SD / music");
    if (s_music_seek_wait)
    {
        uint32_t distance = v.played_ms > s_music_preview_ms ? v.played_ms - s_music_preview_ms :
                            s_music_preview_ms - v.played_ms;
        if (v.seeking)
            s_music_seek_seen = true;
        else if (s_music_seek_seen || distance < 1200U ||
                 (int32_t)(app_platform_time_ms() - s_music_seek_deadline) >= 0)
            s_music_seek_wait = false;
    }
    if (!s_music_dragging)
        music_position_set(s_music_seek_wait ? s_music_preview_ms :
                           v.seeking ? v.seek_target_ms : v.played_ms,
                           v.total_ms, v.duration_known);
    s_music_spinning = v.state == APP_MUSIC_PLAYING && !v.seeking;
    music_text(s_music_toggle, v.state == APP_MUSIC_PLAYING ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
    if (s_music_stop_button) {
        bool paused = v.state == APP_MUSIC_PAUSED;
        if (lv_obj_has_flag(s_music_stop_button, LV_OBJ_FLAG_HIDDEN) == paused) {
            if (paused) lv_obj_clear_flag(s_music_stop_button, LV_OBJ_FLAG_HIDDEN);
            else lv_obj_add_flag(s_music_stop_button, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_style_pad_column(lv_obj_get_parent(s_music_stop_button), paused ? 8 : 24, 0);
        }
    }
    {
        lv_obj_t *toggle = lv_obj_get_parent(s_music_toggle);
        bool loading = v.state == APP_MUSIC_LOADING || v.state == APP_MUSIC_SCANNING;
        if (loading && !lv_obj_has_state(toggle, LV_STATE_DISABLED))
            lv_obj_add_state(toggle, LV_STATE_DISABLED);
        else if (!loading && lv_obj_has_state(toggle, LV_STATE_DISABLED))
            lv_obj_clear_state(toggle, LV_STATE_DISABLED);
    }
    lv_slider_set_value(s_music_volume, v.volume, LV_ANIM_OFF);
}
static void music_lyrics_open(lv_event_t *event)
{
    (void)event;
    if (s_lyrics && s_lyric_state == 2U) {
        s_music_in_lyrics = true;s_music_remount = true;s_lyric_manual_until = 0;s_lyric_current = -2;
    }
}
static void music_create_view(void)
{
    lv_obj_t *row, *button, *label;
    unsigned i;
    /* Defer deletion until the input callback returns. / 等事件回调退出后再销毁旧视图。 */
    music_view_reset();
    lv_obj_clean(s_body);
    lv_obj_set_style_pad_row(s_body, 2, 0);
    lv_obj_set_style_pad_ver(s_body, 4, 0);
    lv_obj_set_flex_align(s_body, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    s_music_status = lv_label_create(s_body);
    lv_obj_set_width(s_music_status, LV_PCT(100));
    lv_obj_set_style_text_align(s_music_status, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(s_music_status, "音乐");
    lv_obj_set_style_text_color(s_music_status, lv_color_hex(UI_MUTED), 0);
    lv_label_set_text(s_page_title, s_music_in_lyrics ? "歌词" : "音乐");
    if (s_music_in_lyrics) {
        s_lyric_canvas = lv_obj_create(s_body);lv_obj_remove_style_all(s_lyric_canvas);
        lv_obj_clear_flag(s_lyric_canvas, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(s_lyric_canvas, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(s_lyric_canvas, lyrics_draw, LV_EVENT_DRAW_MAIN, NULL);
        lv_obj_add_event_cb(s_lyric_canvas, lyrics_manual, LV_EVENT_PRESSED, NULL);
        lv_obj_add_event_cb(s_lyric_canvas, lyrics_manual, LV_EVENT_PRESSING, NULL);
        s_lyric_current = -2;lyrics_layout();
    }
    else if (s_music_in_library)
    {
        for (i = 0; i < APP_MUSIC_MAX_TRACKS; ++i)
        {
            s_music_rows[i] =
                shell_button(s_body, "正在加载", music_action, 16 + i);
            lv_obj_set_style_bg_color(s_music_rows[i], lv_color_hex(UI_SURFACE), 0);
            lv_obj_set_style_text_color(s_music_rows[i], lv_color_hex(UI_TEXT), 0);
            lv_obj_set_style_text_align(lv_obj_get_child(s_music_rows[i], 0), LV_TEXT_ALIGN_LEFT, 0);
        }
        shell_button(s_body, "刷新曲库", music_action, 0);
        shell_button(s_body, "停止播放", music_action, 4);
    }
    else
    {
        lv_obj_t *disc = lv_obj_create(s_body);
        lv_obj_remove_style_all(disc);
        lv_obj_set_size(disc, 60, 60);
        lv_obj_add_event_cb(disc, music_disc, LV_EVENT_DRAW_MAIN, NULL);
        lv_obj_clear_flag(disc, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        s_music_art = lv_img_create(disc);
        lv_img_set_pivot(s_music_art, 32, 32);
        lv_img_set_zoom(s_music_art, 240); /* 64 px source -> 60 px; no RAM copy. */
        lv_img_set_antialias(s_music_art, true);
        lv_obj_add_flag(s_music_art, LV_OBJ_FLAG_HIDDEN);
        s_music_track = lv_label_create(s_body);
        lv_obj_set_width(s_music_track, LV_PCT(100));
        lv_label_set_long_mode(s_music_track, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_align(s_music_track, LV_TEXT_ALIGN_CENTER, 0);
        lv_label_set_text(s_music_track, "选择音乐");
        /* Reuse the status label as a two-line lyric. The transport stays on screen. */
        lv_obj_move_to_index(s_music_status, 2);
        lv_obj_set_height(s_music_status, 36);
        lv_label_set_long_mode(s_music_status, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_color(s_music_status, lv_color_hex(UI_ACCENT), 0);
        lv_obj_add_flag(s_music_status, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(s_music_status, music_lyrics_open, LV_EVENT_LONG_PRESSED, NULL);
        s_music_seek_touch = lv_obj_create(s_body);
        lv_obj_remove_style_all(s_music_seek_touch);
        lv_obj_set_size(s_music_seek_touch, LV_PCT(100), 36);
        lv_obj_clear_flag(s_music_seek_touch, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_SCROLL_CHAIN);
        lv_obj_add_flag(s_music_seek_touch, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_PRESS_LOCK);
        lv_obj_add_event_cb(s_music_seek_touch, music_seek_event, LV_EVENT_ALL, NULL);
        s_music_progress = lv_bar_create(s_music_seek_touch);
        lv_obj_set_size(s_music_progress, LV_PCT(92), 4);
        lv_obj_set_pos(s_music_progress, 8, 16);
        lv_obj_clear_flag(s_music_progress, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(s_music_progress, lv_color_hex(UI_BORDER), 0);
        lv_obj_set_style_bg_color(s_music_progress, lv_color_hex(UI_ACCENT), LV_PART_INDICATOR);
        lv_bar_set_range(s_music_progress, 0, 1000);
        s_music_seek_knob = lv_obj_create(s_music_seek_touch);
        lv_obj_remove_style_all(s_music_seek_knob);
        lv_obj_set_size(s_music_seek_knob, 10, 10);
        lv_obj_set_pos(s_music_seek_knob, 3, 13);
        lv_obj_clear_flag(s_music_seek_knob, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(s_music_seek_knob, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(s_music_seek_knob, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(s_music_seek_knob, lv_color_hex(UI_ACCENT), 0);
        row = lv_obj_create(s_body);
        lv_obj_remove_style_all(row);
        lv_obj_set_size(row, LV_PCT(100), 22);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        s_music_position = lv_label_create(row);
        lv_label_set_text(s_music_position, "0:00 / --:--");
        lv_obj_set_style_text_color(s_music_position, lv_color_hex(UI_MUTED), 0);
        button = lv_btn_create(row);
        lv_obj_set_size(button, 88, 22);
        lv_obj_set_style_pad_all(button, 0, 0);
        lv_obj_set_style_radius(button, 8, 0);
        lv_obj_set_style_bg_color(button, lv_color_hex(UI_RAISED), 0);
        lv_obj_set_style_text_color(button, lv_color_hex(UI_ACCENT), 0);
        label = lv_label_create(button);lv_label_set_text(label, "单曲播放");lv_obj_center(label);
        lv_obj_add_event_cb(button, music_action, LV_EVENT_CLICKED, (void *)9);
        row = lv_obj_create(s_body);
        lv_obj_remove_style_all(row);
        lv_obj_set_size(row, LV_PCT(100), 46);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(row, 24, 0);
        for (i = 0; i < 3; ++i)
        {
            button = lv_btn_create(row);
            lv_obj_set_size(button, i == 1 ? 44 : 38, i == 1 ? 44 : 38);
            lv_obj_set_style_pad_all(button, 0, 0);
            lv_obj_set_style_radius(button, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_color(button, lv_color_hex(UI_PRIMARY), 0);
            if (i != 1)
            {
                lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);
                lv_obj_set_style_text_color(button, lv_color_hex(UI_TEXT), 0);
            }
            label = lv_label_create(button);
            lv_label_set_text(label, i == 0   ? LV_SYMBOL_PREV
                                     : i == 1 ? LV_SYMBOL_PLAY
                                              : LV_SYMBOL_NEXT);
            lv_obj_center(label);
            if (i == 1)
                s_music_toggle = label;
            lv_obj_add_event_cb(button, music_action, LV_EVENT_CLICKED,
                                (void *)(uintptr_t)(i == 0   ? 2
                                                    : i == 1 ? 1
                                                             : 3));
        }
        s_music_stop_button = lv_btn_create(row);
        lv_obj_set_size(s_music_stop_button, 60, 38);
        lv_obj_set_style_pad_all(s_music_stop_button, 0, 0);
        lv_obj_set_style_radius(s_music_stop_button, 14, 0);
        lv_obj_add_flag(s_music_stop_button, LV_OBJ_FLAG_HIDDEN);
        label = lv_label_create(s_music_stop_button);
        lv_label_set_text(label, LV_SYMBOL_STOP " 停止");lv_obj_center(label);
        lv_obj_add_event_cb(s_music_stop_button, music_action, LV_EVENT_CLICKED, (void *)4);
        row = lv_obj_create(s_body);
        lv_obj_remove_style_all(row);
        lv_obj_set_size(row, LV_PCT(100), 28);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(row, 12, 0);
        button = lv_btn_create(row);
        lv_obj_set_size(button, 88, 28); /* 与音量共用一行，240像素竖屏无需增加滚动。 */
        lv_obj_set_style_pad_all(button, 0, 0);
        lv_obj_set_style_radius(button, 14, 0);
        lv_obj_set_style_bg_color(button, lv_color_hex(UI_RAISED), 0);
        lv_obj_set_style_text_color(button, lv_color_hex(UI_ACCENT), 0);
        lv_obj_add_event_cb(button, music_action, LV_EVENT_CLICKED, (void *)8);
        s_music_output = lv_label_create(button);
        lv_label_set_text(s_music_output, "音频输出");
        lv_obj_center(s_music_output);
        s_music_volume = lv_slider_create(row);
        lv_obj_set_size(s_music_volume, 100, 4);
        lv_slider_set_range(s_music_volume, 0, 100);
        lv_obj_add_event_cb(s_music_volume, music_action, LV_EVENT_VALUE_CHANGED, (void *)5);
    }
    s_music_last = app_platform_time_ms() - 100U;
}
static void music_create(void)
{
    app_music_snapshot_t v;
    lv_obj_t *button = lv_btn_create(s_header), *label = lv_label_create(button);
    lv_obj_set_size(button, 42, 38);
    lv_obj_set_style_pad_all(button, 0, 0);
    lv_obj_align(button, LV_ALIGN_RIGHT_MID, -2, 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);
    lv_obj_set_style_text_color(button, lv_color_hex(UI_ACCENT), 0);
    lv_label_set_text(label, LV_SYMBOL_LIST);
    lv_obj_center(label);
    lv_obj_add_event_cb(button, music_action, LV_EVENT_CLICKED, (void *)7);
    s_music_in_library = s_music_in_lyrics = s_music_remount = false;
    music_create_view();
    if (app_music_read(&v) && !v.scan_complete && v.state == APP_MUSIC_IDLE)
        app_music_library_refresh();
    music_poll();
}
