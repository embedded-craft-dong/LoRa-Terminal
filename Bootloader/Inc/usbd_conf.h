/* Boot-only CDC configuration. No RTOS, storage, commands or dynamic allocation. */
#ifndef BOOT_USBD_CONF_H
#define BOOT_USBD_CONF_H
#include "stm32f4xx_hal.h"
#include <string.h>
#define USBD_MAX_NUM_INTERFACES 2U
#define USBD_MAX_NUM_CONFIGURATION 1U
#define USBD_MAX_STR_DESC_SIZ 128U
#define USBD_MAX_POWER 250U
#define USBD_DEBUG_LEVEL 0U
#define USBD_LPM_ENABLED 0U
#define USBD_SELF_POWERED 0U
#define DEVICE_FS 0U
#define DEVICE_HS 1U
void *Boot_USBAlloc(uint32_t size);
void Boot_USBFree(void *p);
#define USBD_malloc Boot_USBAlloc
#define USBD_free Boot_USBFree
#define USBD_memset memset
#define USBD_memcpy memcpy
#define USBD_Delay HAL_Delay
#define USBD_UsrLog(...)
#define USBD_ErrLog(...)
#define USBD_DbgLog(...)
#endif
