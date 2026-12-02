/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/stubs/logic/app_board_config.h
 * ZH: app_board_config 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for app_board_config.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef LOGIC_FAKE_HAL
#define LOGIC_FAKE_HAL
#include <stdint.h>
typedef enum {HAL_OK,HAL_ERROR} HAL_StatusTypeDef;
typedef struct {uint32_t CR1,DIER,PSC,ARR,CNT,EGR,SR;} TIM_TypeDef;
typedef struct {uint32_t CFGR;} RCC_TypeDef;
typedef struct {uint32_t IDR;} GPIO_TypeDef;
typedef struct {uint32_t Channel,Direction,PeriphInc,MemInc,PeriphDataAlignment,MemDataAlignment,Mode,Priority,FIFOMode;} DMA_InitTypeDef;
typedef struct DMA_HandleTypeDef {void *Instance;DMA_InitTypeDef Init;void (*XferCpltCallback)(struct DMA_HandleTypeDef*);void (*XferErrorCallback)(struct DMA_HandleTypeDef*);} DMA_HandleTypeDef;
typedef struct {DMA_HandleTypeDef *hdmatx;} SPI_HandleTypeDef;
typedef struct {TIM_TypeDef *Instance;} TIM_HandleTypeDef;
extern TIM_TypeDef fake_tim;
extern RCC_TypeDef fake_rcc;
extern GPIO_TypeDef fake_gpio;
extern SPI_HandleTypeDef fake_spi;
extern TIM_HandleTypeDef htim1;
#define TIM1 (&fake_tim)
#define RCC (&fake_rcc)
#define GPIOA (&fake_gpio)
#define APP_BOARD_LCD_SPI fake_spi
#define DMA2_Stream5 ((void*)5)
#define DMA2_Stream5_IRQn 5
#define DMA_CHANNEL_6 6
#define DMA_PERIPH_TO_MEMORY 1
#define DMA_PINC_DISABLE 0
#define DMA_MINC_ENABLE 1
#define DMA_PDATAALIGN_HALFWORD 2
#define DMA_MDATAALIGN_HALFWORD 2
#define DMA_NORMAL 0
#define DMA_PRIORITY_VERY_HIGH 3
#define DMA_FIFOMODE_DISABLE 0
#define TIM_CR1_CEN 1U
#define TIM_DIER_UDE 256U
#define TIM_EGR_UG 1U
#define RCC_CFGR_PPRE2 0xE000U
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: app_board_config 主机测试替身/断言：初始化（HAL_DMA_Init）。
 * EN: Host test fixtures and assertions for app_board_config: initialize (HAL_DMA_Init).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef HAL_DMA_Init(DMA_HandleTypeDef*);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: app_board_config 主机测试替身/断言：初始化（HAL_DMA_DeInit）。
 * EN: Host test fixtures and assertions for app_board_config: initialize (HAL_DMA_DeInit).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef HAL_DMA_DeInit(DMA_HandleTypeDef*);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: app_board_config 主机测试替身/断言中的辅助函数 HAL_DMA_Abort；具体数据流见下面的调用和返回分支。
 * EN: Helper HAL_DMA_Abort in Host test fixtures and assertions for app_board_config; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef HAL_DMA_Abort(DMA_HandleTypeDef*);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: app_board_config 主机测试替身/断言：启动/初始化（HAL_DMA_Start_IT）。
 * EN: Host test fixtures and assertions for app_board_config: start/initialize (HAL_DMA_Start_IT).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef HAL_DMA_Start_IT(DMA_HandleTypeDef*,uint32_t,uint32_t,uint32_t);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: app_board_config 主机测试替身/断言中的辅助函数 HAL_DMA_IRQHandler；具体数据流见下面的调用和返回分支。
 * EN: Helper HAL_DMA_IRQHandler in Host test fixtures and assertions for app_board_config; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void HAL_DMA_IRQHandler(DMA_HandleTypeDef*);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: app_board_config 主机测试替身/断言中的辅助函数 HAL_NVIC_ClearPendingIRQ；具体数据流见下面的调用和返回分支。
 * EN: Helper HAL_NVIC_ClearPendingIRQ in Host test fixtures and assertions for app_board_config; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void HAL_NVIC_ClearPendingIRQ(int);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: app_board_config 主机测试替身/断言：取得（HAL_RCC_GetPCLK2Freq）。
 * EN: Host test fixtures and assertions for app_board_config: get (HAL_RCC_GetPCLK2Freq).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint32_t HAL_RCC_GetPCLK2Freq(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: app_board_config 主机测试替身/断言：取得（HAL_GetTick）。
 * EN: Host test fixtures and assertions for app_board_config: get (HAL_GetTick).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint32_t HAL_GetTick(void);
#endif
