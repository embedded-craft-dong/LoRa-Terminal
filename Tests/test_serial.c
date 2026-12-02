/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_serial.c
 * ZH: serial 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for serial.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_serial_port.h"
#include "usart.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static DMA_HandleTypeDef dma[2];
UART_HandleTypeDef huart1 = {&dma[1], 0, 0}, huart3 = {&dma[0], 0, 0};
static uint8_t *rx[2], *tx;
static unsigned tx_bytes, position[2], aux = 1, abort_count;
static uint32_t now, mask;
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *);
void HAL_UART_ErrorCallback(UART_HandleTypeDef *);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: serial 主机测试替身/断言：取得（__get_PRIMASK）。
 * EN: Host test fixtures and assertions for serial: get (__get_PRIMASK).
 * 返回类型 / Return type: uint32_t
 */
uint32_t __get_PRIMASK(void)
{
    return mask;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: serial 主机测试替身/断言中的辅助函数 __disable_irq；具体数据流见下面的调用和返回分支。
 * EN: Helper __disable_irq in Host test fixtures and assertions for serial; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 */
void __disable_irq(void)
{
    mask = 1;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: serial 主机测试替身/断言：设置（__set_PRIMASK）。
 * EN: Host test fixtures and assertions for serial: set (__set_PRIMASK).
 * 参数 / Parameters: uint32_t m
 * 返回类型 / Return type: void
 */
void __set_PRIMASK(uint32_t m)
{
    mask = m;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: serial 主机测试替身/断言中的辅助函数 __DMB；具体数据流见下面的调用和返回分支。
 * EN: Helper __DMB in Host test fixtures and assertions for serial; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 */
void __DMB(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: serial 主机测试替身/断言：取得（HAL_GetTick）。
 * EN: Host test fixtures and assertions for serial: get (HAL_GetTick).
 * 返回类型 / Return type: uint32_t
 */
uint32_t HAL_GetTick(void)
{
    return now;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: serial 主机测试替身/断言：读取（HAL_GPIO_ReadPin）。
 * EN: Host test fixtures and assertions for serial: read (HAL_GPIO_ReadPin).
 * 参数 / Parameters: unsigned p, unsigned n
 * 返回类型 / Return type: unsigned
 */
unsigned HAL_GPIO_ReadPin(unsigned p, unsigned n)
{
    (void)p;
    (void)n;
    return aux;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: serial 主机测试替身/断言：写入（HAL_GPIO_WritePin）。
 * EN: Host test fixtures and assertions for serial: write (HAL_GPIO_WritePin).
 * 参数 / Parameters: unsigned p, unsigned n, unsigned v
 * 返回类型 / Return type: void
 */
void HAL_GPIO_WritePin(unsigned p, unsigned n, unsigned v)
{
    (void)p;
    (void)n;
    (void)v;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: serial 主机测试替身/断言中的辅助函数 HAL_UART_Abort；具体数据流见下面的调用和返回分支。
 * EN: Helper HAL_UART_Abort in Host test fixtures and assertions for serial; see calls and return branches for its data flow.
 * 参数 / Parameters: UART_HandleTypeDef *h
 * 返回类型 / Return type: HAL_StatusTypeDef
 */
HAL_StatusTypeDef HAL_UART_Abort(UART_HandleTypeDef *h)
{
    h->gState = h->RxState = 0;
    h->hdmarx->flag = 0;
    abort_count++;
    return HAL_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: serial 主机测试替身/断言：接收（HAL_UART_Receive_DMA）。
 * EN: Host test fixtures and assertions for serial: receive (HAL_UART_Receive_DMA).
 * 参数 / Parameters: UART_HandleTypeDef *h, uint8_t *p, uint16_t n
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: assert
 */
HAL_StatusTypeDef HAL_UART_Receive_DMA(UART_HandleTypeDef *h, uint8_t *p, uint16_t n)
{
    unsigned id = h == &huart1 ? 1 : 0;
    assert(n == 2048);
    rx[id] = p;
    position[id] = 0;
    h->RxState = 1;
    h->hdmarx->counter = n;
    return HAL_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: serial 主机测试替身/断言中的辅助函数 HAL_UART_Transmit_DMA；具体数据流见下面的调用和返回分支。
 * EN: Helper HAL_UART_Transmit_DMA in Host test fixtures and assertions for serial; see calls and return branches for its data flow.
 * 参数 / Parameters: UART_HandleTypeDef *h, uint8_t *p, uint16_t n
 * 返回类型 / Return type: HAL_StatusTypeDef
 */
HAL_StatusTypeDef HAL_UART_Transmit_DMA(UART_HandleTypeDef *h, uint8_t *p, uint16_t n)
{
    tx = p;
    tx_bytes = n;
    h->gState = 1;
    return HAL_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: serial 主机测试替身/断言中的辅助函数 inject；具体数据流见下面的调用和返回分支。
 * EN: Helper inject in Host test fixtures and assertions for serial; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned id, unsigned n, bool irq
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: HAL_UART_RxCpltCallback
 */
static void inject(unsigned id, unsigned n, bool irq)
{
    unsigned i;
    UART_HandleTypeDef *h = id ? &huart1 : &huart3;
    for (i = 0; i < n; i++)
    {
        rx[id][position[id]++] = (uint8_t)i;
        if (position[id] == 2048)
        {
            position[id] = 0;
            if (irq)
                HAL_UART_RxCpltCallback(h);
            else
                h->hdmarx->flag = 1;
        }
        h->hdmarx->counter = 2048 - position[id];
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: serial 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for serial: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: assert, app_serial_start, inject, app_serial_read, app_serial_send, HAL_UART_RxCpltCallback, app_serial_losses, HAL_UART_ErrorCallback, app_serial_poll, puts
 */
int main(void)
{
    uint8_t data[2048], msg[3] = {1, 2, 3};
    uint32_t loss;
    unsigned old;
    assert(app_serial_start(APP_SERIAL_RADIO) && app_serial_start(APP_SERIAL_WIFI));
    inject(0, 10, true);
    assert(app_serial_read(APP_SERIAL_RADIO, data, sizeof(data)) == 10 && data[9] == 9);
    assert(app_serial_send(APP_SERIAL_RADIO, msg, 3) == APP_SERIAL_OK && tx_bytes == 3);
    msg[0] = 99;
    assert(tx[0] == 1);
    assert(app_serial_send(APP_SERIAL_RADIO, msg, 3) == APP_SERIAL_BUSY && tx[0] == 1);
    huart3.gState = 0;
    aux = 0;
    assert(app_serial_send(APP_SERIAL_RADIO, msg, 3) == APP_SERIAL_BUSY);
    aux = 1;
    inject(1, 2048, false);
    assert(app_serial_read(APP_SERIAL_WIFI, data, sizeof(data)) == 2048);
    dma[1].flag = 0;
    HAL_UART_RxCpltCallback(&huart1);
    assert(app_serial_read(APP_SERIAL_WIFI, data, sizeof(data)) == 0);
    loss = app_serial_losses(APP_SERIAL_WIFI);
    inject(1, 2050, true);
    assert(app_serial_read(APP_SERIAL_WIFI, data, sizeof(data)) == 0 &&
           app_serial_losses(APP_SERIAL_WIFI) == loss + 1);
    loss = app_serial_losses(APP_SERIAL_RADIO);
    HAL_UART_ErrorCallback(&huart3);
    old = abort_count;
    app_serial_poll(APP_SERIAL_RADIO);
    assert(abort_count == old + 1 && app_serial_losses(APP_SERIAL_RADIO) == loss + 1);
    assert(app_serial_send(APP_SERIAL_RADIO, msg, 3) == APP_SERIAL_OK);
    now = 2001;
    app_serial_poll(APP_SERIAL_RADIO);
    assert(huart3.gState == 0);
    assert(app_serial_read((app_serial_id_t)99, data, 1) == 0);
    assert(app_serial_send(APP_SERIAL_WIFI, NULL, 1) == APP_SERIAL_ERROR);
    puts("PASS: UART DMA private TX, BUSY/AUX, pending TC wrap, RX overrun, UART error and TX "
         "timeout recovery");
    return 0;
}
