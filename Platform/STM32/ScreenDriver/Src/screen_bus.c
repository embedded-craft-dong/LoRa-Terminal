/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Platform/STM32/ScreenDriver/Src/screen_bus.c
 * ZH: 屏幕硬件总线。片选、数据命令线和8/16位切换必须按传输顺序控制；DMA完成不等于线已空闲。
 * EN: Screen hardware bus.
 * 上下文 / Context: 此层连接HAL/寄存器；任务函数与中断回调上下文不同。 / This layer connects HAL/registers; task functions and ISR callbacks differ.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "screen_delay.h"
#include "app_i2c_stm32.h"
#include "screen_bus.h"
#include <string.h>
static ScreenPort port;
static uint8_t initialized;
static uint8_t selected;
static void spi_speed(uint32_t prescaler);
static uint8_t tx_buffer[1024],rx_buffer[1024];
static struct {const uint16_t *source;uint32_t remaining,started,timeout;uint8_t busy,repeat;} stream;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线中的辅助函数 ScreenBus_CanCall；具体数据流见下面的调用和返回分支。
 * EN: Helper ScreenBus_CanCall in Screen hardware bus; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint8_t
 * 阅读下游调用 / Follow calls: __get_IPSR, __get_PRIMASK, __get_BASEPRI, __get_FAULTMASK
 */
uint8_t ScreenBus_CanCall(void)
{return __get_IPSR()==0U && __get_PRIMASK()==0U && __get_BASEPRI()==0U && __get_FAULTMASK()==0U;}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线：写入（pin_write）。
 * EN: Screen hardware bus: write (pin_write).
 * 参数 / Parameters: ScreenPin pin,uint8_t on
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: HAL_GPIO_WritePin
 */
static void pin_write(ScreenPin pin,uint8_t on)
{if(pin.port && pin.pin) HAL_GPIO_WritePin(pin.port,pin.pin,on?pin.active:(pin.active==GPIO_PIN_SET?GPIO_PIN_RESET:GPIO_PIN_SET));}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线中的辅助函数 ScreenBus_Select；具体数据流见下面的调用和返回分支。
 * EN: Helper ScreenBus_Select in Screen hardware bus; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t on
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: __HAL_SPI_ENABLE, pin_write
 */
void ScreenBus_Select(uint8_t on)
{
    /* 改变SPE会影响SCK空闲状态。先使能SPI建立稳定时钟，再拉低CS。 */
    if(on && port.spi) __HAL_SPI_ENABLE(port.spi);
    pin_write(port.cs,on);selected=on;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线中的辅助函数 ScreenBus_DataMode；具体数据流见下面的调用和返回分支。
 * EN: Helper ScreenBus_DataMode in Screen hardware bus; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t on
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: pin_write
 */
void ScreenBus_DataMode(uint8_t on) {pin_write(port.dc,on);}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线中的辅助函数 ScreenBus_Backlight；具体数据流见下面的调用和返回分支。
 * EN: Helper ScreenBus_Backlight in Screen hardware bus; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t on
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: pin_write
 */
void ScreenBus_Backlight(uint8_t on) {pin_write(port.backlight,on);}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线中的辅助函数 ScreenBus_LCDReset；具体数据流见下面的调用和返回分支。
 * EN: Helper ScreenBus_LCDReset in Screen hardware bus; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t on
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: pin_write
 */
void ScreenBus_LCDReset(uint8_t on) {pin_write(port.lcd_reset,on);}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线中的辅助函数 ScreenBus_TouchReset；具体数据流见下面的调用和返回分支。
 * EN: Helper ScreenBus_TouchReset in Screen hardware bus; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t on
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: pin_write
 */
void ScreenBus_TouchReset(uint8_t on) {pin_write(port.touch_reset,on);}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线中的辅助函数 ScreenBus_Bind；具体数据流见下面的调用和返回分支。
 * EN: Helper ScreenBus_Bind in Screen hardware bus; see calls and return branches for its data flow.
 * 参数 / Parameters: const ScreenPort *p
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: IS_SPI_BAUDRATE_PRESCALER
 */
HAL_StatusTypeDef ScreenBus_Bind(const ScreenPort *p)
{
    if(initialized || stream.busy) return HAL_BUSY;
    if(!p || !p->spi || !p->i2c || !p->cs.port || !p->dc.port || !p->lcd_reset.port ||
       !p->touch_reset.port || !IS_SPI_BAUDRATE_PRESCALER(p->write_prescaler) ||
       !IS_SPI_BAUDRATE_PRESCALER(p->read_prescaler) || p->touch_address>127) return HAL_ERROR;
    port=*p;return HAL_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线：初始化（ScreenBus_Init）。
 * EN: Screen hardware bus: initialize (ScreenBus_Init).
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: ScreenBus_CanCall, ScreenBoard_Init, ScreenBus_Select, spi_speed
 */
HAL_StatusTypeDef ScreenBus_Init(void)
{
    SPI_HandleTypeDef *s;
    if(!ScreenBus_CanCall()) return HAL_ERROR;
    if(initialized) return HAL_OK;
#if SCREEN_USE_DEFAULT_BOARD
    if(!port.spi) {extern HAL_StatusTypeDef ScreenBoard_Init(void);if(ScreenBoard_Init()!=HAL_OK) return HAL_ERROR;}
#endif
    s=port.spi;
    if(!s || !port.i2c || !s->hdmatx || !s->hdmarx || !port.i2c->hdmatx || !port.i2c->hdmarx) return HAL_ERROR;
    if(s->State!=HAL_SPI_STATE_READY ||
       s->Init.Mode!=SPI_MODE_MASTER || s->Init.Direction!=SPI_DIRECTION_2LINES ||
       s->Init.DataSize!=SPI_DATASIZE_8BIT || s->Init.FirstBit!=SPI_FIRSTBIT_MSB ||
       s->Init.CLKPolarity!=SPI_POLARITY_LOW || s->Init.CLKPhase!=SPI_PHASE_1EDGE ||
       s->Init.NSS!=SPI_NSS_SOFT || s->Init.CRCCalculation!=SPI_CRCCALCULATION_DISABLE ||
       s->hdmatx->Init.Mode!=DMA_NORMAL || s->hdmarx->Init.Mode!=DMA_NORMAL ||
       port.i2c->hdmatx->Init.Mode!=DMA_NORMAL || port.i2c->hdmarx->Init.Mode!=DMA_NORMAL) return HAL_ERROR;
    initialized=1;ScreenBus_Select(0);spi_speed(port.write_prescaler);return HAL_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线中的辅助函数 spi_speed；具体数据流见下面的调用和返回分支。
 * EN: Helper spi_speed in Screen hardware bus; see calls and return branches for its data flow.
 * 参数 / Parameters: uint32_t prescaler
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: __HAL_SPI_DISABLE, MODIFY_REG
 */
static void spi_speed(uint32_t prescaler)
{
    if(port.spi->Init.BaudRatePrescaler==prescaler) return;
    __HAL_SPI_DISABLE(port.spi);
    MODIFY_REG(port.spi->Instance->CR1,SPI_CR1_BR,prescaler);
    port.spi->Init.BaudRatePrescaler=prescaler;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线：写入（ScreenBus_WritePrescaler）。
 * EN: Screen hardware bus: write (ScreenBus_WritePrescaler).
 * 返回类型 / Return type: uint32_t
 */
uint32_t ScreenBus_WritePrescaler(void) {return port.write_prescaler;}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线：写入（ScreenBus_WriteHz）。
 * EN: Screen hardware bus: write (ScreenBus_WriteHz).
 * 返回类型 / Return type: uint32_t
 * 阅读下游调用 / Follow calls: HAL_RCC_GetPCLK2Freq, HAL_RCC_GetPCLK1Freq
 */
uint32_t ScreenBus_WriteHz(void)
{
    uint32_t clock;
    if(!port.spi) return 0;
    clock=port.spi->Instance==SPI1?HAL_RCC_GetPCLK2Freq():HAL_RCC_GetPCLK1Freq();
    return clock/(2U<<((port.write_prescaler&SPI_CR1_BR)>>3));
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线：写入（ScreenBus_SetWritePrescaler）。
 * EN: Screen hardware bus: write (ScreenBus_SetWritePrescaler).
 * 参数 / Parameters: uint32_t divider
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: ScreenBus_CanCall, IS_SPI_BAUDRATE_PRESCALER, HAL_SPI_GetState, spi_speed
 */
HAL_StatusTypeDef ScreenBus_SetWritePrescaler(uint32_t divider)
{
    if(!initialized || !ScreenBus_CanCall() || !IS_SPI_BAUDRATE_PRESCALER(divider)) return HAL_ERROR;
    if(selected || stream.busy || HAL_SPI_GetState(port.spi)!=HAL_SPI_STATE_READY) return HAL_BUSY;
    port.write_prescaler=divider;spi_speed(divider);return HAL_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线：读取（ScreenBus_ReadBegin）。
 * EN: Screen hardware bus: read (ScreenBus_ReadBegin).
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: ScreenBus_CanCall, HAL_SPI_GetState, spi_speed
 */
HAL_StatusTypeDef ScreenBus_ReadBegin(void)
{
    if(!initialized || !ScreenBus_CanCall()) return HAL_ERROR;
    if(selected || stream.busy || HAL_SPI_GetState(port.spi)!=HAL_SPI_STATE_READY) return HAL_BUSY;
    spi_speed(port.read_prescaler);return HAL_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线：读取（ScreenBus_ReadEnd）。
 * EN: Screen hardware bus: read (ScreenBus_ReadEnd).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: spi_speed
 */
void ScreenBus_ReadEnd(void)
{if(!selected && !stream.busy) spi_speed(port.write_prescaler);}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线：读取（ScreenBus_DMACanRead）。
 * EN: Screen hardware bus: read (ScreenBus_DMACanRead).
 * 参数 / Parameters: const void *data,uint32_t bytes
 * 返回类型 / Return type: uint8_t
 */
uint8_t ScreenBus_DMACanRead(const void *data,uint32_t bytes)
{
    uintptr_t a=(uintptr_t)data;
    if(!bytes || (a&1U)) return 0;
    /* DMA可读范围来自screen_config.h，必须与链接脚本一致。 */
    return (a>=SCREEN_DMA_SRAM_BEGIN && a<SCREEN_DMA_SRAM_END && bytes<=SCREEN_DMA_SRAM_END-a) ||
           (a>=SCREEN_DMA_FLASH_BEGIN && a<SCREEN_DMA_FLASH_END && bytes<=SCREEN_DMA_FLASH_END-a);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线：格式化（spi_format）。
 * EN: Screen hardware bus: format (spi_format).
 * 参数 / Parameters: uint8_t halfword,uint8_t repeat
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: __HAL_SPI_DISABLE, MODIFY_REG, HAL_DMA_Init
 */
static HAL_StatusTypeDef spi_format(uint8_t halfword,uint8_t repeat)
{
    DMA_HandleTypeDef *d=port.spi->hdmatx;
    if(!halfword && !repeat && port.spi->Init.DataSize==SPI_DATASIZE_8BIT &&
       d->Init.MemInc==DMA_MINC_ENABLE && d->Init.PeriphDataAlignment==DMA_PDATAALIGN_BYTE &&
       d->Init.MemDataAlignment==DMA_MDATAALIGN_BYTE) return HAL_OK;
    __HAL_SPI_DISABLE(port.spi);
    port.spi->Init.DataSize=halfword?SPI_DATASIZE_16BIT:SPI_DATASIZE_8BIT;
    MODIFY_REG(port.spi->Instance->CR1,SPI_CR1_DFF|SPI_CR1_BR,port.spi->Init.DataSize|port.write_prescaler);
    port.spi->Init.BaudRatePrescaler=port.write_prescaler;
    d->Init.MemInc=repeat?DMA_MINC_DISABLE:DMA_MINC_ENABLE;
    d->Init.PeriphDataAlignment=halfword?DMA_PDATAALIGN_HALFWORD:DMA_PDATAALIGN_BYTE;
    d->Init.MemDataAlignment=halfword?DMA_MDATAALIGN_HALFWORD:DMA_MDATAALIGN_BYTE;
    return HAL_DMA_Init(d);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线中的辅助函数 ScreenBus_SPI；具体数据流见下面的调用和返回分支。
 * EN: Helper ScreenBus_SPI in Screen hardware bus; see calls and return branches for its data flow.
 * 参数 / Parameters: const uint8_t *tx,uint8_t *rx,uint16_t n
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: ScreenBus_CanCall, HAL_SPI_GetState, memcpy, memset, HAL_GetTick, HAL_SPI_TransmitReceive_DMA, HAL_SPI_Transmit_DMA, HAL_SPI_GetError, HAL_SPI_Abort
 */
HAL_StatusTypeDef ScreenBus_SPI(const uint8_t *tx,uint8_t *rx,uint16_t n)
{
    HAL_StatusTypeDef s;uint32_t start;
    if(!initialized || !ScreenBus_CanCall() || !n || n>sizeof(tx_buffer)) return HAL_ERROR;
    if(stream.busy || HAL_SPI_GetState(port.spi)!=HAL_SPI_STATE_READY) return HAL_BUSY;
    if(tx) memcpy(tx_buffer,tx,n);else memset(tx_buffer,0xFF,n);
    start=HAL_GetTick();
    s=rx?HAL_SPI_TransmitReceive_DMA(port.spi,tx_buffer,rx_buffer,n):HAL_SPI_Transmit_DMA(port.spi,tx_buffer,n);
    if(s==HAL_OK) {
        while(HAL_SPI_GetState(port.spi)!=HAL_SPI_STATE_READY) {
            if((uint32_t)(HAL_GetTick()-start)>=SCREEN_TIMEOUT_MARGIN_MS) {s=HAL_TIMEOUT;break;}
        }
        if(s==HAL_OK && HAL_SPI_GetError(port.spi)!=HAL_SPI_ERROR_NONE) s=HAL_ERROR;
    }
    if(s!=HAL_OK) HAL_SPI_Abort(port.spi);else if(rx) memcpy(rx,rx_buffer,n);
    return s;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线中的辅助函数 next_chunk；具体数据流见下面的调用和返回分支。
 * EN: Helper next_chunk in Screen hardware bus; see calls and return branches for its data flow.
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: ScreenBus_WriteHz, HAL_GetTick, HAL_SPI_Transmit_DMA
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
static HAL_StatusTypeDef next_chunk(void)
{
    HAL_StatusTypeDef s;uint32_t hz=ScreenBus_WriteHz();
    uint16_t n=stream.remaining>65535U?65535U:(uint16_t)stream.remaining;
    stream.started=HAL_GetTick();
    stream.timeout=(uint32_t)(((uint64_t)n*16000U+hz-1U)/hz)+SCREEN_TIMEOUT_MARGIN_MS;
    s=HAL_SPI_Transmit_DMA(port.spi,(uint8_t*)stream.source,n);
    if(s==HAL_OK) {stream.remaining-=n;if(!stream.repeat) stream.source+=n;}
    return s;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线：启动/初始化（ScreenBus_PixelsStart）。
 * EN: Screen hardware bus: start/initialize (ScreenBus_PixelsStart).
 * 参数 / Parameters: const uint16_t *pixels,uint32_t n,uint8_t repeat
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: ScreenBus_CanCall, ScreenBus_DMACanRead, HAL_SPI_GetState, spi_format, ScreenBus_Select, next_chunk, HAL_SPI_Abort
 */
HAL_StatusTypeDef ScreenBus_PixelsStart(const uint16_t *pixels,uint32_t n,uint8_t repeat)
{
    HAL_StatusTypeDef s;
    if(!initialized || !ScreenBus_CanCall() || !n || n>76800U || !ScreenBus_DMACanRead(pixels,repeat?2:n*2)) return HAL_ERROR;
    if(selected || stream.busy || HAL_SPI_GetState(port.spi)!=HAL_SPI_STATE_READY) return HAL_BUSY;
    s=spi_format(1,repeat);if(s!=HAL_OK) return s;
    ScreenBus_Select(1);
    stream.source=pixels;stream.remaining=n;stream.repeat=repeat;stream.busy=1;
    s=next_chunk();
    if(s!=HAL_OK) {ScreenBus_Select(0);HAL_SPI_Abort(port.spi);spi_format(0,0);stream.busy=0;}
    return s;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线：轮询推进（ScreenBus_PixelsPoll）。
 * EN: Screen hardware bus: poll/advance (ScreenBus_PixelsPoll).
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: ScreenBus_CanCall, HAL_SPI_GetState, HAL_GetTick, HAL_SPI_GetError, next_chunk, ScreenBus_Select, HAL_SPI_Abort, spi_format
 */
HAL_StatusTypeDef ScreenBus_PixelsPoll(void)
{
    HAL_StatusTypeDef s=HAL_OK,restore;
    if(!ScreenBus_CanCall()) return HAL_ERROR;
    if(!stream.busy) return HAL_OK;
    if(HAL_SPI_GetState(port.spi)!=HAL_SPI_STATE_READY) {
        if((uint32_t)(HAL_GetTick()-stream.started)<stream.timeout) return HAL_BUSY;
        s=HAL_TIMEOUT;
    } else if(HAL_SPI_GetError(port.spi)!=HAL_SPI_ERROR_NONE) s=HAL_ERROR;
    else if(stream.remaining) {s=next_chunk();if(s==HAL_OK) return HAL_BUSY;}
    ScreenBus_Select(0); /* 总线空闲后先释放CS，再切回8bit，避免额外时钟被从机采样 */
    if(s!=HAL_OK) HAL_SPI_Abort(port.spi);
    restore=spi_format(0,0);stream.busy=0;
    return s==HAL_OK?restore:s;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线：判断忙状态（ScreenBus_PixelsBusy）。
 * EN: Screen hardware bus: check busy state (ScreenBus_PixelsBusy).
 * 返回类型 / Return type: uint8_t
 */
uint8_t ScreenBus_PixelsBusy(void) {return stream.busy;}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线中的辅助函数 ScreenBus_PixelsAbort；具体数据流见下面的调用和返回分支。
 * EN: Helper ScreenBus_PixelsAbort in Screen hardware bus; see calls and return branches for its data flow.
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: ScreenBus_CanCall, ScreenBus_Select, HAL_SPI_Abort, spi_format
 */
HAL_StatusTypeDef ScreenBus_PixelsAbort(void)
{
    HAL_StatusTypeDef s,restore;
    if(!initialized || !ScreenBus_CanCall()) return HAL_ERROR;
    if(!stream.busy) return HAL_OK;
    ScreenBus_Select(0);
    s=HAL_SPI_Abort(port.spi);restore=spi_format(0,0);stream.busy=0;
    return s==HAL_OK?restore:s;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕硬件总线中的辅助函数 ScreenBus_I2C；具体数据流见下面的调用和返回分支。
 * EN: Helper ScreenBus_I2C in Screen hardware bus; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t reg,uint8_t *data,uint16_t n,uint8_t read
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: ScreenBus_CanCall, app_i2c_screen_transfer
 */
HAL_StatusTypeDef ScreenBus_I2C(uint8_t reg,uint8_t *data,uint16_t n,uint8_t read)
{
    if (!initialized || !ScreenBus_CanCall()) return HAL_ERROR;
    return app_i2c_screen_transfer(port.i2c,port.touch_address,reg,data,n,read);
}
