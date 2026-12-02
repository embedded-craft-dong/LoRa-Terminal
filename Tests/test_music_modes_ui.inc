static void test_music_modes_ui(void)
{
    static const char *const names[]={"单曲播放","单曲循环","列表循环","随机播放"};
    mock_music.mode=APP_MUSIC_ONCE;mock_music.state=APP_MUSIC_PLAYING;mock_music.played_ms=12500;
    visit(UI_MUSIC);
    for(unsigned orientation=0;orientation<2;orientation++) {
        for(unsigned i=0;i<4;i++) {
            lv_obj_t *button=lv_obj_get_child(lv_obj_get_parent(s_music_position),1);
            lv_area_t a;lv_obj_get_coords(button,&a);
            assert(a.x1>=0&&a.x2<lv_disp_get_hor_res(NULL)&&a.y1>=0&&a.y2<lv_disp_get_ver_res(NULL));
            assert(!strcmp(lv_label_get_text(lv_obj_get_child(button,0)),names[i]));
            unsigned epoch=mock_music.track_epoch;
            music_pointer((a.x1+a.x2)/2,(a.y1+a.y2)/2,true);music_pointer(0,0,false);render();
            assert(mock_music.mode==(i+1)%4&&mock_music.played_ms==12500&&mock_music.track_epoch==epoch);
        }
        app_ui_rotate(NULL);app_ui_navigation_poll();render();
    }
    visit(UI_HOME);mock_music.state=APP_MUSIC_IDLE;
    puts("PASS music mode UI: four single-tap choices, both orientations, no position/epoch change");
}
