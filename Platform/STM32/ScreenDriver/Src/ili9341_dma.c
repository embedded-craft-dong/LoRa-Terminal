/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Platform/STM32/ScreenDriver/Src/ili9341_dma.c
 * ZH: ILI9341硬件SPI显示驱动。窗口命令和像素流分开；刷新完成回调负责结束缓冲借用。
 * EN: ILI9341 hardware-SPI display driver.
 * 上下文 / Context: 此层连接HAL/寄存器；任务函数与中断回调上下文不同。 / This layer connects HAL/registers; task functions and ISR callbacks differ.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "screen_delay.h"
#include "ili9341_dma.h"
#include <stdlib.h>

static uint16_t width = 240, height = 320;
static uint8_t direction, ready;
static uint16_t pixel_scratch[320], fill_color;
static volatile uint8_t flushing; /* UI设置；DMA完成ISR只读它以决定是否唤醒UI，不转移缓冲所有权。 */
static LCD_FlushCallback flush_callback;
static void *flush_user;
static uint32_t flush_started,flush_pixels;
static HAL_StatusTypeDef last_flush=HAL_OK;
static LCD_Statistics statistics;
#define TRY(call) do { HAL_StatusTypeDef s_ = (call); if (s_ != HAL_OK) return s_; } while (0)

/* 一条命令及其参数共用一次 CS，命令和参数都走 DMA。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 command；具体数据流见下面的调用和返回分支。
 * EN: Helper command in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t cmd, const uint8_t *data, uint16_t n
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: ScreenBus_Select, ScreenBus_DataMode, ScreenBus_SPI
 */
static HAL_StatusTypeDef command(uint8_t cmd, const uint8_t *data, uint16_t n)
{
    HAL_StatusTypeDef s;
    if (flushing) return HAL_BUSY;
    ScreenBus_Select(1); ScreenBus_DataMode(0);
    s = ScreenBus_SPI(&cmd, 0, 1);
    if (s == HAL_OK && n) { ScreenBus_DataMode(1); s = ScreenBus_SPI(data, 0, n); }
    ScreenBus_Select(0);
    return s;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动：设置（LCD_SetSleep）。
 * EN: ILI9341 hardware-SPI display driver: set (LCD_SetSleep).
 * 参数 / Parameters: uint8_t sleep
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: ScreenBus_CanCall, TRY, LCD_Wait, command, screen_delay_ms
 */
HAL_StatusTypeDef LCD_SetSleep(uint8_t sleep)
{
    if(!ready || !ScreenBus_CanCall())return HAL_ERROR;
    TRY(LCD_Wait());
    if(sleep){TRY(command(0x28,0,0));TRY(command(0x10,0,0));}
    else {TRY(command(0x11,0,0));}
    screen_delay_ms(120);
    if(!sleep)TRY(command(0x29,0,0));
    return HAL_OK;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 window；具体数据流见下面的调用和返回分支。
 * EN: Helper window in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 参数 / Parameters: uint16_t x, uint16_t y, uint16_t w, uint16_t h
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: TRY, command
 */
static HAL_StatusTypeDef window(uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
    uint16_t end = x + w - 1U;
    uint8_t p[4] = {(uint8_t)(x>>8), (uint8_t)x, (uint8_t)(end>>8), (uint8_t)end};
    TRY(command(0x2A, p, 4));
    end = y + h - 1U;
    p[0] = (uint8_t)(y>>8); p[1] = (uint8_t)y;
    p[2] = (uint8_t)(end>>8); p[3] = (uint8_t)end;
    return command(0x2B, p, 4);
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 begin_pixels；具体数据流见下面的调用和返回分支。
 * EN: Helper begin_pixels in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: ScreenBus_Select, ScreenBus_DataMode, ScreenBus_SPI
 */
static HAL_StatusTypeDef begin_pixels(void)
{
    uint8_t c = 0x2C;
    HAL_StatusTypeDef s;
    ScreenBus_Select(1); ScreenBus_DataMode(0);
    s = ScreenBus_SPI(&c, 0, 1);
    ScreenBus_DataMode(1);
    ScreenBus_Select(0); /* 先结束8bit命令事务，让总线在CS高时切换16bit像素格式 */
    return s;
}

/* 回调只在Task/Abort中执行，先撤销占用再通知上层；不占HAL全局回调。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 flush_finish；具体数据流见下面的调用和返回分支。
 * EN: Helper flush_finish in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 参数 / Parameters: HAL_StatusTypeDef result
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: HAL_GetTick, ScreenBus_Select, cb
 */
static void flush_finish(HAL_StatusTypeDef result)
{
    LCD_FlushCallback cb=flush_callback;void *arg=flush_user;
    uint32_t elapsed=HAL_GetTick()-flush_started;
    ScreenBus_Select(0);flushing=0;flush_callback=0;flush_user=0;last_flush=result;
    statistics.last_ms=elapsed;if(elapsed>statistics.max_ms) statistics.max_ms=elapsed;
    if(result==HAL_OK) {++statistics.transfers;statistics.pixels+=flush_pixels;statistics.total_ms+=elapsed;}
    else ++statistics.errors;
    if(cb) cb(result,arg);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动：判断忙状态（LCD_IsBusy）。
 * EN: ILI9341 hardware-SPI display driver: check busy state (LCD_IsBusy).
 * 返回类型 / Return type: uint8_t
 */
uint8_t LCD_IsBusy(void) {return flushing;}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动：执行任务循环（LCD_Task）。
 * EN: ILI9341 hardware-SPI display driver: run the task loop (LCD_Task).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: ScreenBus_CanCall, ScreenBus_PixelsPoll, flush_finish
 */
void LCD_Task(void)
{
    HAL_StatusTypeDef s;
    if(!flushing || !ScreenBus_CanCall()) return;
    s=ScreenBus_PixelsPoll();if(s!=HAL_BUSY) flush_finish(s);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_Wait；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_Wait in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: ScreenBus_CanCall, LCD_Task
 */
HAL_StatusTypeDef LCD_Wait(void)
{
    if(!ScreenBus_CanCall()) return HAL_ERROR;
    while(flushing) LCD_Task();
    return last_flush;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_Abort；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_Abort in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: ScreenBus_CanCall, ScreenBus_PixelsAbort, flush_finish
 */
HAL_StatusTypeDef LCD_Abort(void)
{
    HAL_StatusTypeDef s;
    if(!ScreenBus_CanCall()) return HAL_ERROR;
    if(!flushing) return HAL_OK;
    s=ScreenBus_PixelsAbort();flush_finish(HAL_ERROR);return s;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动：取得（LCD_GetStatistics）。
 * EN: ILI9341 hardware-SPI display driver: get (LCD_GetStatistics).
 * 参数 / Parameters: LCD_Statistics *out
 * 返回类型 / Return type: void
 */
void LCD_GetStatistics(LCD_Statistics *out) {if(out) *out=statistics;}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动：启动/初始化（flush_start）。
 * EN: ILI9341 hardware-SPI display driver: start/initialize (flush_start).
 * 参数 / Parameters: uint16_t x,uint16_t y,uint16_t w,uint16_t h, const uint16_t *pixels,uint8_t repeat,LCD_FlushCallback cb,void *user
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: ScreenBus_CanCall, ScreenBus_DMACanRead, HAL_GetTick, TRY, window, begin_pixels, ScreenBus_PixelsStart, ScreenBus_Select
 */
static HAL_StatusTypeDef flush_start(uint16_t x,uint16_t y,uint16_t w,uint16_t h,
                                    const uint16_t *pixels,uint8_t repeat,LCD_FlushCallback cb,void *user)
{
    HAL_StatusTypeDef s;uint32_t n=(uint32_t)w*h;
    if(!ready || !ScreenBus_CanCall() || !w || !h || (uint32_t)x+w>width || (uint32_t)y+h>height ||
       !ScreenBus_DMACanRead(pixels,repeat?2:n*2)) return HAL_ERROR;
    if(flushing) return HAL_BUSY;
    flush_started=HAL_GetTick();
    TRY(window(x,y,w,h));TRY(begin_pixels());
    s=ScreenBus_PixelsStart(pixels,n,repeat);
    if(s!=HAL_OK) {ScreenBus_Select(0);return s;}
    flush_pixels=n;flush_callback=cb;flush_user=user;flushing=1;last_flush=HAL_BUSY;
    return HAL_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_FlushAsync；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_FlushAsync in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 参数 / Parameters: uint16_t x,uint16_t y,uint16_t w,uint16_t h,const uint16_t *p,LCD_FlushCallback cb,void *user
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: flush_start
 */
HAL_StatusTypeDef LCD_FlushAsync(uint16_t x,uint16_t y,uint16_t w,uint16_t h,const uint16_t *p,LCD_FlushCallback cb,void *user)
{return flush_start(x,y,w,h,p,0,cb,user);}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_Rotation；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_Rotation in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint8_t
 */
uint8_t LCD_Rotation(void) { return direction; }
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_Width；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_Width in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint16_t
 */
uint16_t LCD_Width(void) { return width; }
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_Height；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_Height in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint16_t
 */
uint16_t LCD_Height(void) { return height; }
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动：设置（LCD_SetRotation）。
 * EN: ILI9341 hardware-SPI display driver: set (LCD_SetRotation).
 * 参数 / Parameters: uint8_t r
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: ScreenBus_CanCall, TRY, command
 */
HAL_StatusTypeDef LCD_SetRotation(uint8_t r)
{
    static const uint8_t madctl[4] = {0x08, 0x68, 0xC8, 0xA8};
    if (!ready || r > 3 || !ScreenBus_CanCall()) return HAL_ERROR;
    TRY(command(0x36, &madctl[r], 1));
    direction = r; width = (r & 1) ? 320 : 240; height = (r & 1) ? 240 : 320;
    return HAL_OK;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动：初始化（LCD_Init）。
 * EN: ILI9341 hardware-SPI display driver: initialize (LCD_Init).
 * 参数 / Parameters: uint8_t r
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: ScreenBus_CanCall, TRY, ScreenBus_Init, ScreenBus_Backlight, ScreenBus_WritePrescaler, ScreenBus_SetWritePrescaler, ScreenBus_LCDReset, screen_delay_ms, command, LCD_SetRotation ...
 */
HAL_StatusTypeDef LCD_Init(uint8_t r)
{
    /* 面板电源/伽马参数依据用户提供的 MSP3222/MSP3223 厂商示例。
     * 本驱动独立实现 HAL + DMA；未移植示例的软件 I2C 或逐字节轮询。 */
    static const struct { uint8_t cmd, n, data[15]; } init[] = {
        {0xCF,3,{0x00,0xC1,0x30}}, {0xED,4,{0x64,0x03,0x12,0x81}},
        {0xE8,3,{0x85,0x00,0x78}}, {0xCB,5,{0x39,0x2C,0x00,0x34,0x02}},
        {0xF7,1,{0x20}}, {0xEA,2,{0,0}}, {0xC0,1,{0x13}}, {0xC1,1,{0x13}},
        {0xC5,2,{0x1C,0x35}}, {0xC7,1,{0xC8}}, {0x21,0,{0}},
        {0xB6,2,{0x0A,0xA2}}, {0x3A,1,{0x55}}, {0xF6,2,{0x01,0x30}},
        {0xB1,2,{0,0x1B}}, {0xF2,1,{0}}, {0x26,1,{1}},
        {0xE0,15,{0x0F,0x35,0x31,0x0B,0x0E,0x06,0x49,0xA7,0x33,0x07,0x0F,0x03,0x0C,0x0A,0}},
        {0xE1,15,{0,0x0A,0x0F,0x04,0x11,0x08,0x36,0x58,0x4D,0x07,0x10,0x0C,0x32,0x34,0x0F}}
    };
    uint32_t i, saved_prescaler;
    if (r > 3 || !ScreenBus_CanCall()) return HAL_ERROR;
    if (flushing) return HAL_BUSY;
    ready = 0;
    TRY(ScreenBus_Init()); ScreenBus_Backlight(0);
    saved_prescaler=ScreenBus_WritePrescaler();
    TRY(ScreenBus_SetWritePrescaler(SCREEN_INIT_PRESCALER));
    ScreenBus_LCDReset(1); screen_delay_ms(20);
    ScreenBus_LCDReset(0); screen_delay_ms(120);
    for (i=0; i<sizeof(init)/sizeof(init[0]); ++i) TRY(command(init[i].cmd, init[i].data, init[i].n));
    TRY(command(0x11, 0, 0)); screen_delay_ms(120);
    TRY(command(0x29, 0, 0)); screen_delay_ms(20);
    ready = 1;
    TRY(LCD_SetRotation(r)); TRY(LCD_Fill(LCD_BLACK));
    TRY(ScreenBus_SetWritePrescaler(saved_prescaler));
    ScreenBus_Backlight(1);
    return HAL_OK;
}

/* 32 位中间量防止 x+w、像素总数和负坐标裁剪溢出。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 clip；具体数据流见下面的调用和返回分支。
 * EN: Helper clip in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 参数 / Parameters: int32_t *x, int32_t *y, int32_t *w, int32_t *h
 * 返回类型 / Return type: uint8_t
 */
static uint8_t clip(int32_t *x, int32_t *y, int32_t *w, int32_t *h)
{
    if (*x < 0) { *w += *x; *x = 0; }
    if (*y < 0) { *h += *y; *y = 0; }
    if (*x + *w > width) *w = width - *x;
    if (*y + *h > height) *h = height - *y;
    return *w > 0 && *h > 0;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_FillRect；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_FillRect in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 参数 / Parameters: int16_t x,int16_t y,uint16_t w,uint16_t h,uint16_t color
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: ScreenBus_CanCall, clip, TRY, flush_start, LCD_Wait
 */
HAL_StatusTypeDef LCD_FillRect(int16_t x,int16_t y,uint16_t w,uint16_t h,uint16_t color)
{
    int32_t cx=x,cy=y,cw=w,ch=h;
    if(!ready || !ScreenBus_CanCall()) return HAL_ERROR;
    if(flushing) return HAL_BUSY;
    if(!clip(&cx,&cy,&cw,&ch)) return HAL_OK;
    fill_color=color; /* 固定地址DMA，无需反复填充/复制色块 */
    TRY(flush_start((uint16_t)cx,(uint16_t)cy,(uint16_t)cw,(uint16_t)ch,&fill_color,1,0,0));
    return LCD_Wait();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_Fill；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_Fill in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 参数 / Parameters: uint16_t color
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: LCD_FillRect
 */
HAL_StatusTypeDef LCD_Fill(uint16_t color) { return LCD_FillRect(0,0,width,height,color); }
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_DrawPixel；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_DrawPixel in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 参数 / Parameters: int16_t x,int16_t y,uint16_t c
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: LCD_FillRect
 */
HAL_StatusTypeDef LCD_DrawPixel(int16_t x,int16_t y,uint16_t c) { return LCD_FillRect(x,y,1,1,c); }

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_DrawRGB565；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_DrawRGB565 in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 参数 / Parameters: int16_t x,int16_t y,uint16_t w,uint16_t h,const uint16_t *pixels,uint16_t stride
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: ScreenBus_CanCall, clip, ScreenBus_DMACanRead, TRY, LCD_FlushAsync, LCD_Wait
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
HAL_StatusTypeDef LCD_DrawRGB565(int16_t x,int16_t y,uint16_t w,uint16_t h,const uint16_t *pixels,uint16_t stride)
{
    int32_t cx=x,cy=y,cw=w,ch=h,row,col;
    const uint16_t *src;
    if(!ready || !ScreenBus_CanCall() || !pixels || stride<w) return HAL_ERROR;
    if(flushing) return HAL_BUSY;
    if(!clip(&cx,&cy,&cw,&ch)) return HAL_OK;
    src=pixels+(uint32_t)(cy-y)*stride+(uint32_t)(cx-x);
    if(cw==stride && ScreenBus_DMACanRead(src,(uint32_t)cw*ch*2)) {
        TRY(LCD_FlushAsync((uint16_t)cx,(uint16_t)cy,(uint16_t)cw,(uint16_t)ch,src,0,0));
        return LCD_Wait();
    }
    for(row=0;row<ch;++row,src+=stride) {
        const uint16_t *p=src;
        if(!ScreenBus_DMACanRead(src,(uint32_t)cw*2)) {
            for(col=0;col<cw;++col) pixel_scratch[col]=src[col];
            p=pixel_scratch;
        }
        TRY(LCD_FlushAsync((uint16_t)cx,(uint16_t)(cy+row),(uint16_t)cw,1,p,0,0));TRY(LCD_Wait());
    }
    return HAL_OK;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_DrawLine；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_DrawLine in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 参数 / Parameters: int16_t x0,int16_t y0,int16_t x1,int16_t y1,uint16_t c
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: abs, ScreenBus_CanCall, TRY, LCD_DrawPixel
 */
HAL_StatusTypeDef LCD_DrawLine(int16_t x0,int16_t y0,int16_t x1,int16_t y1,uint16_t c)
{
    int32_t x=x0,y=y0,dx=abs((int)x1-x0),dy=-abs((int)y1-y0);
    int32_t sx=x0<x1?1:-1,sy=y0<y1?1:-1,err=dx+dy,e;
    if (!ready || !ScreenBus_CanCall()) return HAL_ERROR;
    for (;;) {
        TRY(LCD_DrawPixel((int16_t)x,(int16_t)y,c));
        if (x==x1 && y==y1) break;
        e=2*err; if(e>=dy) {err+=dy;x+=sx;} if(e<=dx) {err+=dx;y+=sy;}
    }
    return HAL_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_DrawRect；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_DrawRect in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 参数 / Parameters: int16_t x,int16_t y,uint16_t w,uint16_t h,uint16_t c
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: ScreenBus_CanCall, TRY, LCD_FillRect
 */
HAL_StatusTypeDef LCD_DrawRect(int16_t x,int16_t y,uint16_t w,uint16_t h,uint16_t c)
{
    int32_t right=(int32_t)x+w-1, bottom=(int32_t)y+h-1;
    if (!ready || !ScreenBus_CanCall()) return HAL_ERROR;
    if (!w || !h) return HAL_OK;
    TRY(LCD_FillRect(x,y,w,1,c)); TRY(LCD_FillRect(x,y,1,h,c));
    if (bottom>=0 && bottom<height) TRY(LCD_FillRect(x,(int16_t)bottom,w,1,c));
    if (right>=0 && right<width) TRY(LCD_FillRect((int16_t)right,y,1,h,c));
    return HAL_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_DrawCircle；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_DrawCircle in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 参数 / Parameters: int16_t cx,int16_t cy,uint16_t r,uint16_t c
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: ScreenBus_CanCall, TRY, LCD_DrawPixel
 */
HAL_StatusTypeDef LCD_DrawCircle(int16_t cx,int16_t cy,uint16_t r,uint16_t c)
{
    int32_t x=r,y=0,err=1-(int32_t)r;
    /* 限制半径，避免无意义的超长循环；先在 32 位坐标中裁剪。 */
    if (!ready || !ScreenBus_CanCall() || r>1024) return HAL_ERROR;
    while (x>=y) {
        const int32_t px[8]={cx+x,cx+y,cx-y,cx-x,cx-x,cx-y,cx+y,cx+x};
        const int32_t py[8]={cy+y,cy+x,cy+x,cy+y,cy-y,cy-x,cy-x,cy-y};
        uint8_t i;
        for(i=0;i<8;++i) if(px[i]>=0 && px[i]<width && py[i]>=0 && py[i]<height)
            TRY(LCD_DrawPixel((int16_t)px[i],(int16_t)py[i],c));
        ++y; if(err<0) err+=2*y+1; else {--x;err+=2*(y-x)+1;}
    }
    return HAL_OK;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动：读取（LCD_ReadID）。
 * EN: ILI9341 hardware-SPI display driver: read (LCD_ReadID).
 * 参数 / Parameters: uint16_t *id
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: ScreenBus_CanCall, TRY, ScreenBus_ReadBegin, command, ScreenBus_Select, ScreenBus_DataMode, ScreenBus_SPI, ScreenBus_ReadEnd
 */
HAL_StatusTypeDef LCD_ReadID(uint16_t *id)
{
    uint8_t i,index,c=0xD3,rx[3]={0};HAL_StatusTypeDef s=HAL_OK;
    if(!ready || !ScreenBus_CanCall() || !id) return HAL_ERROR;
    if(flushing) return HAL_BUSY;
    *id=0;TRY(ScreenBus_ReadBegin());
    /* 此模块使用厂商示例的D9索引式串行读ID；连续读D3在实板返回FFFF。 */
    for(i=0;i<3 && s==HAL_OK;++i) {
        index=(uint8_t)(0x11+i);s=command(0xD9,&index,1);
        if(s!=HAL_OK) break;
        ScreenBus_Select(1);ScreenBus_DataMode(0);s=ScreenBus_SPI(&c,0,1);
        ScreenBus_DataMode(1);if(s==HAL_OK) s=ScreenBus_SPI(0,&rx[i],1);
        ScreenBus_Select(0);
    }
    ScreenBus_ReadEnd();
    if(s==HAL_OK) *id=(uint16_t)((uint16_t)rx[1]<<8)|rx[2];
    return s;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动：读取（LCD_ReadPixel）。
 * EN: ILI9341 hardware-SPI display driver: read (LCD_ReadPixel).
 * 参数 / Parameters: uint16_t x,uint16_t y,uint16_t *color
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: ScreenBus_CanCall, TRY, ScreenBus_ReadBegin, window, ScreenBus_ReadEnd, ScreenBus_Select, ScreenBus_DataMode, ScreenBus_SPI, LCD_RGB565
 */
HAL_StatusTypeDef LCD_ReadPixel(uint16_t x,uint16_t y,uint16_t *color)
{
    uint8_t c=0x2E,rx[4]; HAL_StatusTypeDef s;
    if (!ready || !ScreenBus_CanCall() || !color || x>=width || y>=height) return HAL_ERROR;
    if(flushing) return HAL_BUSY;
    *color=0;
    TRY(ScreenBus_ReadBegin());
    s=window(x,y,1,1);
    if(s!=HAL_OK) {ScreenBus_ReadEnd();return s;}
    ScreenBus_Select(1); ScreenBus_DataMode(0);
    s=ScreenBus_SPI(&c,0,1); ScreenBus_DataMode(1);
    if(s==HAL_OK) s=ScreenBus_SPI(0,rx,4);
    ScreenBus_Select(0); ScreenBus_ReadEnd();
    if(s==HAL_OK) *color=LCD_RGB565(rx[1],rx[2],rx[3]);
    return s;
}

/* Read one logical display row without allocating a full framebuffer. */
HAL_StatusTypeDef LCD_ReadSpan(uint16_t x,uint16_t y,uint16_t *pixels,uint16_t count)
{
    uint8_t command_byte=0x2E, raw[96];
    unsigned at=0;
    HAL_StatusTypeDef status;
    if(!ready || !ScreenBus_CanCall() || !pixels || !count || x>=width || count>width-x || y>=height)
        return HAL_ERROR;
    if(flushing) return HAL_BUSY;
    TRY(ScreenBus_ReadBegin());
    status=window(x,y,count,1);
    if(status==HAL_OK) {
        ScreenBus_Select(1);ScreenBus_DataMode(0);
        status=ScreenBus_SPI(&command_byte,0,1);ScreenBus_DataMode(1);
        if(status==HAL_OK) status=ScreenBus_SPI(0,raw,1);
        while(status==HAL_OK && at<count) {
            unsigned i,n=count-at;if(n>32)n=32;
            status=ScreenBus_SPI(0,raw,(uint16_t)(n*3));
            if(status==HAL_OK)for(i=0;i<n;++i)pixels[at+i]=LCD_RGB565(raw[3*i],raw[3*i+1],raw[3*i+2]);
            at+=n;
        }
        ScreenBus_Select(0);
    }
    ScreenBus_ReadEnd();
    return status;
}

HAL_StatusTypeDef LCD_ReadRow(uint16_t y,uint16_t *pixels,uint16_t count)
{
    if(count!=width)return HAL_ERROR;
    return LCD_ReadSpan(0,y,pixels,count);
}

/* 紧凑 5x7 字模：每列一个字节，bit0 在顶部。 */
static const uint8_t font[][5] = {
    {0x3E,0x51,0x49,0x45,0x3E},{0,0x42,0x7F,0x40,0},{0x42,0x61,0x51,0x49,0x46},
    {0x21,0x41,0x45,0x4B,0x31},{0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},
    {0x3C,0x4A,0x49,0x49,0x30},{1,0x71,9,5,3},{0x36,0x49,0x49,0x49,0x36},{6,0x49,0x49,0x29,0x1E},
    {0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,9,9,9,1},
    {0x3E,0x41,0x49,0x49,0x7A},{0x7F,8,8,8,0x7F},{0,0x41,0x7F,0x41,0},
    {0x20,0x40,0x41,0x3F,1},{0x7F,8,0x14,0x22,0x41},{0x7F,0x40,0x40,0x40,0x40},
    {0x7F,2,0x0C,2,0x7F},{0x7F,4,8,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,9,9,9,6},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,9,0x19,0x29,0x46},
    {0x46,0x49,0x49,0x49,0x31},{1,1,0x7F,1,1},{0x3F,0x40,0x40,0x40,0x3F},
    {0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},{0x63,0x14,8,0x14,0x63},
    {7,8,0x70,8,7},{0x61,0x51,0x49,0x45,0x43}
};
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_DrawText；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_DrawText in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 参数 / Parameters: int16_t x,int16_t y,const char *text,uint16_t fg,uint16_t bg,uint8_t scale
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: ScreenBus_CanCall, TRY, LCD_DrawRGB565
 */
HAL_StatusTypeDef LCD_DrawText(int16_t x,int16_t y,const char *text,uint16_t fg,uint16_t bg,uint8_t scale)
{
    /* 一字符最多 24x32 像素，逐扫描行发送，避免栈上大缓冲。 */
    uint16_t row[24]; int32_t px=x,py=y; uint8_t gx,gy,rep,bits[5],i;
    if(!ready || !ScreenBus_CanCall() || !text || scale<1 || scale>4) return HAL_ERROR;
    while(*text) {
        unsigned char c=(unsigned char)*text++;
        if(c=='\n') {px=x;py+=8*scale;if(py>=height) break;continue;}
        if(px>=width) {px=x;py+=8*scale;}
        if(py>=height) break;
        if(c>='a'&&c<='z') c=(unsigned char)(c-'a'+'A');
        for(i=0;i<5;++i) bits[i]=0;
        if(c>='0'&&c<='9') for(i=0;i<5;++i) bits[i]=font[c-'0'][i];
        else if(c>='A'&&c<='Z') for(i=0;i<5;++i) bits[i]=font[c-'A'+10][i];
        else if(c==':') bits[2]=0x24;
        else if(c=='.') bits[2]=0x40;
        else if(c=='-') for(i=0;i<5;++i) bits[i]=8;
        else if(c=='/') {bits[0]=0x20;bits[1]=0x10;bits[2]=8;bits[3]=4;bits[4]=2;}
        else if(c!=' ') {bits[0]=2;bits[1]=1;bits[2]=0x51;bits[3]=9;bits[4]=6;}
        for(gy=0;gy<8;++gy) {
            for(gx=0;gx<6*scale;++gx)
                row[gx]=(gx/scale<5 && ((bits[gx/scale]>>gy)&1))?fg:bg;
            for(rep=0;rep<scale;++rep) {
                int32_t ry=py+gy*scale+rep;
                if(px>=-32768 && px<=32767 && ry>=0 && ry<height)
                    TRY(LCD_DrawRGB565((int16_t)px,(int16_t)ry,6*scale,1,row,6*scale));
            }
        }
        px+=6*scale;
    }
    return HAL_OK;
}
