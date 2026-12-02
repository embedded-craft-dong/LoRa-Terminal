#ifndef RX_FILE_H
#define RX_FILE_H
#include "app_radio.h"
typedef struct {
 bool (*open)(uint32_t,uint32_t); /* 创建独立临时文件或独占RAM，不覆盖已完成文件。 */
 bool (*write)(const uint8_t *,unsigned);
 bool (*commit)(void); /* SD必须sync、close、rename全部成功才允许结束ACK。 */
 void (*abort)(void);
} rx_store_ops_t;
typedef struct {
 uint32_t id,size,done,crc,last_offset,at,arm_at,completed_id,completed_size,completed_crc;
 uint32_t completed_count;
 uint8_t last_data[40],last_bytes,ack[16],ack_seq,error;
 bool armed,busy,ack_ready,last_valid,complete_valid;
} rx_file_t;
void rx_file_init(rx_file_t *);
void rx_file_arm(rx_file_t *,uint32_t); /* 接收窗口五分钟；活动接收不能重新arm。 */
void rx_file_cancel(rx_file_t *,const rx_store_ops_t *);
void rx_file_receive(rx_file_t *,const rx_store_ops_t *,uint8_t,uint8_t,const uint8_t *,unsigned,uint32_t);
void rx_file_poll(rx_file_t *,const rx_store_ops_t *,uint32_t,app_radio_send_fn,void *);
#endif
