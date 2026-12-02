static lv_obj_t *test_focus_root(void){return lv_obj_get_child(s_body,0);}
static lv_obj_t *test_focus_hero(void){return lv_obj_get_child(test_focus_root(),1);}
static void test_focus_poll(void){s_now+=500;lv_tick_inc(500);app_ui_desktop_poll();render();}
static void test_focus_button(unsigned i)
{
    lv_obj_t *keys=lv_obj_get_child(test_focus_root(),3);assert(lv_obj_check_type(keys,&lv_btnmatrix_class));
    lv_btnmatrix_set_selected_btn(keys,i);lv_event_send(keys,LV_EVENT_VALUE_CHANGED,NULL);test_focus_poll();
}
static void test_focus_ui(void)
{
    mock_pet_greetings = 0;
    uint16_t *picture=malloc(sizeof(frame));assert(picture);
    mock_focus_testing=true;mock_clock_valid=true;mock_clock_seconds=0;mock_focus_starts=0;
    memset(mock_focus_notes,0,sizeof(mock_focus_notes));visit(UI_DESKTOP);
    lv_obj_t *hero=test_focus_hero(),*pet=lv_obj_get_child(hero,0),*choice=lv_obj_get_child(test_focus_root(),2);
    lv_area_t p,controls;lv_obj_get_coords(pet,&p);lv_obj_get_coords(lv_obj_get_child(test_focus_root(),3),&controls);
    assert(p.x1>=0&&p.x2<240&&p.y1>=48&&controls.y2<302);assert(p.y2<controls.y1);
    assert(find_label(hero,"桌宠")&&find_label(hero,"25:00"));
    for(unsigned human=0;human<2;human++){
        unsigned changed=0;
        for(unsigned f=0;f<64;f++){
            uint32_t next=((s_now/10240U)+1)*10240U+f*160U;lv_tick_inc(next-s_now);s_now=next;
            app_ui_desktop_poll();render();
            char name[64];snprintf(name,sizeof(name),"ui_pet_%s_%02u.ppm",human?"human":"cat",f);save(name);
            if(f&&memcmp(picture,frame,sizeof(frame)))changed++;
            memcpy(picture,frame,sizeof(frame));lv_obj_invalidate(s_page);render();assert(!memcmp(picture,frame,sizeof(frame)));
        }
        printf("PET %s changed_frames=%u\n",human?"human":"cat",changed);
        assert(mock_pet_greetings == human); /* Idle animation never requests speech. */
        assert(changed>=5); /* Human idle: blink plus four breathing transitions; wave is click-only. */
        music_pointer((p.x1+p.x2)/2,(p.y1+p.y2)/2,true);music_pointer(0,0,false);test_focus_poll();
        assert(memcmp(picture,frame,sizeof(frame))); /* Actual pointer switches the full character. */
    }
    /* Watch the raised-hand region through actual pointer input and > one idle cycle.
       One contiguous raise must finish; an idle timer must not start another wave. */
    music_pointer((p.x1+p.x2)/2,(p.y1+p.y2)/2,true);music_pointer(0,0,false);
    {unsigned raises=0;bool was_raised=false;
     const uint16_t arm_color=0x6314U; /* Public robot sprite color in the second form. */
     for(unsigned sample=0;sample<70;sample++) {
        unsigned marked=0;app_ui_desktop_poll();render();
        for(int y=p.y1+56;y<p.y1+68;y++)for(int x=p.x1+77;x<p.x1+81;x++)
            if(frame[y*320+x]==arm_color)marked++;
        bool raised=marked>10;
        if(raised&&!was_raised)raises++;
        was_raised=raised;
     }
     assert(raises==1&&!was_raised);puts("PASS pet click: one contiguous wave, then idle with no repeated wave");}
    music_pointer((p.x1+p.x2)/2,(p.y1+p.y2)/2,true);music_pointer(0,0,false);test_focus_poll();
    free(picture);
    mock_clock_valid=false;test_focus_button(0);assert(mock_focus_starts==0);mock_clock_valid=true;
    mock_life_ready=false;test_focus_button(0);assert(mock_focus_starts==0);mock_life_ready=true;
    lv_dropdown_set_selected(choice,2);lv_event_send(choice,LV_EVENT_VALUE_CHANGED,NULL);test_focus_poll();
    test_focus_button(0);assert(mock_focus_starts==1&&find_label(hero,"01:00"));
    test_focus_button(0);test_focus_button(1);assert(mock_focus_starts==1); /* No duplicate start, even with injected callbacks. */
    mock_clock_seconds=17;test_focus_poll();assert(find_label(hero,"00:43"));
    visit(UI_HOME);visit(UI_DESKTOP);hero=test_focus_hero();assert(find_label(hero,"00:43"));
    test_focus_button(2);assert(!mock_focus_notes[0].used&&find_label(hero,"已停止"));
    test_focus_button(1);assert(mock_focus_starts==2&&find_label(hero,"05:00")&&find_label(hero,"休息中"));
    test_focus_button(2);test_focus_button(0);assert(mock_focus_starts==3);
    mock_clock_seconds+=61;mock_focus_notes[0].fired=1;test_focus_poll();
    assert(find_label(hero,"00:00")&&find_label(hero,"专注完成"));save("ui_focus_complete.ppm");
    for(unsigned i=0;i<LIFE_NOTES;i++){mock_focus_notes[i].used=1;mock_focus_notes[i].kind=0;mock_focus_notes[i].fired=0;}
    test_focus_button(0);assert(mock_focus_starts==3); /* Full notebook is never overwritten. */
    app_ui_rotate(NULL);app_ui_navigation_poll();app_ui_desktop_poll();render();save("ui_focus_landscape.ppm");
    {lv_obj_t *keys=find_type(test_focus_root(),&lv_btnmatrix_class);lv_area_t a;lv_obj_get_coords(keys,&a);assert(a.y2<222&&a.x2<320);}
    app_ui_rotate(NULL);app_ui_navigation_poll();app_ui_desktop_poll();render();
    visit(UI_HOME);unsigned flushes=display_flushes;test_focus_poll();test_focus_poll();assert(display_flushes==flushes);
    mock_focus_testing=false;mock_clock_valid=false;mock_clock_seconds=0;mock_life_ready=true;
    puts("PASS focus/pet UI: 64 phases / 10.24s idle cycle, partial/full equality, real tap morph, duration, invalid clock/SD, duplicate rejection, countdown, return, stop, break, completion and full notebook");
}
