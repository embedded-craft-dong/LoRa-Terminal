#include "rx_store.h"
#include "fatfs.h"
#include <stdio.h>
#include <string.h>
static FIL writer,reader; /* FatFS对象仅由主循环使用，不从中断读卡。 */
static bool card,writing,reading,ram_session,ram_complete,available;
static uint32_t expected,position,complete_size,read_position;
static char part[32],pending_final[32],last_name[32];
void rx_store_init(void){card=f_mount(&SDFatFS,SDPath,1)==FR_OK;} /* 无卡允许进入文本/RAM验证，不自动格式化。 */
bool rx_store_card(void){return card;}
bool rx_store_available(void){return available;}
const char *rx_store_name(void){return last_name;}
static bool open_write(uint32_t id,uint32_t size)
{
 FRESULT result;
 if(writing || reading || !size || size>2097152U)return false;
 if(!card){
  if(size>RX_RAM_BYTES)return false;
  ram_session=true;available=false; /* 单个RAM槽开始新录音后旧内容不可回放。 */
 }else{
  result=f_mkdir("LORA");if(result!=FR_OK && result!=FR_EXIST)return false;
  snprintf(part,sizeof(part),"LORA/%08lX.PRT",(unsigned long)id);
  snprintf(pending_final,sizeof(pending_final),"LORA/%08lX.WAV",(unsigned long)id);
  {FILINFO info;result=f_stat(pending_final,&info);if(result!=FR_NO_FILE)return false;} /* 已存在完成文件拒绝覆盖。 */
  if(f_open(&writer,part,FA_WRITE|FA_CREATE_NEW)!=FR_OK)return false;
  ram_session=false;
 }
 expected=size;position=0;writing=true;return true;
}
static bool write_data(const uint8_t *p,unsigned n)
{
 UINT done=0;
 if(!writing || !p || n>expected-position)return false;
 if(ram_session)memcpy(rx_ram+position,p,n);
 else if(f_write(&writer,p,n,&done)!=FR_OK || done!=n)return false;
 position+=n;return true; /* 短写不得作为已接收进度。 */
}
static bool commit(void)
{
 if(!writing || position!=expected)return false;
 if(!ram_session){
  if(f_sync(&writer)!=FR_OK)return false;
  if(f_close(&writer)!=FR_OK){writing=false;return false;} /* 关闭失败不发布完成文件。 */
  writing=false;
  if(f_rename(part,pending_final)!=FR_OK)return false;
  strcpy(last_name,pending_final);
 }else{writing=false;strcpy(last_name,"RAM voice (volatile)");}
 complete_size=expected;ram_complete=ram_session;available=true;return true;
}
static void abort_write(void)
{
 if(writing && !ram_session)(void)f_close(&writer);
 writing=false; /* 保留.PRT供排查，绝不因超时把部分录音重命名为WAV。 */
}
const rx_store_ops_t rx_store_ops={open_write,write_data,commit,abort_write};
bool rx_store_read_open(void)
{
 if(!available || writing || reading)return false;
 if(!ram_complete && f_open(&reader,last_name,FA_READ)!=FR_OK)return false;
 reading=true;read_position=0;return true;
}
bool rx_store_read(void *data,unsigned bytes)
{
 UINT got=0;
 if(!reading || !data || bytes>complete_size-read_position)return false;
 if(ram_complete)memcpy(data,rx_ram+read_position,bytes);
 else if(f_read(&reader,data,bytes,&got)!=FR_OK || got!=bytes)return false;
 read_position+=bytes;return true;
}
bool rx_store_seek(uint32_t offset)
{
 if(!reading || offset>complete_size)return false;
 if(!ram_complete && f_lseek(&reader,offset)!=FR_OK)return false;
 read_position=offset;return true;
}
uint32_t rx_store_size(void){return complete_size;}
void rx_store_read_close(void){if(reading && !ram_complete)(void)f_close(&reader);reading=false;}
