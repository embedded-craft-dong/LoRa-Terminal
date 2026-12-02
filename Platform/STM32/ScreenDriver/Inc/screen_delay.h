/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Platform/STM32/ScreenDriver/Inc/screen_delay.h
 * ZH: 屏幕驱动延时桥接。初始化等待满足控制器时序；运行期按内核状态选择等待方式。
 * EN: Screen-driver delay bridge.
 * 上下文 / Context: 此层连接HAL/寄存器；任务函数与中断回调上下文不同。 / This layer connects HAL/registers; task functions and ISR callbacks differ.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef SCREEN_DELAY_H
#define SCREEN_DELAY_H
#include "cmsis_os2.h"
#include "stm32f4xx_hal.h"
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕驱动延时桥接中的辅助函数 screen_delay_ms；具体数据流见下面的调用和返回分支。
 * EN: Helper screen_delay_ms in Screen-driver delay bridge; see calls and return branches for its data flow.
 * 参数 / Parameters: uint32_t ms
 * 返回类型 / Return type: inline void
 * 阅读下游调用 / Follow calls: osKernelGetState, osKernelGetTickFreq, osDelay, HAL_Delay
 */
static inline void screen_delay_ms(uint32_t ms)
{
    if (osKernelGetState() == osKernelRunning) {
        uint32_t ticks = (uint32_t)(((uint64_t)ms * osKernelGetTickFreq() + 999U) / 1000U);
        (void)osDelay(ticks ? ticks : 1U);
    } else HAL_Delay(ms);
}
#endif
