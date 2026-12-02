#ifndef APP_USB_STORAGE_H
#define APP_USB_STORAGE_H
#include <stdbool.h>
#include <stdint.h>

/* 文件系统与PC整卡访问互斥；READY时只有storage任务代理USB块请求。 */
typedef enum {
    APP_USB_STORAGE_OFF, APP_USB_STORAGE_PREPARING, APP_USB_STORAGE_READY,
    APP_USB_STORAGE_RETURNING, APP_USB_STORAGE_ERROR
} app_usb_storage_state_t;
typedef struct {
    app_usb_storage_state_t state;
    uint32_t error, read_blocks, written_blocks;
} app_usb_storage_snapshot_t;
bool app_usb_storage_request(bool enabled);
void app_usb_storage_read(app_usb_storage_snapshot_t *out);
bool app_usb_storage_busy(void);

/* 以下接口只由单一storage任务调用；UI/USB IRQ不得调用FatFs或SDIO。 */
bool app_usb_storage_wants_card(void);
void app_usb_storage_claim(uint32_t error);
void app_usb_storage_worker(bool card_present);
bool app_usb_storage_can_release(void);
void app_usb_storage_released(void);
#endif
