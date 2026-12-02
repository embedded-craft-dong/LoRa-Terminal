/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_watchdog.c
 * ZH: watchdog 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for watchdog.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_platform.h"
#include "stm32f4xx.h"
#include <assert.h>
#include <stdio.h>
watchdog_registers mock_watchdog;
static uint32_t reason;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: watchdog 主机测试替身/断言中的辅助函数 app_platform_fault；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_fault in Host test fixtures and assertions for watchdog; see calls and return branches for its data flow.
 * 参数 / Parameters: uint32_t n
 * 返回类型 / Return type: void
 */
void app_platform_fault(uint32_t n)
{
    reason = n;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: watchdog 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for watchdog: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: app_platform_watchdog_boot, assert, app_platform_watchdog_start, app_platform_watchdog_refresh, puts
 */
int main(void)
{
    app_platform_watchdog_boot();
    assert(IWDG->RLR == 4095U && IWDG->PR == 6U && IWDG->KR == 0xAAAAU);
    app_platform_watchdog_start();
    assert(IWDG->RLR == 999U && IWDG->KR == 0xAAAAU);
    IWDG->KR = 0;
    app_platform_watchdog_refresh();
    assert(IWDG->KR == 0xAAAAU);
    IWDG->SR = 1;
    app_platform_watchdog_start();
    assert(reason == 0x1002U && IWDG->KR != 0xAAAAU);
    puts("PASS watchdog: startup/runtime budgets, refresh, bounded register-ready fault");
    return 0;
}
