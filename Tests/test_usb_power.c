/* 直接编译产品状态机；只有寄存器/不可返回停机由替身代替。
 * Compile the actual production state machine; replace hardware and noreturn parking only. */
#include <assert.h>
#include <setjmp.h>
#include <stdio.h>
#include <string.h>
#define APP_USB_POWER_HOST_TEST 1
#include "../Platform/STM32/src/app_usb_power_stm32.c"

GPIO_TypeDef host_gpio_a = {0}, host_gpio_c = {2}, host_gpio_d = {3};
USBD_HandleTypeDef hUsbDeviceFS;
static PCD_HandleTypeDef pcd;
static uint32_t irq_mask, fatal_reason;
static bool vbus, pgood, pd14;
static unsigned starts, attaches, detaches, init_calls;
static bool init_failure;
static jmp_buf fatal_exit;

uint32_t __get_PRIMASK(void) { return irq_mask; }
void __disable_irq(void) { irq_mask = 1U; }
void __set_PRIMASK(uint32_t mask) { irq_mask = mask; }
unsigned HAL_GPIO_ReadPin(GPIO_TypeDef *gpio, uint32_t pin)
{
    assert((gpio == GPIOA && pin == GPIO_PIN_9) || (gpio == GPIOC && pin == GPIO_PIN_2));
    return gpio == GPIOA ? vbus : !pgood;
}
void HAL_GPIO_WritePin(GPIO_TypeDef *gpio, uint32_t pin, unsigned value)
{
    assert(gpio == GPIOD && pin == GPIO_PIN_14 && irq_mask <= 1U);
    pd14 = value != 0U;
}
void HAL_GPIO_Init(GPIO_TypeDef *gpio, GPIO_InitTypeDef *pin) { (void)gpio; (void)pin; }
HAL_StatusTypeDef HAL_PCD_Init(PCD_HandleTypeDef *handle)
{
    assert(handle->Init.vbus_sensing_enable == DISABLE);
    assert(handle->Init.low_power_enable == DISABLE);
    ++init_calls;
    return init_failure ? HAL_ERROR : HAL_OK;
}
HAL_StatusTypeDef HAL_PCD_Stop(PCD_HandleTypeDef *handle) { (void)handle; return HAL_OK; }
HAL_StatusTypeDef HAL_PCD_DeInit(PCD_HandleTypeDef *handle) { (void)handle; return HAL_OK; }
HAL_StatusTypeDef USB_DevConnect(void *instance) { assert(instance == USB_OTG_FS); ++attaches; return HAL_OK; }
HAL_StatusTypeDef USB_DevDisconnect(void *instance) { assert(instance == USB_OTG_FS); ++detaches; return HAL_OK; }
USBD_StatusTypeDef USBD_LL_Reset(USBD_HandleTypeDef *device)
{
    device->dev_state = USBD_STATE_DEFAULT;
    app_usb_power_class_ready(false);
    return USBD_OK;
}
USBD_StatusTypeDef USBD_LL_Suspend(USBD_HandleTypeDef *device)
{
    device->dev_old_state = device->dev_state;
    device->dev_state = USBD_STATE_SUSPENDED;
    return USBD_OK;
}
USBD_StatusTypeDef USBD_LL_Resume(USBD_HandleTypeDef *device)
{
    device->dev_state = device->dev_old_state;
    return USBD_OK;
}
USBD_StatusTypeDef USBD_LL_DevDisconnected(USBD_HandleTypeDef *device)
{
    device->dev_state = USBD_STATE_DEFAULT;
    app_usb_power_class_ready(false);
    return USBD_OK;
}
void app_usb_power_host_shutdown(uint32_t reason)
{
    assert(irq_mask == 1U);
    fatal_reason = reason;
    longjmp(fatal_exit, 1);
}
void MX_USB_DEVICE_Init(void)
{
    if (!app_usb_power_usb_init_begin()) return;
    pcd.Instance = USB_OTG_FS;
    pcd.Init.vbus_sensing_enable = 1U;
    pcd.Init.low_power_enable = 1U;
    assert(app_usb_power_pcd_init(&pcd) == HAL_OK);
    assert(app_usb_power_pcd_start(&pcd) == HAL_OK);
    ++starts;
    app_usb_power_usb_init_end();
}
static void reset(bool usb, bool input)
{
    s_initialized = s_class_ready = s_suspended = s_granted = false;
    s_committed = s_usb_guard = s_pcd_live = s_started = s_attached = false;
    s_usb_init_state = 0U;
    s_resets = s_suspends = 0U;
    app_usb_power_fault_reason = fatal_reason = irq_mask = 0U;
    starts = attaches = detaches = init_calls = 0U;
    init_failure = false;
    memset(&hUsbDeviceFS, 0, sizeof(hUsbDeviceFS));
    vbus = usb; pgood = input; pd14 = false;
    app_usb_power_early_init();
}
static void configured(void)
{
    app_usb_power_class_ready(true);
    hUsbDeviceFS.dev_state = USBD_STATE_CONFIGURED;
    app_usb_power_poll();
    assert(pd14 && app_usb_power_granted());
}
static void expect_event_shutdown(app_usb_power_event_t event)
{
    reset(true, true); configured();
    assert(app_usb_power_commit_runtime());
    if (setjmp(fatal_exit) == 0)
    {
        app_usb_power_event(event);
        assert(!"committed USB revoke returned to business code");
    }
    assert(fatal_reason == 0x7500U + (uint32_t)event);
}
int main(void)
{
    unsigned bits;
    app_usb_power_snapshot_t snapshot;
    /* 全部条件的真值表不是唯一测试；后面还执行真实生命周期序列。
     * Cover every permission condition, then exercise real transition sequences. */
    for (bits = 0; bits < 32U; ++bits)
    {
        reset((bits & 1U) != 0U, (bits & 2U) != 0U);
        s_started = (bits & 4U) != 0U;
        app_usb_power_class_ready((bits & 8U) != 0U);
        hUsbDeviceFS.dev_state = bits & 16U ? USBD_STATE_CONFIGURED : USBD_STATE_ADDRESSED;
        app_usb_power_poll();
        assert(app_usb_power_granted() == (bits == 31U));
        assert(pd14 == (bits == 31U));
    }
    reset(true, true);
    app_usb_power_early_init(); MX_USB_DEVICE_Init();
    assert(starts == 1U && init_calls == 1U);
    assert(!app_usb_power_ready_to_run() && !app_usb_power_commit_runtime());
    app_usb_power_bus_suspend(&hUsbDeviceFS);
    app_usb_power_poll();
    assert(!pd14 && !s_class_ready);
    app_usb_power_bus_reset(&hUsbDeviceFS); configured();
    app_usb_power_bus_suspend(&hUsbDeviceFS);
    assert(!pd14 && s_class_ready && !app_usb_power_granted());
    app_usb_power_bus_resume(&hUsbDeviceFS); app_usb_power_poll();
    assert(pd14 && app_usb_power_ready_to_run());
    app_usb_power_snapshot(&snapshot);
    assert(snapshot.resets == 1U && snapshot.suspends == 2U && !snapshot.committed);
    app_usb_power_class_ready(false);
    assert(!pd14 && !app_usb_power_commit_runtime());
    configured();
    pgood = false; /* 检查授权检查后输入变化的提交竞态。 / Recheck inputs at commit. */
    assert(!app_usb_power_commit_runtime());
    app_usb_power_poll(); assert(!pd14);
    for (bits = APP_USB_POWER_RESET; bits <= APP_USB_POWER_INIT_FAILED; ++bits)
        if (bits != APP_USB_POWER_RESUME)
            expect_event_shutdown((app_usb_power_event_t)bits);
    reset(true, true); configured(); assert(app_usb_power_commit_runtime());
    if (setjmp(fatal_exit) == 0)
    {
        vbus = false; app_usb_power_poll(); assert(!"unplug returned");
    }
    assert(fatal_reason == 0x7500U + APP_USB_POWER_DISCONNECT);
    reset(true, true); configured(); assert(app_usb_power_commit_runtime());
    if (setjmp(fatal_exit) == 0)
    {
        pgood = false; app_usb_power_poll(); assert(!"input loss returned");
    }
    assert(fatal_reason == 0x7500U + APP_USB_POWER_INPUT_LOST);
    reset(false, false);
    assert(attaches == 0U && !pd14 && app_usb_power_commit_runtime());
    app_usb_power_poll(); assert(!fatal_reason && !pd14);
    vbus = pgood = true; app_usb_power_poll();
    assert(attaches == 1U && !pd14 && !s_usb_guard);
    app_usb_power_bus_reset(&hUsbDeviceFS); configured();
    assert(s_usb_guard);
    reset(false, true); assert(!app_usb_power_ready_to_run());
    reset(true, false); assert(!app_usb_power_ready_to_run());
    /* 未提交阶段的STOP/DEINIT可返回，但必须撤权；再启动需重新配置。
     * Stop/deinit before runtime revoke permission and require fresh configuration. */
    reset(true, true); configured();
    assert(app_usb_power_pcd_stop(&pcd) == HAL_OK && !pd14 && !s_started && !s_class_ready);
    assert(app_usb_power_pcd_start(&pcd) == HAL_OK);
    app_usb_power_poll(); assert(!pd14);
    configured();
    assert(app_usb_power_pcd_deinit(&pcd) == HAL_OK && !pd14 && !s_pcd_live);
    app_usb_power_snapshot(NULL);
    reset(true, true);
    init_failure = true;
    if (setjmp(fatal_exit) == 0)
    {
        (void)app_usb_power_pcd_init(&pcd); assert(!"failed HAL init returned");
    }
    assert(fatal_reason == 0x7500U + APP_USB_POWER_INIT_FAILED && !s_pcd_live);
    puts("PASS actual USB power C: permission matrix, early suspend/resume/reset, class failure, atomic commit, strict revoke, battery attach, stop/deinit, init-once");
    return 0;
}
