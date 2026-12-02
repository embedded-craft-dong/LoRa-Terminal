#include "app_usb_power_stm32.h"
#if defined(APP_USB_POWER_HOST_TEST)
#include "usb_power_host.h"
#else
#include "main.h"
#include "usb_device.h"
#include "usbd_core.h"
extern USBD_HandleTypeDef hUsbDeviceFS; /* CubeMX定义在usb_device.c，生成头文件未声明。 / Owned by the generated USB module. */
#endif

/* 本状态机既由USB中断也由启动/任务访问，所有复合状态更新均在短临界区中完成。
 * USB ISR and task code share these flags; transitions use short PRIMASK critical sections. */
static volatile bool s_initialized, s_class_ready, s_suspended, s_granted;
static volatile bool s_committed, s_usb_guard, s_pcd_live, s_started, s_attached;
static volatile uint8_t s_usb_init_state; /* 0未开始，1执行中，2完成。 / Not started, busy, ready. */
static volatile uint32_t s_resets, s_suspends;
volatile uint32_t app_usb_power_fault_reason;

static bool vbus_present(void)
{
    return HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_9) == GPIO_PIN_SET;
}

static bool input_good(void)
{
    return HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_2) == GPIO_PIN_RESET;
}

static void current_limit(bool high)
{
    /* EN2硬接地：PD14低为100mA，高为500mA；都不是USB suspend模式。
     * EN2 is grounded: this selects 100/500mA, not the charger's suspend mode. */
    HAL_GPIO_WritePin(GPIOD, GPIO_PIN_14, high ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static bool permission(void)
{
    /* dev_config写入发生在class Init成功之前，因此不能仅用它判断授权。
     * dev_config alone can be nonzero after a failed class initialization. */
    return s_initialized && s_started && s_class_ready && !s_suspended &&
           hUsbDeviceFS.dev_state == USBD_STATE_CONFIGURED && vbus_present() && input_good();
}

static void shutdown(uint32_t reason)
{
    __disable_irq();
    app_usb_power_fault_reason = reason;
    s_granted = false;
    s_class_ready = false;
#if defined(APP_USB_POWER_HOST_TEST)
    /* 测试替身用longjmp捕获不可返回路径；生产没有这个出口。 / Host captures this noreturn path. */
    app_usb_power_host_shutdown(reason);
#else
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOE_CLK_ENABLE();
    /* 先把背光从定时器接管为物理低，再移除负载和500mA许可。
     * Preload low before switching the backlight from timer AF to GPIO. */
    GPIOD->BSRR = (uint32_t)GPIO_PIN_12 << 16U;
    GPIOD->MODER = (GPIOD->MODER & ~(3UL << 24U)) | (1UL << 24U);
    if ((RCC->APB1ENR & RCC_APB1ENR_TIM4EN) != 0U)
        TIM4->CCER &= ~TIM_CCER_CC1E;
    GPIOE->BSRR = (uint32_t)(GPIO_PIN_10 | GPIO_PIN_11 | GPIO_PIN_12) << 16U;
    GPIOD->BSRR = (uint32_t)(GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_13) << 16U;
    GPIOC->BSRR = (uint32_t)GPIO_PIN_5 << 16U;
    GPIOB->BSRR = (uint32_t)(GPIO_PIN_3 | GPIO_PIN_5) << 16U;
    GPIOB->MODER = (GPIOB->MODER & ~((3UL << 6U) | (3UL << 10U))) |
                   (1UL << 6U) | (1UL << 10U);
    GPIOE->BSRR = (uint32_t)GPIO_PIN_14 << 16U;
    GPIOE->MODER = (GPIOE->MODER & ~(3UL << 28U)) | (1UL << 28U);
    /* 只停止LCD的SPI请求，不复位与SD/其他业务共享的DMA2控制器。
     * Do not reset the shared DMA2 controller during a product fault. */
    if ((RCC->APB2ENR & RCC_APB2ENR_SPI1EN) != 0U)
    {
        SPI1->CR2 &= ~SPI_CR2_TXDMAEN;
        SPI1->CR1 &= ~SPI_CR1_SPE;
    }
    /* 信号先低再断共享升压，避免已掉电屏幕经信号脚反灌。
     * Drive screen signals low before disabling the shared boost rail. */
    GPIOE->BSRR = (uint32_t)GPIO_PIN_15 << 16U;
    current_limit(false);
    __HAL_RCC_PWR_CLK_ENABLE();
    PWR->CR |= PWR_CR_DBP;
    RTC->BKP2R = reason;
    RTC->BKP4R = 0x4641554CUL;
    /* 降CPU时钟无需等待PLL；保留较长Flash延迟是安全的。
     * Slow only AHB; keep the existing PLL and conservative flash latency. */
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_HPRE) | RCC_CFGR_HPRE_DIV512;
    __DSB();
    __ISB();
    GPIOE->BSRR = (uint32_t)GPIO_PIN_9 << 16U;
    /* 若用户仍按SW1，电源可能不消失。本路径不返回任务，也不自动复位循环。
     * If SW1 is held, remain parked; feeding here prevents an IWDG reboot loop. */
    for (;;)
    {
        IWDG->KR = 0xAAAAU;
        /* 不能等待可能已停止的tick，否则IWDG会把故障park变成复位循环。
         * Do not depend on an interrupt/tick wakeup after a shutdown fault. */
        __NOP();
    }
#endif
}

static void revoke(app_usb_power_event_t event)
{
    if (s_committed && s_usb_guard)
        shutdown(0x7500U + (uint32_t)event);
    s_granted = false;
    current_limit(false);
}

void app_usb_power_event(app_usb_power_event_t event)
{
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    if (event == APP_USB_POWER_RESET)
        ++s_resets;
    if (event == APP_USB_POWER_SUSPEND)
        ++s_suspends;
    if (event == APP_USB_POWER_RESUME)
        s_suspended = false;
    else
    {
        if (event == APP_USB_POWER_SUSPEND)
            s_suspended = true;
        else
        {
            s_class_ready = false;
            s_suspended = false;
        }
        if (s_initialized)
            revoke(event);
    }
    __set_PRIMASK(mask);
}

void app_usb_power_class_ready(bool ready)
{
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    s_class_ready = ready;
    if (!ready && s_initialized)
        revoke(APP_USB_POWER_CLASS_LOST);
    __set_PRIMASK(mask);
}

void app_usb_power_poll(void)
{
    uint32_t mask;
    bool vbus, allow;
    if (!s_initialized)
        return;
    mask = __get_PRIMASK();
    __disable_irq();
    vbus = vbus_present();
    /* 关闭专用VBUS感测后，必须由实际PA9电平控制D+连接，不能只伪造VBUS有效。
     * With dedicated sensing disabled, real PA9 controls the USB pull-up. */
    if (s_pcd_live && s_started && vbus != s_attached)
    {
        if (!vbus)
        {
            app_usb_power_event(APP_USB_POWER_DISCONNECT);
            (void)USB_DevDisconnect(USB_OTG_FS);
            (void)USBD_LL_DevDisconnected(&hUsbDeviceFS);
        }
        else
            (void)USB_DevConnect(USB_OTG_FS);
        s_attached = vbus;
    }
    allow = permission();
    if (!allow)
        revoke(APP_USB_POWER_INPUT_LOST);
    else
    {
        current_limit(true);
        s_granted = true;
        if (s_committed)
            s_usb_guard = true;
    }
    __set_PRIMASK(mask);
}

bool app_usb_power_granted(void)
{
    uint32_t mask = __get_PRIMASK();
    bool result;
    __disable_irq();
    result = s_granted && permission();
    __set_PRIMASK(mask);
    return result;
}

bool app_usb_power_ready_to_run(void)
{
    uint32_t mask = __get_PRIMASK();
    bool result;
    __disable_irq();
    /* 无USB且无外部PGOOD时保留电池开机路径；不把它称作电池健康检测。
     * Preserve battery-only boot. This is not a battery-health measurement. */
    result = s_initialized && ((s_granted && permission()) ||
             (!s_usb_guard && !vbus_present() && !input_good()));
    __set_PRIMASK(mask);
    return result;
}

bool app_usb_power_commit_runtime(void)
{
    uint32_t mask = __get_PRIMASK();
    bool ready;
    __disable_irq();
    ready = app_usb_power_ready_to_run();
    if (ready)
    {
        s_committed = true;
        if (s_granted && permission())
            s_usb_guard = true;
    }
    __set_PRIMASK(mask);
    return ready;
}

void app_usb_power_early_init(void)
{
    GPIO_InitTypeDef pin = {0};
    if (s_initialized)
        return;
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    current_limit(false);
    pin.Pin = GPIO_PIN_14;
    pin.Mode = GPIO_MODE_OUTPUT_PP;
    pin.Pull = GPIO_NOPULL;
    pin.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOD, &pin);
    pin.Pin = GPIO_PIN_9;
    pin.Mode = GPIO_MODE_INPUT;
    HAL_GPIO_Init(GPIOA, &pin);
    pin.Pin = GPIO_PIN_2;
    pin.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(GPIOC, &pin);
    s_initialized = true;
    MX_USB_DEVICE_Init();
}

bool app_usb_power_usb_init_begin(void)
{
    if (s_usb_init_state != 0U)
        return false;
    s_usb_init_state = 1U;
    return true;
}

void app_usb_power_usb_init_end(void)
{
    s_usb_init_state = 2U;
}

void app_usb_power_init_failed(void)
{
    shutdown(0x7500U + APP_USB_POWER_INIT_FAILED);
}

void app_usb_power_snapshot(app_usb_power_snapshot_t *snapshot)
{
    uint32_t mask;
    if (snapshot == NULL)
        return;
    mask = __get_PRIMASK();
    __disable_irq();
    snapshot->fault_reason = app_usb_power_fault_reason;
    snapshot->resets = s_resets;
    snapshot->suspends = s_suspends;
    snapshot->usb_state = hUsbDeviceFS.dev_state;
    snapshot->granted = s_granted && permission();
    snapshot->committed = s_committed;
    snapshot->usb_guard = s_usb_guard;
    snapshot->vbus = vbus_present();
    snapshot->input_good = input_good();
    snapshot->class_ready = s_class_ready;
    __set_PRIMASK(mask);
}

/* 以下适配器只替换生成器中的HAL/USBD接入点；原库文件不修改。
 * These adapters preserve generated callbacks and leave the vendor library unchanged. */
HAL_StatusTypeDef app_usb_power_pcd_init(PCD_HandleTypeDef *pcd)
{
    HAL_StatusTypeDef result;
    pcd->Init.vbus_sensing_enable = DISABLE;
    pcd->Init.low_power_enable = DISABLE;
    result = HAL_PCD_Init(pcd);
    s_pcd_live = result == HAL_OK;
    if (result != HAL_OK)
        app_usb_power_init_failed();
    return result;
}

HAL_StatusTypeDef app_usb_power_pcd_start(PCD_HandleTypeDef *pcd)
{
    /* HAL_PCD_Start无条件接通D+，因此在无VBUS的电池启动时只开中断。
     * Start interrupts without briefly asserting D+ on an unpowered host bus. */
    __HAL_PCD_ENABLE(pcd);
    s_started = true;
    s_attached = vbus_present();
    if (s_attached)
        (void)USB_DevConnect(pcd->Instance);
    else
        (void)USB_DevDisconnect(pcd->Instance);
    return HAL_OK;
}

HAL_StatusTypeDef app_usb_power_pcd_stop(PCD_HandleTypeDef *pcd)
{
    app_usb_power_event(APP_USB_POWER_STOP);
    s_started = s_attached = false;
    return HAL_PCD_Stop(pcd);
}

HAL_StatusTypeDef app_usb_power_pcd_deinit(PCD_HandleTypeDef *pcd)
{
    app_usb_power_event(APP_USB_POWER_DEINIT);
    s_pcd_live = s_started = s_attached = false;
    return HAL_PCD_DeInit(pcd);
}

USBD_StatusTypeDef app_usb_power_bus_reset(USBD_HandleTypeDef *device)
{
    app_usb_power_event(APP_USB_POWER_RESET);
    return USBD_LL_Reset(device);
}

USBD_StatusTypeDef app_usb_power_bus_suspend(USBD_HandleTypeDef *device)
{
    app_usb_power_event(APP_USB_POWER_SUSPEND);
    return USBD_LL_Suspend(device);
}

USBD_StatusTypeDef app_usb_power_bus_resume(USBD_HandleTypeDef *device)
{
    USBD_StatusTypeDef result = USBD_LL_Resume(device);
    app_usb_power_event(APP_USB_POWER_RESUME);
    return result;
}

USBD_StatusTypeDef app_usb_power_bus_disconnect(USBD_HandleTypeDef *device)
{
    app_usb_power_event(APP_USB_POWER_DISCONNECT);
    s_attached = false;
    return USBD_LL_DevDisconnected(device);
}
