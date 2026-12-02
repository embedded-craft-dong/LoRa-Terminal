static void test_lyrics_ui(void)
{
    static char data[16000];app_music_snapshot_t previous=mock_music;
    unsigned used=0,opens,closes;lv_area_t area;lv_coord_t manual;
    for(unsigned i=0;i<72;i++)used+=(unsigned)sprintf(data+used,"[%02u:%02u.00]Line %u - synchronized lyric test\n",i/60,i%60,i);
    mock_lrc_text=data;mock_music.state=APP_MUSIC_PLAYING;mock_music.played_ms=7000;
    mock_music.indexing=mock_music.seeking=false;++mock_music.track_epoch;
    visit(UI_MUSIC);render();render();
    assert(s_lyrics && s_lyric_state==2 && s_lyrics->count==72 && s_lyric_current==7);
    assert(!s_lyric_open && !s_lyric_pending && !mock_lrc_open);
    assert(!strcmp(lv_label_get_text(s_music_status),"Line 7 - synchronized lyric test"));
    opens=mock_lrc_opens;mock_music.played_ms=12000;render();
    assert(s_lyric_current==12 && mock_lrc_opens==opens);
    save("ui_music_lyrics_line.ppm");
    lv_obj_get_coords(s_music_status,&area);
    music_pointer((area.x1+area.x2)/2,(area.y1+area.y2)/2,true);
    for(unsigned i=0;i<5;i++)render();
    music_pointer(0,0,false);render();
    assert(s_music_in_lyrics && s_lyric_canvas && s_current==UI_MUSIC);
    assert(lv_obj_get_scroll_bottom(s_body)>0);save("ui_music_lyrics_full.ppm");
    lv_event_send(s_lyric_canvas,LV_EVENT_PRESSED,NULL);
    lv_obj_scroll_to_y(s_body,100,LV_ANIM_OFF);render();manual=lv_obj_get_scroll_y(s_body);
    mock_music.played_ms=45000;render();assert(s_lyric_current==45 && lv_obj_get_scroll_y(s_body)==manual);
    for(unsigned i=0;i<27;i++)render();
    assert(lv_obj_get_scroll_y(s_body)>manual && !s_lyric_manual_until);
    {static uint16_t partial[320*320];memcpy(partial,frame,sizeof(partial));
     lv_obj_invalidate(lv_scr_act());render();assert(!memcmp(partial,frame,sizeof(partial)));}
    app_ui_request_back();render();assert(!s_music_in_lyrics && s_music_toggle && mock_music.state==APP_MUSIC_PLAYING);
    mock_music.state=APP_MUSIC_PAUSED;mock_music.played_ms=8000;render();assert(s_lyric_current==8);
    click_text(LV_SYMBOL_LIST);render();assert(!s_lyrics && !s_lyric_pending && !mock_lrc_open);
    /* Leaving while OPEN is in flight must drain and close, never reuse its mailbox. */
    visit(UI_HOME);closes=mock_lrc_closes;mock_lrc_delay=true;++mock_music.track_epoch;
    visit(UI_MUSIC);assert(mock_lrc_pending);visit(UI_HOME);assert(mock_lrc_pending);
    mock_lrc_delay=false;render();assert(!mock_lrc_pending && !mock_lrc_open && !s_lyrics && mock_lrc_closes==closes+1);
    /* A copied READ may be pending during a quick leave/re-entry of the same track. */
    ++mock_music.track_epoch;closes=mock_lrc_closes;
    lyrics_step(true);lyrics_step(true);assert(s_lyrics && s_lyric_pending && s_lyric_open);
    mock_lrc_delay=true;visit(UI_MUSIC);assert(!s_lyrics && s_lyric_pending);
    mock_lrc_delay=false;render();render();
    assert(s_lyrics && s_lyric_state==2 && !s_lyric_pending && !mock_lrc_open && mock_lrc_closes>=closes+1);
    visit(UI_HOME);render();
    /* Maximum supported file and large full-song canvas must fit with transport controls. */
    used=0;for(unsigned i=0;i<150;i++)used+=(unsigned)sprintf(data+used,"[%02u:%02u.00]This is a longer lyric line that wraps over several rows in the small display.\n",i/60,i%60);
    assert(used<=sizeof(data)-1); /* This fixture intentionally exceeds the 12KiB policy. */
    ++mock_music.track_epoch;visit(UI_MUSIC);render();render();assert(s_lyric_state==4 && !s_lyrics && !s_lyric_open);
    visit(UI_HOME);data[0]=0;used=0;
    for(unsigned i=0;i<140;i++)used+=(unsigned)sprintf(data+used,"[%02u:%02u.00]A supported long line checks wrap, memory and scroll boundaries.\n",i/60,i%60);
    assert(used<APP_LRC_MAX_BYTES);++mock_music.track_epoch;visit(UI_MUSIC);render();render();
    assert(s_lyric_state==2 && s_lyrics->count==140);music_lyrics_open(NULL);render();
    s_lyric_manual_until=app_platform_time_ms()+5000U;
    lv_obj_scroll_to_y(s_body,lv_obj_get_scroll_y(s_body)+lv_obj_get_scroll_bottom(s_body),LV_ANIM_OFF);render();save("ui_lyrics_maximum.ppm");
    assert(s_lyric_y[140]<32700 && lv_obj_get_width(s_lyric_canvas)<=240);
    music_pointer(120,24,true);music_pointer(0,0,false);app_ui_rotate(NULL);app_ui_navigation_poll();render();
    assert(s_music_in_lyrics && lv_obj_get_width(s_lyric_canvas)==lv_obj_get_content_width(s_body));
    s_lyric_manual_until=0;lyrics_follow(true);render();
    save("ui_lyrics_landscape.ppm");
    music_pointer(120,24,true);music_pointer(0,0,false);app_ui_rotate(NULL);app_ui_navigation_poll();render();
    visit(UI_HOME);render();assert(!s_lyrics && !s_lyric_pending && !mock_lrc_open);
    mock_lrc_text=NULL;mock_music=previous;
    puts("PASS lyrics UI: timed current line, long press/full view/back, cached playback, paused seek, manual browse/follow, exact partial redraw, in-flight exit cleanup, file limits and both orientations");
}
