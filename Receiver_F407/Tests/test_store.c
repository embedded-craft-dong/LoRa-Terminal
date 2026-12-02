#include "rx_store.h"
#include "fatfs.h"
#include "diskio.h"
#include "rx_send.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
FATFS SDFatFS;char SDPath[4]="0:";
static BYTE media[4*1024*1024];static bool attached,write_failure;
DSTATUS disk_initialize(BYTE drive){assert(drive==0);return attached?0:STA_NOINIT;}
DSTATUS disk_status(BYTE drive){return disk_initialize(drive);}
DRESULT disk_read(BYTE drive,BYTE *data,DWORD sector,UINT count){assert(drive==0 && sector+count<=8192);if(!attached)return RES_NOTRDY;memcpy(data,media+sector*512,count*512);return RES_OK;}
DRESULT disk_write(BYTE drive,const BYTE *data,DWORD sector,UINT count){assert(drive==0 && sector+count<=8192);if(write_failure)return RES_ERROR;memcpy(media+sector*512,data,count*512);return RES_OK;}
DRESULT disk_ioctl(BYTE drive,BYTE cmd,void *out){assert(drive==0);if(cmd==CTRL_SYNC)return write_failure?RES_ERROR:RES_OK;if(cmd==GET_SECTOR_COUNT)*(DWORD*)out=8192;else if(cmd==GET_BLOCK_SIZE)*(DWORD*)out=1;else if(cmd==GET_SECTOR_SIZE)*(WORD*)out=512;else return RES_PARERR;return RES_OK;}
static uint8_t packet[55];
static unsigned transmitted;
static bool capture(void *ctx,const uint8_t *src,unsigned n)
{
 (void)ctx;assert(n && n<=sizeof(packet));memcpy(packet,src,n);++transmitted;return true;
}
static void test_send(bool ota,const uint8_t *data,unsigned total)
{
 const char *name=ota?"UPDATE.LTU":"SEND.WAV";
 FIL input;UINT wrote;
 assert(f_open(&input,name,FA_WRITE|FA_CREATE_NEW)==FR_OK);
 assert(f_write(&input,data,total,&wrote)==FR_OK && wrote==total);
 assert(f_close(&input)==FR_OK);
 rx_send_t tx={0};
 unsigned sends=transmitted;
 assert(rx_send_start(&tx,ota,0,100));
 assert(tx.size==total);
 uint32_t now=100;
 while(tx.active){
  uint8_t ack[9],saved[55];
  uint8_t type=tx.base+tx.stage;
  rx_send_poll(&tx,now,capture);
  assert(packet[2]==type && transmitted==++sends);
  if(tx.stage==1)assert(!memcmp(packet+13,data+tx.offset,tx.chunk));
  if(tx.stage==2){
   /* Python zlib CRC32 of the first 265 bytes of the test pattern. */
   uint8_t crc[4];rx_send_put(crc,0x03c057deU);
   assert(!memcmp(packet+13,crc,4));
  }
  ack[0]=type;
  memcpy(ack+1,packet+5,8);
  rx_send_ack(&tx,tx.base+3U,packet[3]+1U,ack,9,now); /* Wrong sequence must not advance. */
  assert(tx.active && tx.tries==1);
  memcpy(saved,packet,sizeof(saved));
  now+=750;
  rx_send_poll(&tx,now,capture);
  assert(transmitted==++sends && !memcmp(packet,saved,sizeof(saved)));
  rx_send_ack(&tx,tx.base+3U,packet[3],ack,9,now++);
 }
 assert(tx.result==1 && tx.offset==total);
}
int main(void)
{
 uint8_t data[1024],readback[1024],work[512];for(unsigned i=0;i<sizeof(data);i++)data[i]=(uint8_t)i;
 rx_store_init();assert(!rx_store_card());assert(!rx_store_ops.open(1,RX_RAM_BYTES+1));assert(rx_store_ops.open(1,RX_RAM_BYTES));
 for(unsigned i=0;i<RX_RAM_BYTES/1024;i++)assert(rx_store_ops.write(data,1024));
 assert(!rx_store_ops.write(data,1));assert(rx_store_ops.commit());assert(rx_store_read_open());assert(rx_store_seek(RX_RAM_BYTES-1024));assert(rx_store_read(readback,1024));assert(!memcmp(data,readback,1024));assert(!rx_store_read(readback,1));rx_store_read_close();
 assert(rx_store_ops.open(2,100));assert(!rx_store_available());assert(!rx_store_ops.commit());rx_store_ops.abort();assert(!rx_store_available());
 attached=true;assert(f_mkfs("0:",FM_FAT|FM_SFD,0,work,sizeof(work))==FR_OK);rx_store_init();assert(rx_store_card());
 test_send(false,data,265);test_send(true,data,265);
 assert(rx_store_ops.open(123,1024));assert(rx_store_ops.write(data,1024));assert(rx_store_ops.commit());assert(rx_store_available());assert(!strcmp(rx_store_name(),"LORA/0000007B.WAV"));
 assert(!rx_store_ops.open(123,1024));assert(rx_store_read_open());assert(!rx_store_ops.open(124,10));assert(rx_store_read(readback,1024));assert(!memcmp(data,readback,1024));rx_store_read_close();
 assert(rx_store_ops.open(124,1024));assert(rx_store_ops.write(data,1024));write_failure=true;assert(!rx_store_ops.commit());rx_store_ops.abort();write_failure=false;
 assert(!strcmp(rx_store_name(),"LORA/0000007B.WAV"));assert(rx_store_available());assert(rx_store_read_open());assert(rx_store_read(readback,1024));assert(!memcmp(data,readback,1024));rx_store_read_close();
 FILINFO info;assert(f_stat("LORA/0000007C.WAV",&info)==FR_NO_FILE);assert(f_stat("LORA/0000007B.WAV",&info)==FR_OK);
 FIL filler;UINT wrote=0;assert(f_open(&filler,"FILL.BIN",FA_WRITE|FA_CREATE_NEW)==FR_OK);
 for(unsigned i=0;i<8193;i++){assert(f_write(&filler,data,sizeof(data),&wrote)==FR_OK);if(wrote<sizeof(data))break;}
 assert(wrote<sizeof(data));assert(f_close(&filler)==FR_OK); /* 空间耗尽通过真实FatFS返回短写。 */
 assert(rx_store_ops.open(125,1024));assert(!rx_store_ops.write(data,1024));rx_store_ops.abort();
 assert(rx_store_read_open());assert(rx_store_read(readback,1024));assert(!memcmp(data,readback,1024));rx_store_read_close();
 puts("PASS actual FatFS + receive storage: RAM bounds, no overwrite, reader/writer exclusion, failed sync and full-card short write preserve previous WAV");return 0;
}
