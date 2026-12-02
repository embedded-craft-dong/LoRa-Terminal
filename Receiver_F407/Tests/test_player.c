#include "rx_player.h"
#include "rx_store.h"
#include "platform.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static uint8_t wav[65536];static uint32_t size,pos,now;static bool opened,abort_dma,fail_read,fail_init,fail_start,fail_process;
static int16_t *dma;static Platform_AudioCallback callback;static unsigned starts,stops;
bool rx_store_read_open(void){assert(!opened);opened=true;pos=0;return true;}
bool rx_store_read(void *p,unsigned n){assert(opened && n<=size-pos);if(fail_read)return false;memcpy(p,wav+pos,n);pos+=n;return true;}
bool rx_store_seek(uint32_t p){assert(p<=size);pos=p;return true;}
uint32_t rx_store_size(void){return size;}
void rx_store_read_close(void){opened=false;}
bool Platform_AudioInit(void){return !fail_init;}
void Platform_MemoryBarrier(void){}
uint32_t Platform_Millis(void){return now;}
bool Platform_AudioProcess(void){return !fail_process;}
bool Platform_AudioStart(int16_t *p,uint16_t n,Platform_AudioCallback cb){assert(n==16384);starts++;dma=p;callback=cb;abort_dma=false;return !fail_start;}
void Platform_AudioAbort(void){abort_dma=true;}
bool Platform_AudioStop(void){stops++;callback=0;return true;}
static void put32(unsigned off,uint32_t v){for(unsigned i=0;i<4;i++)wav[off+i]=(uint8_t)(v>>(8*i));}
static int16_t value(unsigned i){return (int16_t)((i*97U)%30001U-15000);}
static void prepare(unsigned hz,unsigned count,unsigned head)
{
 memset(wav,0,sizeof(wav));size=head+count*2U;assert(size<=sizeof(wav));memcpy(wav,"RIFF",4);put32(4,size-8);memcpy(wav+8,"WAVEfmt ",8);put32(16,16);wav[20]=wav[22]=1;put32(24,hz);put32(28,hz*2);wav[32]=2;wav[34]=16;
 if(head==512){memcpy(wav+36,"JUNK",4);put32(40,460);}
 memcpy(wav+head-8,"data",4);put32(head-4,count*2);for(unsigned i=0;i<count;i++){int16_t v=value(i);wav[head+i*2]=(uint8_t)v;wav[head+i*2+1]=(uint8_t)((uint16_t)v>>8);}
 now=0;fail_read=fail_init=fail_start=fail_process=false;starts=0;abort_dma=false;
}
static void play_check(unsigned rate,unsigned count,unsigned header)
{
 prepare(rate,count,header);unsigned f=rate<=8000?6:rate<=16000?3:1,total=4800+count*f;
 assert(rx_player_start(false));now=119;rx_player_poll();assert(!starts);now=120;rx_player_poll();assert(starts==1 && callback);
 unsigned global=0,half=0;
 while(rx_player_busy()){
  for(unsigned j=0;j<4096;j++,global++){
   int16_t expected=0;
   if(global>=4800 && global<total){unsigned n=global-4800,i=n/f,phase=n%f;int16_t a=value(i),b=value(i+1<count?i+1:i);expected=(int16_t)(((int32_t)a*(int)(f-phase)+(int32_t)b*(int)phase)/(int)f);}
   assert(dma[half*8192+j*2]==expected && dma[half*8192+j*2+1]==expected);
  }
  assert(callback);callback((int)half);now+=86;rx_player_poll();half^=1;assert(global<300000);
 }
 assert(!opened && !rx_player_error() && abort_dma && global>=total);
 printf("PASS actual player %uHz samples=%u header=%u: PCM interpolation, first/last sample, lead/tail zeros\n",rate,count,header);
}
int main(void)
{
 play_check(7998,1,44);play_check(8000,5000,44);play_check(15997,11000,512);play_check(16000,10000,44);play_check(47991,4000,512);play_check(48000,9010,44);
 prepare(44100,1000,44);assert(!rx_player_start(false) && rx_player_error()==1 && !opened);
 prepare(16000,10000,44);fail_read=true;assert(!rx_player_start(false) && !opened);
 prepare(16000,10000,44);fail_init=true;assert(!rx_player_start(false) && rx_player_error()==4 && !opened);
 prepare(16000,10000,44);assert(rx_player_start(false));now=120;fail_start=true;rx_player_poll();assert(!rx_player_busy() && rx_player_error()==3 && !opened);
 prepare(16000,10000,44);assert(rx_player_start(false));now=120;rx_player_poll();callback(0);callback(1);assert(rx_player_error()==5 && abort_dma);rx_player_poll();assert(!rx_player_busy() && !opened);
 prepare(16000,10000,44);assert(rx_player_start(false));now=120;rx_player_poll();callback(-1);rx_player_poll();assert(rx_player_error()==3 && !opened);
 prepare(16000,10000,44);assert(rx_player_start(false));rx_player_stop();assert(!rx_player_busy() && !opened);
 prepare(16000,10000,44);assert(rx_player_start(true));now=120;rx_player_poll();assert(!opened);rx_player_stop();
 puts("PASS player format/read/codec/DMA/underrun/early stop/tone isolation");return 0;
}
