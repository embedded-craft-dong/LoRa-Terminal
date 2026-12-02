/* The UI owner exports a scrollable content atlas without moving the real view.
 * The PC owns its large cache; firmware reuses the existing USB packet buffer. */
typedef struct {
    lv_obj_t *obj;
    lv_area_t box;
    uint32_t key;
    int y,max,total;
    lv_color_t background;
} remote_scene_t;
static uint16_t remote_atlas_end; /* At most 64 rows per transaction; commands run between batches. */

static uint32_t scene_word(uint32_t h,int32_t value)
{
    return home_hash_bytes(h,&value,sizeof(value));
}

/* Hash normalized layout, content and widget state, not the scroll offset.
 * Unknown custom widgets stay on the existing pixel protocol. */
static bool scene_hash_tree(lv_obj_t *obj,remote_scene_t *scene,uint32_t *hash,unsigned depth)
{
    unsigned i,n;lv_area_t a;const lv_obj_class_t *kind=lv_obj_get_class(obj);
    uint32_t h=*hash;
    if(depth>12)return false;
    if(lv_obj_has_flag(obj,LV_OBJ_FLAG_HIDDEN)){*hash=scene_word(h,-1);return true;}
    if(lv_obj_has_flag(obj,LV_OBJ_FLAG_FLOATING))return false;
    if(kind!=&lv_obj_class && kind!=&lv_btn_class && kind!=&lv_label_class &&
       kind!=&lv_slider_class && kind!=&lv_checkbox_class && kind!=&lv_dropdown_class)return false;
    lv_obj_get_coords(obj,&a);
    h=scene_word(h,(int32_t)(uintptr_t)kind);
    h=scene_word(h,a.x1-scene->box.x1);h=scene_word(h,a.y1-scene->box.y1+scene->y);
    h=scene_word(h,lv_area_get_width(&a));h=scene_word(h,lv_area_get_height(&a));
    h=scene_word(h,lv_obj_get_state(obj));
    h=scene_word(h,lv_obj_get_style_bg_color(obj,0).full);
    h=scene_word(h,lv_obj_get_style_bg_opa(obj,0));
    h=scene_word(h,lv_obj_get_style_text_color(obj,0).full);
    h=scene_word(h,(int32_t)(uintptr_t)lv_obj_get_style_text_font(obj,0));
    h=scene_word(h,lv_obj_get_style_radius(obj,0));
    h=scene_word(h,lv_obj_get_style_border_width(obj,0));
    h=scene_word(h,lv_obj_get_style_border_color(obj,0).full);
    if(obj==s_lyric_canvas) {
        if(!s_lyrics || s_lyric_state!=2)return false;
        h=scene_word(h,s_lyric_epoch);h=scene_word(h,s_lyric_generation);
        h=scene_word(h,s_lyric_size);h=scene_word(h,s_lyrics->count);
    } else if(kind==&lv_label_class) {
        const char *text=lv_label_get_text(obj);
        h=home_hash_bytes(h,text,(unsigned)strlen(text));
        if(lv_label_get_long_mode(obj)==LV_LABEL_LONG_SCROLL ||
           lv_label_get_long_mode(obj)==LV_LABEL_LONG_SCROLL_CIRCULAR)return false;
    } else if(kind==&lv_slider_class) {
        h=scene_word(h,lv_slider_get_value(obj));h=scene_word(h,lv_slider_get_left_value(obj));
        h=scene_word(h,lv_slider_get_min_value(obj));h=scene_word(h,lv_slider_get_max_value(obj));
    } else if(kind==&lv_checkbox_class) {
        const char *text=lv_checkbox_get_text(obj);h=home_hash_bytes(h,text,(unsigned)strlen(text));
    } else if(kind==&lv_dropdown_class) {
        const char *text=lv_dropdown_get_options(obj);
        if(lv_dropdown_is_open(obj))return false;
        h=home_hash_bytes(h,text,(unsigned)strlen(text));h=scene_word(h,lv_dropdown_get_selected(obj));
    }
    n=lv_obj_get_child_cnt(obj);h=scene_word(h,n);*hash=h;
    for(i=0;i<n;++i)if(!scene_hash_tree(lv_obj_get_child(obj,i),scene,hash,depth+1))return false;
    return true;
}

static lv_obj_t *scene_find(lv_obj_t *obj,unsigned depth)
{
    lv_obj_t *best=NULL;unsigned i;int area=0;
    if(!obj || depth>10 || lv_obj_has_flag(obj,LV_OBJ_FLAG_HIDDEN))return NULL;
    if(lv_obj_has_flag(obj,LV_OBJ_FLAG_SCROLLABLE) &&
       lv_obj_get_scroll_y(obj)+lv_obj_get_scroll_bottom(obj)>8 &&
       (lv_obj_get_scroll_dir(obj)&LV_DIR_VER)==LV_DIR_VER) {
        best=obj;area=lv_obj_get_width(obj)*lv_obj_get_height(obj);
    }
    for(i=0;i<lv_obj_get_child_cnt(obj);++i) {
        lv_obj_t *child=scene_find(lv_obj_get_child(obj,i),depth+1);
        if(child) {
            int size=lv_obj_get_width(child)*lv_obj_get_height(child);
            if(!best || size>area){best=child;area=size;}
        }
    }
    return best;
}

static bool scene_get_core(remote_scene_t *out,bool content_hash)
{
    unsigned i;int border;lv_obj_t *p;uint32_t hash=2166136261U;
    app_storage_snapshot_t sd;
    if(s_parked || s_sleep_overlay || !s_body || remote_textarea() || s_navigation_pending)return false;
    switch(s_current) {
    case UI_HOME:case UI_PHOTOS:case UI_DIGIT:case UI_DESKTOP:case UI_GAME:
    case UI_LEVEL:case UI_WAVEFORM:case UI_MEASURE:return false;
    case UI_MUSIC:if(!s_music_in_library && !s_music_in_lyrics)return false;break;
    default:break;
    }
    /* Top-layer menus/keyboard obscure the cached body and require real pixels. */
    for(i=0;i<lv_obj_get_child_cnt(lv_layer_top());++i)
        if(!lv_obj_has_flag(lv_obj_get_child(lv_layer_top(),i),LV_OBJ_FLAG_HIDDEN))return false;
    lv_obj_update_layout(s_body);
    p=active_overlay();out->obj=scene_find(p?p:s_body,0);if(!out->obj)return false;
    lv_obj_get_coords(out->obj,&out->box);
    border=lv_obj_get_style_border_width(out->obj,0);
    if(border && lv_obj_get_style_radius(out->obj,0))return false;
    out->box.x1+=border;out->box.x2-=border;
    out->box.y1+=border;out->box.y2-=border;
    if(out->box.x1<0 || out->box.y1<0 || out->box.x2>=lv_disp_get_hor_res(NULL) ||
       out->box.y2>=lv_disp_get_ver_res(NULL) || lv_area_get_width(&out->box)<60 ||
       lv_area_get_height(&out->box)<40 || lv_obj_get_style_clip_corner(out->obj,0))return false;
    for(p=lv_obj_get_parent(out->obj);p;p=lv_obj_get_parent(p)) {
        lv_area_t parent;lv_obj_get_coords(p,&parent);
        if(!lv_obj_has_flag(p,LV_OBJ_FLAG_OVERFLOW_VISIBLE) &&
           (out->box.x1<parent.x1 || out->box.x2>parent.x2 || out->box.y1<parent.y1 || out->box.y2>parent.y2))return false;
    }
    out->y=lv_obj_get_scroll_y(out->obj);
    out->max=out->y+lv_obj_get_scroll_bottom(out->obj);
    out->total=out->max+lv_area_get_height(&out->box);
    if(out->max<1 || out->total>8192 || out->y<0 || out->y>out->max)return false;
    out->background=lv_color_hex(UI_BG);
    for(p=out->obj;p;p=lv_obj_get_parent(p)) {
        lv_opa_t opacity=lv_obj_get_style_bg_opa(p,0);
        if(opacity==LV_OPA_COVER){out->background=lv_obj_get_style_bg_color(p,0);break;}
        if(opacity!=LV_OPA_TRANSP)return false;
    }
    hash=scene_word(hash,s_current);hash=scene_word(hash,out->max);
    app_runtime_storage_read(&sd);hash=scene_word(hash,sd.generation);hash=scene_word(hash,sd.state);
    hash=home_hash_bytes(hash,&out->box,sizeof(out->box));
    hash=scene_word(hash,out->background.full);
    if(content_hash)for(i=0;i<lv_obj_get_child_cnt(out->obj);++i)
        if(!scene_hash_tree(lv_obj_get_child(out->obj,i),out,&hash,0))return false;
    out->key=hash?hash:1;return true;
}
static bool scene_get(remote_scene_t *out){return scene_get_core(out,true);}

/* Render small virtual rows using LVGL's own glyphs and drawing functions.
 * No framebuffer, LCD read, viewport movement, SD write or persistent allocation. */
static unsigned scene_tile(remote_scene_t *scene,unsigned row)
{
    lv_disp_t fake,*original=_lv_refr_get_disp_refreshing(),*real=lv_disp_get_default();
    lv_disp_drv_t driver=*real->driver;
    lv_draw_ctx_t *ctx;lv_area_t area;uint16_t pixels[320];
    unsigned used=0,n=0,width=lv_area_get_width(&scene->box),header;
    int current=s_lyric_current;
    if(row>=(unsigned)scene->total || (remote_stream && remote_full!=2) || remote_sent<remote_size)return 0;
    ctx=lv_mem_alloc(driver.draw_ctx_size);if(!ctx)return false;
    memset(&fake,0,sizeof(fake));fake.driver=&driver;driver.draw_ctx=ctx;
    driver.draw_ctx_init(&driver,ctx);_lv_refr_set_disp_refreshing(&fake);
    s_lyric_current=-1; /* The PC recolors the current line; atlas text stays neutral. */
    while(n<4 && row+n<(unsigned)scene->total) {
        unsigned i,runs=0,need,at;
        if(used && 96+used+1+width*2>sizeof(remote_packet))break;
        area=scene->box;area.y1=area.y2=(lv_coord_t)(scene->box.y1+(int)row+(int)n-scene->y);
        for(i=0;i<width;++i)pixels[i]=scene->background.full;
        ctx->buf=pixels;ctx->buf_area=&area;ctx->clip_area=&area;
        for(i=0;i<lv_obj_get_child_cnt(scene->obj);++i) {
            lv_obj_t *child=lv_obj_get_child(scene->obj,i);
            if(!lv_obj_has_flag(child,LV_OBJ_FLAG_HIDDEN))lv_obj_redraw(ctx,child);
        }
        ctx->wait_for_finish(ctx);
        for(i=0;i<width;) {unsigned end=i+1;while(end<width && end-i<255 && pixels[end]==pixels[i])++end;++runs;i=end;}
        need=1+(runs*3<width*2?runs*3:width*2);at=96+used;
        remote_packet[at++]=(uint8_t)(runs*3<width*2);
        for(i=0;i<width;) {
            unsigned end=i+1;
            if(runs*3<width*2){while(end<width && end-i<255 && pixels[end]==pixels[i])++end;remote_packet[at++]=(uint8_t)(end-i);}
            remote_packet[at++]=(uint8_t)pixels[i];remote_packet[at++]=(uint8_t)(pixels[i]>>8);i=end;
        }
        used+=need;++n;
    }
    s_lyric_current=current;_lv_refr_set_disp_refreshing(original);
    driver.draw_ctx_deinit(&driver,ctx);lv_mem_free(ctx);
    if(!app_font_cache_settled())return 0; /* Retry after the UI owner's asynchronous glyph load. */
    header=(unsigned)snprintf((char *)remote_packet,96,"RATL %08lX %u %u %u %u %u\n",
        (unsigned long)scene->key,width,row,n,used,remote_sum(remote_packet+96,used));
    memmove(remote_packet+header,remote_packet+96,used);remote_size=header+used;remote_sent=0;
    remote_progress_ms=app_platform_time_ms();return n;
}

static void remote_scene_idle(void)
{
    remote_scene_t scene;char message[64];unsigned n;
    bool complete=remote_y>=remote_atlas_end;
    /* Validate content at both batch boundaries. The desktop commits these rows
     * only after RADONE, so a changed scene cannot publish a mixed cache batch. */
    if(s_touch.pressed || remote_pressed || !scene_get_core(&scene,complete) ||
       (complete && scene.key!=remote_frame)) {
        remote_stream=false;remote_message("RERR SCENE_CHANGED");return;
    }
    if(complete) {
        snprintf(message,sizeof(message),"RADONE %08lX %u",(unsigned long)remote_frame,remote_y);
        remote_stream=false;remote_message(message);return;
    }
    scene.key=remote_frame;
    /* Keep the last packet within this batch's boundary. */
    if(scene.total>remote_atlas_end)scene.total=remote_atlas_end;
    n=scene_tile(&scene,remote_y);
    if(!n){remote_stream=false;remote_message(app_font_cache_settled()?"RERR SCENE_RENDER":"RERR SCENE_FONT_WAIT");return;}
    remote_y+=n;
}

static bool remote_scene_command(const char *line,char *reply,unsigned capacity)
{
    remote_scene_t scene;unsigned long key;unsigned row,count;int position;char extra;
    if(!strcmp(line,"R SCENE STATE")) {
        if(scene_get(&scene)) {
            int hy=-1,hh=0;lv_area_t hbar,vbar;
            lv_obj_get_scrollbar_area(scene.obj,&hbar,&vbar);
            if(s_music_in_lyrics && s_current==UI_MUSIC && s_lyric_current>=0 && s_lyrics) {
                lv_area_t a;lv_obj_get_coords(s_lyric_canvas,&a);
                hy=a.y1-scene.box.y1+scene.y+s_lyric_y[s_lyric_current];
                hh=s_lyric_y[s_lyric_current+1]-s_lyric_y[s_lyric_current];
            }
            snprintf(reply,capacity,"OK SCENE P=%u W=%u H=%u K=%08lX Y=%d MAX=%d B=%d,%d,%d,%d N=%d BG=%u MC=%u AC=%u HL=%d,%d SB=%d,%d,%d,%d T=%u\r\n",
                (unsigned)s_current,(unsigned)lv_disp_get_hor_res(NULL),(unsigned)lv_disp_get_ver_res(NULL),
                (unsigned long)scene.key,scene.y,scene.max,scene.box.x1,scene.box.y1,
                (int)lv_area_get_width(&scene.box),(int)lv_area_get_height(&scene.box),scene.total,
                (unsigned)scene.background.full,(unsigned)lv_color_hex(UI_MUTED).full,(unsigned)lv_color_hex(UI_ACCENT).full,
                hy,hh,vbar.x1,vbar.y1,(int)lv_area_get_width(&vbar),(int)lv_area_get_height(&vbar),(unsigned)(s_touch.pressed||remote_pressed));
        } else snprintf(reply,capacity,"OK SCENE P=%u K=0\r\n",(unsigned)s_current);
        app_power_activity();return true;
    }
    if(sscanf(line,"R SCENE TILE %lx %u %c",&key,&row,&extra)==2) {
        bool ok=scene_get(&scene) && scene.key==(uint32_t)key && scene_tile(&scene,row);
        snprintf(reply,capacity,ok?"OK R TILE\r\n":"ERR R SCENE_CHANGED\r\n");return true;
    }
    if(sscanf(line,"R SCENE STREAM %lx %u %u %c",&key,&row,&count,&extra)==3) {
        bool ok=!remote_stream && remote_sent>=remote_size && count>0 && count<=64 &&
            scene_get(&scene) && scene.key==(uint32_t)key && row<(unsigned)scene.total &&
            !s_touch.pressed && !remote_pressed;
        if(ok) {
            remote_y=row;remote_atlas_end=(uint16_t)(row+count);
            if(remote_atlas_end>scene.total)remote_atlas_end=(uint16_t)scene.total;
            remote_frame=scene.key;remote_full=2;remote_stream=true;app_power_activity();
        }
        snprintf(reply,capacity,ok?"OK R ATLAS\r\n":"ERR R SCENE_CHANGED\r\n");return true;
    }
    if(sscanf(line,"R SCENE POS %lx %d %c",&key,&position,&extra)==2) {
        bool ok=scene_get(&scene) && scene.key==(uint32_t)key && position>=0 && position<=scene.max &&
            !s_touch.pressed && !remote_pressed;
        if(ok) {
            lv_obj_scroll_to_y(scene.obj,(lv_coord_t)position,LV_ANIM_OFF);
            if(s_music_in_lyrics && s_current==UI_MUSIC)s_lyric_manual_until=app_platform_time_ms()+5000U;
            app_power_activity();
        }
        snprintf(reply,capacity,ok?"OK R\r\n":"ERR R SCENE_POSITION\r\n");return true;
    }
    if(sscanf(line,"R SCENE CHROME %lx %c",&key,&extra)==1) {
        if(scene_get(&scene) && scene.key==(uint32_t)key && remote_baseline && !remote_stream && remote_sent>=remote_size) {
            for(row=scene.box.y1;row<=(unsigned)scene.box.y2;++row){remote_left[row]=255;remote_right[row]=0;}
            remote_full=false;remote_y=0;++remote_frame;remote_stream=true;++remote_diffs;
            snprintf(reply,capacity,"OK R FRAME=%u W=%u H=%u FULL=0\r\n",remote_frame,remote_w,remote_h);
        } else snprintf(reply,capacity,"ERR R SCENE_CHANGED\r\n");
        return true;
    }
    return false;
}
