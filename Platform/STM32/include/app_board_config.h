/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Platform/STM32/include/app_board_config.h
 * ZH: 板级引脚与外设映射。换板先核对CubeMX句柄及这里的映射，再验证电平和DMA冲突。
 * EN: Board pin and peripheral mapping.
 * 上下文 / Context: 此层连接HAL/寄存器；任务函数与中断回调上下文不同。 / This layer connects HAL/registers; task functions and ISR callbacks differ.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_BOARD_CONFIG_H
#define APP_BOARD_CONFIG_H
/* 唯一手工硬件绑定点。GPIO 名称由 CubeMX User Label 生成。 */
#include "main.h"
#include "spi.h"
#include "i2c.h"
#include "tim.h"
#define APP_BOARD_LCD_SPI hspi1
#define APP_BOARD_LCD_WRITE_DIV SPI_BAUDRATEPRESCALER_2 /* 本板用户已确认42MHz显示改善；慢初始化和读速率仍独立。 / Retain this board's accepted 42 MHz writes; initialization and reads remain slow. */
#define APP_BOARD_TOUCH_I2C hi2c1
#define APP_BOARD_ENCODER_TIMER htim2
#define APP_BOARD_BACKLIGHT_TIMER htim4
#define APP_BOARD_BACKLIGHT_CHANNEL TIM_CHANNEL_1
#define APP_BOARD_LCD_READ_DIV SPI_BAUDRATEPRESCALER_32
#define APP_BOARD_TOUCH_ADDRESS 0x38U
#endif
