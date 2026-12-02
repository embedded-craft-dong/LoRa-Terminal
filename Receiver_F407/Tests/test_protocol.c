/* Exercise the actual F427 sender and shared byte parser, not a rewritten protocol. */
#define FILE_TEST_BYTES 65536U
#define main legacy_main
#include "../../Tests/test_file_radio.c"
#undef main
#include "rx_file.h"
static rx_file_t receiver;
static app_radio_t decoder;
static uint8_t sink[65536];
static unsigned used_sink,opens,commits,aborts,write_calls;
static unsigned fault_io;
static bool io_open(uint32_t id,uint32_t size){(void)id;assert(size<=sizeof(sink));if(fault_io==1)return false;used_sink=0;opens++;return true;}
static bool io_write(const uint8_t *p,unsigned n){if(fault_io==2)return false;assert(used_sink+n<=sizeof(sink));memcpy(sink+used_sink,p,n);used_sink+=n;write_calls++;return true;}
static bool io_commit(void){if(fault_io==3)return false;assert(used_sink==receiver.size);commits++;return true;}
static void io_abort(void){aborts++;}
static const rx_store_ops_t ops={io_open,io_write,io_commit,io_abort};
static void delivered(uint8_t t,uint8_t s,const uint8_t *p,unsigned n,uint32_t now){rx_file_receive(&receiver,&ops,t,s,p,n,now);}
static uint8_t air[55];static unsigned air_n;static uint32_t air_at;
static unsigned injected,duplicate,packet_count,air_faults;
static bool to_receiver(void *ctx,const uint8_t *p,unsigned n)
{
 (void)ctx;if(air_n)return false;assert(n<=55);memcpy(air,p,n);air_n=n;
 air_at=tick+(2U*n*10000U+9599U)/9600U+(n*8000U+19199U)/19200U+10U;packet_count++;
 if(air_faults && p[2]==0x11 && !(injected&1)){air[n-1]^=0x80;injected|=1;}
 else if(air_faults && p[2]==0x11 && !(injected&2)){duplicate=1;injected|=2;}
 return true;
}
static uint8_t feedback[16];static bool feedback_pending;static uint32_t feedback_at;
static bool to_sender(void *ctx,const uint8_t *p,unsigned n)
{
 (void)ctx;if(feedback_pending)return false;assert(n==16);
 unsigned mask=p[5]==0x10?4:p[5]==0x12?8:16;
 if(p[5]==0x12)assert(commits>0); /* END success must be after publication. */
 if(air_faults && !(injected&mask)){injected|=mask;return true;}
 memcpy(feedback,p,16);feedback_pending=true;feedback_at=tick+51;return true;
}
static void reset_receiver(void){rx_file_init(&receiver);app_radio_init(&decoder);decoder.payload=delivered;used_sink=opens=commits=aborts=write_calls=0;fault_io=0;}
static void run_transfer(unsigned bytes,bool faults)
{
 reset_receiver();assert(bytes<=sizeof(disk));disk_size=bytes;for(unsigned i=0;i<bytes;i++)disk[i]=(uint8_t)((i*137U)^ (i>>8));
 tick=0;air_n=0;feedback_pending=false;injected=duplicate=packet_count=0;air_faults=faults;
 rx_file_arm(&receiver,tick);assert(app_file_radio_send("voice/test.wav",false));
 app_file_radio_snapshot_t view={0};
 for(unsigned loops=0;loops<400000;loops++,tick+=5){
  if(air_n && tick>=air_at){
   for(unsigned j=0;j<air_n;j++)app_radio_receive(&decoder,air[j],tick);
   if(duplicate){for(unsigned j=0;j<air_n;j++)app_radio_receive(&decoder,air[j],tick);duplicate=0;}
   air_n=0;
  }
  if(feedback_pending && tick>=feedback_at){
   uint16_t expected=(uint16_t)(feedback[14]|((uint16_t)feedback[15]<<8));
   uint8_t packed[16];assert(app_radio_pack(packed,0x13,feedback[3],feedback+5,9)==16);assert(expected==(uint16_t)(packed[14]|((uint16_t)packed[15]<<8)));
   app_file_radio_receive(0x13,feedback[3],feedback+5,9,tick);feedback_pending=false;
  }
  app_file_radio_poll(tick,to_receiver,0);rx_file_poll(&receiver,&ops,tick,to_sender,0);
  assert(app_file_radio_read(&view));if(loops>10 && !view.busy)break;
 }
 assert(!view.busy && !view.failed && view.done==bytes && receiver.completed_count==1 && commits==1 && opens==1);
 assert(used_sink==bytes && !memcmp(disk,sink,bytes));assert(write_calls==(bytes+39U)/40U);
 if(faults){assert(injected==31 && decoder.crc_errors==1);}
 printf("PASS actual sender -> receiver %u bytes faults=%u packets=%u modeled_ms=%lu\n",bytes,faults,packet_count,(unsigned long)tick);
}
static bool discard(void *ctx,const uint8_t *p,unsigned n){(void)ctx;(void)p;(void)n;return true;}
static void unit_faults(void)
{
 uint8_t p[48]={0};put(p,77);put(p+4,3);
 reset_receiver();rx_file_receive(&receiver,&ops,0x10,1,p,8,0);assert(!opens);
 rx_file_arm(&receiver,0);put(p+4,2097153);rx_file_receive(&receiver,&ops,0x10,1,p,8,0);assert(receiver.error==1 && !opens);
 put(p+4,3);fault_io=1;rx_file_receive(&receiver,&ops,0x10,1,p,8,0);assert(receiver.error==2 && !opens);
 fault_io=0;rx_file_receive(&receiver,&ops,0x10,1,p,8,0);assert(receiver.busy);receiver.ack_ready=false;
 put(p+4,1);p[8]=42;rx_file_receive(&receiver,&ops,0x11,2,p,9,1);assert(!used_sink && !receiver.ack_ready); /* gap rejected */
 put(p+4,0);fault_io=2;rx_file_receive(&receiver,&ops,0x11,2,p,9,2);assert(receiver.error==3 && !receiver.busy && !receiver.ack_ready && aborts==1);
 for(unsigned scenario=0;scenario<3;scenario++){
  reset_receiver();rx_file_arm(&receiver,0);put(p+4,3);rx_file_receive(&receiver,&ops,0x10,1,p,8,0);
  put(p+4,0);p[8]=1;p[9]=2;p[10]=3;rx_file_receive(&receiver,&ops,0x11,2,p,11,1);assert(used_sink==3);
  rx_file_poll(&receiver,&ops,2,discard,0);put(p+4,3);uint32_t c=crc(0xFFFFFFFFU,sink,3)^0xFFFFFFFFU;put(p+8,c+(scenario==0));
  fault_io=scenario==1?3:0;rx_file_receive(&receiver,&ops,0x12,3,p,12,3);
  if(scenario<2)assert(receiver.error==(scenario==0?4:5) && !receiver.ack_ready && !commits);
  else {assert(commits==1);rx_file_receive(&receiver,&ops,0x12,3,p,12,4);assert(commits==1);}
 }
 reset_receiver();rx_file_arm(&receiver,UINT32_MAX-100U);rx_file_poll(&receiver,&ops,300000U,discard,0);assert(!receiver.armed);
 rx_file_arm(&receiver,0);put(p+4,3);rx_file_receive(&receiver,&ops,0x10,1,p,8,UINT32_MAX-100U);rx_file_poll(&receiver,&ops,30001U,discard,0);assert(receiver.error==6 && aborts==1);
 puts("PASS receive arm/bounds/duplicate/gap/write/CRC/commit/timeout/wrap invariants");
}
int main(void)
{
 assert(app_file_radio_start());run_transfer(997,false);run_transfer(997,true);run_transfer(65533,false);run_transfer(60001,true);unit_faults();return 0;
}
