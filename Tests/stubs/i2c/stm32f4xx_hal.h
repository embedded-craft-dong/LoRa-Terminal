/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/stubs/i2c/stm32f4xx_hal.h
 * ZH: stm32f4xx_hal 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for stm32f4xx_hal.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef TEST_HAL_H
#define TEST_HAL_H
#include <stdint.h>
typedef enum { HAL_OK,HAL_ERROR,HAL_BUSY,HAL_TIMEOUT } HAL_StatusTypeDef;
typedef struct { uint32_t unused; } DMA_HandleTypeDef;
typedef struct { uint32_t CR1,CR2,SR2; } I2C_TypeDef;
typedef struct { I2C_TypeDef *Instance; DMA_HandleTypeDef *hdmatx,*hdmarx; uint32_t State,Lock,ErrorCode; } I2C_HandleTypeDef;
#define I2C_IT_EVT 1U
#define I2C_IT_BUF 2U
#define I2C_IT_ERR 4U
#define I2C_CR2_DMAEN 1U
#define I2C_CR1_SWRST 2U
#define HAL_I2C_STATE_READY 0U
#define HAL_UNLOCKED 0U
#define I2C_MEMADD_SIZE_8BIT 1U
#define HAL_I2C_ERROR_NONE 0U
#define __HAL_I2C_DISABLE_IT(h,m) ((void)(h),(void)(m))
#define __HAL_I2C_DISABLE(h) ((h)->Instance->CR1 &= ~1U)
#define __HAL_I2C_ENABLE(h) ((h)->Instance->CR1 |= 1U)
#define __HAL_I2C_GET_FLAG(h,f) ((h)->Instance->SR2 & (f))
#define I2C_FLAG_BUSY 2U
#define RESET 0U
#define HAL_I2C_ERROR_AF 4U
typedef struct { uint32_t ODR; } GPIO_TypeDef;
typedef struct { uint32_t Pin,Mode,Pull,Speed,Alternate; } GPIO_InitTypeDef;
typedef enum { GPIO_PIN_RESET,GPIO_PIN_SET } GPIO_PinState;
extern GPIO_TypeDef test_gpio_b;
#define GPIOB (&test_gpio_b)
#define GPIO_PIN_8 (1U<<8)
#define GPIO_PIN_9 (1U<<9)
#define GPIO_PIN_10 (1U<<10)
#define GPIO_PIN_11 (1U<<11)
#define GPIO_MODE_OUTPUT_OD 1U
#define GPIO_MODE_AF_OD 2U
#define GPIO_NOPULL 0U
#define GPIO_SPEED_FREQ_VERY_HIGH 3U
#define GPIO_AF4_I2C1 4U
#define GPIO_AF4_I2C2 4U
void HAL_GPIO_WritePin(GPIO_TypeDef *,uint16_t,GPIO_PinState);
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *,uint16_t);
void HAL_GPIO_Init(GPIO_TypeDef *,GPIO_InitTypeDef *);
#define CLEAR_BIT(r,m) ((r)&=~(m))
#define SET_BIT(r,m) ((r)|=(m))
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: stm32f4xx_hal 主机测试替身/断言：取得（__get_IPSR）。
 * EN: Host test fixtures and assertions for stm32f4xx_hal: get (__get_IPSR).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint32_t __get_IPSR(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: stm32f4xx_hal 主机测试替身/断言中的辅助函数 HAL_DMA_Abort；具体数据流见下面的调用和返回分支。
 * EN: Helper HAL_DMA_Abort in Host test fixtures and assertions for stm32f4xx_hal; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef HAL_DMA_Abort(DMA_HandleTypeDef *h);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: stm32f4xx_hal 主机测试替身/断言：初始化（HAL_I2C_Init）。
 * EN: Host test fixtures and assertions for stm32f4xx_hal: initialize (HAL_I2C_Init).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef HAL_I2C_Init(I2C_HandleTypeDef *h);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: stm32f4xx_hal 主机测试替身/断言：取得（HAL_I2C_GetError）。
 * EN: Host test fixtures and assertions for stm32f4xx_hal: get (HAL_I2C_GetError).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint32_t HAL_I2C_GetError(I2C_HandleTypeDef *h);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: stm32f4xx_hal 主机测试替身/断言：读取（HAL_I2C_Mem_Read_DMA）。
 * EN: Host test fixtures and assertions for stm32f4xx_hal: read (HAL_I2C_Mem_Read_DMA).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef HAL_I2C_Mem_Read_DMA(I2C_HandleTypeDef*,uint16_t,uint16_t,uint16_t,uint8_t*,uint16_t);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: stm32f4xx_hal 主机测试替身/断言：写入（HAL_I2C_Mem_Write_DMA）。
 * EN: Host test fixtures and assertions for stm32f4xx_hal: write (HAL_I2C_Mem_Write_DMA).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef HAL_I2C_Mem_Write_DMA(I2C_HandleTypeDef*,uint16_t,uint16_t,uint16_t,uint8_t*,uint16_t);
#define __DMB() ((void)0)
#define __get_PRIMASK() 0U
#define __disable_irq() ((void)0)
#define __set_PRIMASK(x) ((void)(x))
#endif
