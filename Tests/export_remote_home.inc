/* Export the real LVGL raster/layout for the desktop launcher cache. */
static void home_save_crop(const char *path,int x,int y,int w,int h)
{
    FILE *f=fopen(path,"wb");assert(f);fprintf(f,"P6\n%d %d\n255\n",w,h);
    for(int j=0;j<h;++j)for(int i=0;i<w;++i){uint16_t c=frame[(y+j)*320+x+i];
        uint8_t p[]={((c>>11)&31)*255/31,((c>>5)&63)*255/63,(c&31)*255/31};fwrite(p,1,3,f);}
    fclose(f);
}
static void home_export_font(void)
{
    FILE *f=fopen("home_font.json","w");const lv_font_t *font=app_font_ui();
    lv_obj_t *label=lv_label_create(lv_scr_act());lv_obj_set_pos(label,10,10);
    lv_obj_set_style_text_color(label,lv_color_hex(UI_MUTED),0);
    fprintf(f,"{\"line_height\":%u,\"baseline\":%u,\"glyphs\":{",font->line_height,font->base_line);
    for(unsigned c=32;c<127;++c){lv_font_glyph_dsc_t g;char t[2]={(char)c,0},path[80];
        lv_font_get_glyph_dsc(font,&g,c,0);lv_label_set_text(label,t);render();
        fprintf(f,"%s\"%u\":{\"advance\":%u,\"x\":%d,\"y\":%d,\"w\":%u,\"h\":%u,\"kern\":{",
            c==32?"":",",c,g.adv_w,g.ofs_x,font->line_height-font->base_line-g.box_h-g.ofs_y,g.box_w,g.box_h);
        unsigned count=0;for(unsigned n=32;n<127;++n){lv_font_glyph_dsc_t next;lv_font_get_glyph_dsc(font,&next,c,n);
            if(next.adv_w!=g.adv_w)fprintf(f,"%s\"%u\":%u",count++?",":"",n,next.adv_w);}
        fprintf(f,"}}");
        if(g.box_w&&g.box_h){snprintf(path,sizeof(path),"home_glyph_%u.ppm",c);
            home_save_crop(path,10+g.ofs_x,10+font->line_height-font->base_line-g.box_h-g.ofs_y,g.box_w,g.box_h);}
    }
    fprintf(f,"}}\n");fclose(f);lv_obj_del(label);
}
static void export_remote_home(void)
{
    char path[100],reply[256];
    for(unsigned mode=0;mode<2;++mode){
        if(mode){app_ui_rotate(NULL);app_ui_navigation_poll();render();}
        lv_obj_t *grid=lv_obj_get_child(s_body,1);lv_area_t b,clock,footer;
        lv_obj_scroll_to_y(s_body,0,LV_ANIM_OFF);render();
        lv_obj_get_coords(s_body,&b);lv_obj_get_coords(s_clock_label,&clock);lv_obj_get_coords(s_status_label,&footer);
        int max=lv_obj_get_scroll_bottom(s_body),bh=lv_area_get_height(&b);
        uint32_t id=remote_home_id();
        snprintf(path,sizeof(path),"home_%u.json",mode);FILE *f=fopen(path,"w");assert(f);
        fprintf(f,"{\"id\":\"%08lX\",\"w\":%u,\"h\":%u,\"body\":[%d,%d,%d,%d],\"max\":%d,\"clock\":[%d,%d],\"footer\":[%d,%d,%d,%d],\"cards\":[",
            (unsigned long)id,(unsigned)s_display_driver.hor_res,(unsigned)s_display_driver.ver_res,b.x1,b.y1,lv_area_get_width(&b),bh,max,
            clock.x1-b.x1,clock.y1-b.y1,footer.x1,footer.y1,lv_area_get_width(&footer),lv_area_get_height(&footer));
        for(unsigned i=0;i<27;++i){lv_obj_t *card=lv_obj_get_child(grid,i);lv_area_t a;lv_obj_get_coords(card,&a);
            fprintf(f,"%s[%d,%d,%d,%d]",i?",":"",a.x1-b.x1,a.y1-b.y1,lv_area_get_width(&a),lv_area_get_height(&a));lv_obj_clear_state(card,LV_STATE_FOCUSED);}
        fprintf(f,"],\"tiles\":[");
        lv_label_set_text(s_clock_label," ");lv_label_set_text(s_status_label," ");lv_obj_set_scrollbar_mode(s_body,LV_SCROLLBAR_MODE_OFF);render();
        snprintf(path,sizeof(path),"home_%u_base.ppm",mode);save(path);
        unsigned tile=0;for(int y=0;;){lv_obj_scroll_to_y(s_body,y,LV_ANIM_OFF);render();
            assert(lv_obj_get_scroll_y(s_body)==y);snprintf(path,sizeof(path),"home_%u_tile_%u.ppm",mode,tile);
            home_save_crop(path,b.x1,b.y1,lv_area_get_width(&b),bh);fprintf(f,"%s%d",tile++?",":"",y);
            if(y==max)break;y=(y+bh>max)?max:y+bh;}
        fprintf(f,"]}\n");fclose(f);
        for(unsigned i=0;i<27;++i){lv_obj_t *card=lv_obj_get_child(grid,i);lv_area_t a;lv_obj_get_coords(card,&a);
            int y=a.y1-b.y1+lv_obj_get_scroll_y(s_body);if(y>max)y=max;
            lv_obj_scroll_to_y(s_body,y,LV_ANIM_OFF);lv_obj_add_state(card,LV_STATE_FOCUSED);render();lv_obj_get_coords(card,&a);
            assert(a.y1>=b.y1&&a.y2<=b.y2);snprintf(path,sizeof(path),"home_%u_focus_%u.ppm",mode,i);
            home_save_crop(path,a.x1,a.y1,lv_area_get_width(&a),lv_area_get_height(&a));lv_obj_clear_state(card,LV_STATE_FOCUSED);}
        /* Independent arbitrary-offset reference frames, with dynamic ASCII text. */
        lv_label_set_text(s_clock_label,"2026-10-30  23:45:12");lv_label_set_text(s_status_label,"SD ready | 100% USB");
        for(unsigned i=0;i<4;++i){int y=(max*i)/3;lv_obj_scroll_to_y(s_body,y,LV_ANIM_OFF);render();
            assert(app_remote_command("R HOME STATE",reply,sizeof(reply)));snprintf(path,sizeof(path),"home_%u_ref_%u.txt",mode,i);
            FILE *r=fopen(path,"w");fputs(reply,r);fclose(r);snprintf(path,sizeof(path),"home_%u_ref_%u.ppm",mode,i);save(path);}
        lv_obj_set_scrollbar_mode(s_body,LV_SCROLLBAR_MODE_AUTO);render();
        {lv_area_t h,v;lv_obj_get_scrollbar_area(s_body,&h,&v);assert(lv_area_get_height(&v)>0);
         snprintf(path,sizeof(path),"home_%u_scrollbar.ppm",mode);home_save_crop(path,v.x1,v.y1,lv_area_get_width(&v),lv_area_get_height(&v));}
        /* Focus and scrollbar also have to survive arbitrary crop boundaries. */
        for(unsigned i=0;i<4;++i){int y=(max*i)/3;lv_obj_t *card=lv_obj_get_child(grid,i*8);
            lv_obj_add_state(card,LV_STATE_FOCUSED);lv_obj_scroll_to_y(s_body,y,LV_ANIM_OFF);render();
            assert(app_remote_command("R HOME STATE",reply,sizeof(reply)));snprintf(path,sizeof(path),"home_%u_ref_%u.txt",mode,i+4);
            FILE *r=fopen(path,"w");fputs(reply,r);fclose(r);snprintf(path,sizeof(path),"home_%u_ref_%u.ppm",mode,i+4);save(path);
            lv_obj_clear_state(card,LV_STATE_FOCUSED);}
        assert(app_remote_command("R HOME POS -1",reply,sizeof(reply))&&strstr(reply,"ERR"));
        assert(app_remote_command("R HOME POS 9999",reply,sizeof(reply))&&strstr(reply,"ERR"));
        s_parked=true;assert(app_remote_command("R HOME STATE",reply,sizeof(reply))&&strstr(reply,"P=255"));s_parked=false;
    }
    /* The glyph tiles use the same flat background as both dynamic labels. */
    app_ui_unmount();lv_obj_clean(lv_scr_act());render();home_export_font();
    puts("PASS exported both launcher orientations, focus cards and font glyphs");
}
