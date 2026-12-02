#include <math.h>
static lv_obj_t *test_calc_view(void){return lv_obj_get_child(s_body,0);}
static const char *test_calc_value(void){return lv_label_get_text(lv_obj_get_child(test_calc_view(),1));}
static void test_calc_key(const char *text)
{
    lv_obj_t *keys=find_type(test_calc_view(),&lv_btnmatrix_class);assert(keys);
    for(unsigned i=0;i<20;++i)if(!strcmp(lv_btnmatrix_get_btn_text(keys,i),text)){
        lv_btnmatrix_set_selected_btn(keys,i);lv_event_send(keys,LV_EVENT_VALUE_CHANGED,NULL);render();return;}
    assert(0);
}
static void test_calc_mode(unsigned mode)
{
    lv_obj_t *menu_button=lv_obj_get_child(s_header,2);lv_event_send(menu_button,LV_EVENT_CLICKED,NULL);render();
    lv_obj_t *overlay=lv_obj_get_child(lv_layer_top(),-1),*box=lv_obj_get_child(overlay,0);assert(box&&lv_obj_get_child_cnt(box)==6);
    if(mode==1)save("ui_calculator_menu.ppm");
    lv_event_send(lv_obj_get_child(box,mode),LV_EVENT_CLICKED,NULL);render();
}
static void test_calc_fn(unsigned id)
{
    lv_obj_t *functions=lv_obj_get_child(test_calc_view(),3);assert(lv_obj_check_type(functions,&lv_btnmatrix_class));
    lv_btnmatrix_set_selected_btn(functions,id);lv_event_send(functions,LV_EVENT_VALUE_CHANGED,NULL);render();
}
static void test_calculator_ui(void)
{
    visit(UI_CALCULATOR);test_calc_key("AC");test_calc_key("2");test_calc_key("+");test_calc_key("3");test_calc_key("*");test_calc_key("4");test_calc_key("=");assert(!strcmp(test_calc_value(),"14"));
    test_calc_key("AC");test_calc_key("2");test_calc_key("0");test_calc_key("0");test_calc_key("+");test_calc_key("1");test_calc_key("0");test_calc_key("%");test_calc_key("=");assert(!strcmp(test_calc_value(),"220"));
    test_calc_key("AC");test_calc_key("8");test_calc_key("/");test_calc_key("0");test_calc_key("=");assert(!strcmp(test_calc_value(),"错误"));
    test_calc_key("7");test_calc_key(".");test_calc_key(".");test_calc_key("5");test_calc_key("+/-");test_calc_key("=");assert(!strcmp(test_calc_value(),"-7.5"));
    test_calc_key("AC");for(unsigned n=0;n<8;++n)test_calc_key("8");
    {lv_obj_t *v=lv_obj_get_child(test_calc_view(),1);assert(lv_txt_get_width(test_calc_value(),8,lv_obj_get_style_text_font(v,0),0,0)<=lv_obj_get_width(v));
     uint16_t *partial=malloc(sizeof(frame));assert(partial);memcpy(partial,frame,sizeof(frame));lv_obj_invalidate(s_page);render();assert(!memcmp(partial,frame,sizeof(frame)));free(partial);}
    test_calc_key("AC");save("ui_calculator_basic.ppm");test_calc_mode(1);
    test_calc_key("3");test_calc_key("0");test_calc_fn(0);test_calc_key("=");assert(!strcmp(test_calc_value(),"0.5"));
    save("ui_calculator_science.ppm");
    lv_obj_t *toggle=lv_obj_get_child(test_calc_view(),4);lv_event_send(toggle,LV_EVENT_CLICKED,NULL);render();
    test_calc_key("AC");test_calc_fn(4);test_calc_key("/");test_calc_key("2");test_calc_key("=");test_calc_fn(3);
    assert(!strcmp(lv_btnmatrix_get_btn_text(lv_obj_get_child(test_calc_view(),3),3),"RAD"));save("ui_calculator_rad.ppm");
    lv_event_send(toggle,LV_EVENT_CLICKED,NULL);render();test_calc_fn(0);test_calc_key("=");assert(!strcmp(test_calc_value(),"1"));test_calc_fn(3);
    test_calc_key("AC");test_calc_key("1");test_calc_key("0");test_calc_key("/");test_calc_key("1");
    for(unsigned z=0;z<15;++z)test_calc_key("0");test_calc_key("=");printf("CALC tiny = %s\n",test_calc_value());assert(fabs(strtod(test_calc_value(),NULL)/1e-14-1)<1e-10);
    test_calc_fn(5);test_calc_key("=");assert(fabs(strtod(test_calc_value(),NULL)-1e-7)<1e-17);
    app_ui_rotate(NULL);app_ui_navigation_poll();render();save("ui_calculator_landscape.ppm");
    {lv_obj_t *m=find_type(test_calc_view(),&lv_btnmatrix_class);lv_area_t a;lv_obj_get_coords(m,&a);assert(a.x1>=0&&a.y1>=32&&a.x2<320&&a.y2<240);}
    for(unsigned mode=2;mode<6;++mode){test_calc_mode(mode);lv_obj_t *ta=find_type(test_calc_view(),&lv_textarea_class);assert(ta);lv_textarea_set_text(ta,mode==2?"100":mode==3?"255":mode==4?"2024-02-28":"472");
        if(mode==4){lv_obj_t *second=lv_obj_get_child(test_calc_view(),2);assert(lv_obj_check_type(second,&lv_textarea_class));lv_textarea_set_text(second,"2024-03-01");}
        lv_obj_t *go=find_label(test_calc_view(),"计算");assert(go);lv_event_send(lv_obj_get_parent(go),LV_EVENT_CLICKED,NULL);render();
        assert(find_label(test_calc_view(),mode==2?"212 F":mode==3?"DEC 255\nHEX 000000FF\nBIN 00000000000000000000000011111111":mode==4?"B - A = 2 days":"Yellow / Violet / Red\n4700 ohm\n4th band: gold +/-5%\nor silver +/-10%"));}
    test_calc_mode(0);app_ui_rotate(NULL);app_ui_navigation_poll();render();test_calc_key("AC");
    /* Exercise the real pointer hit boxes, not only synthetic button values. */
    music_pointer(30,162,true);render();music_pointer(30,162,false);render();assert(!strcmp(test_calc_value(),"7"));
    visit(UI_HOME);assert(!lv_obj_get_child_cnt(lv_layer_top()));
    puts("PASS calculator UI: modes, percent, error recovery, functions, RAD, rotation, legacy tools and overlay cleanup");
}
