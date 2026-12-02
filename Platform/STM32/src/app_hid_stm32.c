/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Platform/STM32/src/app_hid_stm32.c
 * ZH: USB鼠标键盘报告。按下和释放需要保持顺序；USB发送完成前不能改写报告缓冲。
 * EN: USB mouse/keyboard reports.
 * 上下文 / Context: 此层连接HAL/寄存器；任务函数与中断回调上下文不同。 / This layer connects HAL/registers; task functions and ISR callbacks differ.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
/* CDC interfaces 0/1 + report-protocol HID interface 2.
 * CDC keeps ownership of classData. HID owns only EP3 and static report storage.
 * All report producers run in the application task; ISR only clears busy.
 */
#include "app_hid.h"
#include "app_usb_stm32.h"
#include "app_usb_power_stm32.h"
#include "app_usb_msc_stm32.h"
#include "usbd_cdc.h"
#include "usbd_ctlreq.h"
#include "usb_device.h"
#include <string.h>
static int hid_ready(void);
static int hid_chord(uint8_t modifiers, uint8_t key);
extern USBD_HandleTypeDef hUsbDeviceFS;
#define HID_EP 0x82U
static const uint8_t report_desc[] = {
    /* ID1: 3 buttons, relative X/Y and vertical wheel. */
    0x05, 1, 0x09, 2, 0xA1, 1, 0x85, 1, 0x09, 1, 0xA1, 0, 0x05, 9, 0x19, 1, 0x29, 3, 0x15, 0, 0x25,
    1, 0x95, 3, 0x75, 1, 0x81, 2, 0x95, 1, 0x75, 5, 0x81, 3, 0x05, 1, 0x09, 0x30, 0x09, 0x31, 0x09,
    0x38, 0x15, 0x81, 0x25, 0x7F, 0x75, 8, 0x95, 3, 0x81, 6, 0xC0, 0xC0,
    /* ID2: keyboard, report protocol; host LED output is received through EP0. */
    0x05, 1, 0x09, 6, 0xA1, 1, 0x85, 2, 0x05, 7, 0x19, 0xE0, 0x29, 0xE7, 0x15, 0, 0x25, 1, 0x75, 1,
    0x95, 8, 0x81, 2, 0x75, 8, 0x95, 1, 0x81, 3, 0x19, 0, 0x29, 0x65, 0x15, 0, 0x25, 0x65, 0x75, 8,
    0x95, 6, 0x81, 0,
    0x05, 8, 0x19, 1, 0x29, 5, 0x15, 0, 0x25, 1, 0x75, 1, 0x95, 5, 0x91, 2,
    0x75, 3, 0x95, 1, 0x91, 3, 0xC0, /* Num/Caps/Scroll/Compose/Kana + padding. */
    /* ID3: one 16-bit consumer usage; zero releases it. */
    0x05, 0x0C, 0x09, 1, 0xA1, 1, 0x85, 3, 0x15, 0, 0x26, 0xFF, 3, 0x19, 0, 0x2A, 0xFF, 3, 0x75, 16,
    0x95, 1, 0x81, 0, 0xC0};
static uint8_t hid_desc[] = {9, 0x21, 0x11, 1, 0, 1, 0x22, sizeof(report_desc), 0};
static uint8_t config[128], idle_rate, alternate;
static uint16_t config_size;
static volatile uint8_t busy, configured;
static volatile uint8_t host_leds = 0x80U; /* 高位表示还没有电脑确认。 */
static uint8_t led_rx[2], led_pending;
typedef struct
{
    uint8_t data[9], size;
} Report;
static Report queue[24], tx;
static uint8_t head, tail, release_pending;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 descriptor；具体数据流见下面的调用和返回分支。
 * EN: Helper descriptor in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 参数 / Parameters: uint16_t *length
 * 返回类型 / Return type: uint8_t *
 * 阅读下游调用 / Follow calls: GetFSConfigDescriptor, memcpy
 */
static uint8_t *descriptor(uint16_t *length)
{
    uint16_t n;
    uint8_t *cdc = USBD_CDC.GetFSConfigDescriptor(&n);
    const uint8_t iad[] = {8, 11, 0, 2, 2, 2, 1, 0};
    const uint8_t interface[] = {9, 4, 2, 0, 1, 3, 0, 0, 0};
    const uint8_t ep[] = {7, 5, HID_EP, 3, 16, 0, 10};
    /* CDC notification is optional. EP2 belongs to HID; EP3 belongs to MSC.
     * Keep CDC's data interface and IAD so Windows binds usbser to interfaces 0/1. */
    const uint8_t msc[] = {9,4,3,0,2,8,6,0x50,0,
                          7,5,APP_USB_MSC_EP_OUT,2,64,0,0,
                          7,5,APP_USB_MSC_EP_IN,2,64,0,0};
    uint16_t pos;
    memcpy(config, cdc, 9);
    memcpy(config + 9, iad, 8);
    config_size = 17U;
    for (pos=9U;pos<n;pos=(uint16_t)(pos+cdc[pos]))
    {
        uint8_t size=cdc[pos];
        if(size<2U || pos+size>n) { *length=0U;return config; }
        if(cdc[pos+1U]==5U && cdc[pos+2U]==0x82U) continue;
        memcpy(config+config_size,cdc+pos,size);
        if(cdc[pos+1U]==4U && cdc[pos+2U]==0U) config[config_size+4U]=0U;
        if(cdc[pos+1U]==0x24U && cdc[pos+2U]==2U) config[config_size+3U]=0U;
        config_size=(uint16_t)(config_size+size);
    }
    memcpy(config + config_size, interface, 9);config_size += 9;
    memcpy(config + config_size, hid_desc, 9);config_size += 9;
    memcpy(config + config_size, ep, 7);config_size += 7;
    memcpy(config + config_size, msc, sizeof(msc));config_size += sizeof(msc);
    config[2] = (uint8_t)config_size;config[3] = 0;config[4] = 4;
    *length = config_size;
    return config;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告：初始化（init）。
 * EN: USB mouse/keyboard reports: initialize (init).
 * 参数 / Parameters: USBD_HandleTypeDef *p, uint8_t c
 * 返回类型 / Return type: uint8_t
 * 阅读下游调用 / Follow calls: Init, USBD_LL_OpenEP, DeInit
 */
static uint8_t init(USBD_HandleTypeDef *p, uint8_t c)
{
    /* CDC和HID均完成才允许申请电源预算。 / Publish readiness only after both classes succeed. */
    app_usb_power_class_ready(false);
    configured = 0;
    uint8_t s = USBD_CDC.Init(p, c);
    head = tail = busy = 0;
    release_pending = 1;
    idle_rate = alternate = 0;
    host_leds = 0x80U; led_pending = 0U;
    if (s != USBD_OK)
        return s;
    if (USBD_LL_OpenEP(p, HID_EP, USBD_EP_TYPE_INTR, 16) != USBD_OK)
    {
        USBD_CDC.DeInit(p, c);
        return USBD_FAIL;
    }
    p->ep_in[2].is_used = 1;
    if (app_usb_msc_init(p) != USBD_OK)
    {
        USBD_LL_CloseEP(p,HID_EP);p->ep_in[2].is_used=0;
        USBD_CDC.DeInit(p,c);return USBD_FAIL;
    }
    configured = 1;
    app_usb_power_class_ready(true);
    return USBD_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 deinit；具体数据流见下面的调用和返回分支。
 * EN: Helper deinit in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 参数 / Parameters: USBD_HandleTypeDef *p, uint8_t c
 * 返回类型 / Return type: uint8_t
 * 阅读下游调用 / Follow calls: USBD_LL_CloseEP, DeInit
 */
static uint8_t deinit(USBD_HandleTypeDef *p, uint8_t c)
{
    app_usb_power_class_ready(false); /* 先撤回许可再释放端点。 / Revoke before endpoint teardown. */
    configured = busy = head = tail = 0;
    host_leds = 0x80U; led_pending = 0U;
    release_pending = 1;
    USBD_LL_CloseEP(p, HID_EP);
    p->ep_in[2].is_used = 0;
    app_usb_msc_deinit(p);
    return USBD_CDC.DeInit(p, c);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 setup；具体数据流见下面的调用和返回分支。
 * EN: Helper setup in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 参数 / Parameters: USBD_HandleTypeDef *p, USBD_SetupReqTypedef *q
 * 返回类型 / Return type: uint8_t
 * 阅读下游调用 / Follow calls: USBD_CtlSendData, USBD_CtlError, Setup, memset, MIN
 */
static uint8_t setup(USBD_HandleTypeDef *p, USBD_SetupReqTypedef *q)
{
    static uint8_t zero[9];
    unsigned recipient = q->bmRequest & 0x1F;
    led_pending = 0U; /* 新SETUP取消旧EP0数据阶段；不能截获之后的CDC请求。 */
    if (recipient == USB_REQ_RECIPIENT_ENDPOINT && (q->wIndex & 0xFF) == HID_EP)
    {
        if (q->bRequest == USB_REQ_GET_STATUS)
        {
            zero[0] = zero[1] = 0;
            USBD_CtlSendData(p, zero, 2);
            return USBD_OK;
        }
        USBD_CtlError(p, q);
        return USBD_FAIL;
    }
    if ((recipient == USB_REQ_RECIPIENT_INTERFACE && q->wIndex == 3U) ||
        (recipient == USB_REQ_RECIPIENT_ENDPOINT &&
         ((q->wIndex & 0xFFU)==APP_USB_MSC_EP_IN || (q->wIndex & 0xFFU)==APP_USB_MSC_EP_OUT)))
        return app_usb_msc_setup(p,q);
    if (recipient == USB_REQ_RECIPIENT_INTERFACE && q->wIndex > 3U)
    {
        USBD_CtlError(p, q);
        return USBD_FAIL;
    }
    if (recipient != USB_REQ_RECIPIENT_INTERFACE || q->wIndex != 2)
        return USBD_CDC.Setup(p, q);
    if ((q->bmRequest & USB_REQ_TYPE_MASK) == USB_REQ_TYPE_CLASS)
    {
        switch (q->bRequest)
        {
        case 0x09: /* SET_REPORT(Output, ID2)，兼容含ID和仅LED字节两种控制传输。 */
            if (q->bmRequest != 0x21U || q->wValue != 0x0202U ||
                (q->wLength != 1U && q->wLength != 2U)) break;
            memset(led_rx, 0, sizeof(led_rx));
            led_pending = (uint8_t)q->wLength;
            USBD_CtlPrepareRx(p, led_rx, q->wLength);
            return USBD_OK;
        case 0x0A:
            idle_rate = q->wValue >> 8;
            return USBD_OK;
        case 0x02:
            USBD_CtlSendData(p, &idle_rate, 1);
            return USBD_OK;
        case 0x01:
            if (q->wValue == 0x0202U) {
                zero[0] = 2U; zero[1] = host_leds & 0x1FU;
                USBD_CtlSendData(p, zero, MIN(q->wLength, 2U));
                return USBD_OK;
            }
            memset(zero, 0, sizeof(zero));
            zero[0] = q->wValue & 255;
            if (zero[0] < 1 || zero[0] > 3)
                break;
            USBD_CtlSendData(p, zero, MIN(q->wLength, zero[0] == 1 ? 5 : zero[0] == 2 ? 9 : 3));
            return USBD_OK;
        default:
            break;
        }
    }
    else if ((q->bmRequest & USB_REQ_TYPE_MASK) == USB_REQ_TYPE_STANDARD)
    {
        if (q->bRequest == USB_REQ_GET_DESCRIPTOR)
        {
            if ((q->wValue >> 8) == 0x22)
            {
                USBD_CtlSendData(p, (uint8_t *)report_desc, MIN(q->wLength, sizeof(report_desc)));
                return USBD_OK;
            }
            if ((q->wValue >> 8) == 0x21)
            {
                USBD_CtlSendData(p, hid_desc, MIN(q->wLength, sizeof(hid_desc)));
                return USBD_OK;
            }
        }
        if (q->bRequest == USB_REQ_GET_INTERFACE)
        {
            USBD_CtlSendData(p, &alternate, 1);
            return USBD_OK;
        }
        if (q->bRequest == USB_REQ_SET_INTERFACE && !q->wValue)
            return USBD_OK;
        if (q->bRequest == USB_REQ_GET_STATUS)
        {
            zero[0] = zero[1] = 0;
            USBD_CtlSendData(p, zero, 2);
            return USBD_OK;
        }
    }
    USBD_CtlError(p, q);
    return USBD_FAIL;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 in；具体数据流见下面的调用和返回分支。
 * EN: Helper in in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 参数 / Parameters: USBD_HandleTypeDef *p, uint8_t ep
 * 返回类型 / Return type: uint8_t
 * 阅读下游调用 / Follow calls: DataIn
 */
static uint8_t in(USBD_HandleTypeDef *p, uint8_t ep)
{
    if (ep == 3) return app_usb_msc_in(p);
    if (ep == 2)
    {
        busy = 0;
        return USBD_OK;
    }
    return USBD_CDC.DataIn(p, ep);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 out；具体数据流见下面的调用和返回分支。
 * EN: Helper out in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 参数 / Parameters: USBD_HandleTypeDef *p, uint8_t ep
 * 返回类型 / Return type: uint8_t
 * 阅读下游调用 / Follow calls: DataOut
 */
static uint8_t out(USBD_HandleTypeDef *p, uint8_t ep)
{
    if (ep == 3) return app_usb_msc_out(p);
    return USBD_CDC.DataOut(p, ep);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 rx；具体数据流见下面的调用和返回分支。
 * EN: Helper rx in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 参数 / Parameters: USBD_HandleTypeDef *p
 * 返回类型 / Return type: uint8_t
 * 阅读下游调用 / Follow calls: EP0_RxReady
 */
static uint8_t rx(USBD_HandleTypeDef *p)
{
    if (led_pending) {
        uint8_t size = led_pending;
        led_pending = 0U;
        if (USBD_LL_GetRxDataSize(p, 0U) == size && (size == 1U || led_rx[0] == 2U))
            host_leds = led_rx[size - 1U] & 0x1FU; /* ISR只发布一个字节，不操作LVGL。 */
        return USBD_OK;
    }
    return USBD_CDC.EP0_RxReady(p);
}
int app_hid_leds(void)
{
    uint32_t mask = __get_PRIMASK();
    int result;
    __disable_irq();
    result = app_hid_ready() && !(host_leds & 0x80U) ? (int)host_leds : -1;
    __set_PRIMASK(mask);
    return result;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 qualifier；具体数据流见下面的调用和返回分支。
 * EN: Helper qualifier in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 参数 / Parameters: uint16_t *n
 * 返回类型 / Return type: uint8_t *
 * 阅读下游调用 / Follow calls: GetDeviceQualifierDescriptor
 */
static uint8_t *qualifier(uint16_t *n)
{
    return USBD_CDC.GetDeviceQualifierDescriptor(n);
}
USBD_ClassTypeDef app_usb_composite = {init,       deinit,     setup,      NULL,     rx,
                                       in,         out,        NULL,       NULL,     NULL,
                                       descriptor, descriptor, descriptor, qualifier};
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 hid_ready；具体数据流见下面的调用和返回分支。
 * EN: Helper hid_ready in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 返回类型 / Return type: int
 */
static int hid_ready(void)
{
    return configured && hUsbDeviceFS.dev_state == USBD_STATE_CONFIGURED;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 free_reports；具体数据流见下面的调用和返回分支。
 * EN: Helper free_reports in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 返回类型 / Return type: unsigned
 */
static unsigned free_reports(void)
{
    return (tail + 24 - head - 1) % 24;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 enqueue；具体数据流见下面的调用和返回分支。
 * EN: Helper enqueue in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 参数 / Parameters: const uint8_t *d, uint8_t n
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: hid_ready, free_reports, memcpy
 */
static int enqueue(const uint8_t *d, uint8_t n)
{
    if (!hid_ready() || !free_reports())
        return 0;
    memcpy(queue[head].data, d, n);
    queue[head].size = n;
    head = (head + 1) % 24;
    return 1;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 clamp；具体数据流见下面的调用和返回分支。
 * EN: Helper clamp in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 参数 / Parameters: int x
 * 返回类型 / Return type: int
 */
static int clamp(int x)
{
    return x > 127 ? 127 : x < -127 ? -127 : x;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 hid_mouse；具体数据流见下面的调用和返回分支。
 * EN: Helper hid_mouse in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t b, int x, int y, int w
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: clamp, free_reports, enqueue
 */
static int hid_mouse(uint8_t b, int x, int y, int w)
{
    uint8_t d[5] = {1, b & 7, (uint8_t)clamp(x), (uint8_t)clamp(y), (uint8_t)clamp(w)};
    /* Reserve one slot for release after any pressed-button report. */
    if (b && free_reports() < 2)
        return 0;
    return enqueue(d, 5);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 hid_key；具体数据流见下面的调用和返回分支。
 * EN: Helper hid_key in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t key
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: hid_chord
 */
static int hid_key(uint8_t key)
{
    return hid_chord(0, key);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 hid_chord；具体数据流见下面的调用和返回分支。
 * EN: Helper hid_chord in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t modifiers, uint8_t key
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: hid_ready, free_reports, enqueue
 */
static int hid_chord(uint8_t modifiers, uint8_t key)
{
    uint8_t d[9] = {2, 0, 0, 0, 0, 0, 0, 0, 0};
    if (!hid_ready() || free_reports() < 2)
        return 0;
    d[1] = modifiers;
    d[3] = key;
    enqueue(d, 9);
    d[1] = 0;
    d[3] = 0;
    return enqueue(d, 9);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 hid_consumer；具体数据流见下面的调用和返回分支。
 * EN: Helper hid_consumer in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 参数 / Parameters: uint16_t usage
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: hid_ready, free_reports, enqueue
 */
static int hid_consumer(uint16_t usage)
{
    uint8_t d[3] = {3, (uint8_t)usage, (uint8_t)(usage >> 8)};
    if (!hid_ready() || free_reports() < 2)
        return 0;
    enqueue(d, 3);
    d[1] = d[2] = 0;
    return enqueue(d, 3);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 hid_release；具体数据流见下面的调用和返回分支。
 * EN: Helper hid_release in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 */
static void hid_release(void)
{
    head = tail = 0;
    release_pending = 1;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告：轮询推进（hid_poll）。
 * EN: USB mouse/keyboard reports: poll/advance (hid_poll).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: hid_ready, free_reports, enqueue, __get_PRIMASK, __disable_irq, USBD_LL_Transmit, __set_PRIMASK
 */
static void hid_poll(void)
{
    uint32_t mask;
    if (!hid_ready())
    {
        head = tail = 0;
        release_pending = 1;
        return;
    }
    if (release_pending && free_reports() >= 3)
    {
        uint8_t d[9] = {1, 0, 0, 0, 0, 0, 0, 0, 0};
        enqueue(d, 5);
        d[0] = 2;
        enqueue(d, 9);
        d[0] = 3;
        enqueue(d, 3);
        release_pending = 0;
    }
    /* EP buffer must not change until DataIn. Mask only the short submit. */
    mask = __get_PRIMASK();
    __disable_irq();
    if (!busy && tail != head && hid_ready())
    {
        tx = queue[tail];
        busy = 1;
        if (USBD_LL_Transmit(&hUsbDeviceFS, HID_EP, tx.data, tx.size) == USBD_OK)
            tail = (tail + 1) % 24;
        else
            busy = 0;
    }
    __set_PRIMASK(mask);
}

/* 所有报告生产者位于UI任务；USB复位/完成来自IRQ，短临界区保护队列与成对按下/释放。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 app_hid_ready；具体数据流见下面的调用和返回分支。
 * EN: Helper app_hid_ready in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: hid_ready
 */
int app_hid_ready(void)
{
    return hid_ready();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 app_hid_mouse；具体数据流见下面的调用和返回分支。
 * EN: Helper app_hid_mouse in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t buttons, int x, int y, int wheel
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: __get_PRIMASK, __disable_irq, hid_mouse, __set_PRIMASK
 */
int app_hid_mouse(uint8_t buttons, int x, int y, int wheel)
{
    uint32_t mask = __get_PRIMASK();
    int ok;
    __disable_irq();
    ok = hid_mouse(buttons, x, y, wheel);
    __set_PRIMASK(mask);
    return ok;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 app_hid_key；具体数据流见下面的调用和返回分支。
 * EN: Helper app_hid_key in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t key
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: __get_PRIMASK, __disable_irq, hid_key, __set_PRIMASK
 */
int app_hid_key(uint8_t key)
{
    uint32_t mask = __get_PRIMASK();
    int ok;
    __disable_irq();
    ok = hid_key(key);
    __set_PRIMASK(mask);
    return ok;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 app_hid_chord；具体数据流见下面的调用和返回分支。
 * EN: Helper app_hid_chord in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t modifiers, uint8_t key
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: __get_PRIMASK, __disable_irq, hid_chord, __set_PRIMASK
 */
int app_hid_chord(uint8_t modifiers, uint8_t key)
{
    uint32_t mask = __get_PRIMASK();
    int ok;
    __disable_irq();
    ok = hid_chord(modifiers, key);
    __set_PRIMASK(mask);
    return ok;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 app_hid_consumer；具体数据流见下面的调用和返回分支。
 * EN: Helper app_hid_consumer in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 参数 / Parameters: uint16_t usage
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: __get_PRIMASK, __disable_irq, hid_consumer, __set_PRIMASK
 */
int app_hid_consumer(uint16_t usage)
{
    uint32_t mask = __get_PRIMASK();
    int ok;
    __disable_irq();
    ok = hid_consumer(usage);
    __set_PRIMASK(mask);
    return ok;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 app_hid_release；具体数据流见下面的调用和返回分支。
 * EN: Helper app_hid_release in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: __get_PRIMASK, __disable_irq, hid_release, __set_PRIMASK
 */
void app_hid_release(void)
{
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    hid_release();
    __set_PRIMASK(mask);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告：轮询推进（app_hid_poll）。
 * EN: USB mouse/keyboard reports: poll/advance (app_hid_poll).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: __get_PRIMASK, __disable_irq, hid_poll, __set_PRIMASK
 */
void app_hid_poll(void)
{
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    hid_poll();
    __set_PRIMASK(mask);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB鼠标键盘报告中的辅助函数 app_usb_register_class；具体数据流见下面的调用和返回分支。
 * EN: Helper app_usb_register_class in USB mouse/keyboard reports; see calls and return branches for its data flow.
 * 参数 / Parameters: USBD_HandleTypeDef *device, USBD_ClassTypeDef *unused
 * 返回类型 / Return type: USBD_StatusTypeDef
 * 阅读下游调用 / Follow calls: HAL_PCDEx_SetRxFiFo, HAL_PCDEx_SetTxFiFo, GetDeviceDescriptor, USBD_RegisterClass
 */
USBD_StatusTypeDef app_usb_register_class(USBD_HandleTypeDef *device, USBD_ClassTypeDef *unused)
{
    uint16_t size;
    uint8_t *desc;
    PCD_HandleTypeDef *pcd = (PCD_HandleTypeDef *)device->pData;
    (void)unused;
    /* F4 FS只有320个32位FIFO字，给CDC、HID、MSC各自端点分配独立FIFO。 */
    HAL_PCDEx_SetRxFiFo(pcd, 128U);
    HAL_PCDEx_SetTxFiFo(pcd, 0U, 32U);
    HAL_PCDEx_SetTxFiFo(pcd, 1U, 64U);
    HAL_PCDEx_SetTxFiFo(pcd, 2U, 16U);
    HAL_PCDEx_SetTxFiFo(pcd, 3U, 16U);
    desc = device->pDesc->GetDeviceDescriptor(USBD_SPEED_FULL, &size);
    if (size >= 18U)
    {
        desc[4] = 0xEFU;
        desc[5] = 2U;
        desc[6] = 1U;
        desc[12] = 2U;desc[13] = 2U; /* bcdDevice 2.02: keyboard LED Output report added. */
    }
    return USBD_RegisterClass(device, &app_usb_composite);
}
