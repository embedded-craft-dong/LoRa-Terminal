#include "rx_store.h"
uint8_t rx_ram[RX_RAM_BYTES]; /* 整个编译单元由scatter放CCM；读出后复制到DMA可达SRAM。 */
