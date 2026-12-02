/* Calculator widgets are owned by the UI task; only the bounded expression survives navigation. */
#include <math.h>
#include "app_font.h"
#include "app_ui_calc_font.inc"
static lv_obj_t *calc_parent,*calc_view,*calc_value,*calc_expression,*calc_keys,*calc_functions,*calc_second,*calc_menu;
static char calc_text[97]="0",calc_previous[97],calc_answer[32]="0";
static unsigned calc_mode;
static bool calc_degrees=true,calc_alternate,calc_done,calc_error;
static char calc_highlight;
static const char *calc_names[]={"基础","科学","单位换算","进制转换","日期差","电阻色环"};
static const char *calc_keymap[]={LV_SYMBOL_BACKSPACE,"AC","%","/","\n","7","8","9","*","\n",
    "4","5","6","-","\n","1","2","3","+","\n","+/-","0",".","=",""};
static const char *calc_fnmap[]={"sin","cos","tan","DEG","\n","x^2","sqrt","log","ln",""};
static const char *calc_altmap[]={"(",")","x^y","DEG","\n","pi","e","1/x","10^x",""};
static int calc_glyph(uint32_t c){for(unsigned i=0;i<sizeof(calc_glyphs)/sizeof(calc_glyphs[0]);++i)if(calc_glyphs[i].code==c)return (int)i;return -1;}
static bool calc_font_desc(const lv_font_t *font,lv_font_glyph_dsc_t *g,uint32_t c,uint32_t next)
{
    int i=calc_glyph(c);(void)font;
    if(i<0)return lv_font_montserrat_14.get_glyph_dsc(&lv_font_montserrat_14,g,c,next);
    memset(g,0,sizeof(*g));g->adv_w=calc_glyphs[i].advance;g->box_w=calc_glyphs[i].w;g->box_h=calc_glyphs[i].h;
    g->ofs_x=calc_glyphs[i].x;g->ofs_y=calc_glyphs[i].y;g->bpp=4;return true;
}
static const uint8_t *calc_font_bitmap(const lv_font_t *font,uint32_t c)
{int i=calc_glyph(c);(void)font;return i<0?lv_font_montserrat_14.get_glyph_bitmap(&lv_font_montserrat_14,c):calc_font_bits+calc_glyphs[i].offset;}
static const lv_font_t calc_font={.get_glyph_dsc=calc_font_desc,.get_glyph_bitmap=calc_font_bitmap,.line_height=27,.base_line=5};
static void calc_build(void);
static void calc_layout(lv_event_t *event);
static bool calc_operator(char c){return c=='+'||c=='-'||c=='*'||c=='/'||c=='^';}
static unsigned calc_operand(void)
{
    unsigned n=(unsigned)strlen(calc_text),i=n;int depth=0;
    while(i){char c=calc_text[i-1];if(c==')')++depth;else if(c=='('){if(!depth)break;--depth;}
        if(!depth&&calc_operator(c)){
            if((c=='-'||c=='+')&&i>=3&&(calc_text[i-2]=='e'||calc_text[i-2]=='E')&&
               ((calc_text[i-3]>='0'&&calc_text[i-3]<='9')||calc_text[i-3]=='.')){--i;continue;}
            if(c=='-'&&(i==1||calc_operator(calc_text[i-2])||calc_text[i-2]=='(')){--i;continue;}break;}--i;}
    return i;
}
static void calc_refresh(void)
{
    const char *number=calc_answer;unsigned n=(unsigned)strlen(calc_text);
    if(!calc_value)return;
    if(!calc_done&&!calc_error){unsigned at=calc_operand();number=calc_text+at;if(!*number||calc_operator(calc_text[n-1]))number=calc_text;}
    lv_label_set_text(calc_expression,calc_done?calc_previous:strpbrk(calc_text,"+-*/^()")?calc_text:"");
    lv_label_set_text(calc_value,calc_error?"错误":number);
    const lv_font_t *font=&lv_font_montserrat_14;int width=lv_obj_get_width(calc_value);
    if(lv_txt_get_width(number,(uint32_t)strlen(number),&calc_font,0,LV_TEXT_FLAG_NONE)<=width)font=&calc_font;
    if(calc_mode==0&&lv_txt_get_width(number,(uint32_t)strlen(number),&lv_font_montserrat_48,0,LV_TEXT_FLAG_NONE)<=width)font=&lv_font_montserrat_48;
    lv_obj_set_style_text_font(calc_value,calc_error?app_font_ui():font,0);
    lv_obj_set_style_text_color(calc_value,lv_color_hex(calc_error?0xFF9F0A:0xFFFFFF),0);
    if(calc_keys){char highlight=n&&calc_operator(calc_text[n-1])?calc_text[n-1]:0;
        if(highlight!=calc_highlight){lv_area_t a;lv_obj_get_coords(calc_keys,&a);
            /* Only the operator column changes; number presses already invalidate their own key. */
            a.x1=a.x2-lv_obj_get_width(calc_keys)/4;lv_obj_invalidate_area(calc_keys,&a);calc_highlight=highlight;}}
}
static void calc_append(const char *token,bool fresh)
{
    unsigned n;if(calc_error||(fresh&&calc_done)){strcpy(calc_text,"0");calc_error=false;}
    calc_done=false;n=(unsigned)strlen(calc_text);
    if(fresh&&!strcmp(calc_text,"0")&&strcmp(token,"."))n=0;
    if(fresh&&n&&(calc_text[n-1]==')'||calc_text[n-1]=='%'||calc_text[n-1]=='i'||calc_text[n-1]=='e'||
       (*token=='('&&(calc_text[n-1]>='0'&&calc_text[n-1]<='9'))||
       ((*token=='p'||*token=='e')&&(calc_text[n-1]>='0'&&calc_text[n-1]<='9')))){
        if(n+strlen(token)+1>=sizeof(calc_text))return;calc_text[n++]='*';}
    if(n+strlen(token)>=sizeof(calc_text))return;
    strcpy(calc_text+n,token);
}
static void calc_wrap(const char *prefix,const char *suffix)
{
    char wrapped[97];unsigned at=calc_operand();const char *operand=calc_text+at;
    if(calc_error)return;
    if(!*operand)return;
    if(at+strlen(prefix)+strlen(operand)+strlen(suffix)>=sizeof(wrapped))return;
    memcpy(wrapped,calc_text,at);snprintf(wrapped+at,sizeof(wrapped)-at,"%s%s%s",prefix,operand,suffix);
    strcpy(calc_text,wrapped);calc_done=false;
}
static void calc_key(const char *key)
{
    unsigned n=(unsigned)strlen(calc_text);double value;
    if(!strcmp(key,"AC")){strcpy(calc_text,"0");calc_previous[0]=0;calc_error=calc_done=false;}
    else if(!strcmp(key,LV_SYMBOL_BACKSPACE)){if(calc_error){strcpy(calc_text,"0");calc_error=false;}else if(n>1)calc_text[n-1]=0;else strcpy(calc_text,"0");calc_done=false;}
    else if(!strcmp(key,"=")){
        if(Pocket_CalculateEx(calc_text,calc_degrees,&value)){strcpy(calc_previous,calc_text);if(value==0)value=0;
            snprintf(calc_answer,sizeof(calc_answer),"%.10g",value);strcpy(calc_text,calc_answer);calc_done=true;calc_error=false;}
        else {calc_error=true;calc_done=false;}
    }
    else if(strlen(key)==1&&calc_operator(*key)){
        if(!calc_error){calc_done=false;if(n&&calc_operator(calc_text[n-1]))calc_text[n-1]=*key;else calc_append(key,false);}
    }
    else if(!strcmp(key,"+/-")){calc_wrap("-(",")");}
    else if(!strcmp(key,"%")){
        unsigned at=calc_operand();double base,rhs;char operand[97];
        /* Addition/subtraction percentages are relative to the preceding subtotal. */
        if(at&&(calc_text[at-1]=='+'||calc_text[at-1]=='-')){
            memcpy(operand,calc_text,at-1);operand[at-1]=0;
            if(Pocket_CalculateEx(operand,calc_degrees,&base)&&Pocket_CalculateEx(calc_text+at,calc_degrees,&rhs)){
                snprintf(operand,sizeof(operand),"%.10g",base*rhs/100.0);
                if(at+strlen(operand)<sizeof(calc_text)){strcpy(calc_text+at,operand);calc_done=false;}
            }
        }else calc_wrap("(",")/100");
    }
    else if(!strcmp(key,".")){
        if(calc_done||calc_error){strcpy(calc_text,"0");calc_done=calc_error=false;}
        if(!strchr(calc_text+calc_operand(),'.')){n=(unsigned)strlen(calc_text);if(calc_operator(calc_text[n-1])||calc_text[n-1]=='(')calc_append("0",false);calc_append(".",false);}
    }
    else calc_append(key,true);
    calc_refresh();
}
static void calc_key_event(lv_event_t *e)
{lv_obj_t *obj=lv_event_get_target(e);unsigned id=lv_btnmatrix_get_selected_btn(obj);if(id<20)calc_key(lv_btnmatrix_get_btn_text(obj,id));}
static void calc_fn_event(lv_event_t *e)
{
    unsigned id=lv_btnmatrix_get_selected_btn(lv_event_get_target(e));if(id>=8)return;
    if(id==3){calc_degrees=!calc_degrees;calc_fnmap[3]=calc_altmap[3]=calc_degrees?"DEG":"RAD";lv_obj_invalidate(calc_functions);}
    else if(!calc_alternate){const char *prefix[]={"sin(","cos(","tan(","","(","sqrt(","log(","ln("};calc_wrap(prefix[id],id==4?")^2":")");}
    else if(id==0||id==1)calc_append(id?")":"(",id==0);
    else if(id==2)calc_key("^");
    else if(id==4||id==5)calc_append(id==4?"pi":"e",true);
    else calc_wrap(id==6?"1/(":"10^(",")");
    calc_refresh();
}
static void calc_second_event(lv_event_t *e)
{(void)e;calc_alternate=!calc_alternate;lv_btnmatrix_set_map(calc_functions,calc_alternate?calc_altmap:calc_fnmap);lv_obj_invalidate(calc_functions);}
static void calc_draw_key(lv_event_t *e)
{
    lv_obj_draw_part_dsc_t *d=lv_event_get_draw_part_dsc(e);lv_obj_t *obj=lv_event_get_target(e);unsigned id=d->id;
    if(d->part!=LV_PART_ITEMS)return;
    if(lv_event_get_code(e)==LV_EVENT_DRAW_PART_BEGIN){
        if(obj==calc_functions)return;
        uint32_t color=id%4==3?0xFF9F0A:id<3?0x626264:0x333335;
        unsigned n=(unsigned)strlen(calc_text);bool selected=id%4==3&&id!=19&&n&&calc_text[n-1]==*lv_btnmatrix_get_btn_text(obj,id);
        if(lv_obj_has_state(obj,LV_STATE_PRESSED)&&lv_btnmatrix_get_selected_btn(obj)==id)color=id%4==3?0xFFC578:0x777779;
        d->rect_dsc->bg_color=lv_color_hex(selected?0xFFFFFF:color);d->rect_dsc->radius=LV_RADIUS_CIRCLE;
        d->label_dsc->color=lv_color_hex(selected?0xFF9F0A:0xFFFFFF);
        d->label_dsc->font=id==0||id==16?&lv_font_montserrat_14:&calc_font;
        if(id%4==3){d->text=NULL;d->label_dsc->opa=LV_OPA_TRANSP;} /* The widget keeps its own text pointer; hide its glyph too. */
    }else if(obj==calc_keys&&id%4==3){
        lv_draw_line_dsc_t pen;lv_draw_line_dsc_init(&pen);pen.width=2;pen.round_start=pen.round_end=1;
        unsigned n=(unsigned)strlen(calc_text);pen.color=lv_color_hex(id!=19&&n&&calc_text[n-1]==*lv_btnmatrix_get_btn_text(obj,id)?0xFF9F0A:0xFFFFFF);
        int x=(d->draw_area->x1+d->draw_area->x2)/2,y=(d->draw_area->y1+d->draw_area->y2)/2,r=8;
        lv_point_t a={x-r,y},b={x+r,y};
        if(id==7){a.y=y-r;b.y=y+r;lv_draw_line(d->draw_ctx,&pen,&a,&b);a.y=y+r;b.y=y-r;}
        else if(id==19){a.y=b.y=y-4;lv_draw_line(d->draw_ctx,&pen,&a,&b);a.y=b.y=y+4;}
        lv_draw_line(d->draw_ctx,&pen,&a,&b);
        if(id==15){a.x=b.x=x;a.y=y-r;b.y=y+r;lv_draw_line(d->draw_ctx,&pen,&a,&b);}
        if(id==3){lv_draw_rect_dsc_t dot;lv_draw_rect_dsc_init(&dot);dot.bg_color=pen.color;dot.radius=LV_RADIUS_CIRCLE;
            lv_area_t q={x-1,y-8,x+1,y-6};lv_draw_rect(d->draw_ctx,&dot,&q);q.y1=y+6;q.y2=y+8;lv_draw_rect(d->draw_ctx,&dot,&q);}
    }
}
static lv_obj_t *calc_matrix(lv_obj_t *parent,const char **map,lv_event_cb_t cb)
{
    lv_obj_t *m=lv_btnmatrix_create(parent);lv_obj_remove_style_all(m);lv_btnmatrix_set_map(m,map);
    lv_obj_set_style_bg_opa(m,LV_OPA_TRANSP,0);lv_obj_set_style_bg_opa(m,LV_OPA_COVER,LV_PART_ITEMS);
    lv_obj_set_style_bg_color(m,lv_color_hex(0x29292B),LV_PART_ITEMS);lv_obj_set_style_text_color(m,lv_color_white(),LV_PART_ITEMS);
    lv_obj_set_style_radius(m,10,LV_PART_ITEMS);lv_obj_set_style_text_font(m,&lv_font_montserrat_14,LV_PART_ITEMS);
    lv_btnmatrix_set_btn_ctrl_all(m,LV_BTNMATRIX_CTRL_NO_REPEAT|LV_BTNMATRIX_CTRL_CLICK_TRIG);
    lv_obj_add_event_cb(m,cb,LV_EVENT_VALUE_CHANGED,NULL);lv_obj_add_event_cb(m,calc_draw_key,LV_EVENT_DRAW_PART_BEGIN,NULL);lv_obj_add_event_cb(m,calc_draw_key,LV_EVENT_DRAW_PART_END,NULL);return m;
}
static void calc_layout(lv_event_t *e)
{
    (void)e;if(!calc_keys)return;int w=lv_obj_get_content_width(calc_parent),h=lv_obj_get_content_height(calc_parent);bool land=w>h;
    int key=land?36:calc_mode==1?34:42,gap=land?6:3;
    int kh=key*5+gap*4,kw=key*4+(land?10:calc_mode==1?24:18)*3;
    lv_obj_set_style_pad_row(calc_keys,gap,0);lv_obj_set_style_pad_column(calc_keys,land?10:calc_mode==1?24:18,0);
    lv_obj_set_size(calc_keys,kw,kh);lv_obj_set_pos(calc_keys,land?w-kw-4:(w-kw)/2,h-kh-2);
    lv_obj_set_pos(calc_expression,8,0);lv_obj_set_width(calc_expression,land?w-kw-16:w-16);
    lv_obj_set_pos(calc_value,land?4:38,land?24:calc_mode==1?16:13);lv_obj_set_size(calc_value,land?w-kw-12:w-46,calc_mode==1?28:50);
    if(calc_functions){int fw=land?w-kw-12:w-12;lv_obj_set_size(calc_functions,fw,land?70:54);
        lv_obj_set_style_pad_row(calc_functions,4,0);lv_obj_set_style_pad_column(calc_functions,4,0);
        lv_obj_set_pos(calc_functions,land?4:6,land?h-90:h-kh-62);lv_obj_set_pos(calc_second,4,land?78:17);}
    calc_refresh();
}
static void calc_form_action(lv_event_t *e)
{
    (void)e;unsigned mode=calc_mode==2?1+lv_dropdown_get_selected(s_mode):calc_mode==3?4+lv_dropdown_get_selected(s_mode):calc_mode==4?6:7;
    char output[160];if(!Pocket_Tool(mode,lv_textarea_get_text(s_a),s_b?lv_textarea_get_text(s_b):"",output,sizeof(output)))strcpy(output,"输入无效或超出范围");
    lv_label_set_text(s_result,output);lv_keyboard_set_textarea(s_keyboard,NULL);lv_obj_add_flag(s_keyboard,LV_OBJ_FLAG_HIDDEN);
}
static void calc_build(void)
{
    if(s_keyboard){lv_obj_del(s_keyboard);s_keyboard=NULL;}s_mode=s_a=s_b=s_result=NULL;
    calc_value=calc_expression=calc_keys=calc_functions=calc_second=NULL;calc_highlight=0;lv_obj_clean(calc_view);
    lv_obj_set_layout(calc_view,0);lv_obj_set_style_pad_all(calc_view,0,0);lv_obj_clear_flag(calc_view,LV_OBJ_FLAG_SCROLLABLE);
    if(calc_mode<2){
        calc_expression=lv_label_create(calc_view);lv_label_set_long_mode(calc_expression,LV_LABEL_LONG_DOT);lv_obj_set_style_text_color(calc_expression,lv_color_hex(0x97979C),0);
        calc_value=lv_label_create(calc_view);lv_label_set_long_mode(calc_value,LV_LABEL_LONG_CLIP);lv_obj_set_style_text_align(calc_value,LV_TEXT_ALIGN_RIGHT,0);
        calc_keys=calc_matrix(calc_view,calc_keymap,calc_key_event);
        if(calc_mode==1){calc_functions=calc_matrix(calc_view,calc_alternate?calc_altmap:calc_fnmap,calc_fn_event);
            calc_second=lv_btn_create(calc_view);lv_obj_remove_style_all(calc_second);lv_obj_set_size(calc_second,30,25);
            lv_obj_set_style_bg_color(calc_second,lv_color_hex(0x333335),0);lv_obj_set_style_bg_opa(calc_second,LV_OPA_COVER,0);lv_obj_set_style_radius(calc_second,8,0);
            lv_obj_t *label=lv_label_create(calc_second);lv_label_set_text(label,"2nd");lv_obj_center(label);lv_obj_add_event_cb(calc_second,calc_second_event,LV_EVENT_CLICKED,NULL);}
        lv_obj_update_layout(calc_parent);calc_layout(NULL);
    }else{
        lv_obj_set_flex_flow(calc_view,LV_FLEX_FLOW_COLUMN);lv_obj_set_style_pad_all(calc_view,12,0);lv_obj_set_style_pad_row(calc_view,10,0);lv_obj_add_flag(calc_view,LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t *title=lv_label_create(calc_view);lv_label_set_text(title,calc_names[calc_mode]);
        if(calc_mode==2||calc_mode==3){s_mode=lv_dropdown_create(calc_view);lv_obj_set_width(s_mode,LV_PCT(100));
            lv_obj_set_style_bg_color(s_mode,lv_color_hex(0x29292B),0);lv_obj_set_style_text_color(s_mode,lv_color_white(),0);
            lv_obj_set_style_border_width(s_mode,0,0);
            lv_dropdown_set_options(s_mode,calc_mode==2?"温度  C > F\n长度  cm > inch\n重量  kg > lb":"十进制 > HEX / BIN\n十六进制 > DEC / BIN");}
        for(unsigned i=0;i<(calc_mode==4?2U:1U);++i){lv_obj_t *ta=lv_textarea_create(calc_view);if(i)s_b=ta;else s_a=ta;
            lv_obj_set_width(ta,LV_PCT(100));lv_textarea_set_one_line(ta,true);lv_textarea_set_max_length(ta,96);
            lv_textarea_set_placeholder_text(ta,calc_mode==4?(i?"结束 YYYY-MM-DD":"开始 YYYY-MM-DD"):calc_mode==5?"三位色环代码，如 472":"输入数值");
            lv_obj_set_style_bg_color(ta,lv_color_hex(0x252527),0);lv_obj_set_style_text_color(ta,lv_color_white(),0);lv_obj_set_style_border_width(ta,0,0);
            lv_obj_add_event_cb(ta,input_event,LV_EVENT_FOCUSED,NULL);}
        lv_obj_t *go=lv_btn_create(calc_view),*label=lv_label_create(go);lv_obj_set_width(go,LV_PCT(100));lv_obj_set_height(go,38);
        lv_obj_set_style_bg_color(go,lv_color_hex(0xFF9F0A),0);lv_obj_set_style_shadow_width(go,0,0);lv_label_set_text(label,"计算");lv_obj_center(label);lv_obj_add_event_cb(go,calc_form_action,LV_EVENT_CLICKED,NULL);
        s_result=lv_label_create(calc_view);lv_obj_set_width(s_result,LV_PCT(100));lv_label_set_text(s_result,calc_mode==5?"0 黑  1 棕  2 红  3 橙\n4 黄  5 绿  6 蓝  7 紫\n8 灰  9 白":"结果");
        s_keyboard=lv_keyboard_create(lv_layer_top());lv_obj_set_size(s_keyboard,LV_PCT(100),140);lv_obj_align(s_keyboard,LV_ALIGN_BOTTOM_MID,0,0);
        lv_obj_add_flag(s_keyboard,LV_OBJ_FLAG_HIDDEN);lv_obj_add_event_cb(s_keyboard,keyboard_event,LV_EVENT_ALL,NULL);
    }
}
static void calc_menu_event(lv_event_t *e)
{
    uintptr_t choice=(uintptr_t)lv_event_get_user_data(e);
    if(choice<6){calc_mode=(unsigned)choice;calc_build();}
    if(calc_menu){lv_obj_del(calc_menu);calc_menu=NULL;}
}
static void calc_menu_open(lv_event_t *e)
{
    (void)e;if(calc_menu){lv_obj_del(calc_menu);calc_menu=NULL;return;}
    calc_menu=lv_obj_create(lv_layer_top());lv_obj_remove_style_all(calc_menu);lv_obj_set_size(calc_menu,LV_PCT(100),LV_PCT(100));
    lv_obj_set_style_text_font(calc_menu,app_font_ui(),0);
    lv_obj_set_style_bg_opa(calc_menu,LV_OPA_40,0);lv_obj_set_style_bg_color(calc_menu,lv_color_black(),0);lv_obj_clear_flag(calc_menu,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(calc_menu,calc_menu_event,LV_EVENT_CLICKED,(void *)99);
    lv_obj_t *box=lv_obj_create(calc_menu);lv_obj_remove_style_all(box);int row=lv_disp_get_ver_res(NULL)>240?34:27;
    lv_obj_set_size(box,162,row*6+12);lv_obj_align(box,LV_ALIGN_TOP_RIGHT,-6,34);lv_obj_set_style_radius(box,18,0);
    lv_obj_set_style_bg_color(box,lv_color_hex(0x252527),0);lv_obj_set_style_bg_opa(box,LV_OPA_COVER,0);lv_obj_clear_flag(box,LV_OBJ_FLAG_SCROLLABLE);
    for(unsigned i=0;i<6;++i){lv_obj_t *b=lv_btn_create(box),*l=lv_label_create(b);char text[48];lv_obj_remove_style_all(b);
        lv_obj_set_pos(b,6,6+i*row);lv_obj_set_size(b,150,row);lv_obj_set_style_bg_opa(b,LV_OPA_TRANSP,0);
        snprintf(text,sizeof(text),"%s  %s",calc_mode==i?LV_SYMBOL_OK:"  ",calc_names[i]);lv_label_set_text(l,text);
        lv_obj_set_style_text_color(l,lv_color_white(),0);lv_obj_align(l,LV_ALIGN_LEFT_MID,8,0);lv_obj_add_event_cb(b,calc_menu_event,LV_EVENT_CLICKED,(void *)(uintptr_t)i);}
}
static void calculator_create(lv_obj_t *parent)
{
    calc_parent=parent;lv_obj_set_layout(parent,0);calc_view=lv_obj_create(parent);lv_obj_remove_style_all(calc_view);
    lv_obj_set_size(calc_view,LV_PCT(100),LV_PCT(100));lv_obj_set_style_text_color(calc_view,lv_color_white(),0);
    lv_obj_t *page=lv_obj_get_parent(parent),*header=lv_obj_get_child(page,0),*menu=lv_btn_create(header),*label=lv_label_create(menu);
    lv_obj_remove_style_all(menu);lv_obj_set_size(menu,34,28);lv_obj_align(menu,LV_ALIGN_RIGHT_MID,-6,0);
    lv_obj_set_style_radius(menu,LV_RADIUS_CIRCLE,0);lv_obj_set_style_bg_color(menu,lv_color_hex(0x29292B),0);lv_obj_set_style_bg_opa(menu,LV_OPA_COVER,0);
    lv_label_set_text(label,LV_SYMBOL_LIST);lv_obj_set_style_text_color(label,lv_color_white(),0);lv_obj_center(label);lv_obj_add_event_cb(menu,calc_menu_open,LV_EVENT_CLICKED,NULL);
    lv_obj_add_event_cb(parent,calc_layout,LV_EVENT_SIZE_CHANGED,NULL);calc_build();
}
static void calculator_close(void)
{
    if(calc_menu){lv_obj_del(calc_menu);calc_menu=NULL;}
    calc_parent=calc_view=calc_value=calc_expression=calc_keys=calc_functions=calc_second=NULL;
}
