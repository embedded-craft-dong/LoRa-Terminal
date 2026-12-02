/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Platform/STM32/ScreenDriver/Inc/screen_config.h
 * ZH: 屏幕可移植配置。把引脚和HAL句柄集中配置，不散落在绘图逻辑中。
 * EN: Portable screen configuration.
 * 上下文 / Context: 此层连接HAL/寄存器；任务函数与中断回调上下文不同。 / This layer connects HAL/registers; task functions and ISR callbacks differ.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef SCREEN_CONFIG_H
#define SCREEN_CONFIG_H
/* 1=默认板卡；0=使用 CubeMX 初始化并通过 ScreenBus_Bind 绑定句柄。 */
#ifndef SCREEN_USE_DEFAULT_BOARD
#define SCREEN_USE_DEFAULT_BOARD 0
#endif
/* APB2=84MHz: /16=5.25MHz，/8=10.5MHz，/4=21MHz，/2=42MHz。
 * ILI9341 规格写周期>=100ns；高于10MHz属于超规格，不能保证量产。 */
/* 本次实板42MHz滚动色条经用户确认正常；这是超规格性能档。
 * 新板/长线/量产先降到 /16，再逐级验证。初始化始终先用 /16。 */
#define SCREEN_WRITE_PRESCALER SPI_BAUDRATEPRESCALER_2
#define SCREEN_INIT_PRESCALER  SPI_BAUDRATEPRESCALER_16
#define SCREEN_READ_PRESCALER  SPI_BAUDRATEPRESCALER_32
/* STM32F427: SRAM1/2/3共192KiB；CCM不是DMA可访问内存。移植时集中修改。 */
#define SCREEN_DMA_SRAM_BEGIN 0x20000000U
#define SCREEN_DMA_SRAM_END   0x20030000U
#define SCREEN_DMA_FLASH_BEGIN 0x08000000U
#define SCREEN_DMA_FLASH_END   0x08200000U
#define SCREEN_TIMEOUT_MARGIN_MS 100U
#define SCREEN_TOUCH_ADDRESS 0x38U
#define SCREEN_TOUCH_CLOCK_HZ 100000U
#define SCREEN_LVGL_BUFFER_PIXELS (320U * 24U)
#endif
