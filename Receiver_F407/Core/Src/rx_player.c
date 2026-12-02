#include "rx_player.h"
#include "rx_store.h"
#include "app_wav.h"
#include "platform.h"
#include <string.h>
#define HALF_FRAMES 4096U /* 每半区约85ms；SD读取在主循环，中断只交接所有权。 */
static int16_t pcm[2][HALF_FRAMES*2U]; /* 必须在F407的0x20000000 SRAM，不能放CCM。 */
static int16_t input[1024]; /* 单声道输入预读，减少FatFS小块读取。 */
static volatile bool ready[2],running,ended;
static volatile unsigned error;
static volatile uint32_t consumed;
static uint32_t generated,total_frames,source_remaining,start_at;
static unsigned factor,phase,input_at,input_count;
static int16_t previous,next;
static bool preparing,tone_mode,file_open;
static const int16_t sine[48]={0,1070,2120,3135,4096,4987,5793,6499,7094,7568,7913,8122,8192,8122,7913,7568,7094,6499,5793,4987,4096,3135,2120,1070,0,-1070,-2120,-3135,-4096,-4987,-5793,-6499,-7094,-7568,-7913,-8122,-8192,-8122,-7913,-7568,-7094,-6499,-5793,-4987,-4096,-3135,-2120,-1070}; /* 48k输出约1kHz，幅度四分之一满幅。 */
bool rx_player_busy(void){return preparing || running;}
unsigned rx_player_error(void){return error;}
uint32_t rx_player_elapsed_ms(void){return consumed>4800U?(consumed-4800U)/48U:0U;}
void rx_player_stop(void)
{
 running=preparing=false;Platform_AudioAbort(); /* 先撤销IRQ拥有权并切断DMA请求。 */
 if(!Platform_AudioStop() && !error)error=4; /* 所有错误路径都执行静音和时钟停止。 */
 if(file_open)rx_store_read_close();file_open=false;
}
static bool sample(int16_t *out)
{
 if(input_at==input_count){
  unsigned n=source_remaining>sizeof(input)?sizeof(input):(unsigned)source_remaining;
  if(!n)return false;
  if(!rx_store_read(input,n)){error=2;return false;}
  source_remaining-=n;input_count=n/2U;input_at=0;
 }
 *out=input[input_at++];return true;
}
static bool fill(unsigned half)
{
 for(unsigned i=0;i<HALF_FRAMES;i++){
  int16_t v=0;
  if(generated<total_frames && generated>=4800U){ /* 固定100ms静音前导留给模拟输出稳定，不吞首字。 */
   if(tone_mode)v=sine[(generated-4800U)%48U];
   else{
    if(!phase){previous=next;if(!sample(&next))next=previous;} /* 末尾保持最后一个样本完成最后一组插值。 */
    v=(int16_t)(((int32_t)previous*(int32_t)(factor-phase)+(int32_t)next*(int32_t)phase)/(int32_t)factor);
    phase=(phase+1U)%factor;
   }
  }
  pcm[half][2U*i]=pcm[half][2U*i+1U]=v; /* 两通道同值，WM8978按既有桥接扬声器路由输出。 */
  ++generated;
 }
 if(error)return false;
 Platform_MemoryBarrier();ready[half]=true;return true; /* 完整半区填好后才发布。 */
}
static void consumed_half(int half)
{
 if(!running)return;
 if(half<0){error=3;Platform_AudioAbort();return;}
 consumed+=HALF_FRAMES;ready[half]=false;
 if(consumed>=total_frames){ended=true;Platform_AudioAbort();return;} /* 最后半区播放完成才结束，不截尾。 */
 if(!ready[half^1]){error=5;Platform_AudioAbort();} /* 主循环来不及补帧时立即停止，不能循环播旧缓冲。 */
}
bool rx_player_start(bool tone)
{
 uint8_t h[512];uint32_t hz=0,bytes=0,offset=0;
 if(rx_player_busy())return false;
 error=0;consumed=generated=0;ended=false;ready[0]=ready[1]=false;tone_mode=tone;
 phase=input_at=input_count=0;previous=next=0;file_open=false;
 if(!tone){
  if(!rx_store_read_open()){error=1;return false;}file_open=true;
  unsigned prefix=rx_store_size()<sizeof(h)?(unsigned)rx_store_size():sizeof(h);
  if(!rx_store_read(h,prefix) || !app_wav_parse_pcm16_mono(h,prefix,rx_store_size(),&hz,&bytes,&offset) || !bytes ||
     (hz!=7998U && hz!=8000U && hz!=15997U && hz!=16000U && hz!=47991U && hz!=48000U) || !rx_store_seek(offset)){
   error=1;rx_player_stop();return false;
  }
  factor=hz<=8000U?6U:hz<=16000U?3U:1U;source_remaining=bytes;
  total_frames=4800U+(bytes/2U)*factor; /* 2MiB输入以内乘6不会溢出uint32。 */
  if(!sample(&next)){error=2;rx_player_stop();return false;}previous=next;
 }else{factor=1;total_frames=4800U+48000U;}
 if(!Platform_AudioInit()){error=4;rx_player_stop();return false;}
 if(!fill(0) || !fill(1)){rx_player_stop();return false;}
 preparing=true;start_at=Platform_Millis();return true;
}
void rx_player_poll(void)
{
 if(!rx_player_busy())return;
 if(error || ended){rx_player_stop();return;}
 if(!Platform_AudioProcess()){error=4;rx_player_stop();return;}
 if(preparing){
  if((uint32_t)(Platform_Millis()-start_at)<120U)return;
  preparing=false;running=true;
  if(!Platform_AudioStart(&pcm[0][0],HALF_FRAMES*4U,consumed_half)){error=3;rx_player_stop();}
  return;
 }
 for(unsigned half=0;half<2;half++)if(!ready[half] && !fill(half)){rx_player_stop();return;}
}
