static void test_music_library_ui(void)
{
    app_music_snapshot_t original=mock_music;bool names=mock_cover_names;
    mock_cover_names=true;mock_music.track_count=6;mock_music.selected=0;mock_music.state=APP_MUSIC_IDLE;
    for(unsigned index=4;index<6;index++) {
        visit(UI_MUSIC);click_text(LV_SYMBOL_LIST);render();music_poll();render();
        for(unsigned n=0;n<APP_MUSIC_MAX_TRACKS;n++)
            assert(lv_obj_has_flag(s_music_rows[n],LV_OBJ_FLAG_HIDDEN)==(n>=6));
        assert(!find_label(s_body,"下一页曲库"));
        lv_obj_scroll_to_view(s_music_rows[index],LV_ANIM_OFF);render();
        lv_area_t a;lv_obj_get_coords(s_music_rows[index],&a);
        assert(a.y1>=48&&a.y2<320&&a.x1>=0&&a.x2<240);
        if(index==5)save("ui_music_library_six.ppm");
        music_pointer((a.x1+a.x2)/2,(a.y1+a.y2)/2,true);music_pointer(0,0,false);render();
        assert(mock_music.selected==index&&!s_music_in_library);
        assert(s_music_cover==&generic_disc&&!lv_obj_has_flag(s_music_art,LV_OBJ_FLAG_HIDDEN));
        if(index==5)save("ui_music_track_f.ppm");
    }
    assert(music_cover_for("06 Test Track F.mp3")==&generic_disc);
    assert(music_cover_for("Track A.mp3")==&generic_disc);
    assert(music_cover_for("track a.mp3")==&generic_disc);
    assert(!music_cover_for(""));
    click_text(LV_SYMBOL_LIST);render();
    mock_music.track_count=0;render();music_poll();render();
    for(unsigned n=0;n<APP_MUSIC_MAX_TRACKS;n++)assert(lv_obj_has_flag(s_music_rows[n],LV_OBJ_FLAG_HIDDEN));
    mock_music.track_count=APP_MUSIC_MAX_TRACKS;render();music_poll();render();
    for(unsigned n=0;n<APP_MUSIC_MAX_TRACKS;n++)assert(!lv_obj_has_flag(s_music_rows[n],LV_OBJ_FLAG_HIDDEN));
    music_pointer(120,24,true);music_pointer(0,0,false); /* Release at a coordinate valid in both orientations. */
    app_ui_rotate(NULL);app_ui_navigation_poll();render();
    assert(s_music_in_library); /* Rotation retains the current music subview. */
    lv_obj_scroll_to_view(s_music_rows[APP_MUSIC_MAX_TRACKS-1],LV_ANIM_OFF);render();
    {lv_area_t a;lv_obj_get_coords(s_music_rows[APP_MUSIC_MAX_TRACKS-1],&a);
     assert(a.y1>=48&&a.y2<240&&a.x2<320);
     music_pointer((a.x1+a.x2)/2,(a.y1+a.y2)/2,true);music_pointer(0,0,false);render();
     assert(mock_music.selected==APP_MUSIC_MAX_TRACKS-1);}
    music_pointer(120,24,true);music_pointer(0,0,false);
    app_ui_rotate(NULL);app_ui_navigation_poll();render();visit(UI_HOME);
    mock_music=original;mock_cover_names=names;
    puts("PASS full music library: 6 rows, real scroll/select tracks 5/6, generic cover, 0/16 dynamic entries, landscape last-track selection and cleanup");
}
