/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_hid.c
 * ZH: hid 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for hid.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_hid.h"
#include "app_usb_stm32.h"
#include "app_usb_msc_stm32.h"
#include "app_usb_power_stm32.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
USBD_HandleTypeDef hUsbDeviceFS;
static unsigned cdc_calls, tx_count, ctl_size;
static uint8_t last[16], *inflight, *ctl;
static uint8_t *rx_buffer;
static unsigned rx_expected, rx_actual;
USBD_StatusTypeDef USBD_CtlPrepareRx(USBD_HandleTypeDef *p,uint8_t *d,uint16_t n)
{ (void)p; rx_buffer=d; rx_expected=n; return USBD_OK; }
uint32_t USBD_LL_GetRxDataSize(USBD_HandleTypeDef *p,uint8_t ep)
{ (void)p; assert(ep==0); return rx_actual; }
static unsigned in_size;
static bool usb_class_ready;
/* HID测试观察真实class hook，USB电源状态机另有独立实际C测试。
 * Observe the class contract here; the actual USB policy has its own C tests. */
void app_usb_power_class_ready(bool ready) { usb_class_ready = ready; }
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: hid 主机测试替身/断言：初始化（cdc_init）。
 * EN: Host test fixtures and assertions for hid: initialize (cdc_init).
 * 参数 / Parameters: USBD_HandleTypeDef *p, uint8_t c
 * 返回类型 / Return type: uint8_t
 */
static uint8_t cdc_init(USBD_HandleTypeDef *p, uint8_t c)
{
    (void)p;
    (void)c;
    cdc_calls++;
    return 0;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: hid 主机测试替身/断言中的辅助函数 cdc_setup；具体数据流见下面的调用和返回分支。
 * EN: Helper cdc_setup in Host test fixtures and assertions for hid; see calls and return branches for its data flow.
 * 参数 / Parameters: USBD_HandleTypeDef *p, USBD_SetupReqTypedef *q
 * 返回类型 / Return type: uint8_t
 */
static uint8_t cdc_setup(USBD_HandleTypeDef *p, USBD_SetupReqTypedef *q)
{
    (void)p;
    (void)q;
    cdc_calls++;
    return 0;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: hid 主机测试替身/断言中的辅助函数 cdc_rx；具体数据流见下面的调用和返回分支。
 * EN: Helper cdc_rx in Host test fixtures and assertions for hid; see calls and return branches for its data flow.
 * 参数 / Parameters: USBD_HandleTypeDef *p
 * 返回类型 / Return type: uint8_t
 */
static uint8_t cdc_rx(USBD_HandleTypeDef *p)
{
    (void)p;
    cdc_calls++;
    return 0;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: hid 主机测试替身/断言中的辅助函数 cdc_desc；具体数据流见下面的调用和返回分支。
 * EN: Helper cdc_desc in Host test fixtures and assertions for hid; see calls and return branches for its data flow.
 * 参数 / Parameters: uint16_t *n
 * 返回类型 / Return type: uint8_t *
 */
static uint8_t *cdc_desc(uint16_t *n)
{
    static uint8_t d[67] = {9, 2,    67, 0, 2, 1,    0,    0xC0, 250, 9, 4,    0,    0, 1,
                            2, 2,    1,  0, 5, 0x24, 0,    0x10, 1,   5, 0x24, 1,    0, 1,
                            4, 0x24, 2,  2, 5, 0x24, 6,    0,    1,   7, 5,    0x82, 3, 8,
                            0, 16,   9,  4, 1, 0,    2,    10,   0,   0, 0,    7,    5, 1,
                            2, 64,   0,  0, 7, 5,    0x81, 2,    64,  0, 0};
    *n = 67;
    return d;
}
USBD_ClassTypeDef USBD_CDC = {cdc_init, cdc_init, cdc_setup, 0,       cdc_rx,
                              cdc_init, cdc_init, 0,         0,       0,
                              cdc_desc, cdc_desc, cdc_desc,  cdc_desc};
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: hid 主机测试替身/断言：打开（USBD_LL_OpenEP）。
 * EN: Host test fixtures and assertions for hid: open (USBD_LL_OpenEP).
 * 参数 / Parameters: USBD_HandleTypeDef *p, uint8_t ep, uint8_t t, uint16_t n
 * 返回类型 / Return type: uint8_t
 * 阅读下游调用 / Follow calls: assert
 */
uint8_t USBD_LL_OpenEP(USBD_HandleTypeDef *p, uint8_t ep, uint8_t t, uint16_t n)
{
    (void)p;
    assert(ep == 0x82 && n == 16 && t == 3);
    return 0;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: hid 主机测试替身/断言：关闭/释放（USBD_LL_CloseEP）。
 * EN: Host test fixtures and assertions for hid: close/release (USBD_LL_CloseEP).
 * 参数 / Parameters: USBD_HandleTypeDef *p, uint8_t ep
 * 返回类型 / Return type: uint8_t
 */
uint8_t USBD_LL_CloseEP(USBD_HandleTypeDef *p, uint8_t ep)
{
    (void)p;
    (void)ep;
    return 0;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: hid 主机测试替身/断言中的辅助函数 USBD_LL_Transmit；具体数据流见下面的调用和返回分支。
 * EN: Helper USBD_LL_Transmit in Host test fixtures and assertions for hid; see calls and return branches for its data flow.
 * 参数 / Parameters: USBD_HandleTypeDef *p, uint8_t ep, uint8_t *d, uint16_t n
 * 返回类型 / Return type: uint8_t
 * 阅读下游调用 / Follow calls: assert, memcpy
 */
uint8_t USBD_LL_Transmit(USBD_HandleTypeDef *p, uint8_t ep, uint8_t *d, uint16_t n)
{
    (void)p;
    assert(!inflight && ep == 0x82 && n <= 9);
    inflight = d;
    in_size = n;
    memcpy(last, d, n);
    tx_count++;
    return 0;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: hid 主机测试替身/断言：发送/提交（USBD_CtlSendData）。
 * EN: Host test fixtures and assertions for hid: send/submit (USBD_CtlSendData).
 * 参数 / Parameters: USBD_HandleTypeDef *p, uint8_t *d, uint16_t n
 * 返回类型 / Return type: void
 */
void USBD_CtlSendData(USBD_HandleTypeDef *p, uint8_t *d, uint16_t n)
{
    (void)p;
    ctl = d;
    ctl_size = n;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: hid 主机测试替身/断言中的辅助函数 USBD_CtlError；具体数据流见下面的调用和返回分支。
 * EN: Helper USBD_CtlError in Host test fixtures and assertions for hid; see calls and return branches for its data flow.
 * 参数 / Parameters: USBD_HandleTypeDef *p, USBD_SetupReqTypedef *q
 * 返回类型 / Return type: void
 */
void USBD_CtlError(USBD_HandleTypeDef *p, USBD_SetupReqTypedef *q)
{
    (void)p;
    (void)q;
    ctl_size = 999;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: hid 主机测试替身/断言：处理完成（complete）。
 * EN: Host test fixtures and assertions for hid: handle completion (complete).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: assert, memcmp, DataIn
 */
static void complete(void)
{
    assert(inflight && !memcmp(inflight, last, in_size));
    inflight = NULL;
    app_usb_composite.DataIn(&hUsbDeviceFS, 2);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: hid 主机测试替身/断言中的辅助函数 drain；具体数据流见下面的调用和返回分支。
 * EN: Helper drain in Host test fixtures and assertions for hid; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_hid_poll, complete
 */
static void drain(void)
{
    unsigned i;
    for (i = 0; i < 40; i++)
    {
        app_hid_poll();
        if (inflight)
            complete();
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: hid 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for hid: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: GetFSConfigDescriptor, assert, Init, drain, Setup, app_hid_key, app_hid_poll, complete, app_hid_chord, app_hid_mouse ...
 */
int main(void)
{
    uint16_t n;
    uint8_t *d = app_usb_composite.GetFSConfigDescriptor(&n);
    unsigned i = 0, interfaces = 0, eps = 0;
    assert(n == 116 && d[2] == 116 && d[4] == 4);
    while (i < n)
    {
        assert(d[i] >= 2 && i + d[i] <= n);
        if (d[i + 1] == 4)
            interfaces++;
        if (d[i + 1] == 5)
            eps++;
        i += d[i];
    }
    assert(i == n && interfaces == 4 && eps == 5);
    hUsbDeviceFS.dev_state = 3;
    assert(!app_usb_composite.Init(&hUsbDeviceFS, 0));
    assert(usb_class_ready);
    drain();
    {
        USBD_SetupReqTypedef q = {0x81, 6, 0x2200, 2, 255};
        app_usb_composite.Setup(&hUsbDeviceFS, &q);
        assert(ctl_size > 100 && ctl[0] == 5);
        unsigned size = 0, count = 0, id = 0, bits[4] = {0}, output_bits[4] = {0}, at = 0;
        while (at < ctl_size)
        {
            unsigned pfx = ctl[at++], len = pfx & 3;
            if (len == 3)
                len = 4;
            assert(at + len <= ctl_size);
            unsigned v = 0, j;
            for (j = 0; j < len; j++)
                v |= ctl[at + j] << (8 * j);
            at += len;
            if ((pfx & 0xFC) == 0x74)
                size = v;
            if ((pfx & 0xFC) == 0x94)
                count = v;
            if ((pfx & 0xFC) == 0x84)
                id = v;
            if ((pfx & 0xFC) == 0x90) { assert(id < 4); output_bits[id] += size * count; }
            if ((pfx & 0xFC) == 0x80)
            {
                assert(id < 4);
                bits[id] += size * count;
            }
        }
        assert(output_bits[1] == 0 && output_bits[2] == 8 && output_bits[3] == 0);
        assert(bits[1] == 32 && bits[2] == 64 && bits[3] == 16);
        q.wIndex = 0;
        q.bRequest = 0x22;
        unsigned before = cdc_calls;
        app_usb_composite.Setup(&hUsbDeviceFS, &q);
        assert(cdc_calls == before + 1);
    }
    {
        USBD_SetupReqTypedef q = {0x21,0x09,0x0202,2,2};
        unsigned before = cdc_calls;
        assert(app_hid_leds() == -1);
        assert(app_usb_composite.Setup(&hUsbDeviceFS,&q) == USBD_OK && rx_expected == 2);
        rx_buffer[0]=2; rx_buffer[1]=3; rx_actual=2;
        app_usb_composite.EP0_RxReady(&hUsbDeviceFS);
        assert(app_hid_leds() == 3 && cdc_calls == before);
        q.wLength=1;
        assert(app_usb_composite.Setup(&hUsbDeviceFS,&q) == USBD_OK && rx_expected == 1);
        rx_buffer[0]=2; rx_actual=1;
        app_usb_composite.EP0_RxReady(&hUsbDeviceFS);
        assert(app_hid_leds()==2);
        q.wLength=2; app_usb_composite.Setup(&hUsbDeviceFS,&q);
        rx_buffer[0]=7; rx_buffer[1]=0; rx_actual=2;
        app_usb_composite.EP0_RxReady(&hUsbDeviceFS); assert(app_hid_leds()==2);
        app_usb_composite.Setup(&hUsbDeviceFS,&q);
        rx_buffer[0]=2; rx_buffer[1]=0; rx_actual=1;
        app_usb_composite.EP0_RxReady(&hUsbDeviceFS); assert(app_hid_leds()==2);
        q.wLength=3; assert(app_usb_composite.Setup(&hUsbDeviceFS,&q)==USBD_FAIL);
        q.wLength=2; q.wValue=0x0102; assert(app_usb_composite.Setup(&hUsbDeviceFS,&q)==USBD_FAIL);
        q.wValue=0x0201; assert(app_usb_composite.Setup(&hUsbDeviceFS,&q)==USBD_FAIL);
        q.wValue=0x0202; q.bmRequest=0xA1; assert(app_usb_composite.Setup(&hUsbDeviceFS,&q)==USBD_FAIL);
        q.bmRequest=0x21; app_usb_composite.Setup(&hUsbDeviceFS,&q);
        q.wIndex=0; q.bRequest=0x20; q.wLength=7; /* CDC setup cancels pending HID data. */
        app_usb_composite.Setup(&hUsbDeviceFS,&q);
        before=cdc_calls; app_usb_composite.EP0_RxReady(&hUsbDeviceFS);
        assert(cdc_calls==before+1 && app_hid_leds()==2);
        q.bmRequest=0xA1; q.bRequest=1; q.wValue=0x0202; q.wIndex=2; q.wLength=2;
        assert(app_usb_composite.Setup(&hUsbDeviceFS,&q)==USBD_OK);
        assert(ctl_size==2 && ctl[0]==2 && ctl[1]==2);
        hUsbDeviceFS.dev_state=0; assert(app_hid_leds()==-1); hUsbDeviceFS.dev_state=3;
    }
    assert(app_hid_key(0x4E));
    app_hid_poll();
    assert(last[0] == 2 && last[3] == 0x4E);
    app_hid_poll();
    assert(inflight);
    complete();
    app_hid_poll();
    assert(last[0] == 2 && last[3] == 0);
    complete();
    assert(app_hid_chord(3, 6));
    app_hid_poll();
    assert(last[1] == 3 && last[3] == 6);
    complete();
    app_hid_poll();
    assert(last[1] == 0 && last[3] == 0);
    complete();
    for (i = 0; i < 23; i++)
        app_hid_mouse(0, 10, 10, 0);
    assert(!app_hid_key(0x4E));
    assert(!app_hid_mouse(1, 0, 0, 0));
    app_hid_release();
    drain();
    assert(last[0] == 3 && !last[1] && !last[2]);
    hUsbDeviceFS.dev_state = 0;
    assert(!app_hid_mouse(1, 1, 1, 0));
    app_hid_poll();
    hUsbDeviceFS.dev_state = 3;
    drain();
    app_usb_composite.DeInit(&hUsbDeviceFS, 0);
    assert(!usb_class_ready);
    assert(!app_hid_ready() && app_hid_leds() == -1);
    app_usb_composite.Init(&hUsbDeviceFS,0);
    assert(app_hid_leds() == -1);
    puts("PASS composite HID: descriptor walk/report sizes, CDC dispatch, asynchronous buffer "
         "lifetime, atomic key press/release, queue pressure, release on reconnect, keyboard LED output/GET_REPORT, invalid and interrupted EP0 transfers");
    return 0;
}

static unsigned fifo_words;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: hid 主机测试替身/断言：设置（HAL_PCDEx_SetRxFiFo）。
 * EN: Host test fixtures and assertions for hid: set (HAL_PCDEx_SetRxFiFo).
 * 参数 / Parameters: PCD_HandleTypeDef *p, unsigned n
 * 返回类型 / Return type: void
 */
void HAL_PCDEx_SetRxFiFo(PCD_HandleTypeDef *p, unsigned n)
{
    (void)p;
    fifo_words = n;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: hid 主机测试替身/断言：设置（HAL_PCDEx_SetTxFiFo）。
 * EN: Host test fixtures and assertions for hid: set (HAL_PCDEx_SetTxFiFo).
 * 参数 / Parameters: PCD_HandleTypeDef *p, unsigned ep, unsigned n
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: assert
 */
void HAL_PCDEx_SetTxFiFo(PCD_HandleTypeDef *p, unsigned ep, unsigned n)
{
    (void)p;
    assert(ep < 4);
    fifo_words += n;
    assert(fifo_words <= 320);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: hid 主机测试替身/断言中的辅助函数 USBD_RegisterClass；具体数据流见下面的调用和返回分支。
 * EN: Helper USBD_RegisterClass in Host test fixtures and assertions for hid; see calls and return branches for its data flow.
 * 参数 / Parameters: USBD_HandleTypeDef *p, USBD_ClassTypeDef *c
 * 返回类型 / Return type: USBD_StatusTypeDef
 * 阅读下游调用 / Follow calls: assert
 */
USBD_StatusTypeDef USBD_RegisterClass(USBD_HandleTypeDef *p, USBD_ClassTypeDef *c)
{
    (void)p;
    assert(c == &app_usb_composite);
    return USBD_OK;
}

/* MSC transport has a separate real-source BOT harness; this checks dispatch only. */
uint8_t app_usb_msc_init(USBD_HandleTypeDef *p) {(void)p;return USBD_OK;}
void app_usb_msc_deinit(USBD_HandleTypeDef *p) {(void)p;}
uint8_t app_usb_msc_setup(USBD_HandleTypeDef *p,USBD_SetupReqTypedef *q) {(void)p;(void)q;return USBD_OK;}
uint8_t app_usb_msc_in(USBD_HandleTypeDef *p) {(void)p;return USBD_OK;}
uint8_t app_usb_msc_out(USBD_HandleTypeDef *p) {(void)p;return USBD_OK;}
