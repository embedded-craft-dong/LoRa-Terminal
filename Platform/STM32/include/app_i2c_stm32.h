/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Platform/STM32/include/app_i2c_stm32.h
 * ZH: 共享I2C的DMA事务。互斥锁串行化总线，普通SRAM中转缓冲避免DMA访问CCM；信号量等待完成。
 * EN: Shared I2C DMA transactions.
 * 上下文 / Context: 此层连接HAL/寄存器；任务函数与中断回调上下文不同。 / This layer connects HAL/registers; task functions and ISR callbacks differ.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_I2C_STM32_H
#define APP_I2C_STM32_H
#include "stm32f4xx_hal.h"
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 共享I2C的DMA事务中的辅助函数 app_i2c_screen_transfer；具体数据流见下面的调用和返回分支。
 * EN: Helper app_i2c_screen_transfer in Shared I2C DMA transactions; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef app_i2c_screen_transfer(I2C_HandleTypeDef *handle, uint8_t address, uint8_t reg,
                                          uint8_t *data, uint16_t length, uint8_t read);
/* 仅取缓存：触摸失败次数、IO/HAL码、寄存器、故障时线路电平、恢复次数。 */
void app_i2c_touch_evidence(uint32_t out[6]);
#endif
