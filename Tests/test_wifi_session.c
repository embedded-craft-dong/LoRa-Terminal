/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_wifi_session.c
 * ZH: wifi_session 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for wifi_session.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_wifi_session.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: wifi_session 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for wifi_session: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: assert, app_wifi_session_remember, app_wifi_session_step, app_wifi_session_resume, app_wifi_session_forget, puts
 */
int main(void)
{
    app_wifi_session_t s = {0};
    unsigned i;
    uint32_t now;
    assert(!app_wifi_session_remember(&s, "x\nAT", "pw"));
    assert(app_wifi_session_remember(&s, "network", "secret"));
    assert(app_wifi_session_step(&s, APP_WIFI_ERROR, 999999, true) == APP_WIFI_RETRY_NONE &&
           !s.proven);
    app_wifi_session_step(&s, APP_WIFI_ONLINE, 0, true);
    assert(s.proven);
    now = UINT32_MAX - 1000U;
    assert(!app_wifi_session_step(&s, APP_WIFI_READY, now, true));
    assert(!app_wifi_session_step(&s, APP_WIFI_READY, now + 1999U, true));
    assert(app_wifi_session_step(&s, APP_WIFI_READY, now + 2000U, true) == APP_WIFI_RETRY_JOIN);
    assert(s.attempts == 1U);
    assert(!app_wifi_session_step(&s, APP_WIFI_JOIN, 20000, true));
    assert(!app_wifi_session_step(&s, APP_WIFI_ERROR, 21000, true));
    assert(!app_wifi_session_step(&s, APP_WIFI_ERROR, 31000, false));
    assert(app_wifi_session_step(&s, APP_WIFI_ERROR, 31000, true) == APP_WIFI_RETRY_RESET);
    assert(s.attempts == 2U);
    assert(!app_wifi_session_step(&s, APP_WIFI_BOOT, 32000, true));
    assert(!app_wifi_session_step(&s, APP_WIFI_SETUP, 33000, true));
    assert(app_wifi_session_step(&s, APP_WIFI_READY, 34000, true) == APP_WIFI_RETRY_JOIN &&
           s.attempts == 2U);
    assert(!app_wifi_session_step(&s, APP_WIFI_ERROR, 35000, true));
    assert(app_wifi_session_step(&s, APP_WIFI_ERROR, 65000, true) == APP_WIFI_RETRY_RESET);
    assert(!app_wifi_session_step(&s, APP_WIFI_ERROR, 70000, true));
    for (i = 0; i < 5U; ++i)
        assert(!app_wifi_session_step(&s, APP_WIFI_ERROR, 80000U + i * 60000U, true));
    app_wifi_session_resume(&s);
    assert(s.proven && !s.attempts);
    app_wifi_session_step(&s, APP_WIFI_READY, 0, true);
    assert(app_wifi_session_step(&s, APP_WIFI_READY, 2000, true) == APP_WIFI_RETRY_JOIN);
    app_wifi_session_step(&s, APP_WIFI_ONLINE, 2001, true);
    assert(!s.attempts);
    assert(app_wifi_session_remember(&s, "new", "wrong") && !s.proven);
    app_wifi_session_forget(&s);
    {
        const unsigned char *p = (const unsigned char *)&s;
        for (i = 0; i < sizeof(s); ++i)
            assert(!p[i]);
    }
    puts("PASS Wi-Fi session: success-gated RAM credentials, backoff/wrap, HTTP exclusion, "
         "three-attempt ceiling, reset/setup/join, wake and explicit-off cleanup");
    return 0;
}
