#ifndef PLATFORM_H
#define PLATFORM_H

#include <stdbool.h>
#include <stdint.h>

/* One SD file and one 48 kHz / 16-bit stereo output on this board. */
bool Platform_FileOpen(const char *path);
bool Platform_FileRead(void *buffer, uint32_t bytes);
bool Platform_FileSeek(uint32_t offset);
uint32_t Platform_FileSize(void);
bool Platform_FileClose(void);

/* Callback runs in IRQ: half 0/1 consumed, or -1 for a hardware error. */
typedef void (*Platform_AudioCallback)(int half);
typedef enum {
  PLATFORM_AUDIO_SPEAKER,
  PLATFORM_AUDIO_HEADPHONES
} Platform_AudioOutput;
bool Platform_AudioInit(void);
/* Main context: routing settles asynchronously; DMA and position keep running. */
bool Platform_AudioSetOutput(Platform_AudioOutput output);
Platform_AudioOutput Platform_AudioGetOutput(void);
bool Platform_AudioProcess(void);
bool Platform_AudioSetVolume(uint8_t percent);
uint8_t Platform_AudioVolume(void);
bool Platform_AudioPause(bool paused);
uint32_t Platform_Millis(void);
bool Platform_AudioStart(int16_t *samples, uint16_t count,
                         Platform_AudioCallback callback);
void Platform_AudioAbort(void); /* IRQ-safe request cutoff, not full cleanup. */
bool Platform_AudioStop(void);  /* Main only: mute first, then stop clocks. */
void Platform_MemoryBarrier(void);

#endif
