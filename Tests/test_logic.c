/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_logic.c
 * ZH: logic 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for logic.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "../Platform/STM32/src/app_logic_stm32.c"
#include "app_measure.h"
TIM_TypeDef fake_tim;
RCC_TypeDef fake_rcc;
GPIO_TypeDef fake_gpio;
static DMA_HandleTypeDef display_dma;
SPI_HandleTypeDef fake_spi = {&display_dma};
TIM_HandleTypeDef htim1 = {&fake_tim};
static unsigned mode, restored, waits;
static uint32_t now;
static uint32_t expected_rate = 100000U, test_pclk = 84000000U;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: logic 主机测试替身/断言中的辅助函数 app_display_wait；具体数据流见下面的调用和返回分支。
 * EN: Helper app_display_wait in Host test fixtures and assertions for logic; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 */
void app_display_wait(void)
{
    ++waits;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: logic 主机测试替身/断言中的辅助函数 app_platform_fault；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_fault in Host test fixtures and assertions for logic; see calls and return branches for its data flow.
 * 参数 / Parameters: uint32_t reason
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: abort
 */
void app_platform_fault(uint32_t reason)
{
    (void)reason;
    abort();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: logic 主机测试替身/断言：初始化（HAL_DMA_Init）。
 * EN: Host test fixtures and assertions for logic: initialize (HAL_DMA_Init).
 * 参数 / Parameters: DMA_HandleTypeDef *h
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: assert
 */
HAL_StatusTypeDef HAL_DMA_Init(DMA_HandleTypeDef *h)
{
    if (h == &display_dma)
    {
        assert(h->Init.Channel == 3U);
        ++restored;
        return HAL_OK;
    }
    return mode == 2U ? HAL_ERROR : HAL_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: logic 主机测试替身/断言：初始化（HAL_DMA_DeInit）。
 * EN: Host test fixtures and assertions for logic: initialize (HAL_DMA_DeInit).
 * 参数 / Parameters: DMA_HandleTypeDef *h
 * 返回类型 / Return type: HAL_StatusTypeDef
 */
HAL_StatusTypeDef HAL_DMA_DeInit(DMA_HandleTypeDef *h)
{
    (void)h;
    return HAL_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: logic 主机测试替身/断言中的辅助函数 HAL_DMA_Abort；具体数据流见下面的调用和返回分支。
 * EN: Helper HAL_DMA_Abort in Host test fixtures and assertions for logic; see calls and return branches for its data flow.
 * 参数 / Parameters: DMA_HandleTypeDef *h
 * 返回类型 / Return type: HAL_StatusTypeDef
 */
HAL_StatusTypeDef HAL_DMA_Abort(DMA_HandleTypeDef *h)
{
    (void)h;
    return HAL_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: logic 主机测试替身/断言：启动/初始化（HAL_DMA_Start_IT）。
 * EN: Host test fixtures and assertions for logic: start/initialize (HAL_DMA_Start_IT).
 * 参数 / Parameters: DMA_HandleTypeDef *h, uint32_t p, uint32_t m, uint32_t n
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: assert
 */
HAL_StatusTypeDef HAL_DMA_Start_IT(DMA_HandleTypeDef *h, uint32_t p, uint32_t m, uint32_t n)
{
    (void)p;
    (void)m;
    assert(h->Init.Channel == 6U && n == 4096U &&
           fake_tim.ARR == test_pclk * 2U / expected_rate - 1U);
    return mode == 3U ? HAL_ERROR : HAL_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: logic 主机测试替身/断言中的辅助函数 HAL_DMA_IRQHandler；具体数据流见下面的调用和返回分支。
 * EN: Helper HAL_DMA_IRQHandler in Host test fixtures and assertions for logic; see calls and return branches for its data flow.
 * 参数 / Parameters: DMA_HandleTypeDef *h
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: XferErrorCallback, XferCpltCallback
 */
void HAL_DMA_IRQHandler(DMA_HandleTypeDef *h)
{
    if (mode == 4U)
        h->XferErrorCallback(h);
    else
        h->XferCpltCallback(h);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: logic 主机测试替身/断言中的辅助函数 HAL_NVIC_ClearPendingIRQ；具体数据流见下面的调用和返回分支。
 * EN: Helper HAL_NVIC_ClearPendingIRQ in Host test fixtures and assertions for logic; see calls and return branches for its data flow.
 * 参数 / Parameters: int irq
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: assert
 */
void HAL_NVIC_ClearPendingIRQ(int irq)
{
    assert(irq == 5);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: logic 主机测试替身/断言：取得（HAL_RCC_GetPCLK2Freq）。
 * EN: Host test fixtures and assertions for logic: get (HAL_RCC_GetPCLK2Freq).
 * 返回类型 / Return type: uint32_t
 */
uint32_t HAL_RCC_GetPCLK2Freq(void)
{
    return test_pclk;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: logic 主机测试替身/断言：取得（HAL_GetTick）。
 * EN: Host test fixtures and assertions for logic: get (HAL_GetTick).
 * 返回类型 / Return type: uint32_t
 */
uint32_t HAL_GetTick(void)
{
    return now;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: logic 主机测试替身/断言中的辅助函数 osDelay；具体数据流见下面的调用和返回分支。
 * EN: Helper osDelay in Host test fixtures and assertions for logic; see calls and return branches for its data flow.
 * 参数 / Parameters: uint32_t ticks
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: assert, app_logic_dma_irq
 */
void osDelay(uint32_t ticks)
{
    now += ticks;
    if (mode != 1U)
        assert(app_logic_dma_irq());
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: logic 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for logic: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: assert, app_measure_decode, app_logic_dma_irq, app_logic_capture, app_logic_count, app_logic_copy, puts
 */
int main(void)
{
    uint8_t levels[2], bus[2] = {0x0F, 0xA0}, shunt[2] = {0xFF, 0xF0};
    uint32_t uv;
    int32_t ua;
    assert(app_measure_decode(bus, shunt, 20000U, &uv, &ua) && uv == 5000000U && ua == -2000);
    assert(!app_measure_decode(bus, shunt, 0U, &uv, &ua));
    bus[0] = 0xFF;
    assert(!app_measure_decode(bus, shunt, 20000U, &uv, &ua));
    display_dma.Instance = DMA2_Stream5;
    display_dma.Init.Channel = 3U;
    fake_rcc.CFGR = RCC_CFGR_PPRE2;
    fake_tim.ARR = 123U;
    fake_tim.PSC = 5U;
    s_logic_samples[0] = 0xA0U;
    s_logic_samples[1] = 0x50U;
    assert(!app_logic_dma_irq());
    assert(app_logic_capture() && app_logic_count() == 4096U);
    assert(fake_tim.ARR == 123U && fake_tim.PSC == 5U && restored == 1U && waits == 1U);
    assert(app_logic_copy(0U, 2U, levels) && levels[0] == 10U && levels[1] == 5U);
    assert(!app_logic_copy(4096U, 1U, levels) && !app_logic_dma_irq());
    for (mode = 1U; mode <= 4U; ++mode)
    {
        now = 0xfffffff0U;
        assert(!app_logic_capture());
        assert(!app_logic_count());
        assert(restored == mode + 1U);
        assert(fake_tim.ARR == 123U && fake_tim.PSC == 5U && !app_logic_dma_irq());
    }
    fake_tim.CR1 = TIM_CR1_CEN;
    assert(!app_logic_capture() && restored == 5U);
    fake_tim.CR1 = 0U; mode = 0U;
    {
        const uint32_t rates[] = {100000U, 1000000U, 2000000U, 4000000U};
        unsigned i;
        uint32_t sequence = app_logic_sequence();
        for (i = 0U; i < sizeof(rates)/sizeof(rates[0]); ++i) {
            expected_rate = rates[i];
            assert(app_logic_capture_at(rates[i]));
            assert(app_logic_sample_hz() == rates[i] && app_logic_sequence() == ++sequence);
            assert(fake_tim.ARR == 123U && fake_tim.PSC == 5U);
        }
        assert(!app_logic_capture_at(0U) && !app_logic_capture_at(3999999U));
        assert(app_logic_sequence() == sequence); /* 选项错误不会伪造新帧。 */
        test_pclk = 100000U;
        assert(!app_logic_capture_at(4000000U) && app_logic_count() == 0U);
        assert(app_logic_sequence() == sequence && app_logic_sample_hz() == 0U);
        assert(fake_tim.ARR == 123U && fake_tim.PSC == 5U);
        fake_gpio.IDR = 0xA5F0U;
        assert(app_logic_levels() == 15U);
        fake_gpio.IDR = 0xFF00U;
        assert(app_logic_levels() == 0U);
    }
    puts(
        "PASS measurement: signed INA226 conversion and invalid values; capture adapter success, "
        "timeout/wrap, init/start/IRQ error, DMA and timer restoration, busy timer, sample bounds");
    return 0;
}
