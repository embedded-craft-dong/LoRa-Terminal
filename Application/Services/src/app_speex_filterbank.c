/* SpeexDSP 1.2.1 / BSD license: ThirdParty/speexdsp/COPYING. Separate translation unit preserves upstream static symbols. */
#define HAVE_CONFIG_H 1
#if defined(__CC_ARM)
/* Same reviewed upstream float-to-double math as preprocess; no project-wide suppression. */
#pragma diag_suppress 1035
#endif
#include "../../../ThirdParty/speexdsp/libspeexdsp/filterbank.c"
