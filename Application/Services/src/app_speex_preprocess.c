/* SpeexDSP 1.2.1 / BSD license: ThirdParty/speexdsp/COPYING. Separate translation unit preserves upstream static symbols. */
#define HAVE_CONFIG_H 1
#if defined(__CC_ARM)
/* Upstream floating-point expressions intentionally call C double math.
 * Keep their original numeric behavior; scope warning 1035 to this vendor TU. */
#pragma diag_suppress 1035
#endif
#include "../../../ThirdParty/speexdsp/libspeexdsp/preprocess.c"
