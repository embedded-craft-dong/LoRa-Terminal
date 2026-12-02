#include "rx_ui.h"
#include "e32_config.h"
#include "rx_font.h"
#include <string.h>
#include <stdio.h>
#define BG 0x0863U
#define CARD 0x1126U
#define FG 0xEFBFU
#define MUTED 0x9CF5U
#define ACCENT 0x5ED6U
#define WARN 0xFDAAU
static rx_ui_state_t old;
static bool first=true,down;
static unsigned pressed;
static void text(int x,int y,const char *p,uint16_t color)
{
 while(*p && x<304){
  uint32_t c=(uint8_t)*p++; /* 本地标签UTF-8，接收内容容错解码，禁止读出字符串末尾。 */
  if(c>=0xE0U && c<=0xEFU && p[0] && p[1] && ((p[0]&0xC0)==0x80) && ((p[1]&0xC0)==0x80)) {c=((c&15U)<<12)|(((uint8_t)p[0]&63U)<<6)|((uint8_t)p[1]&63U);p+=2;}
  else if(c>=0xC2U && c<=0xDFU && p[0] && ((p[0]&0xC0)==0x80)){c=((c&31U)<<6)|((uint8_t)*p++&63U);}
  else if(c>=128U)c=0x25A1U;
  unsigned idx=0;while(idx<RX_FONT_COUNT && rx_glyphs[idx].code!=c)++idx;
  if(idx==RX_FONT_COUNT)idx=RX_FONT_COUNT-1U;
  unsigned width=rx_glyphs[idx].width;
  if(x+(int)width>304)break;
  for(unsigned row=0;row<24U;row++){
   uint32_t bits=rx_glyphs[idx].rows[row];unsigned start=0;
   while(start<width){if(!(bits&(1UL<<start))){++start;continue;}unsigned end=start+1U;while(end<width && (bits&(1UL<<end)))++end;
    rx_ui_rect(x+(int)start,y+(int)row,(int)(end-start),1,color);start=end;}
  }
  x+=(int)width;
 }
}
static void card(int y,int h){rx_ui_rect(12,y,296,h,CARD);}
static void button(int x,int y,const char *label){rx_ui_rect(x,y,140,52,0x19AA);text(x+16,y+14,label,FG);}
void rx_ui_init(void)
{
 first=true;down=false;pressed=0;memset(&old,0,sizeof(old));
 rx_ui_rect(0,0,320,480,BG);text(16,17,"LoRa 接收站",FG);text(216,20,"F407",ACCENT);
}
void rx_ui_draw(const rx_ui_state_t *s)
{
 char b[96];
 if(!first && !memcmp(&old,s,sizeof(*s)))return; /* 静态页不反复刷屏；下方仅更新变化的卡片。 */
 if(first || s->radio_state!=old.radio_state || s->radio_error!=old.radio_error || s->received!=old.received || s->acknowledged!=old.acknowledged || s->waiting!=old.waiting || s->failed!=old.failed){
  card(60,82);
  text(24,70,s->radio_state==E32_READY?"链路就绪":s->radio_state==E32_ERROR?"模块无响应 · 点此重试":"正在配置模块",s->radio_state==E32_ERROR?WARN:ACCENT);
  snprintf(b,sizeof(b),"RX %lu  ACK %lu  %s",(unsigned long)s->received,(unsigned long)s->acknowledged,s->waiting?"WAIT":s->failed?"FAIL":"");text(24,104,b,MUTED);
 }
 if(first || strcmp(s->message,old.message)){
  card(152,70);text(24,159,"最近消息",MUTED);text(24,188,s->message[0]?s->message:"等待终端发来文字",FG);
 }
 if(first || s->done!=old.done || s->total!=old.total || s->file_error!=old.file_error || s->armed!=old.armed || s->receiving!=old.receiving || s->available!=old.available || s->completed!=old.completed || s->playing!=old.playing || s->audio_error!=old.audio_error){
  card(232,78);
  const char *state=s->receiving?"接收中":s->armed?"等待语音":s->playing?"扬声器播放":s->available?"录音已校验":"尚无录音";
  snprintf(b,sizeof(b),"%s  %lu/%lu KB",state,(unsigned long)(s->done/1024U),(unsigned long)((s->total+1023U)/1024U));text(24,240,b,FG);
  if(s->file_error || s->audio_error){snprintf(b,sizeof(b),"接收 E%u / 播放 E%u",s->file_error,s->audio_error);text(24,271,b,WARN);}
  else{rx_ui_rect(24,283,272,5,0x29EC);if(s->total)rx_ui_rect(24,283,(int)((uint64_t)s->done*272U/s->total),5,ACCENT);}
 }
 if(first || s->armed!=old.armed || s->receiving!=old.receiving || s->playing!=old.playing){
  button(12,324,"发送测试");button(168,324,s->armed||s->receiving?"取消接收":"接收语音");
  button(12,390,s->playing?"停止播放":"播放录音");button(168,390,"扬声器测试");
 }
 if(first || s->card!=old.card || s->volume!=old.volume || s->losses!=old.losses || s->crc_errors!=old.crc_errors){
  rx_ui_rect(0,450,320,30,BG);snprintf(b,sizeof(b),"%s  音量 %u%%",s->card?"SD 卡":"RAM 短录音",s->volume);text(16,451,b,MUTED);
 }
 old=*s;first=false;
}
static unsigned hit(int x,int y)
{
 if(x<12 || x>=308)return 0;
 if(y>=60 && y<142)return 6;
 if(y>=450 && y<480)return 5;
 if(y>=324 && y<376)return x<152?1:x>=168?2:0;
 if(y>=390 && y<442)return x<152?3:x>=168?4:0;
 return 0;
}
unsigned rx_ui_touch(int x,int y,bool held)
{
 unsigned h=hit(x,y),action=0;
 if(held && !down)pressed=h;
 if(held && h!=pressed)pressed=0; /* 手指移出后不恢复本次点击，避免滑动误触。 */
 if(!held && down && h==pressed)action=pressed;
 down=held;return action;
}
