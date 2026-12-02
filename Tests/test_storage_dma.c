/* Compile the real adapter into this translation unit to exercise its private
 * address classifier without exposing a platform detail as an application API. */
#include "../Platform/STM32/src/app_storage_fatfs.c"
#define main storage_backend_regression_main
#include "test_storage_backend.c"
#undef main
int main(void)
{
    assert(bulk_dma_destination(0x20000000UL, 4096U));
    assert(bulk_dma_destination(0x2002F000UL, 4096U));
    assert(!bulk_dma_destination(0x2002F004UL, 4096U));
    assert(!bulk_dma_destination(0x20000001UL, 512U));
    assert(!bulk_dma_destination(0x10000000UL, 4096U));
    assert(!bulk_dma_destination(0x1000F000UL, 4096U));
    assert(!bulk_dma_destination(UINTPTR_MAX - 3U, 4096U));
    assert(!bulk_dma_destination(0x20000000UL, 0U));
    puts("PASS DMA range: aligned CCM rejected; aligned SRAM accepted; end boundary, misalignment, overflow and empty ranges rejected");
    return storage_backend_regression_main();
}
