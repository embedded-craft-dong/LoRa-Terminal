#ifndef RX_BOARD_H
#define RX_BOARD_H
#include <stdbool.h>
#include <stdint.h>
void rx_board_init(void);
bool rx_board_aux(void);
void rx_board_mode(void *,bool);
bool rx_board_send(void *,const uint8_t *,unsigned);
int rx_board_byte(void);
uint32_t rx_board_losses(void);
unsigned rx_board_keys(void); /* 仅去抖后的按下沿，KEY0/1/2/WKUP对应1/2/3/4。 */
int rx_board_console_byte(void);
void rx_board_print(const char *);
#endif
