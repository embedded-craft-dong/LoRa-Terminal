/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Platform/STM32/src/app_console_stm32.c
 * ZH: USB串口命令和回复。接收分片先组行；输入过长后重新同步，不把截断内容当有效命令。
 * EN: USB serial commands and replies.
 * 上下文 / Context: 此层连接HAL/寄存器；任务函数与中断回调上下文不同。 / This layer connects HAL/registers; task functions and ISR callbacks differ.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_console_stm32.h"
#include "app_console_port.h"
#include "usbd_cdc_if.h"
#include "usb_device.h"
#include <string.h>
extern USBD_HandleTypeDef hUsbDeviceFS;
static uint8_t s_rx[256], s_tx[256];
static volatile uint16_t s_head, s_tail;
static volatile bool s_connected, s_lost;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB串口命令和回复中的辅助函数 app_console_usb_reset；具体数据流见下面的调用和返回分支。
 * EN: Helper app_console_usb_reset in USB serial commands and replies; see calls and return branches for its data flow.
 * 参数 / Parameters: bool connected
 * 返回类型 / Return type: void
 */
void app_console_usb_reset(bool connected)
{
    s_connected = connected;
    s_head = s_tail = 0;
    s_lost = true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB串口命令和回复：接收（app_console_usb_receive）。
 * EN: USB serial commands and replies: receive (app_console_usb_receive).
 * 参数 / Parameters: const uint8_t *data, uint32_t size
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: __DMB
 */
void app_console_usb_receive(const uint8_t *data, uint32_t size)
{
    uint32_t i;
    if (!s_connected || !data)
        return;
    if (size > sizeof(s_rx) - (uint16_t)(s_head - s_tail))
    {
        s_head = s_tail = 0U; /* Discard the entire broken stream before resynchronizing. */
        s_lost = true;
        return;
    }
    for (i = 0; i < size; ++i)
        s_rx[(s_head + i) % sizeof(s_rx)] = data[i];
    __DMB();
    s_head = (uint16_t)(s_head + size);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB串口命令和回复：读取（app_console_port_read）。
 * EN: USB serial commands and replies: read (app_console_port_read).
 * 参数 / Parameters: uint8_t *data, uint16_t capacity, bool *lost
 * 返回类型 / Return type: uint16_t
 * 阅读下游调用 / Follow calls: __get_PRIMASK, __disable_irq, __set_PRIMASK
 */
uint16_t app_console_port_read(uint8_t *data, uint16_t capacity, bool *lost)
{
    uint16_t n = 0;
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    *lost = s_lost;
    s_lost = false;
    while (n < capacity && s_tail != s_head)
    {
        data[n++] = s_rx[s_tail % sizeof(s_rx)];
        ++s_tail;
    }
    __set_PRIMASK(mask);
    return n;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB串口命令和回复：发送/提交（app_console_port_send）。
 * EN: USB serial commands and replies: send/submit (app_console_port_send).
 * 参数 / Parameters: const char *data, uint16_t size
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: __get_PRIMASK, __disable_irq, memcpy, CDC_Transmit_FS, __set_PRIMASK
 */
bool app_console_port_send(const char *data, uint16_t size)
{
    bool sent = false;
    uint32_t mask;
    USBD_CDC_HandleTypeDef *cdc;
    if (!data || !size || size > sizeof(s_tx))
        return false;
    mask = __get_PRIMASK();
    __disable_irq();
    cdc = (USBD_CDC_HandleTypeDef *)hUsbDeviceFS.pClassData;
    if (s_connected && hUsbDeviceFS.dev_state == USBD_STATE_CONFIGURED && cdc && !cdc->TxState)
    {
        memcpy(s_tx, data, size);
        sent = CDC_Transmit_FS(s_tx, size) == USBD_OK;
    }
    __set_PRIMASK(mask);
    return sent;
}
