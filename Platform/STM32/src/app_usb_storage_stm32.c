/* USB Bulk-Only Transport with a single 512-byte owned sector buffer.
 * USB callbacks never wait for SDIO. The storage worker performs each sector,
 * then publishes the USB response under a short interrupt exclusion window.
 * A bus reset quarantines an in-flight buffer until its SD DMA has returned. */
#include "app_usb_storage.h"
#include "app_usb_msc_stm32.h"
#include "app_platform.h"
#include "app_audio.h"
#include "app_power.h"
#include "app_update.h"
#include "usbd_core.h"
#include "usbd_ioreq.h"
#include "usbd_ctlreq.h"
#include "ff_gen_drv.h"
#include "sd_diskio.h"
#include "diskio.h"
#include <string.h>

typedef enum { BOT_CBW, BOT_READ_WAIT, BOT_READ_TX, BOT_WRITE_RX, BOT_WRITE_WAIT,
               BOT_SYNC_WAIT, BOT_RESPONSE, BOT_CSW, BOT_STALLED, BOT_RESET_WAIT } bot_state_t;
static USBD_HandleTypeDef *s_device;
static volatile bot_state_t s_bot=BOT_RESET_WAIT;
static volatile bool s_configured,s_requested,s_claimed,s_io_busy;
static volatile uint32_t s_epoch;
static uint32_t s_blocks,s_lba,s_remaining,s_residue,s_tag;
static uint32_t s_read_blocks,s_written_blocks,s_error;
static uint8_t s_cbw[32],s_csw[13],s_response[64];
/* SDIO DMA can access ordinary SRAM. This buffer must never be linked in CCM. */
static uint32_t s_sector[128];
static uint8_t s_csw_status,s_sense_key,s_sense_asc,s_prevent;
static volatile bool s_unit_attention,s_releasing;
static uint32_t le32(const uint8_t *p) { return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24); }
static uint32_t be32(const uint8_t *p) { return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3]; }
static void put_le32(uint8_t *p,uint32_t v) { p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);p[2]=(uint8_t)(v>>16);p[3]=(uint8_t)(v>>24); }
static void put_be32(uint8_t *p,uint32_t v) { p[0]=(uint8_t)(v>>24);p[1]=(uint8_t)(v>>16);p[2]=(uint8_t)(v>>8);p[3]=(uint8_t)v; }
static bool ready(void) { return s_claimed && s_requested && s_blocks && !s_error; }
static void receive_cbw(void)
{
    if(!s_configured || s_io_busy) { s_bot=BOT_RESET_WAIT;return; }
    s_bot=BOT_CBW;
    (void)USBD_LL_PrepareReceive(s_device,APP_USB_MSC_EP_OUT,s_cbw,31U);
}
static void send_csw(uint8_t status)
{
    memset(s_csw,0,sizeof(s_csw));put_le32(s_csw,0x53425355UL);put_le32(s_csw+4,s_tag);
    put_le32(s_csw+8,s_residue);s_csw[12]=status;s_bot=BOT_CSW;
    (void)USBD_LL_Transmit(s_device,APP_USB_MSC_EP_IN,s_csw,sizeof(s_csw));
}
static void fail_command(uint8_t key,uint8_t asc,uint8_t status)
{
    s_sense_key=key;s_sense_asc=asc;s_csw_status=status;
    if(s_residue && (s_cbw[12]&0x80U)) {
        /* An IN host must clear the data stall before receiving the CSW. */
        s_bot=BOT_STALLED;
        (void)USBD_LL_StallEP(s_device,APP_USB_MSC_EP_IN);
    } else {
        /* OUT may already be complete (especially the final WRITE sector).
         * Queue failure CSW now; waiting for an OUT clear-halt would deadlock a
         * host which is already waiting on IN. Stall any remaining OUT payload. */
        if(s_residue && !(s_bot==BOT_WRITE_WAIT && s_remaining==1U))
            (void)USBD_LL_StallEP(s_device,APP_USB_MSC_EP_OUT);
        send_csw(status);
    }
}
static bool no_data(void)
{
    if(s_residue) { fail_command(5U,0x24U,2U);return false; }
    return true;
}
static bool media_ready(void)
{
    if(!ready()) { fail_command(2U,0x3AU,1U);return false; }
    if(s_unit_attention) { s_unit_attention=false;fail_command(6U,0x28U,1U);return false; }
    return true;
}
static void response(unsigned bytes,unsigned allocation)
{
    if(s_residue && !(s_cbw[12]&0x80U)) { fail_command(5U,0x24U,2U);return; }
    if(bytes>allocation) bytes=allocation;
    if(bytes>s_residue) bytes=s_residue;
    s_residue-=bytes;s_bot=BOT_RESPONSE;
    (void)USBD_LL_Transmit(s_device,APP_USB_MSC_EP_IN,s_response,(uint16_t)bytes);
}
static void command(void)
{
    uint8_t *c=s_cbw+15;uint32_t blocks;unsigned allocation;
    s_tag=le32(s_cbw+4);s_residue=le32(s_cbw+8);s_csw_status=0U;
    memset(s_response,0,sizeof(s_response));
    switch(c[0]) {
    case 0x12: /* INQUIRY does not require inserted media. */
        if(c[1]&1U) {
            if(c[2]!=0U) { fail_command(5U,0x24U,1U);break; }
            s_response[3]=1U;response(5U,c[4]);break;
        }
        if(c[2]) { fail_command(5U,0x24U,1U);break; }
        s_response[1]=0x80U;s_response[2]=5U;s_response[3]=2U;s_response[4]=31U;
        memcpy(s_response+8,"LORA    SD CARD         1.00",28U);response(36U,c[4]);break;
    case 0x03: /* REQUEST SENSE returns and consumes the last command sense. */
        s_response[0]=0x70U;s_response[2]=s_sense_key;s_response[7]=10U;s_response[12]=s_sense_asc;
        s_sense_key=s_sense_asc=0U;response(18U,c[4]);break;
    case 0x00: if(no_data() && media_ready()) send_csw(0U);
        break;
    case 0x25: /* READ CAPACITY(10) */
        if(!media_ready()) break;
        put_be32(s_response,s_blocks-1U);put_be32(s_response+4,512U);response(8U,8U);break;
    case 0x23: /* READ FORMAT CAPACITIES */
        if(!media_ready()) break;
        s_response[3]=8U;put_be32(s_response+4,s_blocks);s_response[8]=2U;s_response[10]=2U;
        allocation=((unsigned)c[7]<<8)|c[8];response(12U,allocation);break;
    case 0x1A: /* MODE SENSE(6), writable with no volatile write cache. */
        s_response[0]=3U;response(4U,c[4]);break;
    case 0x5A: /* MODE SENSE(10) */
        s_response[1]=6U;response(8U,((unsigned)c[7]<<8)|c[8]);break;
    case 0x1E: /* PREVENT/ALLOW MEDIUM REMOVAL */
        if(no_data()) { s_prevent=c[4]&1U;send_csw(0U); } break;
    case 0x1B: /* START STOP UNIT; host eject returns ownership after CSW completion. */
        if(!no_data()) break;
        if((c[4]&3U)==2U) {
            if(s_prevent) { fail_command(5U,0x53U,1U);break; }
            s_requested=false;s_releasing=true;
        }
        send_csw(0U);break;
    case 0x35: /* SYNCHRONIZE CACHE(10), still executes on the storage task. */
        if(no_data() && media_ready()) s_bot=BOT_SYNC_WAIT;
        break;
    case 0x2F: /* VERIFY(10) without comparison data. */
        if(c[1]&2U) { fail_command(5U,0x24U,1U);break; }
        if(no_data() && media_ready()) send_csw(0U);
        break;
    case 0x28: case 0x2A: /* READ/WRITE(10) */
    case 0xA8: case 0xAA: /* READ/WRITE(12) */
        if(!media_ready()) break;
        s_lba=be32(c+2);blocks=(c[0]==0xA8U || c[0]==0xAAU)?be32(c+6):((uint32_t)c[7]<<8)|c[8];
        if(s_lba>s_blocks || blocks>s_blocks-s_lba) { fail_command(5U,0x21U,1U);break; }
        if(blocks>0x7FFFFFUL || s_residue!=blocks*512U ||
           ((c[0]==0x28U || c[0]==0xA8U)!=(bool)(s_cbw[12]&0x80U))) { fail_command(5U,0x24U,2U);break; }
        s_remaining=blocks;
        if(!blocks) { send_csw(0U);break; }
        if(c[0]==0x28U || c[0]==0xA8U) s_bot=BOT_READ_WAIT;
        else { s_bot=BOT_WRITE_RX;(void)USBD_LL_PrepareReceive(s_device,APP_USB_MSC_EP_OUT,(uint8_t*)s_sector,512U); }
        break;
    default:fail_command(5U,0x20U,1U);break;
    }
}
uint8_t app_usb_msc_init(USBD_HandleTypeDef *device)
{
    s_device=device;s_configured=false;++s_epoch;s_prevent=0U;
    if(USBD_LL_OpenEP(device,APP_USB_MSC_EP_IN,USBD_EP_TYPE_BULK,64U)!=USBD_OK) return USBD_FAIL;
    if(USBD_LL_OpenEP(device,APP_USB_MSC_EP_OUT,USBD_EP_TYPE_BULK,64U)!=USBD_OK) {
        (void)USBD_LL_CloseEP(device,APP_USB_MSC_EP_IN);return USBD_FAIL;
    }
    device->ep_in[3].is_used=device->ep_out[3].is_used=1U;s_configured=true;
    s_unit_attention=true;receive_cbw();return USBD_OK;
}
void app_usb_msc_deinit(USBD_HandleTypeDef *device)
{
    s_configured=false;++s_epoch;s_bot=BOT_RESET_WAIT;s_prevent=0U;
    (void)USBD_LL_CloseEP(device,APP_USB_MSC_EP_IN);(void)USBD_LL_CloseEP(device,APP_USB_MSC_EP_OUT);
    device->ep_in[3].is_used=device->ep_out[3].is_used=0U;
}
uint8_t app_usb_msc_setup(USBD_HandleTypeDef *device,USBD_SetupReqTypedef *q)
{
    static uint8_t zero[2];
    if((q->bmRequest&USB_REQ_TYPE_MASK)==USB_REQ_TYPE_CLASS && q->wIndex==3U) {
        if(q->bRequest==0xFEU && q->bmRequest==0xA1U && !q->wValue && q->wLength==1U) {
            zero[0]=0U;USBD_CtlSendData(device,zero,1U);return USBD_OK;
        }
        if(q->bRequest==0xFFU && q->bmRequest==0x21U && !q->wValue && !q->wLength) {
            ++s_epoch;s_prevent=0U;(void)USBD_LL_FlushEP(device,APP_USB_MSC_EP_IN);
            (void)USBD_LL_FlushEP(device,APP_USB_MSC_EP_OUT);receive_cbw();return USBD_OK;
        }
    }
    if((q->bmRequest&USB_REQ_TYPE_MASK)==USB_REQ_TYPE_STANDARD) {
        if((q->bmRequest&0x1FU)==USB_REQ_RECIPIENT_ENDPOINT && q->bRequest==USB_REQ_CLEAR_FEATURE && !q->wValue) {
            (void)USBD_LL_ClearStallEP(device,(uint8_t)q->wIndex);
            if(s_bot==BOT_STALLED) send_csw(s_csw_status);
            return USBD_OK;
        }
        if(q->bRequest==USB_REQ_GET_STATUS) { zero[0]=zero[1]=0U;USBD_CtlSendData(device,zero,2U);return USBD_OK; }
        if(q->wIndex==3U && q->bRequest==USB_REQ_GET_INTERFACE) { zero[0]=0U;USBD_CtlSendData(device,zero,1U);return USBD_OK; }
        if(q->wIndex==3U && q->bRequest==USB_REQ_SET_INTERFACE && !q->wValue) return USBD_OK;
    }
    USBD_CtlError(device,q);return USBD_FAIL;
}
uint8_t app_usb_msc_in(USBD_HandleTypeDef *device)
{
    (void)device;
    if(s_bot==BOT_READ_TX) {
        s_residue-=512U;++s_lba;--s_remaining;
        if(s_remaining) s_bot=BOT_READ_WAIT; else send_csw(0U);
    } else if(s_bot==BOT_RESPONSE) send_csw(0U);
    else if(s_bot==BOT_CSW) receive_cbw();
    return USBD_OK;
}
uint8_t app_usb_msc_out(USBD_HandleTypeDef *device)
{
    uint32_t n=USBD_LL_GetRxDataSize(device,3U);
    if(s_bot==BOT_CBW) {
        if(n!=31U || le32(s_cbw)!=0x43425355UL || (s_cbw[12]&0x7FU) || s_cbw[13] || !s_cbw[14] || s_cbw[14]>16U) {
            s_bot=BOT_RESET_WAIT;(void)USBD_LL_StallEP(device,APP_USB_MSC_EP_IN);(void)USBD_LL_StallEP(device,APP_USB_MSC_EP_OUT);return USBD_FAIL;
        }
        command();
    } else if(s_bot==BOT_WRITE_RX) {
        if(n!=512U) { fail_command(5U,0x24U,2U);return USBD_FAIL; }
        s_bot=BOT_WRITE_WAIT;
    }
    return USBD_OK;
}
bool app_usb_storage_request(bool enabled)
{
    uint32_t mask;bool ok=true;
    if(enabled) {
        app_audio_snapshot_t audio;
        /* Never steal an in-progress recording before its WAV header/close is
         * durable. These snapshots use RTOS locks, so inspect before IRQ mask. */
        if(!app_audio_read(&audio) || app_update_busy() ||
           (audio.state!=APP_AUDIO_IDLE && audio.state!=APP_AUDIO_ERROR &&
            audio.state!=APP_AUDIO_PLAYING)) return false;
    }
    mask=__get_PRIMASK();__disable_irq();
    if(enabled && (!s_configured || s_releasing || (s_claimed && s_error))) ok=false;
    /* Do not enter RETURNING while the host may stop halfway through a command.
     * A busy OFF is retryable; only a completed CBW/CSW boundary can release media. */
    else if(!enabled && (s_prevent || s_io_busy ||
            (s_configured && s_bot!=BOT_CBW && s_bot!=BOT_RESET_WAIT))) ok=false;
    else {
        s_requested=enabled;
        if(enabled && !s_claimed) s_error=0U;
        if(!enabled) s_releasing=s_releasing || s_claimed;
    }
    __set_PRIMASK(mask);
    if(ok && enabled) {app_power_wake();app_audio_stop();}
    return ok;
}
void app_usb_storage_read(app_usb_storage_snapshot_t *out)
{
    uint32_t mask;
    if(!out)return;
    mask=__get_PRIMASK();__disable_irq();
    out->state=s_error?APP_USB_STORAGE_ERROR:s_releasing?APP_USB_STORAGE_RETURNING:
        s_claimed&&s_requested?APP_USB_STORAGE_READY:s_requested?APP_USB_STORAGE_PREPARING:APP_USB_STORAGE_OFF;
    out->error=s_error;out->read_blocks=s_read_blocks;out->written_blocks=s_written_blocks;
    __set_PRIMASK(mask);
}
bool app_usb_storage_busy(void) { return s_requested || s_claimed || s_io_busy || s_releasing; }
bool app_usb_storage_wants_card(void) { return s_requested && !s_claimed; }
void app_usb_storage_claim(uint32_t error)
{
    DWORD sectors=0U;
    if(!error && (SD_Driver.disk_initialize(0U)&STA_NOINIT)) error=1U;
    if(!error && SD_Driver.disk_ioctl(0U,GET_SECTOR_COUNT,&sectors)!=RES_OK) error=2U;
    if(!error && !sectors) error=3U;
    s_blocks=error?0U:sectors;s_claimed=error==0U;s_error=error;s_unit_attention=true;
    if(error) {s_requested=false;s_releasing=true;}
}
bool app_usb_storage_can_release(void)
{
    return !s_requested && !s_io_busy &&
           (!s_configured || s_bot==BOT_CBW || s_bot==BOT_RESET_WAIT);
}
void app_usb_storage_released(void)
{
    s_claimed=false;s_blocks=0U;s_releasing=false;s_unit_attention=true;s_prevent=0U;
}
void app_usb_storage_worker(bool present)
{
    bot_state_t job;uint32_t epoch,lba,mask;DRESULT result;
    mask=__get_PRIMASK();__disable_irq();job=s_bot;
    /* Cache invalidation must not depend on receiving a READ command. A removed
     * card cannot keep reporting READY/capacity, and reinsertion requires OFF/ON. */
    if(s_claimed && !present) {s_error=0x100U+RES_NOTRDY;s_unit_attention=true;}
    if(!s_claimed || s_io_busy || !s_configured ||
       (job!=BOT_READ_WAIT && job!=BOT_WRITE_WAIT && job!=BOT_SYNC_WAIT)) { __set_PRIMASK(mask);return; }
    s_io_busy=true;epoch=s_epoch;lba=s_lba;__set_PRIMASK(mask);
    result=!present?RES_NOTRDY:job==BOT_READ_WAIT?SD_Driver.disk_read(0U,(BYTE*)s_sector,lba,1U):
        job==BOT_WRITE_WAIT?SD_Driver.disk_write(0U,(const BYTE*)s_sector,lba,1U):SD_Driver.disk_ioctl(0U,CTRL_SYNC,NULL);
    mask=__get_PRIMASK();__disable_irq();s_io_busy=false;
    if(epoch!=s_epoch || !s_configured) { receive_cbw();__set_PRIMASK(mask);return; }
    if(result!=RES_OK) { s_error=0x100U+(uint32_t)result;fail_command(3U,job==BOT_WRITE_WAIT?0x0CU:0x11U,1U); }
    else if(job==BOT_READ_WAIT) {
        ++s_read_blocks;s_bot=BOT_READ_TX;(void)USBD_LL_Transmit(s_device,APP_USB_MSC_EP_IN,(uint8_t*)s_sector,512U);
    } else if(job==BOT_WRITE_WAIT) {
        ++s_written_blocks;s_residue-=512U;++s_lba;--s_remaining;
        if(!s_remaining)send_csw(0U);
        else { s_bot=BOT_WRITE_RX;(void)USBD_LL_PrepareReceive(s_device,APP_USB_MSC_EP_OUT,(uint8_t*)s_sector,512U); }
    } else send_csw(0U);
    __set_PRIMASK(mask);
}
