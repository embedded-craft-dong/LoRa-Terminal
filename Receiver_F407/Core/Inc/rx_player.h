#ifndef RX_PLAYER_H
#define RX_PLAYER_H
#include <stdbool.h>
#include <stdint.h>
bool rx_player_start(bool tone);
void rx_player_stop(void);
void rx_player_poll(void);
bool rx_player_busy(void);
unsigned rx_player_error(void);
uint32_t rx_player_elapsed_ms(void);
#endif
