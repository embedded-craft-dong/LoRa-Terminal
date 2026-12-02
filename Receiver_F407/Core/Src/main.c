#include "main.h"
#include "dma.h"
#include "i2c.h"
#include "i2s.h"
#include "sdio.h"
#include "fatfs.h"
#include "tftlcd.h"
#include "touch.h"
#include "rx_board.h"
#include "rx_ui.h"
#include "rx_store.h"
#include "rx_player.h"
#include "rx_send.h"
#include "e32_config.h"
#include "platform.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#pragma import(__use_no_semihosting)
void _sys_exit(int code){(void)code;for(;;){}}
static e32_config_t config;
static app_radio_t radio;
static rx_file_t file;
static rx_send_t file_tx;
static uint32_t ping_number;
static void clock_init(void)
{
 RCC_OscInitTypeDef o={0};RCC_ClkInitTypeDef c={0};
 __HAL_RCC_PWR_CLK_ENABLE();__HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);
 o.OscillatorType=RCC_OSCILLATORTYPE_HSE;o.HSEState=RCC_HSE_ON;o.PLL.PLLState=RCC_PLL_ON;
 o.PLL.PLLSource=RCC_PLLSOURCE_HSE;o.PLL.PLLM=8;o.PLL.PLLN=336;o.PLL.PLLP=RCC_PLLP_DIV2;o.PLL.PLLQ=7;
 if(HAL_RCC_OscConfig(&o)!=HAL_OK)Error_Handler();
 c.ClockType=RCC_CLOCKTYPE_SYSCLK|RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
 c.SYSCLKSource=RCC_SYSCLKSOURCE_PLLCLK;c.AHBCLKDivider=RCC_SYSCLK_DIV1;c.APB1CLKDivider=RCC_HCLK_DIV4;c.APB2CLKDivider=RCC_HCLK_DIV2;
 if(HAL_RCC_ClockConfig(&c,FLASH_LATENCY_5)!=HAL_OK)Error_Handler();
}
void Error_Handler(void){__disable_irq();for(;;){}} /* 已启动看门狗时自动复位；启动时钟失败不运行错误时序的总线。 */
void rx_ui_rect(int x,int y,int w,int h,uint16_t color)
{
 if(w>0 && h>0 && x>=0 && y>=0 && x+w<=320 && y+h<=480)LCD_Fill((u16)x,(u16)y,(u16)(x+w-1),(u16)(y+h-1),color);
}
static bool send(void *ctx,const uint8_t *p,unsigned n){return config.state==E32_READY && rx_board_send(ctx,p,n);} /* 配置回应不能流入普通解帧器。 */
static void payload(uint8_t t,uint8_t seq,const uint8_t *p,unsigned n,uint32_t now)
{
 if(file_tx.active)rx_send_ack(&file_tx,t,seq,p,n,now);
 else rx_file_receive(&file,&rx_store_ops,t,seq,p,n,now);
}
static void start_send(bool ota,uint32_t ram_size)
{
 if(config.state==E32_READY && !file.armed && !file.busy && !file.ack_ready &&
    !radio.waiting && !rx_player_busy() && (!ram_size || !rx_store_available()))
  (void)rx_send_start(&file_tx,ota,ram_size,HAL_GetTick());
}
static void status(void)
{
 char b[240];snprintf(b,sizeof(b),"STATE radio=%u err=%u aux=%u rx=%lu ack=%lu crc=%lu uart_loss=%lu arm=%u file=%lu/%lu ferr=%u play=%u aerr=%u sd=%u\r\n",
 config.state,config.error,rx_board_aux(),(unsigned long)radio.received,(unsigned long)radio.acknowledged,(unsigned long)radio.crc_errors,(unsigned long)rx_board_losses(),file.armed,(unsigned long)file.done,(unsigned long)file.size,file.error,rx_player_busy(),rx_player_error(),rx_store_card());rx_board_print(b);
}
static void action(unsigned a)
{
 if(file_tx.active)return;
 if(a==1 && config.state==E32_READY && !file.busy){char b[40];snprintf(b,sizeof(b),"F407 PING %lu",(unsigned long)++ping_number);(void)app_radio_message(&radio,(uint8_t *)b,(unsigned)strlen(b),HAL_GetTick());}
 else if(a==2){if(file.armed || file.busy)rx_file_cancel(&file,&rx_store_ops);else if(config.state==E32_READY){rx_player_stop();rx_file_arm(&file,HAL_GetTick());}}
 else if(a==3){if(rx_player_busy())rx_player_stop();else if(!file.busy){rx_file_cancel(&file,&rx_store_ops);(void)rx_player_start(false);}}
 else if(a==4 && !file.busy){rx_file_cancel(&file,&rx_store_ops);rx_player_stop();(void)rx_player_start(true);}
 else if(a==5)(void)Platform_AudioSetVolume((uint8_t)(Platform_AudioVolume()>=100?25:Platform_AudioVolume()+25));
 else if(a==6 && !file.busy && !rx_player_busy() && !radio.waiting){rx_file_cancel(&file,&rx_store_ops);app_radio_discontinuity(&radio);e32_config_init(&config,HAL_GetTick(),0x17,5);}
}
static void console(void)
{
 static char line[64];static unsigned used;static bool overflow;int ch;
 while((ch=rx_board_console_byte())>=0){
  if(ch=='\r' || ch=='\n'){
   if(used && !overflow){line[used]=0;
    if(!strcmp(line,"PING"))action(1);else if(!strcmp(line,"ARM")){if(!file.armed && !file.busy)action(2);}
    else if(!strcmp(line,"PLAY"))action(3);else if(!strcmp(line,"TONE"))action(4);else if(!strcmp(line,"CONFIG"))action(6);
    else if(!strcmp(line,"STOP")){rx_send_finish(&file_tx,4);rx_file_cancel(&file,&rx_store_ops);rx_player_stop();}
    else if(!strcmp(line,"SEND"))start_send(false,0);
    else if(!strcmp(line,"SENDOTA"))start_send(true,0);
    else if(!strncmp(line,"SENDRAM ",8)){
     char *end;unsigned long bytes=strtoul(line+8,&end,10);
     if(end!=line+8 && !*end && bytes && bytes<=RX_RAM_BYTES)start_send(false,(uint32_t)bytes);
    }
    else if(!strncmp(line,"VOLUME ",7)){char *end;long v=strtol(line+7,&end,10);if(!*end && end!=line+7 && v>=0 && v<=100)(void)Platform_AudioSetVolume((uint8_t)v);}
    status();
    if(!strncmp(line,"SEND",4) || !strcmp(line,"STATUS")){
     char reply[88];snprintf(reply,sizeof(reply),"TX active=%u done=%lu/%lu result=%u\r\n",file_tx.active,
      (unsigned long)file_tx.offset,(unsigned long)file_tx.size,file_tx.result);rx_board_print(reply);
    }
   }used=0;overflow=false;
  }else if(used<sizeof(line)-1U)line[used++]=(char)ch;else overflow=true;
 }
}
int main(void)
{
 HAL_Init();clock_init();CoreDebug->DEMCR|=CoreDebug_DEMCR_TRCENA_Msk;DWT->CYCCNT=0;DWT->CTRL|=DWT_CTRL_CYCCNTENA_Msk;
 TFTLCD_Init();rx_ui_init();rx_ui_state_t ui={0};rx_ui_draw(&ui); /* 在SD/Codec初始化前显示启动状态。 */
 MX_DMA_Init();MX_I2C1_Init();MX_I2S2_Init();MX_SDIO_SD_Init();MX_FATFS_Init();
 (void)Platform_AudioSetVolume(50);(void)Platform_AudioInit();(void)Platform_AudioStop();rx_store_init();
 Touch_InitInput();rx_board_init();app_radio_init(&radio);radio.payload=payload;rx_file_init(&file);e32_config_init(&config,HAL_GetTick(),0x17,5);
 rx_board_print("LoRa Receiver F407 r1; UART1 115200, radio UART3 9600; STATUS/PING/ARM/PLAY/STOP/TONE/CONFIG/VOLUME n\r\n");
 /* LSI约32kHz，256分频，1000计数约8s；只在主循环完成服务后喂狗，IRQ不能掩盖主循环死锁。 */
 IWDG->KR=0x5555;IWDG->PR=6;IWDG->RLR=1000;IWDG->KR=0xAAAA;IWDG->KR=0xCCCC;
 uint32_t display_at=0,touch_at=0,loss=0,last_text=0;
 for(;;){
  uint32_t now=HAL_GetTick();int b;
  if(loss!=rx_board_losses()){loss=rx_board_losses();app_radio_discontinuity(&radio);}
  while((b=rx_board_byte())>=0){if(config.state==E32_READY)app_radio_receive(&radio,(uint8_t)b,now);else e32_config_feed(&config,(uint8_t)b);}
  e32_config_step(&config,now,rx_board_aux(),rx_board_send,rx_board_mode,0);
  rx_file_poll(&file,&rx_store_ops,now,send,0);app_radio_tick(&radio,now,send,0);rx_send_poll(&file_tx,now,send);rx_player_poll();
  if(last_text!=radio.received){last_text=radio.received;rx_board_print("TEXT ");rx_board_print((char *)radio.message);rx_board_print("\r\n");}
  action(rx_board_keys());console();
  if((uint32_t)(now-touch_at)>=10U){int x,y;touch_at=now;bool held=Touch_Read(&x,&y)!=0;action(rx_ui_touch(x,y,held));}
  if((uint32_t)(now-display_at)>=200U){
   display_at=now;memset(&ui,0,sizeof(ui));ui.radio_state=config.state;ui.radio_error=config.error;ui.file_error=file.error;ui.audio_error=rx_player_error();ui.volume=Platform_AudioVolume();
   ui.received=radio.received;ui.acknowledged=radio.acknowledged;ui.crc_errors=radio.crc_errors;ui.losses=loss;ui.done=file.done;ui.total=file.size;ui.completed=file.completed_count;
   ui.card=rx_store_card();ui.armed=file.armed;ui.receiving=file.busy;ui.playing=rx_player_busy();ui.available=rx_store_available();ui.waiting=radio.waiting;ui.failed=radio.failed;memcpy(ui.message,radio.message,sizeof(ui.message));rx_ui_draw(&ui);
  }
  IWDG->KR=0xAAAA;__WFI(); /* 正常无线静默仍由SysTick唤醒，协议超时和界面始终有进展。 */
 }
}
