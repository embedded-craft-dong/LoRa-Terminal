#include "rx_file.h"
#include <string.h>
static uint32_t get32(const uint8_t *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);} /* 不要求对齐。 */
static void put32(uint8_t *p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(v>>(8*i));} /* 与F427小端线格式一致。 */
static uint32_t crc32(uint32_t c,const uint8_t *p,unsigned n){while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^((c&1U)?0xEDB88320U:0);}return c;} /* IEEE CRC，最后异或FFFFFFFF。 */
void rx_file_init(rx_file_t *s){memset(s,0,sizeof(*s));} /* 初始不开放文件接收，文本仍可收。 */
void rx_file_arm(rx_file_t *s,uint32_t now){if(!s->busy){s->armed=true;s->arm_at=now;s->error=0;}} /* UI显式授权一轮接收。 */
void rx_file_cancel(rx_file_t *s,const rx_store_ops_t *io){if(s->busy)io->abort();s->busy=s->armed=s->ack_ready=false;} /* 取消不把不完整文件当成可播放录音。 */
static void fail(rx_file_t *s,const rx_store_ops_t *io,unsigned code){rx_file_cancel(s,io);s->error=(uint8_t)code;}
static void ack(rx_file_t *s,uint8_t type,uint8_t seq,uint32_t id,uint32_t offset)
{
 uint8_t p[9];p[0]=type;put32(p+1,id);put32(p+5,offset); /* DATA确认的是块起始位置，不是下一块位置。 */
 (void)app_radio_pack(s->ack,0x13,seq,p,9);s->ack_ready=true;s->ack_seq=seq;
}
void rx_file_receive(rx_file_t *s,const rx_store_ops_t *io,uint8_t type,uint8_t seq,const uint8_t *p,unsigned n,uint32_t now)
{
 uint32_t id,off;
 if(!p || type<0x10U || type>0x12U || n<8U || n>48U)return; /* 固件升级类0x20不接收，帧CRC由公共解帧器先验证。 */
 id=get32(p);off=get32(p+4);
 if(type==0x10U && n==8U){
  if(s->busy){if(id==s->id && off==s->size && s->done==0U){ack(s,type,seq,id,off);s->at=now;}return;} /* META丢ACK重试不重新创建文件。 */
  if(!s->armed)return;
  if(!off || off>2097152U){s->error=1;return;} /* 与F427两MiB上限一致；RAM存储另有更小上限。 */
  if(!io->open(id,off)){s->error=2;return;}
  s->id=id;s->size=off;s->done=0;s->crc=0xFFFFFFFFU;s->last_valid=false;s->error=0;s->at=now;
  s->busy=true;s->armed=false;ack(s,type,seq,id,off);return;
 }
 if(type==0x11U && n>8U && s->busy && id==s->id){
  if(off==s->done && n-8U<=s->size-s->done){
   if(!io->write(p+8,n-8U)){fail(s,io,3);return;} /* 写入返回成功后才更新进度和排ACK。 */
   memcpy(s->last_data,p+8,n-8U);s->last_bytes=(uint8_t)(n-8U);s->last_offset=off;s->last_valid=true;
   s->crc=crc32(s->crc,p+8,n-8U);s->done+=n-8U;s->at=now;ack(s,type,seq,id,off);
  }else if(s->last_valid && off==s->last_offset && n-8U==s->last_bytes && !memcmp(s->last_data,p+8,n-8U)){
   s->at=now;ack(s,type,seq,id,off); /* 重复块只重发ACK，不重复写入或重复累计CRC。 */
  }
  return;
 }
 if(type==0x12U && n==12U){
  uint32_t endcrc=get32(p+8);
  if(s->busy && id==s->id && off==s->size && s->done==s->size){
   if(endcrc!=(s->crc^0xFFFFFFFFU)){fail(s,io,4);return;}
   if(!io->commit()){fail(s,io,5);return;} /* 断电可见的完成文件发布后才确认END。 */
   s->busy=false;s->complete_valid=true;s->completed_id=id;s->completed_size=off;s->completed_crc=endcrc;++s->completed_count;
   ack(s,type,seq,id,off);
  }else if(!s->busy && s->complete_valid && id==s->completed_id && off==s->completed_size && endcrc==s->completed_crc){
   ack(s,type,seq,id,off); /* 最终ACK丢失不能造成第二次发布或第二次自动播放。 */
  }
 }
}
void rx_file_poll(rx_file_t *s,const rx_store_ops_t *io,uint32_t now,app_radio_send_fn send,void *ctx)
{
 if(s->armed && (uint32_t)(now-s->arm_at)>=300000U)s->armed=false;
 if(s->busy && (uint32_t)(now-s->at)>30000U)fail(s,io,6); /* 掉线后收尾，允许重新arm，不无限占用文件。 */
 if(s->ack_ready && send(ctx,s->ack,sizeof(s->ack)))s->ack_ready=false; /* AUX忙或UART忙时保留ACK等待下轮。 */
}
