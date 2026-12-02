#ifndef USB_POWER_HOST_H
#define USB_POWER_HOST_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

typedef struct { unsigned id; } GPIO_TypeDef;
extern GPIO_TypeDef host_gpio_a, host_gpio_c, host_gpio_d;
#define GPIOA (&host_gpio_a)
#define GPIOC (&host_gpio_c)
#define GPIOD (&host_gpio_d)
#define GPIO_PIN_2 4U
#define GPIO_PIN_9 512U
#define GPIO_PIN_14 16384U
#define GPIO_PIN_SET 1U
#define GPIO_PIN_RESET 0U
#define GPIO_MODE_OUTPUT_PP 1U
#define GPIO_MODE_INPUT 0U
#define GPIO_NOPULL 0U
#define GPIO_PULLUP 1U
#define GPIO_SPEED_FREQ_LOW 0U
typedef struct { uint32_t Pin, Mode, Pull, Speed; } GPIO_InitTypeDef;
typedef enum { HAL_OK, HAL_ERROR } HAL_StatusTypeDef;
typedef enum { USBD_OK, USBD_FAIL } USBD_StatusTypeDef;
typedef struct { uint8_t dev_state, dev_old_state; } USBD_HandleTypeDef;
typedef struct { struct { uint8_t vbus_sensing_enable, low_power_enable; } Init;
                 void *Instance; } PCD_HandleTypeDef;
#define USBD_STATE_DEFAULT 1U
#define USBD_STATE_ADDRESSED 2U
#define USBD_STATE_CONFIGURED 3U
#define USBD_STATE_SUSPENDED 4U
#define DISABLE 0U
#define USB_OTG_FS ((void *)1)
#define __HAL_RCC_GPIOA_CLK_ENABLE() ((void)0)
#define __HAL_RCC_GPIOC_CLK_ENABLE() ((void)0)
#define __HAL_RCC_GPIOD_CLK_ENABLE() ((void)0)
#define __HAL_PCD_ENABLE(pcd) ((void)(pcd))
extern USBD_HandleTypeDef hUsbDeviceFS;
uint32_t __get_PRIMASK(void);
void __disable_irq(void);
void __set_PRIMASK(uint32_t mask);
unsigned HAL_GPIO_ReadPin(GPIO_TypeDef *gpio, uint32_t pin);
void HAL_GPIO_WritePin(GPIO_TypeDef *gpio, uint32_t pin, unsigned value);
void HAL_GPIO_Init(GPIO_TypeDef *gpio, GPIO_InitTypeDef *pin);
void MX_USB_DEVICE_Init(void);
HAL_StatusTypeDef HAL_PCD_Init(PCD_HandleTypeDef *pcd);
HAL_StatusTypeDef HAL_PCD_Stop(PCD_HandleTypeDef *pcd);
HAL_StatusTypeDef HAL_PCD_DeInit(PCD_HandleTypeDef *pcd);
HAL_StatusTypeDef USB_DevConnect(void *instance);
HAL_StatusTypeDef USB_DevDisconnect(void *instance);
USBD_StatusTypeDef USBD_LL_Reset(USBD_HandleTypeDef *device);
USBD_StatusTypeDef USBD_LL_Suspend(USBD_HandleTypeDef *device);
USBD_StatusTypeDef USBD_LL_Resume(USBD_HandleTypeDef *device);
USBD_StatusTypeDef USBD_LL_DevDisconnected(USBD_HandleTypeDef *device);
void app_usb_power_host_shutdown(uint32_t reason) __attribute__((noreturn));
#endif
