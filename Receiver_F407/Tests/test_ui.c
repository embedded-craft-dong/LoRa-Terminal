#include "rx_ui.h"
#include "e32_config.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint16_t pixels[480][320];static unsigned calls;
void rx_ui_rect(int x,int y,int w,int h,uint16_t c){assert(x>=0 && y>=0 && w>=0 && h>=0 && x+w<=320 && y+h<=480);calls++;for(int j=y;j<y+h;j++)for(int i=x;i<x+w;i++)pixels[j][i]=c;}
int main(int argc,char **argv)
{
 assert(argc==2);rx_ui_state_t s={0};s.card=true;s.radio_state=E32_READY;s.volume=50;s.done=23125;s.total=64044;s.receiving=true;s.received=3;s.acknowledged=1;strcpy(s.message,"F427 PING 1");
 rx_ui_init();rx_ui_draw(&s);unsigned n=calls;rx_ui_draw(&s);assert(n==calls);
 assert(!rx_ui_touch(20,330,true));assert(rx_ui_touch(20,330,false)==1);
 assert(!rx_ui_touch(20,330,true));assert(!rx_ui_touch(160,330,true));assert(!rx_ui_touch(20,330,false));
 assert(!rx_ui_touch(200,405,true));assert(rx_ui_touch(200,405,false)==4);
 FILE *f=fopen(argv[1],"wb");assert(f);assert(fwrite(pixels,1,sizeof(pixels),f)==sizeof(pixels));fclose(f);
 s.radio_state=E32_ERROR;s.radio_error=2;rx_ui_draw(&s);s.message[0]=(char)0xE9;s.message[1]=0;rx_ui_draw(&s);
 puts("PASS UI render bounds/change-only refresh/press-release/drag cancellation/UTF-8 truncation");return 0;
}
