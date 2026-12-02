#include "app_startup_stm32.h"
#include "app_platform.h"
#include "app_usb_power_stm32.h"
#include "main.h"
#include "gpio.h"

static bool s_gpio_initialized;
static volatile uint32_t s_stage;

/* 端口时钟必须先开启；写BSRR只改变输出锁存，不会提前驱动仍为输入的引脚。
 * Enable port clocks first. BSRR preloads the latch without driving input pins. */
static void low_outputs(GPIO_TypeDef *port, uint16_t pins)
{
    GPIO_InitTypeDef gpio = {0};
    port->BSRR = (uint32_t)pins << 16U;
    gpio.Pin = pins;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(port, &gpio);
}

void app_startup_stm32_safe_gpio(void)
{
    GPIO_InitTypeDef input = {0};
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOE_CLK_ENABLE();
    /* 背光先强制拉低，再关闭总线和共享5V；不能靠模块上的10k上拉保持熄灭。
     * Force backlight low before disabling the bus and shared 5 V rail. */
    low_outputs(GPIOD, LCD_BL_Pin | TOUCH_BUS_EN_Pin | LCD_CS_Pin | LCD_DC_Pin | LCD_RST_Pin);
    low_outputs(GPIOC, TOUCH_RST_Pin);
    low_outputs(GPIOB, GPIO_PIN_3 | GPIO_PIN_5);
    low_outputs(GPIOE, MOTOR_EN_Pin | AMP_EN_Pin | WIFI_EN_Pin | SCREEN_SD_CS_Pin | SCREEN_POWER_EN_Pin);
    low_outputs(GPIOD, USB_500MA_EN_Pin);
    /* PB4复位态可能仍属于JTAG；明确释放屏幕输出和I2C线，不向未供电模块上拉。
     * Release MISO and I2C explicitly; PB4 can otherwise retain its JTAG reset mode. */
    input.Pin = GPIO_PIN_4 | GPIO_PIN_8 | GPIO_PIN_9;
    input.Mode = GPIO_MODE_INPUT;
    input.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOB, &input);
}

void app_startup_stm32_gpio_once(void)
{
    if (s_gpio_initialized)
        return;
    MX_GPIO_Init(); /* 本文件不定义main局部宏，因此调用真实的CubeMX函数。 / Calls the real generated function. */
    app_startup_stm32_safe_gpio();
    s_gpio_initialized = true;
    s_stage = APP_STARTUP_GPIO_SAFE;
}

static void clock_42mhz(void)
{
    RCC_OscInitTypeDef oscillator = {0};
    RCC_ClkInitTypeDef clocks = {0};
    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);
    oscillator.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    oscillator.HSEState = RCC_HSE_ON;
    oscillator.PLL.PLLState = RCC_PLL_ON;
    oscillator.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    oscillator.PLL.PLLM = 8U;
    oscillator.PLL.PLLN = 336U;
    oscillator.PLL.PLLP = RCC_PLLP_DIV2;
    oscillator.PLL.PLLQ = 7U;
    /* 和生成的168MHz配置保持同一个PLL，USB一直得到48MHz；这里只把AHB除以4。
     * Keep the production PLL and its continuous 48 MHz USB clock; divide AHB by four. */
    if (HAL_RCC_OscConfig(&oscillator) != HAL_OK)
        app_platform_fault(0x1101U);
    clocks.ClockType = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clocks.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    clocks.AHBCLKDivider = RCC_SYSCLK_DIV4;
    clocks.APB1CLKDivider = RCC_HCLK_DIV4;
    clocks.APB2CLKDivider = RCC_HCLK_DIV2;
    /* 使用较保守的Flash等待周期；HAL会同步更新SystemCoreClock与TIM6毫秒节拍。
     * Conservative Flash latency; HAL updates SystemCoreClock and the TIM6 timebase. */
    if (HAL_RCC_ClockConfig(&clocks, FLASH_LATENCY_5) != HAL_OK)
        app_platform_fault(0x1102U);
    s_stage = APP_STARTUP_CLOCK_42MHZ;
}

void app_startup_stm32_prepare(void)
{
    uint32_t last_refresh;
    app_startup_stm32_gpio_once();
    clock_42mhz();
    app_usb_power_early_init();
    s_stage = APP_STARTUP_WAIT_POWER;
    last_refresh = HAL_GetTick();
    for (;;)
    {
        uint32_t now;
        app_usb_power_poll();
        /* commit会在短临界区再检查许可；检查后撤权由电源模块执行不返回的安全关机。
         * Commit rechecks atomically; subsequent revocation is a non-returning shutdown. */
        if (app_usb_power_ready_to_run() && app_usb_power_commit_runtime())
            break;
        now = HAL_GetTick();
        if ((uint32_t)(now - last_refresh) >= 250U)
        {
            /* 仅这个低负载等待阶段在节拍和策略轮询有进展时喂狗；RTOS仍由健康监督喂狗。
             * Feed only while this low-load startup wait progresses; runtime retains health supervision. */
            app_platform_watchdog_refresh();
            last_refresh = now;
        }
        __DSB();
        __WFI(); /* 等USB或TIM6中断，数据线缺失不会让CPU持续满负荷空转。 / Sleep between USB or tick events. */
    }
    app_platform_watchdog_refresh(); /* 给后续LSE与完整外设初始化一个新的启动预算。 / Renew the boot budget before LSE/full initialization. */
    s_stage = APP_STARTUP_POWER_COMMITTED;
}

void app_startup_stm32_clock_ready(void)
{
    /* 原SystemClock_Config必须保留同一PLL；若CubeMX未来改变它，停止而非默默继续。
     * Reject an unexpected production clock instead of silently assuming the original PLL. */
    if (SystemCoreClock != 168000000U || HAL_RCC_GetPCLK1Freq() != 42000000U || HAL_RCC_GetPCLK2Freq() != 84000000U)
        app_platform_fault(0x1103U);
    app_usb_power_poll();
    s_stage = APP_STARTUP_CLOCK_FULL;
}

void app_startup_stm32_peripherals_ready(void)
{
    /* TIM4的MSP会把背光脚切到AF；在UI明确启动0%PWM前，重新保持GPIO强低。
     * TIM4 MSP selects AF; retain a driven-low GPIO until UI explicitly starts zero-duty PWM. */
    low_outputs(LCD_BL_GPIO_Port, LCD_BL_Pin);
    app_usb_power_poll();
    s_stage = APP_STARTUP_PERIPHERALS_READY;
}

uint32_t app_platform_startup_stage(void)
{
    return s_stage;
}
