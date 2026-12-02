/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Platform/STM32/include/app_usb_stm32.h
 * ZH: 复合USB类适配入口。HID与CDC共享设备但保持端点和回调职责明确。
 * EN: Composite USB class integration.
 * 上下文 / Context: 此层连接HAL/寄存器；任务函数与中断回调上下文不同。 / This layer connects HAL/registers; task functions and ISR callbacks differ.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_USB_STM32_H
#define APP_USB_STM32_H
#include "usbd_def.h"
extern USBD_ClassTypeDef app_usb_composite;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 复合USB类适配入口中的辅助函数 app_usb_register_class；具体数据流见下面的调用和返回分支。
 * EN: Helper app_usb_register_class in Composite USB class integration; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
USBD_StatusTypeDef app_usb_register_class(USBD_HandleTypeDef *device, USBD_ClassTypeDef *unused);
#endif
