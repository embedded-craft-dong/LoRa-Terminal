/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_boot_health.c
 * ZH: boot_health 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for boot_health.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include <assert.h>
#include <stdio.h>
#include "app_boot_health.h"
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: boot_health 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for boot_health: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: assert, app_boot_health_observe, puts
 */
int main(void)
{
    app_boot_health_t s = {0};
    assert(!app_boot_health_observe(&s, 0, true));
    assert(!app_boot_health_observe(&s, 29999, true));
    assert(!app_boot_health_observe(&s, 30000, false));
    assert(!app_boot_health_observe(&s, 31000, true));
    assert(!app_boot_health_observe(&s, 60999, true));
    assert(app_boot_health_observe(&s, 61000, true));
    assert(!app_boot_health_observe(&s, 99000, true));
    s = (app_boot_health_t){0};
    assert(!app_boot_health_observe(&s, 0xFFFFFF00U, true));
    assert(app_boot_health_observe(&s, 0xFFFFFF00U + 30000U, true));
    puts("PASS boot confirmation: uninterrupted healthy active window, reset on unhealthy/sleep, "
         "tick wrap, one attempt");
    return 0;
}
