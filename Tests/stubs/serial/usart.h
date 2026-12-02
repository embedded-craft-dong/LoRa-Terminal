/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/stubs/serial/usart.h
 * ZH: usart 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for usart.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef TEST_USART_H
#define TEST_USART_H
#include <stdint.h>
typedef enum {HAL_OK,HAL_ERROR,HAL_BUSY} HAL_StatusTypeDef;
typedef struct {uint32_t counter,flag;} DMA_HandleTypeDef;
typedef struct {DMA_HandleTypeDef *hdmarx;uint32_t RxState,gState;} UART_HandleTypeDef;
extern UART_HandleTypeDef huart1,huart3;
#define HAL_UART_STATE_READY 0U
#define __HAL_DMA_GET_TC_FLAG_INDEX(d) 1U
#define __HAL_DMA_GET_FLAG(d,f) ((d)->flag & (f))
#define __HAL_DMA_GET_COUNTER(d) ((d)->counter)
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: usart 主机测试替身/断言：取得（__get_PRIMASK）。
 * EN: Host test fixtures and assertions for usart: get (__get_PRIMASK).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint32_t __get_PRIMASK(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: usart 主机测试替身/断言中的辅助函数 __disable_irq；具体数据流见下面的调用和返回分支。
 * EN: Helper __disable_irq in Host test fixtures and assertions for usart; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void __disable_irq(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: usart 主机测试替身/断言：设置（__set_PRIMASK）。
 * EN: Host test fixtures and assertions for usart: set (__set_PRIMASK).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void __set_PRIMASK(uint32_t mask);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: usart 主机测试替身/断言中的辅助函数 __DMB；具体数据流见下面的调用和返回分支。
 * EN: Helper __DMB in Host test fixtures and assertions for usart; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void __DMB(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: usart 主机测试替身/断言：取得（HAL_GetTick）。
 * EN: Host test fixtures and assertions for usart: get (HAL_GetTick).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint32_t HAL_GetTick(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: usart 主机测试替身/断言中的辅助函数 HAL_UART_Abort；具体数据流见下面的调用和返回分支。
 * EN: Helper HAL_UART_Abort in Host test fixtures and assertions for usart; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef HAL_UART_Abort(UART_HandleTypeDef *h);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: usart 主机测试替身/断言：接收（HAL_UART_Receive_DMA）。
 * EN: Host test fixtures and assertions for usart: receive (HAL_UART_Receive_DMA).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef HAL_UART_Receive_DMA(UART_HandleTypeDef *h,uint8_t *p,uint16_t n);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: usart 主机测试替身/断言中的辅助函数 HAL_UART_Transmit_DMA；具体数据流见下面的调用和返回分支。
 * EN: Helper HAL_UART_Transmit_DMA in Host test fixtures and assertions for usart; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef HAL_UART_Transmit_DMA(UART_HandleTypeDef *h,uint8_t *p,uint16_t n);
#endif
