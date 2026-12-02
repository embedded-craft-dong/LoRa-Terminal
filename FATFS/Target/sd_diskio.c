/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    sd_diskio.c
  * @brief   SD Disk I/O driver
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Note: code generation based on sd_diskio_dma_rtos_template_bspv1.c v2.1.4
   as FreeRTOS is enabled. */

/* USER CODE BEGIN firstSection */
/* can be used to modify / undefine following code or add new definitions */
/* USER CODE END firstSection*/

/* Includes ------------------------------------------------------------------*/
#include "ff_gen_drv.h"
#include "sd_diskio.h"

#include <string.h>
#include <stdio.h>

/* Private typedef -----------------------------------------------------------*/
/* Private define ------------------------------------------------------------*/

#define QUEUE_SIZE         (uint32_t) 10
#define READ_CPLT_MSG      (uint32_t) 1
#define WRITE_CPLT_MSG     (uint32_t) 2
/*
==================================================================
enable the defines below to send custom rtos messages
when an error or an abort occurs.
Notice: depending on the HAL/SD driver the HAL_SD_ErrorCallback()
may not be available.
See BSP_SD_ErrorCallback() and BSP_SD_AbortCallback() below
==================================================================

#define RW_ERROR_MSG       (uint32_t) 3
#define RW_ABORT_MSG       (uint32_t) 4
*/
/*
 * the following Timeout is useful to give the control back to the applications
 * in case of errors in either BSP_SD_ReadCpltCallback() or BSP_SD_WriteCpltCallback()
 * the value by default is as defined in the BSP platform driver otherwise 30 secs
 */
#define SD_TIMEOUT 30 * 1000

#define SD_DEFAULT_BLOCK_SIZE 512

/*
 * Depending on the use case, the SD card initialization could be done at the
 * application level: if it is the case define the flag below to disable
 * the BSP_SD_Init() call in the SD_Initialize() and add a call to
 * BSP_SD_Init() elsewhere in the application.
 */
/* USER CODE BEGIN disableSDInit */
/* #define DISABLE_SD_INIT */
/* USER CODE END disableSDInit */

/*
 * when using cacheable memory region, it may be needed to maintain the cache
 * validity. Enable the define below to activate a cache maintenance at each
 * read and write operation.
 * Notice: This is applicable only for cortex M7 based platform.
 */
/* USER CODE BEGIN enableSDDmaCacheMaintenance */
/* #define ENABLE_SD_DMA_CACHE_MAINTENANCE  1 */
/* USER CODE END enableSDDmaCacheMaintenance */

/*
* Some DMA requires 4-Byte aligned address buffer to correctly read/write data,
* in FatFs some accesses aren't thus we need a 4-byte aligned scratch buffer to correctly
* transfer data
*/
/* USER CODE BEGIN enableScratchBuffer */
  /* ZH: 产品接入点（enableScratchBuffer）；业务实现位于Application/Platform，CubeMX块外保持生成器所有。
   * EN: Product integration hook; behavior lives in Application/Platform. Keep generated regions outside USER blocks intact. */
#define ENABLE_SCRATCH_BUFFER
  /* USER CODE END enableScratchBuffer */

/* Private variables ---------------------------------------------------------*/
#if defined(ENABLE_SCRATCH_BUFFER)
#if defined (ENABLE_SD_DMA_CACHE_MAINTENANCE)
ALIGN_32BYTES(static uint8_t scratch[BLOCKSIZE]); // 32-Byte aligned for cache maintenance
#else
__ALIGN_BEGIN static uint8_t scratch[BLOCKSIZE] __ALIGN_END;
#endif
#endif
/* Disk status */
static volatile DSTATUS Stat = STA_NOINIT;

#if (osCMSIS <= 0x20000U)
static osMessageQId SDQueueID = NULL;
#else
static osMessageQueueId_t SDQueueID = NULL;
#endif
/* Private function prototypes -----------------------------------------------*/
static DSTATUS SD_CheckStatus(BYTE lun);
DSTATUS SD_initialize (BYTE);
DSTATUS SD_status (BYTE);
DRESULT SD_read (BYTE, BYTE*, DWORD, UINT);
#if _USE_WRITE == 1
DRESULT SD_write (BYTE, const BYTE*, DWORD, UINT);
#endif /* _USE_WRITE == 1 */
#if _USE_IOCTL == 1
DRESULT SD_ioctl (BYTE, BYTE, void*);
#endif  /* _USE_IOCTL == 1 */

const Diskio_drvTypeDef  SD_Driver =
{
  SD_initialize,
  SD_status,
  SD_read,
#if  _USE_WRITE == 1
  SD_write,
#endif /* _USE_WRITE == 1 */

#if  _USE_IOCTL == 1
  SD_ioctl,
#endif /* _USE_IOCTL == 1 */
};

/* USER CODE BEGIN beforeFunctionSection */
  /* ZH: 产品接入点（beforeFunctionSection）；业务实现位于Application/Platform，CubeMX块外保持生成器所有。
   * EN: Product integration hook; behavior lives in Application/Platform. Keep generated regions outside USER blocks intact. */
#include "sdio.h"
#undef SD_TIMEOUT
#define SD_TIMEOUT 3000U
#define RW_ABORT_MSG 4U

/* 单一storage任务拥有传输；IRQ只锁存错误和唤醒等待者。首个失败跨重挂载保留。 */
#include "app_console_port.h"
#include <stdio.h>
typedef struct {
  uint32_t requests, failures, timeouts, max_ms;
  uint32_t first_op, first_sector, first_count, first_stage, first_hal, first_dma;
  uint32_t writes, write_multi, write_slow, write_ms, dma_wait_max, card_wait_max;
} app_sd_evidence_t;
static app_sd_evidence_t s_sd_evidence;
static volatile uint32_t s_sd_irq_error;
static uint32_t s_sd_op, s_sd_sector, s_sd_count, s_sd_started, s_sd_stage;
static uint32_t s_sd_card_wait_ms;
static bool s_sd_timed_out;
static void app_sd_begin(uint32_t op, uint32_t sector, uint32_t count)
{
  s_sd_op=op; s_sd_sector=sector; s_sd_count=count;
  s_sd_started=osKernelGetTickCount(); s_sd_stage=1U; s_sd_timed_out=false;
  s_sd_card_wait_ms=0U;
  s_sd_irq_error=0U; ++s_sd_evidence.requests;
  if(op==2U) ++s_sd_evidence.writes; /* 写事务尝试次数，成功/失败均统计。 */
  if(SDQueueID != NULL) (void)osMessageQueueReset(SDQueueID);
}
static uint8_t app_sd_card_state(void)
{
  uint32_t began=osKernelGetTickCount();
  uint8_t state=BSP_SD_GetCardState();
  if(state != SD_TRANSFER_OK) osDelay(1U); /* 就绪时不延迟；忙时让其它任务运行。 */
  if(s_sd_op==2U) s_sd_card_wait_ms+=osKernelGetTickCount()-began; /* 同一写事务的前后CMD13及busy等待累计。 */
  return state;
}
static osStatus_t app_sd_wait(uint16_t *event, uint32_t timeout)
{
  osStatus_t status;
  uint32_t began=osKernelGetTickCount(),elapsed;
  s_sd_stage=3U; /* 等待DMA通知。错误回调也发送通知，不再空等3秒。 */
  status=osMessageQueueGet(SDQueueID,event,NULL,timeout);
  elapsed=osKernelGetTickCount()-began; /* 仅等待DMA/SDIO完成通知，不含其后的卡内部编程等待。 */
  if(s_sd_op==2U && elapsed>s_sd_evidence.dma_wait_max) s_sd_evidence.dma_wait_max=elapsed;
  if(status==osOK && s_sd_irq_error) *event=RW_ABORT_MSG; /* Error beats completion. */
  if(status != osOK) s_sd_timed_out=true;
  else if(*event == (s_sd_op == 1U ? READ_CPLT_MSG : WRITE_CPLT_MSG)) s_sd_stage=4U;
  return status;
}
static DRESULT app_sd_end(DRESULT result)
{
  uint32_t elapsed=osKernelGetTickCount()-s_sd_started;
  if(elapsed>s_sd_evidence.max_ms) s_sd_evidence.max_ms=elapsed;
  if(s_sd_op==2U) {
    s_sd_evidence.write_ms+=elapsed; /* 自启动累计；uint32_t自然回绕，不能当永久计费计时。 */
    if(elapsed>=16U) ++s_sd_evidence.write_slow; /* 超过一个录音采样块周期的写事务数。 */
    if(s_sd_card_wait_ms>s_sd_evidence.card_wait_max) s_sd_evidence.card_wait_max=s_sd_card_wait_ms;
  }
  /* A completion token cannot override a CRC/DMA error reported by the same transfer. */
  if(s_sd_irq_error || hsd.ErrorCode) result=RES_ERROR;
  if(result != RES_OK) {
    uint32_t error=hsd.ErrorCode | s_sd_irq_error;
    if(!s_sd_evidence.failures) {
      s_sd_evidence.first_op=s_sd_op; s_sd_evidence.first_sector=s_sd_sector;
      s_sd_evidence.first_count=s_sd_count; s_sd_evidence.first_stage=s_sd_stage;
      s_sd_evidence.first_hal=error;
      s_sd_evidence.first_dma=(s_sd_op==1U ? hsd.hdmarx->ErrorCode : hsd.hdmatx->ErrorCode);
    }
    __DMB(); ++s_sd_evidence.failures;
    if(s_sd_timed_out || s_sd_stage==1U || s_sd_stage==4U) ++s_sd_evidence.timeouts;
    /* 归还FatFs缓冲之前必须撤销DMA；不能让迟到的完成事件污染下一事务。 */
    (void)HAL_SD_Abort(&hsd);
    if(hsd.hdmarx->State==HAL_DMA_STATE_BUSY) (void)HAL_DMA_Abort(hsd.hdmarx);
    if(hsd.hdmatx->State==HAL_DMA_STATE_BUSY) (void)HAL_DMA_Abort(hsd.hdmatx);
    if((hsd.hdmarx->Instance->CR & DMA_SxCR_EN) || (hsd.hdmatx->Instance->CR & DMA_SxCR_EN))
      Error_Handler(); /* 无法停DMA就不能把仍在写的借用区交还调用者。 */
    if(SDQueueID != NULL) (void)osMessageQueueReset(SDQueueID);
    hsd.ErrorCode |= error; /* HAL abort may replace ErrorCode; retain the transport cause. */
  }
  return result;
}
bool app_console_port_sd_diag(char *output, uint16_t capacity)
{
  app_sd_evidence_t d;
  uint32_t mask=__get_PRIMASK(); int n;
  if(!output || !capacity) return false;
  __disable_irq(); d=s_sd_evidence; __set_PRIMASK(mask);
  n=snprintf(output,capacity,"OK SD_DIAG N=%lu FAIL=%lu TIMEOUT=%lu MAX_MS=%lu OP=%lu LBA=%lu COUNT=%lu STAGE=%lu HAL=%08lX DMA=%08lX W=%lu WM=%lu WS=%lu WT=%lu DM=%lu CM=%lu\r\n",
    (unsigned long)d.requests,(unsigned long)d.failures,(unsigned long)d.timeouts,(unsigned long)d.max_ms,
    (unsigned long)d.first_op,(unsigned long)d.first_sector,(unsigned long)d.first_count,
    (unsigned long)d.first_stage,(unsigned long)d.first_hal,(unsigned long)d.first_dma,
    (unsigned long)d.writes,(unsigned long)d.write_multi,(unsigned long)d.write_slow,
    (unsigned long)d.write_ms,(unsigned long)d.dma_wait_max,(unsigned long)d.card_wait_max);
  return n>=0 && n<capacity;
}

  /* USER CODE END beforeFunctionSection */

/* Private functions ---------------------------------------------------------*/

static int SD_CheckStatusWithTimeout(uint32_t timeout)
{
  uint32_t timer;
  /* block until SDIO peripheral is ready again or a timeout occur */
#if (osCMSIS <= 0x20000U)
  timer = osKernelSysTick();
  while( osKernelSysTick() - timer < timeout)
#else
  timer = osKernelGetTickCount();
  while( osKernelGetTickCount() - timer < timeout)
#endif
  {
    if (app_sd_card_state() == SD_TRANSFER_OK)
    {
      return 0;
    }
  }

  return -1;
}

static DSTATUS SD_CheckStatus(BYTE lun)
{
  Stat = STA_NOINIT;

  if(BSP_SD_GetCardState() == SD_TRANSFER_OK)
  {
    Stat &= ~STA_NOINIT;
  }

  return Stat;
}

/**
  * @brief  Initializes a Drive
  * @param  lun : not used
  * @retval DSTATUS: Operation status
  */
DSTATUS SD_initialize(BYTE lun)
{
Stat = STA_NOINIT;

  /*
   * check that the kernel has been started before continuing
   * as the osMessage API will fail otherwise
   */
#if (osCMSIS <= 0x20000U)
  if(osKernelRunning())
#else
  if(osKernelGetState() == osKernelRunning)
#endif
  {
#if !defined(DISABLE_SD_INIT)

    if(BSP_SD_Init() == MSD_OK)
    {
      Stat = SD_CheckStatus(lun);
    }

#else
    Stat = SD_CheckStatus(lun);
#endif

    /*
    * if the SD is correctly initialized, create the operation queue
    * if not already created
    */

    if (Stat != STA_NOINIT)
    {
      if (SDQueueID == NULL)
      {
 #if (osCMSIS <= 0x20000U)
      osMessageQDef(SD_Queue, QUEUE_SIZE, uint16_t);
      SDQueueID = osMessageCreate (osMessageQ(SD_Queue), NULL);
#else
      SDQueueID = osMessageQueueNew(QUEUE_SIZE, 2, NULL);
#endif
      }

      if (SDQueueID == NULL)
      {
        Stat |= STA_NOINIT;
      }
    }
  }

  return Stat;
}

/**
  * @brief  Gets Disk Status
  * @param  lun : not used
  * @retval DSTATUS: Operation status
  */
DSTATUS SD_status(BYTE lun)
{
  return SD_CheckStatus(lun);
}

/* USER CODE BEGIN beforeReadSection */
/* can be used to modify previous code / undefine following code / add new code */
/* USER CODE END beforeReadSection */
/**
  * @brief  Reads Sector(s)
  * @param  lun : not used
  * @param  *buff: Data buffer to store read data
  * @param  sector: Sector address (LBA)
  * @param  count: Number of sectors to read (1..128)
  * @retval DRESULT: Operation result
  */

DRESULT SD_read(BYTE lun, BYTE *buff, DWORD sector, UINT count)
{
  uint8_t ret;
  DRESULT res = RES_ERROR;
  uint32_t timer;
#if (osCMSIS < 0x20000U)
  osEvent event;
#else
  uint16_t event;
  osStatus_t status;
#endif
#if (ENABLE_SD_DMA_CACHE_MAINTENANCE == 1)
  uint32_t alignedAddr;
#endif
  /*
  * ensure the SDCard is ready for a new operation
  */

  app_sd_begin(1U, sector, count);
  if (SD_CheckStatusWithTimeout(SD_TIMEOUT) < 0)
  {
    return app_sd_end(res);
  }

#if defined(ENABLE_SCRATCH_BUFFER)
  if (!((uint32_t)buff & 0x3))
  {
#endif
    s_sd_stage=2U;
    /* Fast path cause destination buffer is correctly aligned */
    ret = BSP_SD_ReadBlocks_DMA((uint32_t*)buff, (uint32_t)(sector), count);

    if (ret == MSD_OK) {
#if (osCMSIS < 0x20000U)
    /* wait for a message from the queue or a timeout */
    event = osMessageGet(SDQueueID, SD_TIMEOUT);

    if (event.status == osEventMessage)
    {
      if (event.value.v == READ_CPLT_MSG)
      {
        timer = osKernelSysTick();
        /* block until SDIO IP is ready or a timeout occur */
        while(osKernelSysTick() - timer <SD_TIMEOUT)
#else
          status = app_sd_wait(&event, SD_TIMEOUT);
          if ((status == osOK) && (event == READ_CPLT_MSG))
          {
            timer = osKernelGetTickCount();
            /* block until SDIO IP is ready or a timeout occur */
            while(osKernelGetTickCount() - timer <SD_TIMEOUT)
#endif
            {
              if (app_sd_card_state() == SD_TRANSFER_OK)
              {
                res = RES_OK;
#if (ENABLE_SD_DMA_CACHE_MAINTENANCE == 1)
                /*
                the SCB_InvalidateDCache_by_Addr() requires a 32-Byte aligned address,
                adjust the address and the D-Cache size to invalidate accordingly.
                */
                alignedAddr = (uint32_t)buff & ~0x1F;
                SCB_InvalidateDCache_by_Addr((uint32_t*)alignedAddr, count*BLOCKSIZE + ((uint32_t)buff - alignedAddr));
#endif
                break;
              }
            }
#if (osCMSIS < 0x20000U)
          }
        }
#else
      }
#endif
    }

#if defined(ENABLE_SCRATCH_BUFFER)
    }
    else
    {
      /* Slow path, fetch each sector a part and memcpy to destination buffer */
      int i;

      for (i = 0; i < count; i++)
      {
        s_sd_stage=2U;
        ret = BSP_SD_ReadBlocks_DMA((uint32_t*)scratch, (uint32_t)sector++, 1);
        if (ret == MSD_OK )
        {
          /* wait until the read is successful or a timeout occurs */
#if (osCMSIS < 0x20000U)
          /* wait for a message from the queue or a timeout */
          event = osMessageGet(SDQueueID, SD_TIMEOUT);
          /* A failed or unrelated notification must not validate scratch data. */
          if (event.status != osEventMessage || event.value.v != READ_CPLT_MSG) { ret = MSD_ERROR; break; }

          if (event.status == osEventMessage)
          {
            if (event.value.v == READ_CPLT_MSG)
            {
              timer = osKernelSysTick();
              /* block until SDIO IP is ready or a timeout occur */
              while(osKernelSysTick() - timer <SD_TIMEOUT)
#else
                status = app_sd_wait(&event, SD_TIMEOUT);
                /* 超时/错误通知立即退出，禁止复制旧数据或假报写入成功。 */
                if (status != osOK || event != READ_CPLT_MSG) { ret = MSD_ERROR; break; }
              if ((status == osOK) && (event == READ_CPLT_MSG))
              {
                timer = osKernelGetTickCount();
                /* block until SDIO IP is ready or a timeout occur */
                ret = MSD_ERROR;
                while(osKernelGetTickCount() - timer < SD_TIMEOUT)
#endif
                {
                  ret = app_sd_card_state();

                  if (ret == MSD_OK)
                  {
                    break;
                  }
                }

                if (ret != MSD_OK)
                {
                  break;
                }
#if (osCMSIS < 0x20000U)
              }
            }
#else
          }
#endif
#if (ENABLE_SD_DMA_CACHE_MAINTENANCE == 1)
          /*
          *
          * invalidate the scratch buffer before the next read to get the actual data instead of the cached one
          */
          SCB_InvalidateDCache_by_Addr((uint32_t*)scratch, BLOCKSIZE);
#endif
          memcpy(buff, scratch, BLOCKSIZE);
          buff += BLOCKSIZE;
        }
        else
        {
          break;
        }
      }

      if ((i == count) && (ret == MSD_OK ))
        res = RES_OK;
    }
#endif
  return app_sd_end(res);
}

/* USER CODE BEGIN beforeWriteSection */
/* can be used to modify previous code / undefine following code / add new code */
/* USER CODE END beforeWriteSection */
/**
  * @brief  Writes Sector(s)
  * @param  lun : not used
  * @param  *buff: Data to be written
  * @param  sector: Sector address (LBA)
  * @param  count: Number of sectors to write (1..128)
  * @retval DRESULT: Operation result
  */
#if _USE_WRITE == 1

DRESULT SD_write(BYTE lun, const BYTE *buff, DWORD sector, UINT count)
{
  DRESULT res = RES_ERROR;
  uint32_t timer;

#if (osCMSIS < 0x20000U)
  osEvent event;
#else
  uint16_t event;
  osStatus_t status;
#endif

#if defined(ENABLE_SCRATCH_BUFFER)
  int32_t ret;
#endif

  /*
  * ensure the SDCard is ready for a new operation
  */

  app_sd_begin(2U, sector, count);
  if (SD_CheckStatusWithTimeout(SD_TIMEOUT) < 0)
  {
    return app_sd_end(res);
  }

#if defined(ENABLE_SCRATCH_BUFFER)
  if (!((uint32_t)buff & 0x3))
  {
#endif
#if (ENABLE_SD_DMA_CACHE_MAINTENANCE == 1)
  uint32_t alignedAddr;
  /*
    the SCB_CleanDCache_by_Addr() requires a 32-Byte aligned address
    adjust the address and the D-Cache size to clean accordingly.
  */
  alignedAddr = (uint32_t)buff & ~0x1F;
  SCB_CleanDCache_by_Addr((uint32_t*)alignedAddr, count*BLOCKSIZE + ((uint32_t)buff - alignedAddr));
#endif

  s_sd_stage=2U;
  if(count>1U) ++s_sd_evidence.write_multi; /* 实际多扇区DMA尝试，未对齐的逐扇区scratch路径不计入。 */
  if(BSP_SD_WriteBlocks_DMA((uint32_t*)buff,
                           (uint32_t) (sector),
                           count) == MSD_OK)
  {
#if (osCMSIS < 0x20000U)
    /* Get the message from the queue */
    event = osMessageGet(SDQueueID, SD_TIMEOUT);

    if (event.status == osEventMessage)
    {
      if (event.value.v == WRITE_CPLT_MSG)
      {
#else
    status = app_sd_wait(&event, SD_TIMEOUT);
    if ((status == osOK) && (event == WRITE_CPLT_MSG))
    {
#endif
 #if (osCMSIS < 0x20000U)
        timer = osKernelSysTick();
        /* block until SDIO IP is ready or a timeout occur */
        while(osKernelSysTick() - timer  < SD_TIMEOUT)
#else
        timer = osKernelGetTickCount();
        /* block until SDIO IP is ready or a timeout occur */
        while(osKernelGetTickCount() - timer  < SD_TIMEOUT)
#endif
        {
          if (app_sd_card_state() == SD_TRANSFER_OK)
          {
            res = RES_OK;
            break;
          }
        }
#if (osCMSIS < 0x20000U)
      }
    }
#else
    }
#endif
  }
#if defined(ENABLE_SCRATCH_BUFFER)
  }
  else {
    /* Slow path, fetch each sector a part and memcpy to destination buffer */
    int i;

#if (ENABLE_SD_DMA_CACHE_MAINTENANCE == 1)
    /*
     * invalidate the scratch buffer before the next write to get the actual data instead of the cached one
     */
     SCB_InvalidateDCache_by_Addr((uint32_t*)scratch, BLOCKSIZE);
#endif
      for (i = 0; i < count; i++)
      {
        memcpy((void *)scratch, buff, BLOCKSIZE);
        buff += BLOCKSIZE;

        s_sd_stage=2U;
        ret = BSP_SD_WriteBlocks_DMA((uint32_t*)scratch, (uint32_t)sector++, 1);
        if (ret == MSD_OK )
        {
          /* wait until the read is successful or a timeout occurs */
#if (osCMSIS < 0x20000U)
          /* wait for a message from the queue or a timeout */
          event = osMessageGet(SDQueueID, SD_TIMEOUT);
          /* A failed or unrelated notification must not validate scratch data. */
          if (event.status != osEventMessage || event.value.v != WRITE_CPLT_MSG) { ret = MSD_ERROR; break; }

          if (event.status == osEventMessage)
          {
            if (event.value.v == WRITE_CPLT_MSG)
            {
              timer = osKernelSysTick();
              /* block until SDIO IP is ready or a timeout occur */
              while(osKernelSysTick() - timer <SD_TIMEOUT)
#else
                status = app_sd_wait(&event, SD_TIMEOUT);
                /* 超时/错误通知立即退出，禁止复制旧数据或假报写入成功。 */
                if (status != osOK || event != WRITE_CPLT_MSG) { ret = MSD_ERROR; break; }
              if ((status == osOK) && (event == WRITE_CPLT_MSG))
              {
                timer = osKernelGetTickCount();
                /* block until SDIO IP is ready or a timeout occur */
                ret = MSD_ERROR;
                while(osKernelGetTickCount() - timer < SD_TIMEOUT)
#endif
                {
                  ret = app_sd_card_state();

                  if (ret == MSD_OK)
                  {
                    break;
                  }
                }

                if (ret != MSD_OK)
                {
                  break;
                }
#if (osCMSIS < 0x20000U)
              }
            }
#else
          }
#endif
        }
        else
        {
          break;
        }
      }

      if ((i == count) && (ret == MSD_OK ))
        res = RES_OK;
    }

#endif

  return app_sd_end(res);
}
 #endif /* _USE_WRITE == 1 */

/* USER CODE BEGIN beforeIoctlSection */
/* can be used to modify previous code / undefine following code / add new code */
/* USER CODE END beforeIoctlSection */
/**
  * @brief  I/O control operation
  * @param  lun : not used
  * @param  cmd: Control code
  * @param  *buff: Buffer to send/receive control data
  * @retval DRESULT: Operation result
  */
#if _USE_IOCTL == 1
DRESULT SD_ioctl(BYTE lun, BYTE cmd, void *buff)
{
  DRESULT res = RES_ERROR;
  BSP_SD_CardInfo CardInfo;

  if (Stat & STA_NOINIT) return RES_NOTRDY;

  switch (cmd)
  {
  /* Make sure that no pending write process */
  case CTRL_SYNC :
    res = RES_OK;
    break;

  /* Get number of sectors on the disk (DWORD) */
  case GET_SECTOR_COUNT :
    BSP_SD_GetCardInfo(&CardInfo);
    *(DWORD*)buff = CardInfo.LogBlockNbr;
    res = RES_OK;
    break;

  /* Get R/W sector size (WORD) */
  case GET_SECTOR_SIZE :
    BSP_SD_GetCardInfo(&CardInfo);
    *(WORD*)buff = CardInfo.LogBlockSize;
    res = RES_OK;
    break;

  /* Get erase block size in unit of sector (DWORD) */
  case GET_BLOCK_SIZE :
    BSP_SD_GetCardInfo(&CardInfo);
    *(DWORD*)buff = CardInfo.LogBlockSize / SD_DEFAULT_BLOCK_SIZE;
    res = RES_OK;
    break;

  default:
    res = RES_PARERR;
  }

  return res;
}
#endif /* _USE_IOCTL == 1 */

/* USER CODE BEGIN afterIoctlSection */
/* can be used to modify previous code / undefine following code / add new code */
/* USER CODE END afterIoctlSection */

/* USER CODE BEGIN callbackSection */
/* can be used to modify / following code or add new code */
/* USER CODE END callbackSection */
/**
  * @brief Tx Transfer completed callbacks
  * @param hsd: SD handle
  * @retval None
  */
void BSP_SD_WriteCpltCallback(void)
{

  /*
   * No need to add an "osKernelRunning()" check here, as the SD_initialize()
   * is always called before any SD_Read()/SD_Write() call
   */
#if (osCMSIS < 0x20000U)
   osMessagePut(SDQueueID, WRITE_CPLT_MSG, 0);
#else
   const uint16_t msg = WRITE_CPLT_MSG;
   osMessageQueuePut(SDQueueID, (const void *)&msg, 0, 0);
#endif
}

/**
  * @brief Rx Transfer completed callbacks
  * @param hsd: SD handle
  * @retval None
  */
void BSP_SD_ReadCpltCallback(void)
{
  /*
   * No need to add an "osKernelRunning()" check here, as the SD_initialize()
   * is always called before any SD_Read()/SD_Write() call
   */
#if (osCMSIS < 0x20000U)
   osMessagePut(SDQueueID, READ_CPLT_MSG, 0);
#else
   const uint16_t msg = READ_CPLT_MSG;
   osMessageQueuePut(SDQueueID, (const void *)&msg, 0, 0);
#endif
}

/* USER CODE BEGIN ErrorAbortCallbacks */
void HAL_SD_ErrorCallback(SD_HandleTypeDef *handle)
{
  const uint16_t msg=RW_ABORT_MSG;
  if(handle != &hsd) return;
  s_sd_irq_error |= handle->ErrorCode ? handle->ErrorCode : HAL_SD_ERROR_GENERAL_UNKNOWN_ERR;
  if(SDQueueID != NULL) (void)osMessageQueuePut(SDQueueID,&msg,0U,0U);
}
void BSP_SD_AbortCallback(void)
{
  HAL_SD_ErrorCallback(&hsd);
}
/* USER CODE END ErrorAbortCallbacks */

/* USER CODE BEGIN lastSection */
  /* ZH: 产品接入点（lastSection）；业务实现位于Application/Platform，CubeMX块外保持生成器所有。
   * EN: Product integration hook; behavior lives in Application/Platform. Keep generated regions outside USER blocks intact. */
void app_sd_transport_reset(void)
{
  extern Disk_drvTypeDef disk;
  unsigned i;
  /* FatFs caches the driver's successful init independently of Stat/hsd.State.
   * Deinit must invalidate that cache, or the next f_mount skips BSP_SD_Init and
   * starts commands on a disabled SDIO peripheral. Leave unrelated drives alone. */
  for (i = 0U; i < _VOLUMES; ++i) {
    if (disk.drv[i] == &SD_Driver) disk.is_initialized[i] = 0U;
  }
  if (hsd.State != HAL_SD_STATE_RESET) {
    (void)HAL_SD_Abort(&hsd);
    (void)HAL_SD_DeInit(&hsd);
  }
  if (SDQueueID != NULL) (void)osMessageQueueReset(SDQueueID);
  Stat = STA_NOINIT;
}
  /* USER CODE END lastSection */
