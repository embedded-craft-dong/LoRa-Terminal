/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_i2c.c
 * ZH: i2c 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for i2c.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_i2c.h"
#include "i2c.h"
#include "app_i2c_stm32.h"
#include "cmsis_os2.h"
#include <assert.h>
#include "app_console_port.h"
#include <stdio.h>
#include <string.h>
static I2C_TypeDef regs[2];
static DMA_HandleTypeDef dma[4];
I2C_HandleTypeDef hi2c1 = {&regs[0], &dma[0], &dma[1], 0, 0, 0};
I2C_HandleTypeDef hi2c2 = {&regs[1], &dma[2], &dma[3], 0, 0, 0};
static unsigned mutex_count, sem_count, mutexes[2], sems[2], abort_count, init_count;
static int mode, from_isr, mutex_busy;
static uint8_t *dma_address;
static uint8_t tx_copy[256];
/* Model physical pull-down separately from MCU open-drain output. */
GPIO_TypeDef test_gpio_b={0xF00U};
static unsigned gpio_mode=GPIO_MODE_AF_OD, gpio_reconfig, gpio_reads;
static unsigned scl_edges, stop_edges, release_after, delay_ticks, read_calls;
static int hold_sda,hold_scl;
static void reset_lines(int sda,int scl,unsigned release)
{
    hold_sda=sda;hold_scl=scl;release_after=release;
    scl_edges=stop_edges=delay_ticks=gpio_reconfig=0;
    test_gpio_b.ODR=0xF00U;
    regs[0].SR2=(sda||scl) ? I2C_FLAG_BUSY : 0U;
}
void HAL_GPIO_WritePin(GPIO_TypeDef *port,uint16_t pin,GPIO_PinState value)
{
    uint32_t old=port->ODR;
    assert(port==GPIOB);
    if(value==GPIO_PIN_SET) port->ODR|=pin;else port->ODR&=~pin;
    if(gpio_mode==GPIO_MODE_OUTPUT_OD && (pin&GPIO_PIN_8) && value==GPIO_PIN_SET && !(old&GPIO_PIN_8) && !hold_scl) {
        if(old&GPIO_PIN_9) {
            ++scl_edges;
            if(release_after && scl_edges>=release_after) hold_sda=0;
        } else ++stop_edges;
    }
    if(!hold_sda && !hold_scl && (port->ODR&0x300U)==0x300U) regs[0].SR2=0U;
}
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *port,uint16_t pin)
{
    assert(port==GPIOB);++gpio_reads;
    if((pin==GPIO_PIN_8 && hold_scl)||(pin==GPIO_PIN_9 && hold_sda)) return GPIO_PIN_RESET;
    return (port->ODR&pin) ? GPIO_PIN_SET : GPIO_PIN_RESET;
}
void HAL_GPIO_Init(GPIO_TypeDef *port,GPIO_InitTypeDef *pins)
{
    assert(port==GPIOB && pins->Pin==0x300U);
    assert(pins->Mode==GPIO_MODE_OUTPUT_OD || pins->Mode==GPIO_MODE_AF_OD);
    assert(mutexes[0]); /* Recovery never races an active shared-bus owner. */
    assert((regs[0].CR1&1U)==0U); /* Peripheral disabled before GPIO takeover. */
    gpio_mode=pins->Mode;++gpio_reconfig;
}
osStatus_t osDelay(uint32_t ticks)
{
    assert(ticks==1U);delay_ticks+=ticks;return osOK;
}
void HAL_I2C_MemRxCpltCallback(I2C_HandleTypeDef *);
void HAL_I2C_MemTxCpltCallback(I2C_HandleTypeDef *);
void HAL_I2C_ErrorCallback(I2C_HandleTypeDef *);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: i2c 主机测试替身/断言中的辅助函数 osMutexNew；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexNew in Host test fixtures and assertions for i2c; see calls and return branches for its data flow.
 * 参数 / Parameters: const osMutexAttr_t *a
 * 返回类型 / Return type: osMutexId_t
 * 阅读下游调用 / Follow calls: assert
 */
osMutexId_t osMutexNew(const osMutexAttr_t *a)
{
    assert(a->attr_bits == osMutexPrioInherit);
    return &mutexes[mutex_count++];
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: i2c 主机测试替身/断言中的辅助函数 osSemaphoreNew；具体数据流见下面的调用和返回分支。
 * EN: Helper osSemaphoreNew in Host test fixtures and assertions for i2c; see calls and return branches for its data flow.
 * 参数 / Parameters: uint32_t max, uint32_t initial, const void *a
 * 返回类型 / Return type: osSemaphoreId_t
 * 阅读下游调用 / Follow calls: assert
 */
osSemaphoreId_t osSemaphoreNew(uint32_t max, uint32_t initial, const void *a)
{
    (void)a;
    assert(max == 1 && initial == 0);
    return &sems[sem_count++];
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: i2c 主机测试替身/断言中的辅助函数 osMutexAcquire；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexAcquire in Host test fixtures and assertions for i2c; see calls and return branches for its data flow.
 * 参数 / Parameters: osMutexId_t m, uint32_t t
 * 返回类型 / Return type: osStatus_t
 * 阅读下游调用 / Follow calls: assert
 */
osStatus_t osMutexAcquire(osMutexId_t m, uint32_t t)
{
    (void)t;
    if (mutex_busy)
        return osErrorTimeout;
    assert(!*(unsigned *)m);
    *(unsigned *)m = 1;
    return osOK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: i2c 主机测试替身/断言中的辅助函数 osMutexRelease；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexRelease in Host test fixtures and assertions for i2c; see calls and return branches for its data flow.
 * 参数 / Parameters: osMutexId_t m
 * 返回类型 / Return type: osStatus_t
 * 阅读下游调用 / Follow calls: assert
 */
osStatus_t osMutexRelease(osMutexId_t m)
{
    assert(*(unsigned *)m);
    *(unsigned *)m = 0;
    return osOK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: i2c 主机测试替身/断言中的辅助函数 osSemaphoreAcquire；具体数据流见下面的调用和返回分支。
 * EN: Helper osSemaphoreAcquire in Host test fixtures and assertions for i2c; see calls and return branches for its data flow.
 * 参数 / Parameters: osSemaphoreId_t s, uint32_t t
 * 返回类型 / Return type: osStatus_t
 */
osStatus_t osSemaphoreAcquire(osSemaphoreId_t s, uint32_t t)
{
    (void)t;
    if (!*(unsigned *)s)
        return osErrorTimeout;
    --*(unsigned *)s;
    return osOK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: i2c 主机测试替身/断言中的辅助函数 osSemaphoreRelease；具体数据流见下面的调用和返回分支。
 * EN: Helper osSemaphoreRelease in Host test fixtures and assertions for i2c; see calls and return branches for its data flow.
 * 参数 / Parameters: osSemaphoreId_t s
 * 返回类型 / Return type: osStatus_t
 * 阅读下游调用 / Follow calls: assert
 */
osStatus_t osSemaphoreRelease(osSemaphoreId_t s)
{
    assert(*(unsigned *)s == 0);
    ++*(unsigned *)s;
    return osOK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: i2c 主机测试替身/断言：取得（osKernelGetState）。
 * EN: Host test fixtures and assertions for i2c: get (osKernelGetState).
 * 返回类型 / Return type: osKernelState_t
 */
osKernelState_t osKernelGetState(void)
{
    return osKernelRunning;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: i2c 主机测试替身/断言：取得（__get_IPSR）。
 * EN: Host test fixtures and assertions for i2c: get (__get_IPSR).
 * 返回类型 / Return type: uint32_t
 */
uint32_t __get_IPSR(void)
{
    return (uint32_t)from_isr;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: i2c 主机测试替身/断言中的辅助函数 HAL_DMA_Abort；具体数据流见下面的调用和返回分支。
 * EN: Helper HAL_DMA_Abort in Host test fixtures and assertions for i2c; see calls and return branches for its data flow.
 * 参数 / Parameters: DMA_HandleTypeDef *h
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: assert
 */
HAL_StatusTypeDef HAL_DMA_Abort(DMA_HandleTypeDef *h)
{
    assert(h);
    ++abort_count;
    return HAL_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: i2c 主机测试替身/断言：初始化（HAL_I2C_Init）。
 * EN: Host test fixtures and assertions for i2c: initialize (HAL_I2C_Init).
 * 参数 / Parameters: I2C_HandleTypeDef *h
 * 返回类型 / Return type: HAL_StatusTypeDef
 */
HAL_StatusTypeDef HAL_I2C_Init(I2C_HandleTypeDef *h)
{
    ++init_count;
    h->ErrorCode = 0;
    return HAL_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: i2c 主机测试替身/断言：取得（HAL_I2C_GetError）。
 * EN: Host test fixtures and assertions for i2c: get (HAL_I2C_GetError).
 * 参数 / Parameters: I2C_HandleTypeDef *h
 * 返回类型 / Return type: uint32_t
 */
uint32_t HAL_I2C_GetError(I2C_HandleTypeDef *h)
{
    return h->ErrorCode;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: i2c 主机测试替身/断言：读取（HAL_I2C_Mem_Read_DMA）。
 * EN: Host test fixtures and assertions for i2c: read (HAL_I2C_Mem_Read_DMA).
 * 参数 / Parameters: I2C_HandleTypeDef *h, uint16_t a, uint16_t r, uint16_t z, uint8_t *b, uint16_t n
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: assert, memset, HAL_I2C_ErrorCallback, HAL_I2C_MemRxCpltCallback
 */
HAL_StatusTypeDef HAL_I2C_Mem_Read_DMA(I2C_HandleTypeDef *h, uint16_t a, uint16_t r, uint16_t z,
                                       uint8_t *b, uint16_t n)
{
    (void)r;
    assert((a == 0x6C || a==0x70 || a==0x80) && z == 1);
    ++read_calls;
    h->ErrorCode=0;
    if(mode==4) { h->ErrorCode=HAL_I2C_ERROR_AF;__HAL_I2C_DISABLE(h);return HAL_ERROR; }
    if(mode==5 && (hold_sda || hold_scl)) return HAL_BUSY;
    dma_address = b;
    if (mode == 3)
        return HAL_BUSY;
    memset(b, 0xA5, n);
    if (mode == 1)
        return HAL_OK;
    if (mode == 2)
    {
        h->ErrorCode = 1;
        HAL_I2C_ErrorCallback(h);
    }
    else
        HAL_I2C_MemRxCpltCallback(h);
    return HAL_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: i2c 主机测试替身/断言：写入（HAL_I2C_Mem_Write_DMA）。
 * EN: Host test fixtures and assertions for i2c: write (HAL_I2C_Mem_Write_DMA).
 * 参数 / Parameters: I2C_HandleTypeDef *h, uint16_t a, uint16_t r, uint16_t z, uint8_t *b, uint16_t n
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: memcpy, HAL_I2C_MemTxCpltCallback
 */
HAL_StatusTypeDef HAL_I2C_Mem_Write_DMA(I2C_HandleTypeDef *h, uint16_t a, uint16_t r, uint16_t z,
                                        uint8_t *b, uint16_t n)
{
    (void)a;
    (void)r;
    (void)z;
    dma_address = b;
    memcpy(tx_copy, b, n);
    HAL_I2C_MemTxCpltCallback(h);
    return HAL_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: i2c 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for i2c: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: assert, app_i2c_start, app_i2c_read, app_i2c_write, memset, puts
 */
int main(void)
{
    uint8_t data[4] = {1, 2, 3, 4};
    assert(app_i2c_start());
    assert(app_i2c_read(APP_I2C_SENSORS, 0x36, 2, data, 4) == APP_IO_OK);
    assert(data[0] == 0xA5 && dma_address != data); /* 调用者栈/CCM地址不直接给DMA */
    assert(app_i2c_write(APP_I2C_CODEC, 0x10, 0, data, 4) == APP_IO_OK && tx_copy[0] == 0xA5);
    mode = 1;
    memset(data, 0x11, 4);
    assert(app_i2c_read(APP_I2C_SENSORS, 0x36, 2, data, 4) == APP_IO_TIMEOUT);
    assert(data[0] == 0x11 && abort_count == 2 && init_count == 1 && !mutexes[0]);
    mode = 2;
    assert(app_i2c_read(APP_I2C_SENSORS, 0x36, 2, data, 4) == APP_IO_ERROR);
    assert(!mutexes[0]);
    mode = 3;
    assert(app_i2c_read(APP_I2C_SENSORS, 0x36, 2, data, 4) == APP_IO_BUSY);
    assert(!mutexes[0]);
    mode = 0;
    assert(app_i2c_read(APP_I2C_SENSORS, 0x36, 2, data, 4) == APP_IO_OK); /* 超时后的恢复 */
    {
        char diag[256];
        assert(app_console_port_i2c_diag(diag,sizeof(diag)));
        assert(strstr(diag,"B0_FAIL=3") && strstr(diag,"ADDR=36 REG=02"));
        assert(strstr(diag,"B1_FAIL=0"));
        assert(!app_console_port_i2c_diag(diag,2));
        assert(!app_console_port_i2c_diag(NULL,256));
    }
    from_isr = 1;
    assert(app_i2c_read(APP_I2C_SENSORS, 0x36, 2, data, 4) == APP_IO_INVALID);
    from_isr = 0;
    mutex_busy = 1;
    assert(app_i2c_read(APP_I2C_SENSORS, 0x36, 2, data, 4) == APP_IO_BUSY);
    mutex_busy = 0;
    assert(app_i2c_read((app_i2c_bus_t)99, 0x36, 2, data, 4) == APP_IO_INVALID);
    assert(app_i2c_read(APP_I2C_SENSORS, 0x80, 2, data, 4) == APP_IO_INVALID);
    assert(app_i2c_read(APP_I2C_SENSORS, 0x36, 2, data, 257) == APP_IO_INVALID);
    /* Expected device NACK already released both lines: preserve the peripheral. */
    {
        unsigned initial=init_count, calls=read_calls;
        uint32_t evidence[6];
        reset_lines(0,0,0);mode=4;
        assert(app_i2c_read(APP_I2C_SENSORS,0x36,2,data,4)==APP_IO_ERROR);
        assert(init_count==initial && gpio_reconfig==0 && read_calls==calls+1);
        assert(regs[0].CR1&1U);
        app_i2c_touch_evidence(evidence);assert(evidence[0]==0 && evidence[5]==0);
        puts("PASS I2C recovery: ordinary NACK does not reset or clock the shared bus");
    }
    /* Actual observed electrical state, then a slave releasing after three clocks. */
    {
        unsigned calls=read_calls,initial=init_count,reads;
        uint32_t evidence[6];
        reset_lines(1,0,3);mode=5;memset(data,0x11,sizeof(data));
        assert(app_i2c_screen_transfer(&hi2c1,0x38,0xA8,data,4,1)==HAL_OK);
        assert(read_calls==calls+2 && data[0]==0xA5 && scl_edges==3 && stop_edges==1);
        assert(gpio_reconfig==2 && gpio_mode==GPIO_MODE_AF_OD && init_count==initial+1);
        assert(!mutexes[0] && sems[0]==0 && delay_ticks<40);
        reads=gpio_reads;app_i2c_touch_evidence(evidence);
        assert(gpio_reads==reads && evidence[0]==1 && evidence[1]==APP_IO_BUSY);
        assert(evidence[2]==0 && evidence[3]==0xA8 && evidence[4]==1 && evidence[5]==1);
        puts("PASS I2C recovery: SDA-low releases after three open-drain clocks and STOP, touch retries once");
    }
    /* Broken/absent slave cannot hold the caller forever or corrupt caller data. */
    {
        unsigned calls=read_calls;
        uint32_t evidence[6];
        reset_lines(1,0,0);mode=5;memset(data,0x11,sizeof(data));
        assert(app_i2c_screen_transfer(&hi2c1,0x38,0x02,data,4,1)==HAL_BUSY);
        assert(read_calls==calls+2 && data[0]==0x11 && scl_edges==18 && stop_edges==2);
        assert(gpio_reconfig==4 && gpio_mode==GPIO_MODE_AF_OD && delay_ticks<60 && !mutexes[0]);
        app_i2c_touch_evidence(evidence);assert(evidence[0]==3 && evidence[3]==2 && evidence[5]==3);
        puts("PASS I2C recovery: permanently held SDA stops after nine clocks per attempt, returns failure");
    }
    {
        unsigned calls=read_calls;
        reset_lines(1,1,0);mode=5;
        assert(app_i2c_screen_transfer(&hi2c1,0x38,0x02,data,4,1)==HAL_BUSY);
        assert(read_calls==calls+2 && scl_edges==0 && stop_edges==0 && delay_ticks<=16);
        assert(gpio_mode==GPIO_MODE_AF_OD && !mutexes[0]);
        puts("PASS I2C recovery: held SCL has a bounded wait and restores alternate-function open-drain pins");
    }
    {
        uint32_t evidence[6];unsigned calls=read_calls;
        reset_lines(0,0,0);mode=0;
        assert(app_i2c_screen_transfer(&hi2c1,0x38,0x02,data,4,1)==HAL_OK);
        assert(read_calls==calls+1 && gpio_reconfig==0);
        app_i2c_touch_evidence(evidence);assert(evidence[0]==5 && evidence[5]==5);
        mode=4;calls=read_calls;
        assert(app_i2c_read(APP_I2C_SENSORS,0x36,2,data,4)==APP_IO_ERROR);
        assert(read_calls==calls+1); /* Generic sensor transactions are never replayed. */
        app_i2c_touch_evidence(evidence);assert(evidence[0]==5 && evidence[3]==2);
        puts("PASS I2C recovery: normal read resumes once, touch evidence survives later sensor NACKs");
    }
    {
        uint32_t error = UINT32_MAX;
        unsigned calls;
        reset_lines(0,0,0); mode=2; memset(data,0x11,sizeof(data));
        assert(app_i2c_read_diagnostic(APP_I2C_SENSORS,0x40,0xFE,data,2,&error)==APP_IO_ERROR);
        assert(error==1 && hi2c1.ErrorCode==0 && data[0]==0x11 && !mutexes[0]);
        mode=4;
        assert(app_i2c_read_diagnostic(APP_I2C_SENSORS,0x40,0xFE,data,2,&error)==APP_IO_ERROR);
        assert(error==HAL_I2C_ERROR_AF && data[0]==0x11 && !mutexes[0]);
        mode=1;
        assert(app_i2c_read_diagnostic(APP_I2C_SENSORS,0x40,0xFE,data,2,&error)==APP_IO_TIMEOUT);
        assert(error==0 && data[0]==0x11 && !mutexes[0]);
        calls=read_calls; mutex_busy=1; error=UINT32_MAX;
        assert(app_i2c_read_diagnostic(APP_I2C_SENSORS,0x40,0xFE,data,2,&error)==APP_IO_BUSY);
        assert(error==0 && read_calls==calls); mutex_busy=0;
        error=UINT32_MAX;
        assert(app_i2c_read_diagnostic(APP_I2C_SENSORS,0x80,0xFE,data,2,&error)==APP_IO_INVALID);
        assert(error==0 && read_calls==calls);
        mode=0;
        assert(app_i2c_read_diagnostic(APP_I2C_SENSORS,0x40,0xFE,data,2,&error)==APP_IO_OK);
        assert(error==0 && data[0]==0xA5 && !mutexes[0]);
        assert(app_i2c_read_diagnostic(APP_I2C_SENSORS,0x40,0xFE,data,2,NULL)==APP_IO_OK);
        puts("PASS I2C diagnostic: transaction error copied before recovery, NACK, timeout, busy/invalid without stale HAL code, successful and optional output");
    }
    puts("PASS I2C: DMA buffer ownership, ISR rejection, mutex contention, timeout/error/busy "
         "recovery, argument bounds");
    return 0;
}
