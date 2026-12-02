#ifndef BOOT_BOARD_H
#define BOOT_BOARD_H
#include <stdint.h>
void Boot_BoardStart(void);
void Boot_BoardProgress(uint32_t base, uint32_t done, uint32_t total);
void Boot_BoardFinish(int slot);
void Boot_BoardLeave(void);
void Boot_BoardRevoke(void);
int Boot_USBStart(void);
int Boot_USBReady(void);
void Boot_USBStop(void);
#endif
