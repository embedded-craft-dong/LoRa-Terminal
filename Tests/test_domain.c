/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_domain.c
 * ZH: domain 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for domain.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_orientation.h"
#include "app_input.h"
#include "app_health.h"
#include "app_battery.h"
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: domain 主机测试替身/断言中的辅助函数 test_key_click_and_bounce；具体数据流见下面的调用和返回分支。
 * EN: Helper test_key_click_and_bounce in Host test fixtures and assertions for domain; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_key_init, assert, app_key_update
 */
static void test_key_click_and_bounce(void)
{
    app_key_state_t key;
    app_key_init(&key, false, 0);
    assert(app_key_update(&key, true, 10) == APP_KEY_NONE);
    assert(app_key_update(&key, false, 20) == APP_KEY_NONE);
    assert(app_key_update(&key, true, 25) == APP_KEY_NONE);
    assert(app_key_update(&key, true, 54) == APP_KEY_NONE);
    assert(app_key_update(&key, true, 55) == APP_KEY_DOWN);
    assert(app_key_update(&key, false, 100) == APP_KEY_NONE);
    assert(app_key_update(&key, false, 130) == APP_KEY_CLICK);
    assert(app_key_update(&key, false, 200) == APP_KEY_NONE);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: domain 主机测试替身/断言中的辅助函数 test_key_boot_hold_and_long；具体数据流见下面的调用和返回分支。
 * EN: Helper test_key_boot_hold_and_long in Host test fixtures and assertions for domain; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_key_init, assert, app_key_update
 */
static void test_key_boot_hold_and_long(void)
{
    app_key_state_t key;
    app_key_init(&key, true, 0);
    assert(app_key_update(&key, true, 5000) == APP_KEY_NONE);
    assert(app_key_update(&key, false, 5010) == APP_KEY_NONE);
    assert(app_key_update(&key, false, 5040) == APP_KEY_UP);
    assert(app_key_update(&key, true, 5100) == APP_KEY_NONE);
    assert(app_key_update(&key, true, 5130) == APP_KEY_DOWN);
    assert(app_key_update(&key, true, 6929) == APP_KEY_NONE);
    assert(app_key_update(&key, true, 6930) == APP_KEY_LONG);
    assert(app_key_update(&key, true, 8000) == APP_KEY_NONE);
    assert(app_key_update(&key, false, 8010) == APP_KEY_NONE);
    assert(app_key_update(&key, false, 8040) == APP_KEY_UP);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: domain 主机测试替身/断言中的辅助函数 test_wraparound；具体数据流见下面的调用和返回分支。
 * EN: Helper test_wraparound in Host test fixtures and assertions for domain; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_key_init, assert, app_key_update, app_health_progress, app_health_check
 */
static void test_wraparound(void)
{
    app_key_state_t key;
    app_health_state_t health = {0};
    unsigned i;
    app_key_init(&key, false, UINT32_MAX - 30U);
    assert(app_key_update(&key, true, UINT32_MAX - 20U) == APP_KEY_NONE);
    assert(app_key_update(&key, true, 10U) == APP_KEY_DOWN);
    assert(app_key_update(&key, true, 1810U) == APP_KEY_LONG);
    for (i = 0; i < APP_HEALTH_TASK_COUNT; i++)
        app_health_progress(&health, i, UINT32_MAX - 20U);
    assert(app_health_check(&health, 10U, 31U));
    assert(!app_health_check(&health, 11U, 31U));
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: domain 主机测试替身/断言中的辅助函数 test_health_missing_and_stall；具体数据流见下面的调用和返回分支。
 * EN: Helper test_health_missing_and_stall in Host test fixtures and assertions for domain; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: assert, app_health_check, app_health_progress
 */
static void test_health_missing_and_stall(void)
{
    app_health_state_t health = {0};
    assert(!app_health_check(&health, 0, 100));
    app_health_progress(&health, 0, 0);
    app_health_progress(&health, 1, 0);
    assert(!app_health_check(&health, 0, 100));
    app_health_progress(&health, 2, 0);
    app_health_progress(&health, 3, 0);
    app_health_progress(&health, 4, 0);
    app_health_progress(&health, 5, 0);
    assert(app_health_check(&health, 100, 100));
    app_health_progress(&health, 0, 101);
    app_health_progress(&health, 1, 101);
    assert(!app_health_check(&health, 101, 100));
    app_health_progress(&health, 99, 101);
    assert(!app_health_check(&health, 101, 100));
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: domain 主机测试替身/断言：解码（test_battery_decode）。
 * EN: Host test fixtures and assertions for domain: decode (test_battery_decode).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: assert, app_battery_decode
 */
static void test_battery_decode(void)
{
    uint16_t mv = 123U, soc = 456U;
    const uint8_t full[4] = {0xD2, 0x00, 0x64, 0x00}; /* 4.2V,100% */
    const uint8_t bad[4] = {0, 0, 0, 0};
    const uint8_t excess[4] = {0xD2, 0x00, 0xFF, 0xFF};
    assert(app_battery_decode(full, &mv, &soc) && mv == 4200U && soc == 25600U);
    assert(!app_battery_decode(bad, &mv, &soc) && mv == 4200U && soc == 25600U);
    assert(app_battery_decode(excess, &mv, &soc) && soc == 25600U);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: domain 主机测试替身/断言中的辅助函数 test_orientation；具体数据流见下面的调用和返回分支。
 * EN: Helper test_orientation in Host test fixtures and assertions for domain; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: assert, app_orientation_step
 */
static void test_orientation(void)
{
    app_orientation_t s = {0};
    bool next = false;
    assert(!app_orientation_step(&s, 16000, 0, 0, true, false, false, 0, &next));
    assert(!app_orientation_step(&s, 16000, 0, 0, true, false, false, 799, &next));
    assert(app_orientation_step(&s, 16000, 0, 0, true, false, false, 800, &next) && next);
    assert(!app_orientation_step(&s, 0, 16000, 0, true, true, true, 900, &next));
    assert(!app_orientation_step(&s, 0, 0, 16000, true, false, true, 1000, &next));
    assert(!app_orientation_step(&s, 0, 16000, 0, false, false, true, 2000, &next));
    assert(!app_orientation_step(&s, 0, 16000, 0, true, false, true, 0xfffffff0, &next));
    assert(app_orientation_step(&s, 0, 16000, 0, true, false, true, 900, &next) && !next);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: domain 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for domain: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: test_orientation, test_battery_decode, app_charge_step, assert, test_key_click_and_bounce, test_key_boot_hold_and_long, test_wraparound, test_health_missing_and_stall, puts
 */
int main(void)
{
    test_orientation();
    test_battery_decode();
    {
        app_charge_state_t charge = {0};
        uint32_t t = UINT32_MAX - 1000U;
        unsigned i;
        for (i = 0; i < 8; i++, t += 100)
            app_charge_step(&charge, t, true, true, true, 4200, 25600);
        assert(charge.charging && !charge.full_estimate);
        for (i = 0; i < 610; i++, t += 100)
            app_charge_step(&charge, t, true, false, true, 4200, 25600);
        assert(!charge.charging && charge.full_estimate);
        app_charge_step(&charge, t, false, false, true, 4200, 25600);
        t += 100;
        assert(!charge.full_estimate && !charge.seen_charge);
        for (i = 0; i < 40; i++, t += 100)
            app_charge_step(&charge, t, true, (i % 2) != 0, true, 4200, 25600);
        assert(charge.fault_hint && !charge.full_estimate);
        app_charge_step(&charge, t + 6000, true, false, true, 4200, 25600);
        assert(!charge.fault_hint && !charge.full_estimate);
    }

    test_key_click_and_bounce();
    test_key_boot_hold_and_long();
    test_wraparound();
    test_health_missing_and_stall();
    puts("PASS: debounce, click, boot hold, long press, timer rollover, missing/stalled task");
    return 0;
}
