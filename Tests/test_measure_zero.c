#include "app_measure.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>

int main(void)
{
    app_measure_zero_t zero;
    unsigned i;
    app_measure_zero_reset(&zero);
    assert(zero.status == APP_ZERO_NONE && app_measure_zero_apply(&zero, -125) == -125);
    app_measure_zero_begin(&zero, 0xfffffff0U, 5000000U);
    for (i=0; i<7; ++i) app_measure_zero_feed(&zero, true, 5000000U, 625);
    assert(zero.status == APP_ZERO_SAMPLING && app_measure_zero_apply(&zero, 625) == 625);
    app_measure_zero_feed(&zero, true, 4990000U, 750);
    assert(zero.status == APP_ZERO_APPLIED && zero.offset_ua == 641);
    assert(app_measure_zero_apply(&zero, 625) == -16 && app_measure_zero_apply(&zero, 4875) == 4234);
    app_measure_zero_feed(&zero, true, 5100000U, 800000);
    assert(zero.status == APP_ZERO_APPLIED); /* 已调零后允许真实负载，不能再拿它当零点。 */
    app_measure_zero_feed(&zero, true, 5100001U, 625);
    assert(zero.status == APP_ZERO_VOLTAGE_CHANGED && app_measure_zero_apply(&zero, 625) == 625);
    app_measure_zero_begin(&zero, 0U, 0U);
    for (i=0; i<8; ++i) app_measure_zero_feed(&zero, true, 1250U, -375);
    assert(zero.offset_ua == -375 && app_measure_zero_apply(&zero, -500) == -125);
    assert(app_measure_zero_apply(&zero, INT32_MAX) == INT32_MAX);
    app_measure_zero_feed(&zero, false, 0U, 0);
    assert(zero.status == APP_ZERO_UNAVAILABLE && app_measure_zero_apply(&zero, -375) == -375);
    app_measure_zero_begin(&zero, 0xfffffff0U, 3300000U);
    app_measure_zero_poll(&zero, 0x1377U);
    assert(zero.status == APP_ZERO_SAMPLING);
    app_measure_zero_poll(&zero, 0x1378U);
    assert(zero.status == APP_ZERO_TIMEOUT);
    app_measure_zero_begin(&zero, 1U, 5000000U);
    app_measure_zero_feed(&zero, true, 5000000U, 5000);
    assert(zero.status == APP_ZERO_TOO_LARGE);
    app_measure_zero_begin(&zero, 1U, 5000000U);
    for (i=0; i<8; ++i) app_measure_zero_feed(&zero, true, 5000000U, i&1 ? 500 : -500);
    assert(zero.status == APP_ZERO_UNSTABLE);
    app_measure_zero_reset(&zero);
    assert(zero.status == APP_ZERO_NONE && zero.offset_ua == 0);
    app_measure_zero_feed(NULL, false, 0U, 0);
    app_measure_zero_poll(NULL, 0U);
    assert(app_measure_zero_apply(NULL, -1) == -1);
    puts("PASS zero: averaged signed offset, no load suppression, voltage invalidation, loss, timeout/wrap, instability, reset");
    return 0;
}
