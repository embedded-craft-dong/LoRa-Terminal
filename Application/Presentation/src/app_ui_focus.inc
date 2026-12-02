static void focus_choice(lv_event_t *e)
{
    static const unsigned minutes[]={25,50,1};
    unsigned i=lv_dropdown_get_selected(lv_event_get_target(e));
    if(i<3)s_focus_minutes=minutes[i];
    s_focus_stopped=false;s_last=app_platform_time_ms()-1000U;app_ui_desktop_poll();
}
static void focus_control(lv_event_t *e)
{
    uint16_t selected=lv_btnmatrix_get_selected_btn(lv_event_get_target(e));
    if(selected<3) {
        /* 共用既有业务回调，但不把按键矩阵的按钮序号当作对象地址。 */
        lv_event_t action_event=*e;
        action_event.user_data=(void *)(uintptr_t)(selected+2U);
        action(&action_event);
    }
}
static void focus_create(void)
{
    static const char *keys[]={"开始","休息","停止",""};
    lv_obj_t *hero,*name,*hint;
    int width;
    bool landscape=lv_disp_get_hor_res(NULL)>lv_disp_get_ver_res(NULL);
    lv_obj_set_style_pad_row(s_root,6,0);
    hero=shape(s_root,0xEBF1ED);lv_obj_set_size(hero,LV_PCT(100),landscape?124:116);
    lv_obj_set_style_radius(hero,12,0);
    lv_obj_set_style_text_color(hero,lv_color_hex(0x203630),0);
    lv_obj_update_layout(hero);width=lv_obj_get_width(hero);
    s_pet=lv_obj_create(hero);lv_obj_remove_style_all(s_pet);
    lv_obj_set_size(s_pet,100,112);lv_obj_set_pos(s_pet,0,2);
    lv_obj_clear_flag(s_pet,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_add_flag(s_pet,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_pet,pet_draw,LV_EVENT_DRAW_MAIN,NULL);
    lv_obj_add_event_cb(s_pet,action,LV_EVENT_CLICKED,(void *)(uintptr_t)1);
    s_pet_decoded=lv_mem_alloc(PET_W*PET_H);
    s_pet_frame=s_pet_pose=255;
    name=lv_label_create(hero);lv_label_set_text(name,"桌宠");lv_obj_set_pos(name,108,8);
    s_focus_time=lv_label_create(hero);lv_obj_set_pos(s_focus_time,108,30);
    lv_obj_set_width(s_focus_time,landscape?84:width-112);
    lv_obj_set_style_text_font(s_focus_time,app_ui_number_font(),0);
    lv_label_set_text(s_focus_time,"25:00");
    lv_obj_set_parent(s_info,hero);lv_obj_set_pos(s_info,landscape?196:108,landscape?38:62);
    lv_obj_set_size(s_info,width-(landscape?200:112),18);lv_label_set_long_mode(s_info,LV_LABEL_LONG_CLIP);
    hint=lv_label_create(hero);lv_obj_set_pos(hint,landscape?200:108,landscape?8:88);
    lv_obj_set_style_text_color(hint,lv_color_hex(0x61766C),0);lv_label_set_text(hint,"点击变身");
    s_focus_choice=lv_dropdown_create(landscape?hero:s_root);
    lv_obj_set_size(s_focus_choice,landscape?width-116:LV_PCT(100),landscape?28:30);
    if(landscape)lv_obj_set_pos(s_focus_choice,108,60);
    lv_obj_set_style_pad_ver(s_focus_choice,5,0);
    lv_dropdown_set_options(s_focus_choice,"专注 25 分钟\n专注 50 分钟\n专注 1 分钟");
    lv_dropdown_set_selected(s_focus_choice,s_focus_minutes==50?1:s_focus_minutes==1?2:0);
    lv_obj_add_event_cb(s_focus_choice,focus_choice,LV_EVENT_VALUE_CHANGED,NULL);
    s_focus_controls=lv_btnmatrix_create(landscape?hero:s_root);
    lv_obj_set_size(s_focus_controls,landscape?width-116:LV_PCT(100),landscape?28:36);
    if(landscape)lv_obj_set_pos(s_focus_controls,108,92);
    lv_obj_set_style_pad_all(s_focus_controls,0,0);lv_obj_set_style_border_width(s_focus_controls,0,0);
    lv_obj_set_style_pad_column(s_focus_controls,6,0);
    lv_btnmatrix_set_map(s_focus_controls,keys);
    lv_btnmatrix_set_btn_ctrl_all(s_focus_controls,LV_BTNMATRIX_CTRL_CLICK_TRIG|LV_BTNMATRIX_CTRL_NO_REPEAT);
    lv_obj_add_event_cb(s_focus_controls,focus_control,LV_EVENT_VALUE_CHANGED,NULL);
}
static void focus_refresh(uint32_t now, uint32_t due)
{
    LifeNote n;unsigned i;uint32_t last=0;bool rest=false;
    char text[16];const char *status;
    for(i=0;i<LIFE_NOTES;i++)
        if(app_life_note(i,&n)&&n.used&&n.kind==2 &&
           ((due&&!n.fired&&n.due==due)||(!due&&n.fired&&n.due>=last))) {
            last=n.due;rest=!strncmp(n.text,"Break",5)||!strncmp(n.text,"休息",6);
        }
    if(due) {
        uint32_t left=now<due?due-now:0;
        snprintf(text,sizeof(text),"%02lu:%02lu",(unsigned long)(left/60U),(unsigned long)(left%60U));
        status=rest?"休息中":"正在专注";
    } else {
        snprintf(text,sizeof(text),"%02u:00",s_focus_minutes);
        status=s_focus_stopped?"已停止":last?(rest?"休息结束":"专注完成"):"准备专注";
        if(last&&!s_focus_stopped)strcpy(text,"00:00");
    }
    if(!app_life_loaded())status="等待SD卡";
    else if(!now){status="请设置时间";strcpy(text,"--:--");}
    else if(app_life_error())status="保存失败";
    if(strcmp(lv_label_get_text(s_focus_time),text))lv_label_set_text(s_focus_time,text);
    if(strcmp(lv_label_get_text(s_info),status))lv_label_set_text(s_info,status);
    if((lv_obj_get_state(s_focus_choice)&LV_STATE_DISABLED)!=(due?LV_STATE_DISABLED:0)) {
        if(due)lv_obj_add_state(s_focus_choice,LV_STATE_DISABLED);
        else lv_obj_clear_state(s_focus_choice,LV_STATE_DISABLED);
    }
    for(i=0;i<3;i++) {
        bool disable=i==2?!due:due!=0;
        if(lv_btnmatrix_has_btn_ctrl(s_focus_controls,i,LV_BTNMATRIX_CTRL_DISABLED)!=disable) {
            if(disable)lv_btnmatrix_set_btn_ctrl(s_focus_controls,i,LV_BTNMATRIX_CTRL_DISABLED);
            else lv_btnmatrix_clear_btn_ctrl(s_focus_controls,i,LV_BTNMATRIX_CTRL_DISABLED);
        }
    }
}
