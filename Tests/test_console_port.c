/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_console_port.c
 * ZH: console_port 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for console_port.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_console_port.h"
#include "app_console_stm32.h"
#include "usbd_cdc_if.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
USBD_HandleTypeDef hUsbDeviceFS;
static USBD_CDC_HandleTypeDef cdc;
static uint8_t *inflight;
static uint32_t mask;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console_port 主机测试替身/断言：取得（__get_PRIMASK）。
 * EN: Host test fixtures and assertions for console_port: get (__get_PRIMASK).
 * 返回类型 / Return type: uint32_t
 */
uint32_t __get_PRIMASK(void)
{
    return mask;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console_port 主机测试替身/断言中的辅助函数 __disable_irq；具体数据流见下面的调用和返回分支。
 * EN: Helper __disable_irq in Host test fixtures and assertions for console_port; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 */
void __disable_irq(void)
{
    mask = 1;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console_port 主机测试替身/断言：设置（__set_PRIMASK）。
 * EN: Host test fixtures and assertions for console_port: set (__set_PRIMASK).
 * 参数 / Parameters: uint32_t n
 * 返回类型 / Return type: void
 */
void __set_PRIMASK(uint32_t n)
{
    mask = n;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console_port 主机测试替身/断言中的辅助函数 CDC_Transmit_FS；具体数据流见下面的调用和返回分支。
 * EN: Helper CDC_Transmit_FS in Host test fixtures and assertions for console_port; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t *p, uint16_t n
 * 返回类型 / Return type: uint8_t
 * 阅读下游调用 / Follow calls: assert
 */
uint8_t CDC_Transmit_FS(uint8_t *p, uint16_t n)
{
    assert(mask && n);
    inflight = p;
    cdc.TxState = 1;
    return 0;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console_port 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for console_port: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: memset, assert, app_console_port_send, app_console_usb_reset, app_console_port_read, app_console_usb_receive, memcmp, puts
 */
int main(void)
{
    uint8_t out[256], data[256];
    bool lost;
    unsigned i;
    memset(data, 'x', sizeof(data));
    assert(!app_console_port_send("x", 1));
    hUsbDeviceFS.dev_state = 3;
    hUsbDeviceFS.pClassData = &cdc;
    app_console_usb_reset(true);
    assert(!app_console_port_read(out, 1, &lost) && lost);
    for (i = 0; i < 300; ++i)
    {
        app_console_usb_receive(data, 256);
        assert(app_console_port_read(out, 256, &lost) == 256 && !lost);
    }
    app_console_usb_receive(data, 256);
    app_console_usb_receive(data, 1);
    assert(!app_console_port_read(out, 256, &lost) && lost);
    app_console_usb_receive((const uint8_t *)"PING\n", 5);
    assert(app_console_port_read(out, 256, &lost) == 5 && !memcmp(out, "PING\n", 5));
    {
        char text[] = "first";
        assert(app_console_port_send(text, 5));
        text[0] = 'X';
        assert(!memcmp(inflight, "first", 5));
    }
    assert(!app_console_port_send("next", 4) && !memcmp(inflight, "first", 5));
    cdc.TxState = 0;
    assert(app_console_port_send("next", 4));
    app_console_usb_reset(false);
    assert(!app_console_port_send("off", 3));
    assert(!mask);
    puts("PASS CDC port: ISR bounded copy, 16-bit counter wrap, overflow stream reset, TX "
         "lifetime/busy, disconnect");
    return 0;
}
