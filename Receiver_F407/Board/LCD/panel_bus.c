/* Local board adapter: no SD, EEPROM, Ethernet or SPI LCD initialization. */
#include "tftlcd.h"

void TFTLCD_GPIO_Init(void)
{
    GPIO_InitTypeDef pin = {0};
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOE_CLK_ENABLE();
    __HAL_RCC_GPIOF_CLK_ENABLE();
    __HAL_RCC_GPIOG_CLK_ENABLE();
    pin.Mode = GPIO_MODE_AF_PP;
    pin.Pull = GPIO_PULLUP;
    pin.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    pin.Alternate = GPIO_AF12_FSMC;
    pin.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_4 | GPIO_PIN_5 |
              GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_14 | GPIO_PIN_15;
    HAL_GPIO_Init(GPIOD, &pin);
    pin.Pin = GPIO_PIN_7 | GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 |
              GPIO_PIN_11 | GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
    HAL_GPIO_Init(GPIOE, &pin);
    pin.Pin = GPIO_PIN_12;
    HAL_GPIO_Init(GPIOF, &pin);
    HAL_GPIO_Init(GPIOG, &pin);
    pin.Mode = GPIO_MODE_OUTPUT_PP;
    pin.Pin = GPIO_PIN_15;
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_15, GPIO_PIN_RESET);
    HAL_GPIO_Init(GPIOB, &pin);
}

void TFTLCD_FSMC_Init(void)
{
    __HAL_RCC_FSMC_CLK_ENABLE();
    /* Bank1/NE4, asynchronous SRAM interface, 16-bit bus, separate write timing.
       Conservative initial timings; this fixture does not benchmark bandwidth. */
    FSMC_Bank1->BTCR[6] = FSMC_BCR1_MWID_0 | FSMC_BCR1_WREN | FSMC_BCR1_EXTMOD;
    FSMC_Bank1->BTCR[7] = 15U | (15U << 4) | (96U << 8);
    FSMC_Bank1E->BWTR[6] = 15U | (15U << 4) | (32U << 8);
    FSMC_Bank1->BTCR[6] |= FSMC_BCR1_MBKEN;
    __DSB();
}
