/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Presentation/src/app_ui_tools.c
 * ZH: LVGL主界面与显示任务。所有控件由UI任务拥有；页面轮询不能越过服务直接控制底层。
 * EN: LVGL main view and display task.
 * 上下文 / Context: 由UI任务创建/修改LVGL对象；异步服务返回快照。 / The UI task owns LVGL objects;
 * asynchronous services return snapshots. 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_ui_palette.h"
#include "app_ui_tools.h"
#include "app_platform.h"
#include "pocket_tools.h"
#include "digit_model.h"
#include <string.h>
#include <stdio.h>
static lv_obj_t *s_mode, *s_a, *s_b, *s_result, *s_keyboard, *s_clock, *s_digit, *s_canvas;
static lv_obj_t *s_digit_buttons[2];
static uint8_t s_ink[784], s_prepared[784];
/* Drawing is binary ink: indexed 1-bit keeps identical 112px geometry while
 * using 1576 bytes instead of a 25088-byte RGB565 framebuffer. */
/* Keep a fine binary stroke separate from the 28x28 recognizer input. */
static uint8_t s_stroke[112 * 112 / 8];
static bool s_running, s_drawing;
static uint32_t s_started, s_elapsed, s_last;
static int s_x, s_y;
static void digit_layout(lv_event_t *event)
{
    lv_obj_t *parent=lv_event_get_target(event);
    bool landscape=lv_disp_get_hor_res(NULL)>lv_disp_get_ver_res(NULL);
    int w=lv_obj_get_content_width(parent),h=lv_obj_get_content_height(parent);
    int cw=landscape?w-108:w,ch=landscape?h:h-64;
    unsigned i;
    if(!s_canvas || !s_digit || cw<28 || ch<28)return;
    lv_obj_set_size(s_canvas,cw,ch);
    lv_obj_set_pos(s_digit,landscape?cw+8:0,landscape?0:ch+4);
    lv_obj_set_width(s_digit,landscape?100:w);
    for(i=0;i<2;++i)if(s_digit_buttons[i]) {
        lv_obj_set_size(s_digit_buttons[i],landscape?100:(w-8)/2,36);
        lv_obj_set_pos(s_digit_buttons[i],landscape?cw+8:(int)i*(w+8)/2,
                       landscape?62+(int)i*48:ch+26);
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：响应事件（input_event）。
 * EN: LVGL main view and display task: handle an event (input_event).
 * 参数 / Parameters: lv_event_t *event
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_keyboard_set_textarea, lv_event_get_target, lv_obj_clear_flag
 */
static void input_event(lv_event_t *event)
{
    lv_keyboard_set_textarea(s_keyboard, lv_event_get_target(event));
    lv_obj_clear_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：响应事件（keyboard_event）。
 * EN: LVGL main view and display task: handle an event (keyboard_event).
 * 参数 / Parameters: lv_event_t *event
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_event_get_code, lv_keyboard_set_textarea, lv_obj_add_flag
 */
static void keyboard_event(lv_event_t *event)
{
    if (lv_event_get_code(event) == LV_EVENT_READY || lv_event_get_code(event) == LV_EVENT_CANCEL)
    {
        lv_keyboard_set_textarea(s_keyboard, NULL);
        lv_obj_add_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 dot；具体数据流见下面的调用和返回分支。
 * EN: Helper dot in LVGL main view and display task; see calls and return branches for its data
 * flow. 参数 / Parameters: int x, int y 返回类型 / Return type: void
 */
static void dot(int x, int y)
{
    int dx, dy;
    for(dy=-2;dy<=2;++dy)for(dx=-2;dx<=2;++dx) {
        int px=x+dx,py=y+dy;
        if(px>=0 && px<112 && py>=0 && py<112 && dx*dx+dy*dy<=5) {
            unsigned bit=(unsigned)(py*112+px);
            s_stroke[bit/8]|=(uint8_t)(1U<<(bit%8));
        }
    }
    x/=4;y/=4;
    for (dy = -1; dy <= 1; ++dy)
        for (dx = -1; dx <= 1; ++dx)
        {
            int px = x + dx, py = y + dy;
            if (px >= 0 && px < 28 && py >= 0 && py < 28)
            {
                s_ink[py * 28 + px] = 255U;
            }
        }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：响应事件（draw_event）。
 * EN: LVGL main view and display task: handle an event (draw_event).
 * 参数 / Parameters: lv_event_t *event
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_event_get_code, lv_indev_get_act, lv_indev_get_point,
 * lv_obj_get_coords, dot, lv_obj_invalidate
 */
static void draw_event(lv_event_t *event)
{
    lv_event_code_t code = lv_event_get_code(event);
    lv_indev_t *input = lv_indev_get_act();
    lv_point_t point;
    lv_area_t area;
    int x, y, dx, dy, steps, i;
    if (code == LV_EVENT_DRAW_MAIN) {
        lv_draw_ctx_t *ctx=lv_event_get_draw_ctx(event);
        lv_draw_rect_dsc_t pen;
        unsigned row,col,end;
        lv_obj_get_content_coords(s_canvas,&area);
        lv_draw_rect_dsc_init(&pen);pen.bg_color=lv_color_hex(UI_ACCENT);
        pen.bg_opa=LV_OPA_COVER;pen.border_width=0;pen.radius=0;
        for(row=0;row<112;++row)for(col=0;col<112;col=end) {
            lv_area_t rect;end=col+1;
            if(!(s_stroke[(row*112+col)/8]&(1U<<(col%8))))continue;
            while(end<112 && (s_stroke[(row*112+end)/8]&(1U<<(end%8))))++end;
            rect.x1=area.x1+col*lv_area_get_width(&area)/112;
            rect.x2=area.x1+end*lv_area_get_width(&area)/112-1;
            rect.y1=area.y1+row*lv_area_get_height(&area)/112;
            rect.y2=area.y1+(row+1)*lv_area_get_height(&area)/112-1;
            lv_draw_rect(ctx,&pen,&rect);
        }
        return;
    }
    if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST)
    {
        s_drawing = false;
        return;
    }
    if ((code != LV_EVENT_PRESSED && code != LV_EVENT_PRESSING) || !input)
        return;
    lv_indev_get_point(input, &point);
    lv_obj_get_content_coords(s_canvas, &area);
    if(point.x<area.x1 || point.y<area.y1 || point.x>area.x2 || point.y>area.y2) {
        s_drawing=false;return;
    }
    x = (point.x - area.x1) * 112 / lv_area_get_width(&area);
    y = (point.y - area.y1) * 112 / lv_area_get_height(&area);
    if (x < 0 || x >= 112 || y < 0 || y >= 112)
    {
        s_drawing = false;
        return;
    }
    if(s_drawing && x==s_x && y==s_y)return; /* A stationary finger changes no pixels. */
    if (!s_drawing)
    {
        s_x = x;
        s_y = y;
    }
    dx = x - s_x;
    dy = y - s_y;
    steps = dx < 0 ? -dx : dx;
    if ((dy < 0 ? -dy : dy) > steps)
        steps = dy < 0 ? -dy : dy;
    for (i = 0; i <= steps; ++i)
        dot(steps ? s_x + dx * i / steps : x, steps ? s_y + dy * i / steps : y);
    {
        lv_area_t dirty;
        int left=(x<s_x?x:s_x)-3,right=(x>s_x?x:s_x)+3;
        int top=(y<s_y?y:s_y)-3,bottom=(y>s_y?y:s_y)+3;
        if(left<0)left=0;if(top<0)top=0;
        if(right>111)right=111;if(bottom>111)bottom=111;
        dirty.x1=area.x1+left*lv_area_get_width(&area)/112;
        dirty.x2=area.x1+(right+1)*lv_area_get_width(&area)/112-1;
        dirty.y1=area.y1+top*lv_area_get_height(&area)/112;
        dirty.y2=area.y1+(bottom+1)*lv_area_get_height(&area)/112-1;
        s_x=x;s_y=y;s_drawing=true;
        lv_obj_invalidate_area(s_canvas,&dirty);
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：分派用户操作（action）。
 * EN: LVGL main view and display task: dispatch a user action (action).
 * 参数 / Parameters: lv_event_t *event
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_event_get_user_data, Pocket_Tool, lv_dropdown_get_selected,
 * lv_textarea_get_text, strcpy, lv_label_set_text, lv_obj_add_flag, lv_keyboard_set_textarea,
 * app_platform_time_ms, Digit_Prepare ...
 */
static void action(lv_event_t *event)
{
    unsigned id = (unsigned)(uintptr_t)lv_event_get_user_data(event);
    if (id == 0U)
    {
        char result[160];
        if (!Pocket_Tool(lv_dropdown_get_selected(s_mode), lv_textarea_get_text(s_a),
                         lv_textarea_get_text(s_b), result, sizeof(result)))
            strcpy(result, "输入无效或结果超出范围");
        lv_label_set_text(s_result, result);
        lv_obj_add_flag(s_keyboard, LV_OBJ_FLAG_HIDDEN);
        lv_keyboard_set_textarea(s_keyboard, NULL);
    }
    else if (id == 1U)
    {
        uint32_t now = app_platform_time_ms();
        if (s_running)
            s_elapsed += now - s_started;
        else
            s_started = now;
        s_running = !s_running;
    }
    else if (id == 2U)
    {
        s_elapsed = 0U;
        s_started = app_platform_time_ms();
    }
    else if (id == 3U)
    {
        float margin;
        int result;
        if (!Digit_Prepare(s_ink, s_prepared))
        {
            lv_label_set_text(s_digit, "请先手写数字");
            return;
        }
        result = Digit_Predict(s_prepared, &margin);
        if (result < 0)
            lv_label_set_text(s_digit, "无法识别");
        else
        {
            char text[64];
            snprintf(text, sizeof(text), "Digit %d  margin %.2f", result, (double)margin);
            lv_label_set_text(s_digit, text);
        }
    }
    else
    {
        memset(s_ink, 0, sizeof(s_ink));
        memset(s_stroke, 0, sizeof(s_stroke));
        lv_obj_invalidate(s_canvas);
        lv_label_set_text(s_digit, "手写 0-9，然后识别");
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：创建操作按钮（button）。
 * EN: LVGL main view and display task: create an action button (button).
 * 参数 / Parameters: lv_obj_t *parent, const char *text, unsigned id
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_btn_create, lv_label_create, lv_obj_set_width, LV_PCT,
 * lv_label_set_text, lv_obj_center, lv_obj_add_event_cb
 */
static void button(lv_obj_t *parent, const char *text, unsigned id)
{
    lv_obj_t *b = lv_btn_create(parent), *label = lv_label_create(b);
    lv_obj_set_width(b, LV_PCT(100));
    lv_label_set_text(label, text);
    lv_obj_center(label);
    lv_obj_add_event_cb(b, action, LV_EVENT_CLICKED, (void *)(uintptr_t)id);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 app_ui_tools_create；具体数据流见下面的调用和返回分支。
 * EN: Helper app_ui_tools_create in LVGL main view and display task; see calls and return branches
 * for its data flow. 参数 / Parameters: lv_obj_t *parent 返回类型 / Return type: void 阅读下游调用
 * / Follow calls: lv_dropdown_create, lv_obj_set_width, LV_PCT, lv_dropdown_set_options,
 * lv_textarea_create, lv_textarea_set_one_line, lv_textarea_set_max_length,
 * lv_textarea_set_placeholder_text, lv_obj_add_event_cb, button ...
 */
#include "app_ui_calculator.inc"
const lv_font_t *app_ui_number_font(void) { return &calc_font; }
void app_ui_tools_create_mode(lv_obj_t *parent, unsigned mode)
{
    if (mode == 0U)
    {
        calculator_create(parent);
    }
    if (mode == 1U)
    {
        s_clock = lv_label_create(parent);
        lv_label_set_text(s_clock, "00:00.0");
        button(parent, "开始 / 暂停", 1U);
        button(parent, "归零", 2U);
    }
    if (mode == 2U)
    {
        unsigned i;
        bool landscape=lv_disp_get_hor_res(NULL)>lv_disp_get_ver_res(NULL);
        int w=lv_disp_get_hor_res(NULL)-8,h=lv_disp_get_ver_res(NULL)-48-8;
        int canvas_w=landscape?w-108:w,canvas_h=landscape?h:h-64;
        memset(s_ink, 0, sizeof(s_ink));
        memset(s_stroke, 0, sizeof(s_stroke));
        lv_obj_set_layout(parent,0); /* LVGL 8 uses layout ID 0 for manual placement. */
        s_canvas = lv_obj_create(parent);
        lv_obj_set_size(s_canvas,canvas_w,canvas_h);
        lv_obj_set_pos(s_canvas,0,0);
        lv_obj_set_style_pad_all(s_canvas,4,0);
        lv_obj_set_style_bg_color(s_canvas,lv_color_hex(UI_SURFACE),0);
        lv_obj_set_style_border_color(s_canvas,lv_color_hex(UI_BORDER),0);
        lv_obj_set_style_border_width(s_canvas,1,0);
        lv_obj_set_style_radius(s_canvas,10,0);
        lv_obj_clear_flag(s_canvas,LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(s_canvas, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_PRESS_LOCK);
        lv_obj_clear_flag(s_canvas, LV_OBJ_FLAG_SCROLL_CHAIN_HOR | LV_OBJ_FLAG_SCROLL_CHAIN_VER);
        lv_obj_add_event_cb(s_canvas, draw_event, LV_EVENT_ALL, NULL);
        s_digit = lv_label_create(parent);
        lv_obj_set_pos(s_digit,landscape?canvas_w+8:0,landscape?0:canvas_h+4);
        lv_obj_set_width(s_digit,landscape?100:w);
        lv_label_set_text(s_digit, "手写 0-9，然后识别");
        for(i=0;i<2;++i) {
            lv_obj_t *b=lv_btn_create(parent),*label=lv_label_create(b);
            s_digit_buttons[i]=b;
            lv_obj_set_size(b,landscape?100:(w-8)/2,36);
            lv_obj_set_pos(b,landscape?canvas_w+8:i*(w+8)/2,landscape?62+i*48:canvas_h+26);
            lv_obj_set_style_pad_all(b,0,0);
            lv_label_set_text(label,i?"清除手写":"识别数字");lv_obj_center(label);
            lv_obj_add_event_cb(b,action,LV_EVENT_CLICKED,(void *)(uintptr_t)(3+i));
        }
        lv_obj_add_event_cb(parent,digit_layout,LV_EVENT_SIZE_CHANGED,NULL);
        lv_obj_update_layout(parent);
        lv_event_send(parent,LV_EVENT_SIZE_CHANGED,NULL);
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：轮询推进（app_ui_tools_poll）。
 * EN: LVGL main view and display task: poll/advance (app_ui_tools_poll).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_platform_time_ms, lv_label_set_text_fmt
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned
 * differences, wraparound and declared units.
 */
void app_ui_tools_poll(void)
{
    uint32_t now = app_platform_time_ms(), elapsed;
    char text[32]; /* 最大uint32毫秒也能完整格式化，不增加全局缓存。 / Fits the full uint32
                      millisecond range without persistent storage. */
    if (!s_clock || (uint32_t)(now - s_last) < 100U)
        return;
    s_last = now;
    elapsed = s_elapsed + (s_running ? now - s_started : 0U);
    snprintf(text, sizeof(text), "%02lu:%02lu.%lu", (unsigned long)(elapsed / 60000U),
             (unsigned long)(elapsed / 1000U % 60U), (unsigned long)(elapsed / 100U % 10U));
    if (strcmp(lv_label_get_text(s_clock), text) !=
        0) /* 暂停或同一显示刻度时不重绘，启动/复位仍在原100ms周期内生效。 / Skip unchanged text;
              start/reset retain the existing 100 ms cadence. */
        lv_label_set_text(s_clock, text);
}

void app_ui_tools_close(void)
{
    calculator_close();
    if (s_keyboard)
    {
        lv_keyboard_set_textarea(s_keyboard, NULL);
        lv_obj_del(s_keyboard);
    }
    s_mode = s_a = s_b = s_result = s_keyboard = s_clock = s_digit = s_canvas = NULL;
    s_digit_buttons[0]=s_digit_buttons[1]=NULL;
    s_drawing = false; /* Stopwatch elapsed/running state intentionally survives navigation. */
}
void app_ui_tools_create(lv_obj_t *parent)
{
    app_ui_tools_create_mode(parent, 0U);
}
