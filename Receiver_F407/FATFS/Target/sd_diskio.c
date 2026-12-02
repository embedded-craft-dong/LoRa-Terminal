/* 接收板专用有界轮询后端：避免原示例30秒DMA等待，所有FatFS缓冲先经对齐SRAM。 */
#include "ff_gen_drv.h"
#include "sd_diskio.h"
#include "sdio.h"
#include <stdbool.h>
#include <string.h>
static DSTATUS status=STA_NOINIT;
static uint32_t scratch[128]; /* HAL只使用普通SRAM，不把CCM回放缓存传给SDIO。 */
static bool ready(void)
{
 uint32_t at=HAL_GetTick();
 do{if(HAL_SD_GetCardState(&hsd)==HAL_SD_CARD_TRANSFER)return true;}while((uint32_t)(HAL_GetTick()-at)<500U);
 status=STA_NOINIT;return false;
}
static DSTATUS init(BYTE lun){(void)lun;status=BSP_SD_Init()==MSD_OK?0:STA_NOINIT;return status;}
static DSTATUS stat(BYTE lun){(void)lun;return status;} /* 普通查询不发长等待CMD，读写前再核查卡状态。 */
static DRESULT read_blocks(BYTE lun,BYTE *data,DWORD sector,UINT n)
{
 (void)lun;
 if(status)return RES_NOTRDY;
 if(!data || !n || sector>=hsd.SdCard.LogBlockNbr || n>hsd.SdCard.LogBlockNbr-sector)return RES_PARERR;
 for(UINT i=0;i<n;i++){
  if(!ready() || HAL_SD_ReadBlocks(&hsd,(uint8_t *)scratch,sector+i,1,500)!=HAL_OK || !ready()){
   (void)HAL_SD_Abort(&hsd);status=STA_NOINIT;return RES_ERROR;
  }
  memcpy(data+512U*i,scratch,512); /* 完整块成功后才拷给文件层。 */
 }
 return RES_OK;
}
static DRESULT write_blocks(BYTE lun,const BYTE *data,DWORD sector,UINT n)
{
 (void)lun;
 if(status)return RES_NOTRDY;
 if(!data || !n || sector>=hsd.SdCard.LogBlockNbr || n>hsd.SdCard.LogBlockNbr-sector)return RES_PARERR;
 for(UINT i=0;i<n;i++){
  memcpy(scratch,data+512U*i,512);
  if(!ready() || HAL_SD_WriteBlocks(&hsd,(uint8_t *)scratch,sector+i,1,500)!=HAL_OK || !ready()){
   (void)HAL_SD_Abort(&hsd);status=STA_NOINIT;return RES_ERROR;
  }
 }
 return RES_OK;
}
static DRESULT control(BYTE lun,BYTE cmd,void *out)
{
 (void)lun;if(status)return RES_NOTRDY;
 if(cmd==CTRL_SYNC)return ready()?RES_OK:RES_ERROR;
 if(!out)return RES_PARERR;
 if(cmd==GET_SECTOR_COUNT){*(DWORD *)out=hsd.SdCard.LogBlockNbr;return RES_OK;}
 if(cmd==GET_SECTOR_SIZE){*(WORD *)out=512;return RES_OK;}
 if(cmd==GET_BLOCK_SIZE){*(DWORD *)out=1;return RES_OK;}
 return RES_PARERR;
}
const Diskio_drvTypeDef SD_Driver={init,stat,read_blocks,write_blocks,control};
