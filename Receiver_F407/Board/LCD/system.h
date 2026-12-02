#ifndef PANEL_HAL_COMPAT_H
#define PANEL_HAL_COMPAT_H
#include "stm32f4xx_hal.h"
#include <stdio.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
/* STM32F407 peripheral bit-band alias, PB output data register. */
#define PBout(n) (*((volatile uint32_t *)(0x42000000UL + (GPIOB_BASE + 0x14UL - 0x40000000UL) * 32UL + (n) * 4UL)))
#endif
