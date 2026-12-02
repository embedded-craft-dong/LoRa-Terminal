/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Platform/STM32/ScreenDriver/Inc/ft6336_dma.h
 * ZH: FT6336触摸控制器驱动。读触点寄存器后再按屏幕方向映射坐标，原始坐标与UI坐标不要混用。
 * EN: FT6336 touch-controller driver.
 * 上下文 / Context: 此层连接HAL/寄存器；任务函数与中断回调上下文不同。 / This layer connects HAL/registers; task functions and ISR callbacks differ.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef FT6336_DMA_H
#define FT6336_DMA_H
#include "screen_bus.h"
typedef struct {
    uint16_t x, y;         /* 当前 LCD 方向的像素坐标 */
    uint16_t raw_x, raw_y; /* 竖屏原始坐标，范围 0..239 / 0..319 */
    uint8_t id, event;     /* 硬件触点 ID；event 0=按下，2=接触/移动 */
} TouchPoint;
typedef struct {
    uint8_t count;         /* 0=抬起，1/2=有效触点数；错误时也清零 */
    TouchPoint point[2];
} TouchState;
typedef struct { uint8_t vendor, chip_high, chip_mid, chip_low; } TouchID;
/* 可单独初始化；正常情况下先 LCD_Init 再 Touch_Init。复位等待约 0.52 秒。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: FT6336触摸控制器驱动：初始化（Touch_Init）。
 * EN: FT6336 touch-controller driver: initialize (Touch_Init).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef Touch_Init(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: FT6336触摸控制器驱动：读取（Touch_ReadID）。
 * EN: FT6336 touch-controller driver: read (Touch_ReadID).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef Touch_ReadID(TouchID *id);
/* 一次连续 DMA 读取两个触点；建议主循环每 10~20ms 调用。
 * HAL_OK 且 count==0 才表示正常松开；非 HAL_OK 表示总线/报文错误。
 * 自动跟随 LCD_SetRotation；无需电阻屏式校准。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: FT6336触摸控制器驱动：读取（Touch_Read）。
 * EN: FT6336 touch-controller driver: read (Touch_Read).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef Touch_Read(TouchState *state);
#endif
