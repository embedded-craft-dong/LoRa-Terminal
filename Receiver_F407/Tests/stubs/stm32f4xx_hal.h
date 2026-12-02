/* FatFS configuration includes HAL but does not use its declarations. */
#ifndef TEST_HAL_H
#define TEST_HAL_H
#include <stdint.h>
typedef struct {uint32_t unused;} HAL_SD_CardInfoTypeDef;
#endif
