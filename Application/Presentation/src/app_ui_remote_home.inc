/* Launcher scene metadata. The PC renders the same exported LVGL assets locally. */
static uint32_t remote_home_ids[2];
static uint32_t home_hash_bytes(uint32_t hash,const void *data,unsigned size)
{
    const uint8_t *p=data;while(size--){hash^=*p++;hash*=16777619U;}return hash;
}
static uint32_t remote_home_id(void)
{
    unsigned mode=lv_disp_get_hor_res(NULL)>lv_disp_get_ver_res(NULL),i,c;
    uint32_t hash=2166136261U;
    lv_obj_t *grid;
    lv_area_t body;
    const lv_font_t *font;
    if(remote_home_ids[mode])return remote_home_ids[mode];
    if(s_current!=UI_HOME || !s_body || lv_obj_get_child_cnt(s_body)!=2)return 0;
    grid=lv_obj_get_child(s_body,1);font=lv_obj_get_style_text_font(s_clock_label,LV_PART_MAIN);
    lv_obj_get_coords(s_body,&body);
    {
        uint32_t geometry[]={1U,(uint32_t)lv_disp_get_hor_res(NULL),(uint32_t)lv_disp_get_ver_res(NULL),
            (uint32_t)body.x1,(uint32_t)body.y1,(uint32_t)lv_area_get_width(&body),(uint32_t)lv_area_get_height(&body),
            font->line_height,font->base_line,UI_RAISED,14U,UI_BG,UI_TEXT,UI_MUTED,UI_PRIMARY};
        hash=home_hash_bytes(hash,geometry,sizeof(geometry));
    }
#if APP_UI_VECTOR_ICONS
    hash^=0x56454354U;
#else
    hash=home_hash_bytes(hash,s_launcher_alpha,sizeof(s_launcher_alpha));
#endif
    for(i=0;i<UI_APP_COUNT-1;++i) {
        lv_area_t card;uint32_t box[4];
        lv_obj_get_coords(lv_obj_get_child(grid,i),&card);
        box[0]=card.x1-body.x1;box[1]=card.y1-body.y1+lv_obj_get_scroll_y(s_body);
        box[2]=lv_area_get_width(&card);box[3]=lv_area_get_height(&card);
        hash=home_hash_bytes(hash,box,sizeof(box));
        hash=home_hash_bytes(hash,s_apps[i].name,strlen(s_apps[i].name));
        hash=home_hash_bytes(hash,&s_apps[i].color,sizeof(s_apps[i].color));
    }
    for(c=32;c<127;++c) {
        lv_font_glyph_dsc_t glyph;const uint8_t *pixels;uint32_t metrics[6];
        if(!lv_font_get_glyph_dsc(font,&glyph,c,0))continue;
        metrics[0]=glyph.adv_w;metrics[1]=glyph.box_w;metrics[2]=glyph.box_h;
        metrics[3]=(uint32_t)glyph.ofs_x;metrics[4]=(uint32_t)glyph.ofs_y;metrics[5]=glyph.bpp;
        hash=home_hash_bytes(hash,metrics,sizeof(metrics));
        pixels=lv_font_get_glyph_bitmap(glyph.resolved_font,c);
        if(pixels)hash=home_hash_bytes(hash,pixels,(glyph.box_w*glyph.box_h*glyph.bpp+7)/8);
    }
    remote_home_ids[mode]=hash?hash:1U;return remote_home_ids[mode];
}
static bool home_text_hex(const char *text,char *out,unsigned capacity)
{
    static const char hex[]="0123456789abcdef";unsigned i,n=(unsigned)strlen(text);
    if(!n){if(capacity<2)return false;strcpy(out,"-");return true;}
    if(n*2+1>capacity)return false;
    for(i=0;i<n;++i){out[2*i]=hex[((uint8_t)text[i])>>4];out[2*i+1]=hex[((uint8_t)text[i])&15];}
    out[2*n]=0;return true;
}
static bool remote_home_command(const char *line,char *reply,unsigned capacity)
{
    int position;char extra;
    if(!strcmp(line,"R HOME STATE")) {
        if(s_parked || s_sleep_overlay || s_current!=UI_HOME || !s_body || !s_clock_label || !s_status_label)
            snprintf(reply,capacity,"OK HOME P=%u W=%u H=%u\r\n",s_parked || s_sleep_overlay ? 255U : (unsigned)s_current,
                (unsigned)lv_disp_get_hor_res(NULL),(unsigned)lv_disp_get_ver_res(NULL));
        else {
            unsigned i,focus=0;char clock[65],status[97];lv_area_t hbar,vbar;
            lv_obj_t *grid=lv_obj_get_child(s_body,1);
            int y=lv_obj_get_scroll_y(s_body),max=y+lv_obj_get_scroll_bottom(s_body),n;
            lv_obj_get_scrollbar_area(s_body,&hbar,&vbar);
            for(i=0;i<lv_obj_get_child_cnt(grid) && i<27;++i)
                if(lv_obj_has_state(lv_obj_get_child(grid,i),LV_STATE_FOCUSED))focus|=1U<<i;
            if(!home_text_hex(lv_label_get_text(s_clock_label),clock,sizeof(clock)) ||
               !home_text_hex(lv_label_get_text(s_status_label),status,sizeof(status))) {
                snprintf(reply,capacity,"ERR R HOME_TEXT_SIZE\r\n");return true;
            }
            n=snprintf(reply,capacity,"OK HOME P=0 W=%u H=%u ID=%08lX Y=%d MAX=%d F=%X SB=%d,%d,%d,%d C=%s T=%s\r\n",
                (unsigned)lv_disp_get_hor_res(NULL),(unsigned)lv_disp_get_ver_res(NULL),
                (unsigned long)remote_home_id(),y,max,focus,vbar.x1,vbar.y1,
                (int)lv_area_get_width(&vbar),(int)lv_area_get_height(&vbar),clock,status);
            if(n<0 || (unsigned)n>=capacity)snprintf(reply,capacity,"ERR R HOME_TEXT_SIZE\r\n");
        }
        app_power_activity();return true;
    }
    if(sscanf(line,"R HOME POS %d %c",&position,&extra)==1) {
        if(s_current==UI_HOME && s_body && position>=0 &&
           position<=lv_obj_get_scroll_y(s_body)+lv_obj_get_scroll_bottom(s_body)) {
            lv_obj_scroll_to_y(s_body,(lv_coord_t)position,LV_ANIM_OFF);app_power_activity();
            snprintf(reply,capacity,"OK R\r\n");
        } else snprintf(reply,capacity,"ERR R HOME_POSITION\r\n");
        return true;
    }
    return false;
}
