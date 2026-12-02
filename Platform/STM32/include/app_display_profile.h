#ifndef APP_DISPLAY_PROFILE_H
#define APP_DISPLAY_PROFILE_H
#include <stdint.h> /* 固定8位请求，不依赖HAL或全局状态。 / Fixed-width requests without HAL or global state. */

/* 调用者须先把无供电许可的请求归零；任何档位都保留0作为关灯。
 * The caller first forces an unauthorized request to zero; every profile preserves off. */
static inline uint8_t app_display_profile_backlight(uint8_t percent)
{
#if defined(APP_DISPLAY_MAX_TEST) && APP_DISPLAY_MAX_TEST
    if (percent)
        percent = 100U; /* 满亮试验优先于恢复限制，0仍为关灯。 / The max trial overrides the recovery cap, while zero stays off. */
#elif defined(APP_POWER_RECOVERY_TEST) && APP_POWER_RECOVERY_TEST
    if (percent > 50U)
        percent = 50U; /* 本次实板恢复候选限定到已验证上限；普通产品仍保留0~100%功能。 / Recovery profile only: cap at the verified 50 percent level. */
#else
    if (percent > 100U) /* 上限裁剪，防传200导致比较值超期望范围。 */
        percent = 100U; /* 超100统一按100处理。 */
#endif
    return percent; /* 返回实际占空比，不修改用户设置或硬件。 / Return the applied duty without changing settings or hardware. */
}
#endif
