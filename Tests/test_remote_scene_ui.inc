/* Compare the virtual atlas with independently rendered real LVGL viewports. */
static uint16_t scene_test_atlas[320*8192];
static void scene_test_capture(remote_scene_t *scene)
{
    unsigned y=0,reads=remote_read_calls;int old_y=lv_obj_get_scroll_y(scene->obj);
    while(y<(unsigned)scene->total) {
        unsigned w,row,n,size,sum;unsigned long key;int offset=0;unsigned at=0;
        remote_size=remote_sent=0;remote_stream=false;
        unsigned attempts=0;
        while(!scene_tile(scene,y)) {
            assert(!app_font_cache_settled() && ++attempts<100);
            render();
        }
        assert(sscanf((char *)remote_packet,"RATL %lx %u %u %u %u %u\n%n",&key,&w,&row,&n,&size,&sum,&offset)==6);
        assert(key==scene->key && row==y && w==(unsigned)lv_area_get_width(&scene->box));
        assert(remote_sum(remote_packet+offset,size)==sum);
        const uint8_t *data=remote_packet+offset;
        for(unsigned j=0;j<n;++j) {
            unsigned mode=data[at++],x=0;
            while(x<w) {
                unsigned run=mode?data[at++]:1;uint16_t c=data[at]|data[at+1]<<8;at+=2;
                assert(run && x+run<=w);
                for(unsigned k=0;k<run;++k)scene_test_atlas[(y+j)*w+x++]=c;
            }
        }
        assert(at==size);y+=n;
    }
    remote_size=remote_sent=0;
    assert(old_y==lv_obj_get_scroll_y(scene->obj) && reads==remote_read_calls);
}

static void scene_test_view(remote_scene_t *scene)
{
    int width=lv_area_get_width(&scene->box);unsigned mismatch=0,total=0;
    lv_area_t horizontal,bar;lv_obj_get_scrollbar_area(scene->obj,&horizontal,&bar);
    for(int y=scene->box.y1;y<=scene->box.y2;++y)for(int x=scene->box.x1;x<=scene->box.x2;++x) {
        if(x>=bar.x1 && x<=bar.x2 && y>=bar.y1 && y<=bar.y2)continue;
        uint16_t actual=frame[y*320+x];
        uint16_t expected=scene_test_atlas[(scene->y+y-scene->box.y1)*width+x-scene->box.x1];
        ++total;if(actual!=expected) {
            if(mismatch<8)printf("SCENE pixel %d,%d actual=%04X expected=%04X box=%d,%d,%d,%d\n",x,y,actual,expected,scene->box.x1,scene->box.y1,scene->box.x2,scene->box.y2);
            ++mismatch;
        }
    }
    printf("SCENE compare page=%u y=%d mismatch=%u/%u\n",s_current,scene->y,mismatch,total);
    assert(mismatch==0);
}

static void test_remote_scenes(void)
{
    remote_scene_t scene,after;unsigned count=0;char reply[256];
    app_music_snapshot_t previous=mock_music;
    for(unsigned mode=0;mode<2;++mode) {
        if(mode){app_ui_rotate(NULL);app_ui_navigation_poll();render();}
        for(unsigned p=1;p<UI_APP_COUNT;++p) {
            visit((app_ui_page_t)p);
            if(p==UI_MUSIC){s_music_in_library=true;s_music_remount=true;render();}
            if(!scene_get(&scene))continue;
            printf("SCENE supported page=%u orientation=%u height=%d\n",p,mode,scene.total);
            scene_test_capture(&scene);
            uint32_t key=scene.key;
            for(unsigned j=0;j<3;++j) {
                lv_obj_scroll_to_y(scene.obj,(scene.max*j)/2,LV_ANIM_OFF);render();
                assert(scene_get(&after) && after.key==key);
                scene_test_view(&after);
            }
            assert(app_remote_command("R SCENE TILE 0 0",reply,sizeof(reply)) && strstr(reply,"ERR"));
            assert(app_remote_command("R SCENE POS 0 1",reply,sizeof(reply)) && strstr(reply,"ERR"));
            ++count;
        }
    }
    assert(count>=6);
    /* A real nested reader viewport, independent of the SD directory mock. */
    visit(UI_READER);render();
    lv_obj_t *reader_root=lv_obj_get_child(s_body,0);
    lv_obj_t *reader_row=lv_obj_get_child(reader_root,1);
    lv_obj_t *reader_text=lv_obj_get_child(reader_row,0);
    lv_label_set_text(reader_text,"中文阅读测试，一二三四五。\nA long page of real LVGL text.\nLine 3\nLine 4\nLine 5\nLine 6\nLine 7\nLine 8\nLine 9\nLine 10\nLine 11\nLine 12\nLine 13\nLine 14\nLine 15\nLine 16\nLine 17\nLine 18\nLine 19\nLine 20");
    render();assert(scene_get(&scene));scene_test_capture(&scene);
    for(unsigned j=0;j<3;++j) {
        lv_obj_scroll_to_y(scene.obj,(scene.max*j)/2,LV_ANIM_OFF);render();
        assert(scene_get(&after) && after.key==scene.key);scene_test_view(&after);
    }
    /* Current-lyric changes reuse neutral pixels; manual scroll pauses following. */
    static char lrc[4000];unsigned used=0;
    for(unsigned j=0;j<40;++j)used+=(unsigned)sprintf(lrc+used,"[%02u:%02u.00]Lyric line %u wraps naturally\n",j/60,j%60,j);
    mock_lrc_text=lrc;mock_music.state=APP_MUSIC_PLAYING;mock_music.played_ms=7000;++mock_music.track_epoch;
    visit(UI_MUSIC);render();render();music_lyrics_open(NULL);render();
    assert(scene_get(&scene));scene_test_capture(&scene);
    assert(s_lyric_current==7);
    mock_music.played_ms=12000;render();assert(scene_get(&after) && after.key==scene.key);
    snprintf(reply,sizeof(reply),"R SCENE POS %08lX 100",(unsigned long)scene.key);
    char response[256];assert(app_remote_command(reply,response,sizeof(response)) && !strncmp(response,"OK",2));
    assert(s_lyric_manual_until && lv_obj_get_scroll_y(s_body)==100);
    /* Neutralize only the highlight in the independent comparison reference. */
    int selected=s_lyric_current;s_lyric_current=-1;lv_obj_invalidate(s_lyric_canvas);
    lv_refr_now(NULL);app_display_wait();assert(scene_get(&after));scene_test_view(&after);s_lyric_current=selected;
    visit(UI_HOME);render();mock_lrc_text=NULL;mock_music=previous;
    visit(UI_SETTINGS);render();assert(scene_get(&scene));
    lv_obj_t *offscreen=lv_label_create(s_body);lv_label_set_text(offscreen,"龘龖靐齉");render();
    assert(scene_get(&scene));scene_test_capture(&scene);
    assert(app_font_cache_settled());
    lv_obj_scroll_to_y(scene.obj,scene.max,LV_ANIM_OFF);render();assert(scene_get(&after));scene_test_view(&after);
    lv_obj_del(offscreen);render();assert(scene_get(&scene));
    remote_size=remote_sent=remote_capture_size=0;remote_stream=false;
    snprintf(reply,sizeof(reply),"R SCENE STREAM %08lX 0 64",(unsigned long)scene.key);
    char response2[256];assert(app_remote_command(reply,response2,sizeof(response2)) && strstr(response2,"OK R ATLAS"));
    unsigned spins=0,reads=remote_read_calls;
    while((remote_stream || remote_sent<remote_size) && spins++<1000)
        if(!app_remote_tx_busy())app_remote_idle();
    assert(spins<1000 && remote_read_calls==reads);
    snprintf(response2,sizeof(response2),"RADONE %08lX 64\n",(unsigned long)scene.key);
    assert(remote_capture_size>strlen(response2) && !memcmp(remote_capture+remote_capture_size-strlen(response2),response2,strlen(response2)));
    remote_size=remote_sent=remote_capture_size=0;remote_stream=false;
    assert(app_remote_command(reply,response2,sizeof(response2)) && strstr(response2,"OK R ATLAS"));
    remote_scene_idle(); /* Begin with old content, then change it before commit. */
    lv_label_set_text(s_brightness_label,"changed contents");
    spins=0;while((remote_stream || remote_sent<remote_size) && spins++<1000)
        if(!app_remote_tx_busy())app_remote_idle();
    strcpy(response2,"RERR SCENE_CHANGED\n");
    assert(remote_capture_size>strlen(response2) && !memcmp(remote_capture+remote_capture_size-strlen(response2),response2,strlen(response2)));
    lv_label_set_text(s_brightness_label,"changed contents");render();
    assert(scene_get(&after) && after.key!=scene.key);
    s_parked=true;assert(!scene_get(&scene));s_parked=false;
    visit(UI_MUSIC);assert(!scene_get(&scene));
    visit(UI_HOME);assert(!scene_get(&scene));
    mock_music=previous;
    printf("PASS remote scenes: %u page/orientation views, exact atlas pixels, scroll-independent keys, content invalidation, no LCD reads or viewport movement\n",count);
}
