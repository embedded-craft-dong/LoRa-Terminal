/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Platform/STM32/ScreenDriver/Src/ft6336_dma.c
 * ZH: FT6336触摸控制器驱动。读触点寄存器后再按屏幕方向映射坐标，原始坐标与UI坐标不要混用。
 * EN: FT6336 touch-controller driver.
 * 上下文 / Context: 此层连接HAL/寄存器；任务函数与中断回调上下文不同。 / This layer connects HAL/registers; task functions and ISR callbacks differ.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "screen_delay.h"
#include "ft6336_dma.h"
#include "ili9341_dma.h"
#include <string.h>
#include "app_console_port.h"
#include "app_i2c_stm32.h"
#include <stdio.h>
static uint8_t touch_ready;
static uint32_t s_touch_init_attempts, s_touch_init_stage;
static uint32_t s_touch_reads; /* 实际触点I2C读取次数；用于核验安静录音是否仍在轮询总线。 */
static TouchID s_touch_init_id;
#define TRY(call) do { HAL_StatusTypeDef s_=(call); if(s_!=HAL_OK) return s_; } while(0)

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: FT6336触摸控制器驱动：读取（Touch_ReadID）。
 * EN: FT6336 touch-controller driver: read (Touch_ReadID).
 * 参数 / Parameters: TouchID *id
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: ScreenBus_CanCall, memset, TRY, ScreenBus_I2C
 */
HAL_StatusTypeDef Touch_ReadID(TouchID *id)
{
    uint8_t pair[2];
    if(!id || !ScreenBus_CanCall()) return HAL_ERROR;
    memset(id,0,sizeof(*id));
    TRY(ScreenBus_I2C(0xA8,&id->vendor,1,1));
    TRY(ScreenBus_I2C(0xA3,&id->chip_high,1,1));
    TRY(ScreenBus_I2C(0x9F,pair,2,1));
    id->chip_mid=pair[0];id->chip_low=pair[1];return HAL_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: FT6336触摸控制器驱动：初始化（Touch_Init）。
 * EN: FT6336 touch-controller driver: initialize (Touch_Init).
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: ScreenBus_CanCall, TRY, ScreenBus_Init, ScreenBus_TouchReset, screen_delay_ms, Touch_ReadID, ScreenBus_I2C
 */
HAL_StatusTypeDef Touch_Init(void)
{
    TouchID id; uint8_t zero=0;
    ++s_touch_init_attempts; s_touch_init_stage=1U; memset(&s_touch_init_id,0,sizeof(s_touch_init_id));
    if(!ScreenBus_CanCall()) return HAL_ERROR;
    touch_ready=0;
    s_touch_init_stage=2U; TRY(ScreenBus_Init());
    ScreenBus_TouchReset(1);screen_delay_ms(20);
    ScreenBus_TouchReset(0);screen_delay_ms(500);
    s_touch_init_stage=3U; TRY(Touch_ReadID(&id));
    s_touch_init_id=id; s_touch_init_stage=4U;
    /* 与随屏示例一致的 FT6336 / G / U 标识；拒绝把总线浮空当成正常设备。 */
    if(id.vendor!=0x11 || id.chip_high!=0x64 || id.chip_mid!=0x26 || id.chip_low>2) return HAL_ERROR;
    s_touch_init_stage=5U; TRY(ScreenBus_I2C(0x00,&zero,1,0)); /* 正常工作模式 */
    s_touch_init_stage=6U; TRY(ScreenBus_I2C(0xA4,&zero,1,0)); /* 查询模式，不依赖 INT 脉冲 */
    s_touch_init_stage=7U; touch_ready=1;return HAL_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: FT6336触摸控制器驱动：读取（Touch_Read）。
 * EN: FT6336 touch-controller driver: read (Touch_Read).
 * 参数 / Parameters: TouchState *state
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: memset, ScreenBus_CanCall, TRY, ScreenBus_I2C, LCD_Rotation
 */
HAL_StatusTypeDef Touch_Read(TouchState *state)
{
    uint8_t data[13],count,i,rotation;
    TouchState next={0};
    if(!state) return HAL_ERROR;
    memset(state,0,sizeof(*state)); /* 失败时不沿用上一帧坐标 */
    if(!touch_ready || !ScreenBus_CanCall()) return HAL_ERROR;
    ++s_touch_reads; /* 统计尝试次数，失败读取也会产生电气活动。 */
    TRY(ScreenBus_I2C(0x02,data,sizeof(data),1));
    count=data[0]&0x0F;
    if(count>2) return HAL_ERROR;
    rotation=LCD_Rotation();
    for(i=0;i<count;++i) {
        const uint8_t *p=&data[1+6*i];
        uint16_t x=(uint16_t)(((p[0]&0x0F)<<8)|p[1]);
        uint16_t y=(uint16_t)(((p[2]&0x0F)<<8)|p[3]);
        uint8_t event=p[0]>>6, id=p[2]>>4;
        TouchPoint *point;
        if(event==1) continue; /* UP 记录不是按下的点 */
        if(event==3 || id==15 || x>=240 || y>=320) return HAL_ERROR;
        if(next.count && next.point[0].id==id) return HAL_ERROR;
        point=&next.point[next.count++];
        point->raw_x=x;point->raw_y=y;point->id=id;point->event=event;
        switch(rotation) {
        case 0:point->x=x;point->y=y;break;
        case 1:point->x=y;point->y=239U-x;break;
        case 2:point->x=239U-x;point->y=319U-y;break;
        default:point->x=319U-y;point->y=x;break;
        }
    }
    *state=next;return HAL_OK;
}

/* Cached identification and failed init step; this command does not reset the touch controller. */
bool app_console_port_touch_diag(char *output,uint16_t capacity)
{
    uint32_t mask,attempts,stage,reads,bus[6];TouchID id;uint8_t ready;int n;
    if(!output || !capacity) return false;
    mask=__get_PRIMASK();__disable_irq();attempts=s_touch_init_attempts;stage=s_touch_init_stage;
    id=s_touch_init_id;ready=touch_ready;reads=s_touch_reads;__set_PRIMASK(mask);
    app_i2c_touch_evidence(bus);
    n=snprintf(output,capacity,"OK TOUCH_DIAG ATTEMPTS=%lu STAGE=%lu READY=%u ID=%02X:%02X:%02X:%02X FAIL=%lu IO=%lu HAL=%08lX REG=%02lX LINES=%lu CLEAR=%lu READS=%lu\r\n",
        (unsigned long)attempts,(unsigned long)stage,(unsigned)ready,
        (unsigned)id.vendor,(unsigned)id.chip_high,(unsigned)id.chip_mid,(unsigned)id.chip_low,
        (unsigned long)bus[0],(unsigned long)bus[1],(unsigned long)bus[2],(unsigned long)bus[3],(unsigned long)bus[4],(unsigned long)bus[5],(unsigned long)reads);
    return n>=0 && n<capacity;
}
