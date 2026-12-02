#ifndef PANEL_DELAY_H
#define PANEL_DELAY_H
#include "stm32f4xx_hal.h"
#define delay_ms(ms) HAL_Delay(ms)
static __inline void delay_us(uint32_t us)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = (SystemCoreClock / 1000000UL) * us;
    while ((uint32_t)(DWT->CYCCNT - start) < ticks) { }
}
#endif
