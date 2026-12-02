#ifndef APP_USB_POWER_STM32_H
#define APP_USB_POWER_STM32_H

#include <stdbool.h>
#include <stdint.h>

/* 输入电源存在、USB配置许可、电池供电是不同状态。 / Input presence is not USB permission. */
typedef enum
{
    APP_USB_POWER_RESET = 1,
    APP_USB_POWER_SUSPEND,
    APP_USB_POWER_RESUME,
    APP_USB_POWER_DISCONNECT,
    APP_USB_POWER_STOP,
    APP_USB_POWER_DEINIT,
    APP_USB_POWER_CLASS_LOST,
    APP_USB_POWER_INPUT_LOST,
    APP_USB_POWER_INIT_FAILED
} app_usb_power_event_t;

/* 调用前必须有有效的USB 48MHz与HAL tick；不依赖RTOS。 / Requires clocks, not the RTOS. */
void app_usb_power_early_init(void);
/* 有界、无延时，可从1ms HAL tick调用。 / Bounded and safe before or during the scheduler. */
void app_usb_power_poll(void);
void app_usb_power_class_ready(bool ready);
void app_usb_power_event(app_usb_power_event_t event);
bool app_usb_power_granted(void);
bool app_usb_power_ready_to_run(void);
/* 原子复查后提交完整负载；此后USB撤权会安全关机。 / Commit enables strict fail-closed operation. */
bool app_usb_power_commit_runtime(void);

/* CubeMX USB初始化的幂等边界。 / Guard repeated generated USB initialization. */
bool app_usb_power_usb_init_begin(void);
void app_usb_power_usb_init_end(void);
void app_usb_power_init_failed(void);

typedef struct
{
    uint32_t fault_reason, resets, suspends;
    uint8_t usb_state;
    bool granted, committed, usb_guard, vbus, input_good, class_ready;
} app_usb_power_snapshot_t;
/* 在短临界区复制标量，不分配内存。 / Atomic scalar snapshot, no dynamic storage. */
void app_usb_power_snapshot(app_usb_power_snapshot_t *snapshot);

/* 调试器可读；0表示没有触发本模块的故障关机。 / Debugger-visible shutdown reason. */
extern volatile uint32_t app_usb_power_fault_reason;

#endif
