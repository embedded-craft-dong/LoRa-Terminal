/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Platform/STM32/ScreenDriver/Inc/screen_bus.h
 * ZH: 屏幕硬件总线。片选、数据命令线和8/16位切换必须按传输顺序控制；DMA完成不等于线已空闲。
 * EN: Screen hardware bus.
 * 上下文 / Context: 此层连接HAL/寄存器；任务函数与中断回调上下文不同。 / This layer connects HAL/registers; task functions and ISR callbacks differ.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef SCREEN_BUS_H
#define SCREEN_BUS_H
#include "stm32f4xx_hal.h"
#include "screen_config.h"
#include "stm32f4xx_hal_spi.h"
#include "stm32f4xx_hal_i2c.h"

typedef struct {
    GPIO_TypeDef *port;
    uint16_t pin;
    GPIO_PinState active; /* CS/RST: RESET；DC/LED: SET */
} ScreenPin;
typedef struct {
    SPI_HandleTypeDef *spi;
    I2C_HandleTypeDef *i2c;
    ScreenPin cs, dc, lcd_reset, backlight, touch_reset;
    uint32_t write_prescaler, read_prescaler;
    uint8_t touch_address; /* 未移位的7位地址 */
} ScreenPort;
/* 首次 Init 前绑定；句柄生命周期覆盖整个运行期。
 * SPI 必须独占：8bit、Mode0、MSB、软件NSS、2lines、DMA_NORMAL。
 * GPIO/外设/中断由应用或默认 screen_board.c 配置。
 * 主循环/单任务调用，禁止ISR、关中断、暂停tick环境。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线中的辅助函数 ScreenBus_Bind；具体数据流见下面的调用和返回分支。
 * EN: Helper ScreenBus_Bind in Screen hardware bus; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef ScreenBus_Bind(const ScreenPort *port);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线：初始化（ScreenBus_Init）。
 * EN: Screen hardware bus: initialize (ScreenBus_Init).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef ScreenBus_Init(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线中的辅助函数 ScreenBus_CanCall；具体数据流见下面的调用和返回分支。
 * EN: Helper ScreenBus_CanCall in Screen hardware bus; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint8_t ScreenBus_CanCall(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线中的辅助函数 ScreenBus_Select；具体数据流见下面的调用和返回分支。
 * EN: Helper ScreenBus_Select in Screen hardware bus; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void ScreenBus_Select(uint8_t selected);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线中的辅助函数 ScreenBus_DataMode；具体数据流见下面的调用和返回分支。
 * EN: Helper ScreenBus_DataMode in Screen hardware bus; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void ScreenBus_DataMode(uint8_t data);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线中的辅助函数 ScreenBus_Backlight；具体数据流见下面的调用和返回分支。
 * EN: Helper ScreenBus_Backlight in Screen hardware bus; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void ScreenBus_Backlight(uint8_t on);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线中的辅助函数 ScreenBus_LCDReset；具体数据流见下面的调用和返回分支。
 * EN: Helper ScreenBus_LCDReset in Screen hardware bus; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void ScreenBus_LCDReset(uint8_t asserted);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线中的辅助函数 ScreenBus_TouchReset；具体数据流见下面的调用和返回分支。
 * EN: Helper ScreenBus_TouchReset in Screen hardware bus; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void ScreenBus_TouchReset(uint8_t asserted);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线：写入（ScreenBus_SetWritePrescaler）。
 * EN: Screen hardware bus: write (ScreenBus_SetWritePrescaler).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef ScreenBus_SetWritePrescaler(uint32_t divider);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线：写入（ScreenBus_WriteHz）。
 * EN: Screen hardware bus: write (ScreenBus_WriteHz).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint32_t ScreenBus_WriteHz(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线：写入（ScreenBus_WritePrescaler）。
 * EN: Screen hardware bus: write (ScreenBus_WritePrescaler).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint32_t ScreenBus_WritePrescaler(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线：读取（ScreenBus_ReadBegin）。
 * EN: Screen hardware bus: read (ScreenBus_ReadBegin).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef ScreenBus_ReadBegin(void); /* CS高时切低速8bit，整个读事务前调用 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线：读取（ScreenBus_ReadEnd）。
 * EN: Screen hardware bus: read (ScreenBus_ReadEnd).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void ScreenBus_ReadEnd(void); /* CS高时恢复写速度 */
/* <=1024字节同步DMA；读事务由LCD层用ReadBegin/ReadEnd包围，在CS高时变速。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线中的辅助函数 ScreenBus_SPI；具体数据流见下面的调用和返回分支。
 * EN: Helper ScreenBus_SPI in Screen hardware bus; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef ScreenBus_SPI(const uint8_t *tx,uint8_t *rx,uint16_t size);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线中的辅助函数 ScreenBus_I2C；具体数据流见下面的调用和返回分支。
 * EN: Helper ScreenBus_I2C in Screen hardware bus; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef ScreenBus_I2C(uint8_t reg,uint8_t *data,uint16_t size,uint8_t read);
/* 半字对齐、SRAM/内部Flash可读；禁止CCM。
 * repeat=1固定地址重复发送一个颜色，否则零拷贝发送整个数组。
 * 16bit SPI+半字DMA，原生RGB565不用交换字节。
 * Start返回OK表示已接收；源在Poll结束/Abort返回前不可修改或释放。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线：读取（ScreenBus_DMACanRead）。
 * EN: Screen hardware bus: read (ScreenBus_DMACanRead).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint8_t ScreenBus_DMACanRead(const void *data,uint32_t bytes);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线：启动/初始化（ScreenBus_PixelsStart）。
 * EN: Screen hardware bus: start/initialize (ScreenBus_PixelsStart).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef ScreenBus_PixelsStart(const uint16_t *pixels,uint32_t count,uint8_t repeat);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线：轮询推进（ScreenBus_PixelsPoll）。
 * EN: Screen hardware bus: poll/advance (ScreenBus_PixelsPoll).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef ScreenBus_PixelsPoll(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线中的辅助函数 ScreenBus_PixelsAbort；具体数据流见下面的调用和返回分支。
 * EN: Helper ScreenBus_PixelsAbort in Screen hardware bus; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
HAL_StatusTypeDef ScreenBus_PixelsAbort(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线：判断忙状态（ScreenBus_PixelsBusy）。
 * EN: Screen hardware bus: check busy state (ScreenBus_PixelsBusy).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint8_t ScreenBus_PixelsBusy(void);
#endif
