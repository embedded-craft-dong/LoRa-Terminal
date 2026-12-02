/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Platform/STM32/include/app_logic_stm32.h
 * ZH: 定时器触发GPIO逻辑采样。临时借用DMA通道后必须在成功和失败路径都恢复原外设绑定。
 * EN: Timer-triggered GPIO logic capture.
 * 上下文 / Context: 此层连接HAL/寄存器；任务函数与中断回调上下文不同。 / This layer connects HAL/registers; task functions and ISR callbacks differ.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_LOGIC_STM32_H
#define APP_LOGIC_STM32_H
#include <stdbool.h>
/* Called at the start of the existing CubeMX DMA2 Stream5 IRQ. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 定时器触发GPIO逻辑采样中的辅助函数 app_logic_dma_irq；具体数据流见下面的调用和返回分支。
 * EN: Helper app_logic_dma_irq in Timer-triggered GPIO logic capture; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_logic_dma_irq(void);
#endif
