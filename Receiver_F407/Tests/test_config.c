#include "e32_config.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static bool mode_high;static unsigned sends;static uint8_t reply[6],params[6];static bool pending;static uint32_t due,now;static unsigned scenario;
static bool send(void *ctx,const uint8_t *p,unsigned n)
{
 (void)ctx;assert(mode_high && !pending);++sends;
 assert((n==3 && !memcmp(p,"\xC1\xC1\xC1",3)) || (n==6 && p[0]==0xC2)); /* Never persist C0. */
 if(n==6)memcpy(params,p,6);
 memcpy(reply,params,6);reply[0]=0xC0;if(scenario==3 && n==6)reply[4]^=1;
 if(scenario!=1){due=now+15;pending=true;}
 return true;
}
static void mode(void *ctx,bool high){(void)ctx;mode_high=high;}
int main(void)
{
 for(scenario=0;scenario<5;scenario++){
  e32_config_t c;uint32_t start=scenario==4?UINT32_MAX-400U:0;
  e32_config_init(&c,start,0x17,5);mode_high=pending=false;sends=0;memcpy(params,"\xC0\0\0\x1A\x17\x44",6);
  for(unsigned elapsed=0;elapsed<7000;elapsed+=5){
   now=start+elapsed;
   if(pending && (int32_t)(now-due)>=0){pending=false;e32_config_feed(&c,0x55);for(unsigned i=0;i<6;i++)e32_config_feed(&c,reply[i]);}
   e32_config_step(&c,now,scenario!=2,send,mode,0);
   if(c.state==E32_READY || c.state==E32_ERROR)break;
  }
  if(scenario==0 || scenario==4){assert(c.state==E32_READY && sends==3 && !mode_high);assert(!memcmp(params,"\xC2\0\0\x1D\x17\x47",6));}
  else assert(c.state==E32_ERROR && c.error==(scenario==1?2:scenario==2?1:3) && !mode_high);
 }
 e32_config_t invalid;e32_config_init(&invalid,0,0xFF,5);assert(invalid.state==E32_ERROR && invalid.error==4);
 puts("PASS E32 volatile configuration/readback/AUX timeout/no response/mismatch/tick wrap");return 0;
}
