/* Fixed, audio-owner-only CCM arena; no RTOS heap allocation. */
#include <stddef.h>
#include "app_platform.h"
/* The MCU has no stderr/exit; unexpected DSP controls must use its fault path.
 * This also avoids pulling desktop FILE buffers into the DMA SRAM region. */
#define OVERRIDE_SPEEX_FATAL
#define OVERRIDE_SPEEX_WARNING
#define OVERRIDE_SPEEX_WARNING_INT
#define OVERRIDE_SPEEX_NOTIFY
static inline void _speex_fatal(const char *s,const char *f,int n)
{ (void)s;(void)f;(void)n;app_platform_fault(0xA612U); }
static inline void speex_warning(const char *s)
{ (void)s;app_platform_fault(0xA613U); }
static inline void speex_warning_int(const char *s,int n)
{ (void)s;(void)n;app_platform_fault(0xA613U); }
static inline void speex_notify(const char *s) { (void)s; }
void *app_audio_denoise_alloc(int bytes);
#define OVERRIDE_SPEEX_ALLOC
#define OVERRIDE_SPEEX_ALLOC_SCRATCH
#define OVERRIDE_SPEEX_FREE
#define OVERRIDE_SPEEX_REALLOC
#define speex_alloc app_audio_denoise_alloc
#define speex_alloc_scratch app_audio_denoise_alloc
#define speex_free(p) ((void)(p))
