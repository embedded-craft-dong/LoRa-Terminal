#ifndef RX_UI_H
#define RX_UI_H
#include <stdint.h>
#include <stdbool.h>
typedef struct {
 unsigned radio_state,radio_error,file_error,audio_error,volume;
 uint32_t received,acknowledged,crc_errors,losses,done,total,completed;
 bool card,armed,receiving,playing,available,waiting,failed;
 char message[49]; /* 与公共无线文本包一致；未知汉字显示方框，原字节仍保留在串口诊断。 */
} rx_ui_state_t;
void rx_ui_init(void);
void rx_ui_draw(const rx_ui_state_t *);
unsigned rx_ui_touch(int,int,bool); /* 同一按钮内按下并松开才执行，拖出取消。 */
void rx_ui_rect(int,int,int,int,uint16_t); /* 板上用FSMC，PC测试用RGB565画布。 */
#endif
