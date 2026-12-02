#include "e32_config.h"
#include <string.h>
static void target(const e32_config_t *s,uint8_t p[6])
{
 p[0]=0xC2; p[1]=0; p[2]=0; /* 仅临时配置地址0000；不反复写模块Flash。 */
 p[3]=(uint8_t)(0x18U|s->air); p[4]=s->channel; /* UART9600/8N1与双方一致的空速，信道由项目配置指定。 */
 p[5]=0x47; /* 透明传输、250ms唤醒、FEC开、最低功率档；bit6兼容老E32推挽设置。 */
}
void e32_config_init(e32_config_t *s,uint32_t now,uint8_t channel,uint8_t air)
{
 memset(s,0,sizeof(*s));s->since=now;s->channel=channel;s->air=air; /* 重新启动不继承半帧或旧成功状态。 */
 if(channel>0x1FU || air<2U || air>5U){s->state=E32_ERROR;s->error=4;} /* 本项目只定义433频段配置，不猜测其他频段。 */
}
void e32_config_feed(e32_config_t *s,uint8_t b)
{
 if(!s->waiting || s->used==6U || s->state<E32_QUERY || s->state>E32_VERIFY)return; /* 忽略过期回显和普通数据。 */
 if(!s->used && b!=0xC0U && b!=0xC2U)return; /* 参数响应固定六字节，容忍前面的无关字节。 */
 s->rx[s->used++]=b; /* 收满后保持，直到owner在step验证，避免后续字节覆盖。 */
}
static void phase(e32_config_t *s,unsigned p,uint32_t now)
{
 s->state=(uint8_t)p;s->since=now;s->used=0;s->tries=0;s->waiting=false; /* 每步独立的重试预算。 */
}
static void fail(e32_config_t *s,unsigned why,e32_mode_fn mode,void *ctx)
{
 s->error=(uint8_t)why;s->state=E32_ERROR;s->waiting=false;mode(ctx,false); /* 失败恢复正常引脚，但不宣称链路已就绪。 */
}
void e32_config_step(e32_config_t *s,uint32_t now,bool aux,e32_send_fn send,e32_mode_fn mode,void *ctx)
{
 uint8_t desired[6];bool stable;
 if(s->state==E32_READY || s->state==E32_ERROR)return; /* 用户显式重试才重新配置，避免后台无限切换模式。 */
 if(aux!=s->aux_high){s->aux_high=aux;s->aux_since=now;} /* AUX低电平从不驱动，且要求连续高20ms。 */
 stable=aux && (uint32_t)(now-s->aux_since)>=20U;
 if((uint32_t)(now-s->since)>4000U){fail(s,1,mode,ctx);return;} /* 包括AUX一直低或发送队列一直忙的总步超时。 */
 if(s->state==E32_BOOT){if(stable && (uint32_t)(now-s->since)>=800U){mode(ctx,true);phase(s,E32_SETTLE,now);}return;}
 if(s->state==E32_SETTLE){if(stable && (uint32_t)(now-s->since)>=80U)phase(s,E32_QUERY,now);return;} /* 超过手册9～11ms模式切换时间再发指令。 */
 if(s->state==E32_RUN_WAIT){if(stable && (uint32_t)(now-s->since)>=80U)phase(s,E32_READY,now);return;}
 target(s,desired);
 if(s->waiting && s->used==6U){
  if(s->state==E32_QUERY){memcpy(s->before,s->rx,6);phase(s,E32_WRITE,now);} /* 保留上电参数，不把旧默认值当成已配置。 */
  else if(memcmp(s->rx+1,desired+1,4) || ((s->rx[5]^desired[5])&0xBFU)){fail(s,3,mode,ctx);return;} /* 新版本bit6保留，其他有效位必须逐位一致。 */
  else if(s->state==E32_WRITE)phase(s,E32_VERIFY,now); /* 回显之后再发C1查询，不能把写请求当成成功。 */
  else{mode(ctx,false);phase(s,E32_RUN_WAIT,now);return;}
 }
 if(s->waiting){
  if((uint32_t)(now-s->since)<700U)return; /* 一次命令有界等响应，不阻塞UI/看门狗。 */
  if(s->tries>=3U){fail(s,2,mode,ctx);return;}
  s->waiting=false;s->used=0; /* 丢弃不完整旧应答，重发整条连续命令。 */
 }
 if(stable){
  static const uint8_t read[3]={0xC1,0xC1,0xC1}; /* 配置模式9600/8N1。 */
  bool ok=s->state==E32_WRITE?send(ctx,desired,6):send(ctx,read,3);
  if(ok){s->waiting=true;s->used=0;s->since=now;++s->tries;} /* 只有实际排入串口才开始响应计时。 */
 }
}
