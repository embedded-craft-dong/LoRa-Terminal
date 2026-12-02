/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Platform/STM32/src/app_logic_stm32.c
 * ZH: 定时器触发GPIO逻辑采样。临时借用DMA通道后必须在成功和失败路径都恢复原外设绑定。
 * EN: Timer-triggered GPIO logic capture.
 * 上下文 / Context: 此层连接HAL/寄存器；任务函数与中断回调上下文不同。 / This layer connects HAL/registers; task functions and ISR callbacks differ.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_logic.h"
#include "app_logic_stm32.h"
#include "app_display.h"
#include "app_platform.h"
#include "app_board_config.h"
#include "tim.h"
#include "cmsis_os2.h"
static uint16_t s_logic_samples[APP_LOGIC_SAMPLES];
static DMA_HandleTypeDef s_capture_dma;
static volatile bool s_capturing, s_done, s_failed;
static uint16_t s_count;
static uint32_t s_sample_hz, s_sequence; /* 描述已完成的DMA帧；UI改选项不改变这两个值。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 定时器触发GPIO逻辑采样：处理完成（complete）。
 * EN: Timer-triggered GPIO logic capture: handle completion (complete).
 * 参数 / Parameters: DMA_HandleTypeDef *dma
 * 返回类型 / Return type: void
 */
static void complete(DMA_HandleTypeDef *dma)
{
    (void)dma;
    TIM1->DIER = 0U;
    TIM1->CR1 &= ~TIM_CR1_CEN;
    s_done = true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 定时器触发GPIO逻辑采样中的辅助函数 failed；具体数据流见下面的调用和返回分支。
 * EN: Helper failed in Timer-triggered GPIO logic capture; see calls and return branches for its data flow.
 * 参数 / Parameters: DMA_HandleTypeDef *dma
 * 返回类型 / Return type: void
 */
static void failed(DMA_HandleTypeDef *dma)
{
    (void)dma;
    TIM1->DIER = 0U;
    TIM1->CR1 &= ~TIM_CR1_CEN;
    s_failed = true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 定时器触发GPIO逻辑采样中的辅助函数 app_logic_dma_irq；具体数据流见下面的调用和返回分支。
 * EN: Helper app_logic_dma_irq in Timer-triggered GPIO logic capture; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: HAL_DMA_IRQHandler
 */
bool app_logic_dma_irq(void)
{
    if (!s_capturing)
        return false;
    HAL_DMA_IRQHandler(&s_capture_dma);
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 定时器触发GPIO逻辑采样中的辅助函数 app_logic_capture；具体数据流见下面的调用和返回分支。
 * EN: Helper app_logic_capture in Timer-triggered GPIO logic capture; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_display_wait, HAL_DMA_DeInit, HAL_DMA_Init, HAL_RCC_GetPCLK2Freq, HAL_NVIC_ClearPendingIRQ, HAL_DMA_Start_IT, HAL_GetTick, osDelay, HAL_DMA_Abort, app_platform_fault
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
bool app_logic_capture_at(uint32_t samples_per_second)
{
    DMA_HandleTypeDef *display_dma = APP_BOARD_LCD_SPI.hdmatx;
    uint32_t started, clock = 0U, divisor = 1U, saved_cr1, saved_psc, saved_arr, saved_dier;
    bool success;
    if (samples_per_second != 100000U && samples_per_second != 1000000U &&
        samples_per_second != 2000000U && samples_per_second != 4000000U)
        return false; /* 拒绝0和未经设计的频率，不能除零或用极端值破坏定时器。 */
    if (s_capturing || !display_dma || display_dma->Instance != DMA2_Stream5 ||
        htim1.Instance != TIM1 || (TIM1->CR1 & TIM_CR1_CEN))
        return false;
    app_display_wait();
    s_count = 0U;
    saved_cr1 = TIM1->CR1;
    saved_psc = TIM1->PSC;
    saved_arr = TIM1->ARR;
    saved_dier = TIM1->DIER;
    if (HAL_DMA_DeInit(display_dma) != HAL_OK)
        return false;
    s_capture_dma.Instance = DMA2_Stream5;
    s_capture_dma.Init.Channel = DMA_CHANNEL_6;
    s_capture_dma.Init.Direction = DMA_PERIPH_TO_MEMORY;
    s_capture_dma.Init.PeriphInc = DMA_PINC_DISABLE;
    s_capture_dma.Init.MemInc = DMA_MINC_ENABLE;
    s_capture_dma.Init.PeriphDataAlignment = DMA_PDATAALIGN_HALFWORD;
    s_capture_dma.Init.MemDataAlignment = DMA_MDATAALIGN_HALFWORD;
    s_capture_dma.Init.Mode = DMA_NORMAL;
    s_capture_dma.Init.Priority = DMA_PRIORITY_VERY_HIGH;
    s_capture_dma.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    s_done = s_failed = false;
    if (HAL_DMA_Init(&s_capture_dma) != HAL_OK)
        goto restore;
    s_capture_dma.XferCpltCallback = complete;
    s_capture_dma.XferErrorCallback = failed;
    clock = HAL_RCC_GetPCLK2Freq();
    if ((RCC->CFGR & RCC_CFGR_PPRE2) != 0U)
        clock *= 2U;
    if (clock < samples_per_second)
        goto restore;
    divisor = clock / samples_per_second;
    TIM1->CR1 = 0U;
    TIM1->DIER = 0U;
    TIM1->PSC = 0U;
    TIM1->ARR = divisor - 1U;
    TIM1->CNT = 0U;
    TIM1->EGR = TIM_EGR_UG;
    TIM1->SR = 0U;
    HAL_NVIC_ClearPendingIRQ(DMA2_Stream5_IRQn);
    s_capturing = true;
    if (HAL_DMA_Start_IT(&s_capture_dma, (uint32_t)(uintptr_t)&GPIOA->IDR,
                         (uint32_t)(uintptr_t)s_logic_samples, APP_LOGIC_SAMPLES) == HAL_OK)
    {
        TIM1->DIER = TIM_DIER_UDE;
        TIM1->CR1 = TIM_CR1_CEN;
        started = HAL_GetTick();
        while (!s_done && !s_failed && (uint32_t)(HAL_GetTick() - started) < 150U)
            osDelay(1U);
    }
restore:
    TIM1->DIER = 0U;
    TIM1->CR1 = 0U;
    (void)HAL_DMA_Abort(&s_capture_dma);
    (void)HAL_DMA_DeInit(&s_capture_dma);
    s_capturing = false;
    HAL_NVIC_ClearPendingIRQ(DMA2_Stream5_IRQn);
    TIM1->PSC = saved_psc;
    TIM1->ARR = saved_arr;
    TIM1->EGR = TIM_EGR_UG;
    TIM1->SR = 0U;
    TIM1->DIER = saved_dier;
    TIM1->CR1 = saved_cr1;
    /* A failed restoration must not let the UI transmit using the capture channel. */
    if (HAL_DMA_Init(display_dma) != HAL_OK)
        app_platform_fault(0x7101U);
    success = s_done && !s_failed;
    if (success) {
        s_count = APP_LOGIC_SAMPLES;
        s_sample_hz = clock / divisor; /* 记录整数分频后的实际值，导出时间轴据此计算。 */
        ++s_sequence;
    }
    return success;
}
bool app_logic_capture(void)
{
    return app_logic_capture_at(100000U); /* 保留现有调用者的100k单帧语义。 */
}
uint32_t app_logic_sample_hz(void) { return s_count ? s_sample_hz : 0U; }
uint32_t app_logic_sequence(void) { return s_sequence; }
uint8_t app_logic_levels(void) { return (uint8_t)((GPIOA->IDR >> 4) & 15U); }
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 定时器触发GPIO逻辑采样中的辅助函数 app_logic_count；具体数据流见下面的调用和返回分支。
 * EN: Helper app_logic_count in Timer-triggered GPIO logic capture; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint16_t
 */
uint16_t app_logic_count(void)
{
    return s_count;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 定时器触发GPIO逻辑采样：复制（app_logic_copy）。
 * EN: Timer-triggered GPIO logic capture: copy (app_logic_copy).
 * 参数 / Parameters: uint16_t offset, uint16_t count, uint8_t *levels
 * 返回类型 / Return type: bool
 */
bool app_logic_copy(uint16_t offset, uint16_t count, uint8_t *levels)
{
    unsigned i;
    if (!levels || offset > s_count || count > s_count - offset || s_capturing)
        return false;
    for (i = 0U; i < count; ++i)
        levels[i] = (uint8_t)((s_logic_samples[offset + i] >> 4) & 15U);
    return true;
}
