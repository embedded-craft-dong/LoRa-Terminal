/* Minimal ST CDC adapter used only to obtain USB's configured current budget.
 * A distinct boot serial keeps its single CDC interface separate from the app's
 * composite CDC/HID/MSC instance. Received data is discarded, never executed. */
#include "boot_board.h"
#include "usbd_core.h"
#include "usbd_cdc.h"
#include "usbd_ctlreq.h"
static USBD_HandleTypeDef dev;
static PCD_HandleTypeDef pcd;
static USBD_CDC_HandleTypeDef cdc_storage;
static uint8_t rx[64], tx[64], string_buf[128];
static volatile uint8_t ready, suspended;
static uint8_t live, allocated;
static uint8_t device_desc[] = {18,1,0,2,2,2,0,64,0x83,0x04,0x40,0x57,0,3,1,2,3,1};
static uint8_t lang[] = {4,3,9,4};
static uint8_t *desc_device(USBD_SpeedTypeDef s,uint16_t *n) {(void)s;*n=sizeof(device_desc);return device_desc;}
static uint8_t *desc_lang(USBD_SpeedTypeDef s,uint16_t *n) {(void)s;*n=sizeof(lang);return lang;}
static uint8_t *str(const char *s,uint16_t *n) {USBD_GetString((uint8_t *)s,string_buf,n);return string_buf;}
static uint8_t *desc_maker(USBD_SpeedTypeDef s,uint16_t *n) {(void)s;return str("LORA",n);}
static uint8_t *desc_product(USBD_SpeedTypeDef s,uint16_t *n) {(void)s;return str("LORA Boot Progress",n);}
static uint8_t *desc_serial(USBD_SpeedTypeDef s,uint16_t *n) {
    char text[29];const char hex[]="0123456789ABCDEF";unsigned i;
    const uint8_t *uid=(const uint8_t *)UID_BASE;(void)s;
    for(i=0;i<12;++i){text[2*i]=hex[uid[i]>>4];text[2*i+1]=hex[uid[i]&15];}
    memcpy(text+24,"BOOT",5);return str(text,n);
}
static USBD_DescriptorsTypeDef descriptors={desc_device,desc_lang,desc_maker,desc_product,desc_serial,desc_product,desc_product};
static int8_t cdc_init(void) {
    USBD_CDC_SetTxBuffer(&dev,tx,0);USBD_CDC_SetRxBuffer(&dev,rx);ready=1;return 0;
}
static int8_t cdc_deinit(void) {ready=0;Boot_BoardRevoke();return 0;}
static int8_t cdc_control(uint8_t cmd,uint8_t *p,uint16_t n) {
    static const uint8_t line[7]={0,0xC2,1,0,0,0,8};
    if(cmd==CDC_GET_LINE_CODING && n>=7)memcpy(p,line,7);return 0;
}
static int8_t cdc_receive(uint8_t *p,uint32_t *n) {(void)p;(void)n;USBD_CDC_ReceivePacket(&dev);return 0;}
static USBD_CDC_ItfTypeDef interface={cdc_init,cdc_deinit,cdc_control,cdc_receive,0};
void *Boot_USBAlloc(uint32_t n) {if(allocated || n>sizeof(cdc_storage))return 0;allocated=1;return &cdc_storage;}
void Boot_USBFree(void *p) {(void)p;allocated=0;}
int Boot_USBReady(void) {return live && ready && !suspended && dev.dev_state==USBD_STATE_CONFIGURED;}
int Boot_USBStart(void) {
    if(USBD_Init(&dev,&descriptors,DEVICE_FS)!=USBD_OK)return 0;
    live=1;
    if(USBD_RegisterClass(&dev,&USBD_CDC)!=USBD_OK ||
       USBD_CDC_RegisterInterface(&dev,&interface)!=USBD_OK || USBD_Start(&dev)!=USBD_OK)return 0;
    return 1;
}
void Boot_USBStop(void) {if(live){USBD_Stop(&dev);USBD_DeInit(&dev);live=0;}ready=0;}
void OTG_FS_IRQHandler(void) {HAL_PCD_IRQHandler(&pcd);}
void HAL_PCD_MspInit(PCD_HandleTypeDef *p) {
    GPIO_InitTypeDef g={0};(void)p;__HAL_RCC_GPIOA_CLK_ENABLE();
    g.Pin=GPIO_PIN_11|GPIO_PIN_12;g.Mode=GPIO_MODE_AF_PP;g.Speed=GPIO_SPEED_FREQ_VERY_HIGH;g.Alternate=GPIO_AF10_OTG_FS;HAL_GPIO_Init(GPIOA,&g);
    __HAL_RCC_USB_OTG_FS_CLK_ENABLE();HAL_NVIC_SetPriority(OTG_FS_IRQn,3,0);HAL_NVIC_EnableIRQ(OTG_FS_IRQn);
}
void HAL_PCD_MspDeInit(PCD_HandleTypeDef *p) {(void)p;HAL_NVIC_DisableIRQ(OTG_FS_IRQn);__HAL_RCC_USB_OTG_FS_FORCE_RESET();__HAL_RCC_USB_OTG_FS_RELEASE_RESET();__HAL_RCC_USB_OTG_FS_CLK_DISABLE();HAL_GPIO_DeInit(GPIOA,GPIO_PIN_11|GPIO_PIN_12);}
void HAL_PCD_SetupStageCallback(PCD_HandleTypeDef *p){USBD_LL_SetupStage(p->pData,(uint8_t *)p->Setup);}
void HAL_PCD_DataOutStageCallback(PCD_HandleTypeDef *p,uint8_t ep){USBD_LL_DataOutStage(p->pData,ep,p->OUT_ep[ep].xfer_buff);}
void HAL_PCD_DataInStageCallback(PCD_HandleTypeDef *p,uint8_t ep){USBD_LL_DataInStage(p->pData,ep,p->IN_ep[ep].xfer_buff);}
void HAL_PCD_SOFCallback(PCD_HandleTypeDef *p){USBD_LL_SOF(p->pData);}
void HAL_PCD_ResetCallback(PCD_HandleTypeDef *p){ready=0;suspended=0;Boot_BoardRevoke();USBD_LL_SetSpeed(p->pData,USBD_SPEED_FULL);USBD_LL_Reset(p->pData);}
void HAL_PCD_SuspendCallback(PCD_HandleTypeDef *p){suspended=1;Boot_BoardRevoke();USBD_LL_Suspend(p->pData);}
void HAL_PCD_ResumeCallback(PCD_HandleTypeDef *p){suspended=0;USBD_LL_Resume(p->pData);}
void HAL_PCD_ConnectCallback(PCD_HandleTypeDef *p){USBD_LL_DevConnected(p->pData);}
void HAL_PCD_DisconnectCallback(PCD_HandleTypeDef *p){ready=0;Boot_BoardRevoke();USBD_LL_DevDisconnected(p->pData);}
static USBD_StatusTypeDef status(HAL_StatusTypeDef s){return s==HAL_OK?USBD_OK:USBD_FAIL;}
USBD_StatusTypeDef USBD_LL_Init(USBD_HandleTypeDef *d) {
    pcd.Instance=USB_OTG_FS;pcd.Init.dev_endpoints=4;pcd.Init.speed=PCD_SPEED_FULL;
    pcd.Init.phy_itface=PCD_PHY_EMBEDDED;pcd.Init.dma_enable=DISABLE;
    pcd.Init.Sof_enable=DISABLE;pcd.Init.low_power_enable=DISABLE;pcd.Init.lpm_enable=DISABLE;
    pcd.Init.vbus_sensing_enable=DISABLE;pcd.Init.use_dedicated_ep1=DISABLE;
    pcd.pData=d;d->pData=&pcd;
    if(HAL_PCD_Init(&pcd)!=HAL_OK)return USBD_FAIL;
    HAL_PCDEx_SetRxFiFo(&pcd,128);HAL_PCDEx_SetTxFiFo(&pcd,0,64);
    HAL_PCDEx_SetTxFiFo(&pcd,1,64);HAL_PCDEx_SetTxFiFo(&pcd,2,32);return USBD_OK;
}
USBD_StatusTypeDef USBD_LL_DeInit(USBD_HandleTypeDef *d){return status(HAL_PCD_DeInit(d->pData));}
USBD_StatusTypeDef USBD_LL_Start(USBD_HandleTypeDef *d){return status(HAL_PCD_Start(d->pData));}
USBD_StatusTypeDef USBD_LL_Stop(USBD_HandleTypeDef *d){return status(HAL_PCD_Stop(d->pData));}
USBD_StatusTypeDef USBD_LL_OpenEP(USBD_HandleTypeDef *d,uint8_t a,uint8_t t,uint16_t n){return status(HAL_PCD_EP_Open(d->pData,a,n,t));}
USBD_StatusTypeDef USBD_LL_CloseEP(USBD_HandleTypeDef *d,uint8_t a){return status(HAL_PCD_EP_Close(d->pData,a));}
USBD_StatusTypeDef USBD_LL_FlushEP(USBD_HandleTypeDef *d,uint8_t a){return status(HAL_PCD_EP_Flush(d->pData,a));}
USBD_StatusTypeDef USBD_LL_StallEP(USBD_HandleTypeDef *d,uint8_t a){return status(HAL_PCD_EP_SetStall(d->pData,a));}
USBD_StatusTypeDef USBD_LL_ClearStallEP(USBD_HandleTypeDef *d,uint8_t a){return status(HAL_PCD_EP_ClrStall(d->pData,a));}
uint8_t USBD_LL_IsStallEP(USBD_HandleTypeDef *d,uint8_t a){PCD_HandleTypeDef *p=d->pData;return (a&128)?p->IN_ep[a&127].is_stall:p->OUT_ep[a&127].is_stall;}
USBD_StatusTypeDef USBD_LL_SetUSBAddress(USBD_HandleTypeDef *d,uint8_t a){return status(HAL_PCD_SetAddress(d->pData,a));}
USBD_StatusTypeDef USBD_LL_Transmit(USBD_HandleTypeDef *d,uint8_t a,uint8_t *b,uint32_t n){return status(HAL_PCD_EP_Transmit(d->pData,a,b,n));}
USBD_StatusTypeDef USBD_LL_PrepareReceive(USBD_HandleTypeDef *d,uint8_t a,uint8_t *b,uint32_t n){return status(HAL_PCD_EP_Receive(d->pData,a,b,n));}
uint32_t USBD_LL_GetRxDataSize(USBD_HandleTypeDef *d,uint8_t a){return HAL_PCD_EP_GetRxCount(d->pData,a);}
void USBD_LL_Delay(uint32_t n){HAL_Delay(n);}
USBD_StatusTypeDef USBD_LL_SetTestMode(USBD_HandleTypeDef *d,uint8_t n){(void)d;(void)n;return USBD_OK;}
