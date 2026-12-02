#include "app_console_port.h"
#include "app_platform.h"
#include "app_usb_power_stm32.h"
#include "main.h"
#include "app_board_config.h" /* 背光句柄来自现有板级映射。 / Use the existing backlight timer binding. */
#include "ili9341_dma.h" /* 复用屏幕只读统计与总线写频率接口。 / Reuse read-only LCD statistics and write frequency. */
#include <stdio.h>

/* 使用调用者现有回复缓冲；不增加全局RAM、不重新初始化USB、不改变供电许可。
 * Reuse the caller's buffer; never initialize USB or change power permission here. */
bool app_console_port_power_diag(char *output, uint16_t capacity)
{
    app_usb_power_snapshot_t power; /* 同一短临界区取得USB策略标量。 / Coherent USB policy snapshot. */
    uint32_t display_stage, display_error;
    int length;
    if (output == NULL || capacity == 0U) /* 无有效存储空间时不能写入。 / Reject absent storage. */
        return false;
    output[0] = '\0'; /* 失败时不得留下上条命令的回复。 / Clear stale response before formatting. */
    app_usb_power_snapshot(&power);
    app_platform_display_diagnostics(&display_stage, &display_error);
    length = snprintf(output, capacity,
                      "OK POWER_DIAG CPU=%lu BOOT=%lu DISPLAY=%lu ERROR=%lu USB=%u VBUS=%u PGOOD=%u "
                      "GRANT=%u COMMIT=%u GUARD=%u CLASS=%u RESET=%lu SUSPEND=%lu REASON=%lu\r\n",
                      (unsigned long)SystemCoreClock, (unsigned long)app_platform_startup_stage(),
                      (unsigned long)display_stage, (unsigned long)display_error,
                      (unsigned)power.usb_state, (unsigned)power.vbus, (unsigned)power.input_good,
                      (unsigned)power.granted, (unsigned)power.committed, (unsigned)power.usb_guard,
                      (unsigned)power.class_ready, (unsigned long)power.resets,
                      (unsigned long)power.suspends, (unsigned long)power.fault_reason);
    if (length < 0 || (unsigned)length >= capacity) /* 拒绝截断诊断，避免半截数字误导排查。 / Reject truncated diagnostics. */
    {
        output[0] = '\0';
        return false;
    }
    return true; /* 仅报告当前软件状态；电压仍须用万用表测量。 / Software state is not a voltage measurement. */
}

/* 按当前PD12/TIM4 CH1接线读取配置占空比；不读取用户设置，不测量亮度或电压。
 * Read configured duty for PD12/TIM4 CH1, not the requested setting or measured light/voltage. */
static int display_backlight_percent(void)
{
    uint32_t mode, period, compare; /* TIM4为16位，后面的100倍乘积不会溢出。 / TIM4 is 16-bit; duty arithmetic fits uint32. */
    TIM_TypeDef *timer = APP_BOARD_BACKLIGHT_TIMER.Instance;
    if ((RCC->AHB1ENR & RCC_AHB1ENR_GPIODEN) == 0U || LCD_BL_GPIO_Port != GPIOD || LCD_BL_Pin != GPIO_PIN_12)
        return -1; /* 本诊断只解释已知板级引脚，异常映射不猜数值。 / Unknown pin mapping or clock state. */
    mode = (LCD_BL_GPIO_Port->MODER >> 24U) & 3U;
    if (mode == 1U && (LCD_BL_GPIO_Port->OTYPER & LCD_BL_Pin) == 0U)
        return (LCD_BL_GPIO_Port->ODR & LCD_BL_Pin) != 0U ? 100 : 0; /* 推挽GPIO的高/低配置，覆盖启动和强制熄灭。 / Driven GPIO high/low. */
    if (mode != 2U || (LCD_BL_GPIO_Port->OTYPER & LCD_BL_Pin) != 0U ||
        ((LCD_BL_GPIO_Port->AFR[1] >> 16U) & 15U) != GPIO_AF2_TIM4 ||
        timer != TIM4 || APP_BOARD_BACKLIGHT_CHANNEL != TIM_CHANNEL_1 ||
        (RCC->APB1ENR & RCC_APB1ENR_TIM4EN) == 0U)
        return -1; /* 高阻、错误复用或未开时钟都不解释为PWM。 / No valid PWM pin/timer connection. */
    if ((timer->CR1 & TIM_CR1_CEN) == 0U || (timer->CR1 & (TIM_CR1_DIR | TIM_CR1_CMS | TIM_CR1_OPM)) != 0U ||
        (timer->CCER & (TIM_CCER_CC1E | TIM_CCER_CC1P)) != TIM_CCER_CC1E ||
        (timer->CCMR1 & (TIM_CCMR1_CC1S | TIM_CCMR1_OC1M)) != TIM_OCMODE_PWM1)
        return -1; /* 只支持运行中的向上计数、PWM1、高有效输出；停止后CCR可能残留。 / Require running up-counting active-high PWM1. */
    period = (timer->ARR & 0xFFFFU) + 1U;
    compare = timer->CCR1 & 0xFFFFU;
    return compare >= period ? 100 : (int)(compare * 100U / period); /* 读取CCR配置，预装载值最迟下个更新周期生效。 / Preload takes effect at the next update. */
}

#if defined(APP_DISPLAY_MAX_TEST) && APP_DISPLAY_MAX_TEST
#define DISPLAY_DIAG_PROFILE "DISPLAY_MAX"
#elif defined(APP_DISPLAY_REFRESH_TEST) && APP_DISPLAY_REFRESH_TEST
#define DISPLAY_DIAG_PROFILE "DISPLAY_REFRESH"
#elif defined(APP_POWER_RECOVERY_TEST) && APP_POWER_RECOVERY_TEST
#define DISPLAY_DIAG_PROFILE "POWER_RECOVERY"
#else
#define DISPLAY_DIAG_PROFILE "DEFAULT"
#endif

/* 与LCD_Task同在UI任务内取样，没有ISR在此时改写统计；不用新增全局缓存。
 * Called by the UI owner like LCD_Task; no concurrent statistics writer or extra global buffer. */
bool app_console_port_display_diag(char *output, uint16_t capacity)
{
    LCD_Statistics stats; /* 驱动的累计矩形传输数据，包括初始化填屏。 / Cumulative rectangles, including startup fill. */
    uint32_t write_hz; /* 配置的写时钟，不是示波器测量，也不表示当前正在发送。 / Configured rate, not a measurement. */
    char backlight[4]; /* 最多100加终止符；未知状态用NA，不伪报0%。 / Up to 100 plus NUL, or NA for unknown. */
    int length, percent;
    if (output == NULL || capacity == 0U) /* 无存储空间时不触碰输出。 / Do not write without storage. */
        return false;
    output[0] = '\0'; /* 失败不保留上一次查询的回复。 / Clear stale replies on failure. */
    LCD_GetStatistics(&stats); /* 只复制，不清零计数；32位累计值允许自然回绕。 / Copy without reset; counters wrap at 32 bits. */
    write_hz = ScreenBus_WriteHz(); /* 按绑定SPI的PCLK和写分频计算，未绑定返回0。 / Bound SPI clock/divider; zero when unbound. */
    percent = display_backlight_percent();
    if (percent < 0)
        (void)snprintf(backlight, sizeof(backlight), "NA");
    else
        (void)snprintf(backlight, sizeof(backlight), "%u", (unsigned)percent);
    length = snprintf(output, capacity,
                      "OK DISPLAY_DIAG SPI_HZ=%lu TRANSFERS=%lu PIXELS=%lu ERRORS=%lu "
                      "TOTAL_MS=%lu LAST_MS=%lu MAX_MS=%lu BL_PERCENT=%s PROFILE=%s\r\n",
                      (unsigned long)write_hz, (unsigned long)stats.transfers,
                      (unsigned long)stats.pixels, (unsigned long)stats.errors,
                      (unsigned long)stats.total_ms, (unsigned long)stats.last_ms,
                      (unsigned long)stats.max_ms, backlight, DISPLAY_DIAG_PROFILE); /* Profile只识别档位；分块耗时不是帧周期。 / Profile is not a unique build identity; timings are per rectangle. */
    if (length < 0 || (unsigned)length >= capacity) /* 不向上层交付截断的数字。 / Never publish truncated fields. */
    {
        output[0] = '\0';
        return false;
    }
    return true;
}
