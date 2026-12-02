#ifndef RX_STORE_H
#define RX_STORE_H
#include "rx_file.h"
#define RX_RAM_BYTES 61440U /* F407的64KiB CCM留4KiB余量；DMA绝不直接访问此缓冲。 */
extern uint8_t rx_ram[RX_RAM_BYTES];
extern const rx_store_ops_t rx_store_ops;
void rx_store_init(void);
bool rx_store_card(void);
bool rx_store_available(void);
bool rx_store_read_open(void);
bool rx_store_read(void *,unsigned);
bool rx_store_seek(uint32_t);
uint32_t rx_store_size(void);
void rx_store_read_close(void);
const char *rx_store_name(void);
#endif
