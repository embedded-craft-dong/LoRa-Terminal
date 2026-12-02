/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Platform/STM32/include/app_console_stm32.h
 * ZH: USB串口命令和回复。接收分片先组行；输入过长后重新同步，不把截断内容当有效命令。
 * EN: USB serial commands and replies.
 * 上下文 / Context: 此层连接HAL/寄存器；任务函数与中断回调上下文不同。 / This layer connects HAL/registers; task functions and ISR callbacks differ.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_CONSOLE_STM32_H
#define APP_CONSOLE_STM32_H
#include <stdbool.h>
#include <stdint.h>
/* Called by CubeMX CDC callbacks; no parser, RTOS API or filesystem in ISR. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB串口命令和回复中的辅助函数 app_console_usb_reset；具体数据流见下面的调用和返回分支。
 * EN: Helper app_console_usb_reset in USB serial commands and replies; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_console_usb_reset(bool connected);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB串口命令和回复：接收（app_console_usb_receive）。
 * EN: USB serial commands and replies: receive (app_console_usb_receive).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_console_usb_receive(const uint8_t *data, uint32_t size);
#endif
