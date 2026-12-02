#ifndef E32_CONFIG_H
#define E32_CONFIG_H
#include <stdbool.h> /* 双端使用同一状态机，硬件操作通过回调隔离。 */
#include <stdint.h>
typedef bool (*e32_send_fn)(void *,const uint8_t *,unsigned); /* 成功必须表示数据已复制/发送，不能借用栈缓冲。 */
typedef void (*e32_mode_fn)(void *,bool); /* true为M0=M1=1配置；false为正常透明传输。 */
enum { E32_BOOT,E32_SETTLE,E32_QUERY,E32_WRITE,E32_VERIFY,E32_RUN_WAIT,E32_READY,E32_ERROR }; /* READY只在读回一致且退出配置后出现。 */
typedef struct {
 uint32_t since,aux_since; /* 无符号差值处理毫秒计数回绕。 */
 uint8_t state,error,used,tries,channel,air,rx[6],before[6]; /* 不动态分配内存，保留原参数用于诊断。 */
 bool waiting,aux_high; /* waiting区分已发送与等待可发送，AUX连续高计时独立。 */
} e32_config_t;
void e32_config_init(e32_config_t *,uint32_t,uint8_t,uint8_t);
void e32_config_feed(e32_config_t *,uint8_t); /* 仅配置期间消费字节；普通无线帧交给app_radio。 */
void e32_config_step(e32_config_t *,uint32_t,bool,e32_send_fn,e32_mode_fn,void *);
#endif
