/* Only the UI owner accesses this cache. Every SD operation uses the independent
 * read-only mailbox; no borrowed buffers and no work in the audio task. */
#include "app_lrc.h"
#include "app_storage.h"
static app_lrc_t *s_lyrics;
static uint32_t s_lyric_epoch,s_lyric_generation,s_lyric_size,s_lyric_received;
static bool s_lyric_pending,s_lyric_open;
static bool s_lyric_target_valid;
static app_file_operation_t s_lyric_operation;
static unsigned s_lyric_state; /* 0 new, 1 loading, 2 ready, 3 absent, 4 invalid, 5 no RAM, 6 I/O */
static lv_obj_t *s_lyric_canvas;
static lv_coord_t s_lyric_width;
static uint16_t *s_lyric_y; /* Lives beside the page cache in the existing CCM UI heap. */
static int s_lyric_current=-2;
static uint32_t s_lyric_manual_until;
static bool s_music_in_lyrics;

static void lyrics_free(void)
{
    if(s_lyric_canvas)lv_obj_invalidate(s_lyric_canvas);
    if(s_lyrics)lv_mem_free(s_lyrics);
    s_lyrics=NULL;s_lyric_y=NULL;s_lyric_current=-2;
}
static bool lyrics_step(bool wanted)
{
    app_music_snapshot_t music;app_storage_snapshot_t sd;
    app_file_request_t q;app_file_reply_t a;bool same;
    app_runtime_storage_read(&sd);
    if(!wanted){lyrics_free();s_lyric_target_valid=false;}
    if(!app_music_read(&music))return false; /* Keep an in-flight request owned until a snapshot is available. */
    wanted=wanted && (music.state==APP_MUSIC_LOADING || music.state==APP_MUSIC_PLAYING || music.state==APP_MUSIC_PAUSED)
        && sd.state==APP_STORAGE_READY;
    same=wanted && s_lyric_target_valid && music.track_epoch==s_lyric_epoch && sd.generation==s_lyric_generation;
    /* READ replies are copied, never DMA loans: release page memory immediately,
     * but retain the mailbox/file until take + CLOSE. A quick return must reopen. */
    if(!same){lyrics_free();s_lyric_target_valid=false;}
    if(s_lyric_pending) {
        if(!app_storage_take(APP_STORAGE_LYRICS,&a))return false;
        s_lyric_pending=false;
        if(s_lyric_operation==APP_FILE_CLOSE)s_lyric_open=false;
        else if(s_lyric_operation==APP_FILE_OPEN_READ) {
            s_lyric_open=a.status==APP_FILE_OK;
            if(!s_lyric_open)s_lyric_state=3;
            else if(same) {
                s_lyric_size=a.file_size_bytes;s_lyric_received=0;
                if(!s_lyric_size || s_lyric_size>APP_LRC_MAX_BYTES)s_lyric_state=4;
                else {
                    unsigned layout_at=sizeof(*s_lyrics)+((s_lyric_size+1U)&~1U);
                    s_lyrics=lv_mem_alloc(layout_at+sizeof(uint16_t)*(APP_LRC_MAX_LINES+1U));
                    if(!s_lyrics)s_lyric_state=5;
                    else {s_lyrics->count=0;s_lyric_y=(uint16_t *)((uint8_t *)s_lyrics+layout_at);}
                }
            }
        }
        else if(same && s_lyrics) {
            if(a.status!=APP_FILE_OK || !a.size_bytes || a.size_bytes>APP_STORAGE_BLOCK_BYTES || a.size_bytes>s_lyric_size-s_lyric_received)s_lyric_state=6;
            else {
                memcpy(s_lyrics->text+s_lyric_received,a.data,a.size_bytes);s_lyric_received+=a.size_bytes;
                if(s_lyric_received==s_lyric_size) {
                    int result=app_lrc_parse(s_lyrics,s_lyric_size);
                    s_lyric_state=result==1?2U:result==0?3U:4U;
                    s_lyric_current=-2;
                }
            }
        }
    }
    memset(&q,0,sizeof(q));q.generation=s_lyric_generation;
    if(s_lyric_open && (!same || s_lyric_state!=1U))q.operation=APP_FILE_CLOSE;
    else if(!same) {
        lyrics_free();s_lyric_state=0;s_lyric_epoch=0;
        if(!wanted)return true;
        s_lyric_epoch=music.track_epoch;s_lyric_generation=sd.generation;
        s_lyric_target_valid=true;
        q.generation=sd.generation;
    }
    if(q.operation!=APP_FILE_CLOSE) {
        if(!wanted)return true;
        if(!s_lyric_state) {
            app_music_track_t track;char *extension;
            if(!app_music_library_read(music.selected,&track))return false;
            snprintf(q.path,sizeof(q.path),"music/%s",track.name);
            extension=strrchr(q.path,'.');if(!extension){s_lyric_state=3;return true;}
            strcpy(extension,".lrc");q.operation=APP_FILE_OPEN_READ;
        }
        else if(s_lyric_state==1U && s_lyric_open && s_lyrics) {
            q.operation=APP_FILE_READ;q.size_bytes=(uint16_t)(s_lyric_size-s_lyric_received);
            if(q.size_bytes>APP_STORAGE_BLOCK_BYTES)q.size_bytes=APP_STORAGE_BLOCK_BYTES;
        }
        else return !s_lyric_pending && !s_lyric_open;
    }
    if(app_storage_submit(APP_STORAGE_LYRICS,&q)) {
        s_lyric_operation=q.operation;s_lyric_pending=true;
        if(q.operation==APP_FILE_OPEN_READ)s_lyric_state=1;
    }
    return false;
}
static const char *lyrics_message(void)
{
    static const char *const text[]={"播放音乐后显示歌词","歌词加载中","间奏 · 长按查看歌词",
        "暂无歌词 · 同名 LRC 放入 music","歌词格式或长度不支持","歌词内存不足","歌词读取失败"};
    return text[s_lyric_state<7U?s_lyric_state:6U];
}
static void lyrics_draw(lv_event_t *event)
{
    lv_draw_ctx_t *ctx=lv_event_get_draw_ctx(event);lv_area_t box,area;
    lv_draw_label_dsc_t pen;unsigned i;
    if(!s_lyrics || s_lyric_state!=2U)return;
    lv_obj_get_coords(lv_event_get_target(event),&box);
    lv_draw_label_dsc_init(&pen);pen.font=app_font_ui();pen.align=LV_TEXT_ALIGN_CENTER;
    for(i=0;i<s_lyrics->count;++i) {
        area=box;area.y1=box.y1+s_lyric_y[i]+8;area.y2=box.y1+s_lyric_y[i+1]-9;
        if(area.y2<ctx->clip_area->y1 || area.y1>ctx->clip_area->y2)continue;
        pen.color=lv_color_hex((int)i==s_lyric_current?UI_ACCENT:UI_MUTED);
        lv_draw_label(ctx,&pen,&area,s_lyrics->text+s_lyrics->line[i].offset,NULL);
    }
}
static void lyrics_manual(lv_event_t *event)
{
    if(lv_event_get_code(event)==LV_EVENT_PRESSED || lv_event_get_code(event)==LV_EVENT_PRESSING)
        s_lyric_manual_until=app_platform_time_ms()+5000U;
}
static void lyrics_layout(void)
{
    unsigned i;lv_point_t size;uint32_t y=16;int width=lv_obj_get_content_width(s_body);
    if(!s_lyric_canvas || !s_lyrics || s_lyric_state!=2U)return;
    s_lyric_width=(lv_coord_t)width;
    for(i=0;i<s_lyrics->count;++i) {
        s_lyric_y[i]=(uint16_t)y;
        lv_txt_get_size(&size,s_lyrics->text+s_lyrics->line[i].offset,app_font_ui(),0,0,(lv_coord_t)width,LV_TEXT_FLAG_NONE);
        y+=(unsigned)(size.y<16?16:size.y)+16U;
    }
    s_lyric_y[i]=(uint16_t)y;
    lv_obj_set_size(s_lyric_canvas,(lv_coord_t)width,(lv_coord_t)(y+32U));
    lv_obj_invalidate(s_lyric_canvas);
}
static void lyrics_follow(bool force)
{
    int target,max;
    if(!s_lyric_canvas || !s_lyrics || s_lyric_current<0)return;
    if(!force && (int32_t)(app_platform_time_ms()-s_lyric_manual_until)<0)return;
    lv_obj_update_layout(s_body);
    target=s_lyric_y[s_lyric_current]-lv_obj_get_content_height(s_body)/3;
    max=lv_obj_get_scroll_y(s_body)+lv_obj_get_scroll_bottom(s_body);
    if(target<0)target=0;if(target>max)target=max;
    lv_obj_scroll_to_y(s_body,(lv_coord_t)target,LV_ANIM_OFF);
    s_lyric_manual_until=0;
}
