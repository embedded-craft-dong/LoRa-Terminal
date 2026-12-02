/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Platform/STM32/ScreenDriver/Inc/ili9341_dma.h
 * ZH: ILI9341硬件SPI显示驱动。窗口命令和像素流分开；刷新完成回调负责结束缓冲借用。
 * EN: ILI9341 hardware-SPI display driver.
 * 上下文 / Context: 此层连接HAL/寄存器；任务函数与中断回调上下文不同。 / This layer connects HAL/registers; task functions and ISR callbacks differ.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef ILI9341_DMA_H
#define ILI9341_DMA_H
#include "screen_bus.h"
#define LCD_RGB565(r,g,b) ((uint16_t)((((uint16_t)(r)&0xF8U)<<8)|(((uint16_t)(g)&0xFCU)<<3)|((uint16_t)(b)>>3)))
#define LCD_BLACK 0x0000U
#define LCD_WHITE 0xFFFFU
#define LCD_RED   0xF800U
#define LCD_GREEN 0x07E0U
#define LCD_BLUE  0x001FU
#define LCD_YELLOW 0xFFE0U

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 void；具体数据流见下面的调用和返回分支。
 * EN: Helper void in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
typedef void (*LCD_FlushCallback)(HAL_StatusTypeDef result, void *user);
typedef struct {
    uint32_t transfers, pixels, errors, total_ms, last_ms, max_ms;
} LCD_Statistics;
/* 快速路径：不裁剪，矩形须完全位于屏内；连续原生RGB565，无stride/padding。
 * 源须半字对齐且DMA可访问（SRAM/Flash，禁止CCM）。
 * 返回OK后由LCD_Task推进；完成回调恰好一次，在主循环上下文执行。
 * 其它返回值表示未接收，不产生回调。完成前禁止修改/释放源。
 * 窗口命令仍同步DMA，像素大数据异步；BUSY期间其它绘图返回HAL_BUSY。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_FlushAsync；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_FlushAsync in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef LCD_FlushAsync(uint16_t x,uint16_t y,uint16_t w,uint16_t h,
                               const uint16_t *pixels,LCD_FlushCallback callback,void *user);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动：执行任务循环（LCD_Task）。
 * EN: ILI9341 hardware-SPI display driver: run the task loop (LCD_Task).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void LCD_Task(void); /* 主循环频繁调用；LVGL的flush_wait_cb中也必须调用 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动：判断忙状态（LCD_IsBusy）。
 * EN: ILI9341 hardware-SPI display driver: check busy state (LCD_IsBusy).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint8_t LCD_IsBusy(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_Wait；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_Wait in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef LCD_Wait(void); /* 同步封装，内部持续调用LCD_Task */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_Abort；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_Abort in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef LCD_Abort(void); /* 终止DMA后才释放源，并回调HAL_ERROR */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动：取得（LCD_GetStatistics）。
 * EN: ILI9341 hardware-SPI display driver: get (LCD_GetStatistics).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void LCD_GetStatistics(LCD_Statistics *stats);

/* 以下传统绘图API为同步封装；上方LCD_FlushAsync为异步。底层使用绑定的SPI+DMA。
 * 返回 HAL_OK/HAL_ERROR/HAL_BUSY/HAL_TIMEOUT；不使用动态内存或全屏帧缓冲。
 * 旋转：0=240x320，1=320x240，2=240x320，3=320x240。
 * x/y 从 0 开始；超界矩形自动裁剪；w/h 是尺寸而非终点。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动：初始化（LCD_Init）。
 * EN: ILI9341 hardware-SPI display driver: initialize (LCD_Init).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef LCD_Init(uint8_t rotation);
/* 睡眠保留显存；进/出睡眠包含数据手册要求的120ms等待，应用任务调用。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动：设置（LCD_SetSleep）。
 * EN: ILI9341 hardware-SPI display driver: set (LCD_SetSleep).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef LCD_SetSleep(uint8_t sleep);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动：设置（LCD_SetRotation）。
 * EN: ILI9341 hardware-SPI display driver: set (LCD_SetRotation).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef LCD_SetRotation(uint8_t rotation);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_Rotation；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_Rotation in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint8_t LCD_Rotation(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_Width；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_Width in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint16_t LCD_Width(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_Height；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_Height in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint16_t LCD_Height(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_Fill；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_Fill in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef LCD_Fill(uint16_t color);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_FillRect；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_FillRect in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef LCD_FillRect(int16_t x, int16_t y, uint16_t w, uint16_t h, uint16_t color);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_DrawPixel；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_DrawPixel in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef LCD_DrawPixel(int16_t x, int16_t y, uint16_t color);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_DrawLine；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_DrawLine in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef LCD_DrawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_DrawRect；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_DrawRect in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef LCD_DrawRect(int16_t x, int16_t y, uint16_t w, uint16_t h, uint16_t color);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_DrawCircle；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_DrawCircle in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef LCD_DrawCircle(int16_t x, int16_t y, uint16_t radius, uint16_t color);
/* pixels 为逐行 RGB565 uint16_t 数组（不是大端字节数组），stride 单位为像素。
 * 数组最少包含 (h-1)*stride+w 个元素；返回后可立即复用。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_DrawRGB565；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_DrawRGB565 in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef LCD_DrawRGB565(int16_t x, int16_t y, uint16_t w, uint16_t h,
                               const uint16_t *pixels, uint16_t stride);
/* 内置 5x7 英文大写/数字/常用标点，小写显示为大写；scale=1~4。
 * 中文请用外部字模渲染成 RGB565 后调用 LCD_DrawRGB565。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动中的辅助函数 LCD_DrawText；具体数据流见下面的调用和返回分支。
 * EN: Helper LCD_DrawText in ILI9341 hardware-SPI display driver; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef LCD_DrawText(int16_t x, int16_t y, const char *text,
                             uint16_t fg, uint16_t bg, uint8_t scale);
/* 读回需要SDO连接到所绑定SPI的MISO；写入成功不代表屏幕在线。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动：读取（LCD_ReadID）。
 * EN: ILI9341 hardware-SPI display driver: read (LCD_ReadID).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef LCD_ReadID(uint16_t *id);
/* UI owner only; caller supplies a full logical row (at most 320 pixels). */
HAL_StatusTypeDef LCD_ReadRow(uint16_t y, uint16_t *pixels, uint16_t count);
HAL_StatusTypeDef LCD_ReadSpan(uint16_t x,uint16_t y,uint16_t *pixels,uint16_t count);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ILI9341硬件SPI显示驱动：读取（LCD_ReadPixel）。
 * EN: ILI9341 hardware-SPI display driver: read (LCD_ReadPixel).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef LCD_ReadPixel(uint16_t x, uint16_t y, uint16_t *color);
#endif
