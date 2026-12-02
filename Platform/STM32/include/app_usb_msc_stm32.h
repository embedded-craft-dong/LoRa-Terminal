#ifndef APP_USB_MSC_STM32_H
#define APP_USB_MSC_STM32_H
#include "usbd_def.h"
#include <stdbool.h>
#define APP_USB_MSC_EP_IN 0x83U
#define APP_USB_MSC_EP_OUT 0x03U
uint8_t app_usb_msc_init(USBD_HandleTypeDef *device);
void app_usb_msc_deinit(USBD_HandleTypeDef *device);
uint8_t app_usb_msc_setup(USBD_HandleTypeDef *device,USBD_SetupReqTypedef *request);
uint8_t app_usb_msc_in(USBD_HandleTypeDef *device);
uint8_t app_usb_msc_out(USBD_HandleTypeDef *device);
#endif
