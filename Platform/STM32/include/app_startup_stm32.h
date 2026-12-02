#ifndef APP_STARTUP_STM32_H
#define APP_STARTUP_STM32_H

#include <stdint.h>

/* 启动阶段只描述已到达的位置，不代表该阶段已通过实板验收。
 * A stage records execution progress, not hardware acceptance. */
typedef enum
{
    APP_STARTUP_RESET = 0,
    APP_STARTUP_GPIO_SAFE = 1,
    APP_STARTUP_CLOCK_42MHZ = 2,
    APP_STARTUP_WAIT_POWER = 3,
    APP_STARTUP_POWER_COMMITTED = 4,
    APP_STARTUP_CLOCK_FULL = 5,
    APP_STARTUP_PERIPHERALS_READY = 6
} app_startup_stage_t;

/* 仅在业务启动前调用；输出预置低电平后才切换GPIO模式。
 * Pre-runtime only: preload safe levels before selecting GPIO output mode. */
void app_startup_stm32_safe_gpio(void);
/* 包装生成的GPIO初始化，整个启动只执行一次，避免撤销已经取得的500mA许可。
 * Run generated GPIO initialization once; do not later erase the 500 mA grant. */
void app_startup_stm32_gpio_once(void);
/* 在HAL_Init与电源保持之后执行；返回时才允许原来的168MHz初始化。
 * Run after HAL_Init and power hold; return only when full startup is permitted. */
void app_startup_stm32_prepare(void);
void app_startup_stm32_clock_ready(void);
void app_startup_stm32_peripherals_ready(void);

#endif
