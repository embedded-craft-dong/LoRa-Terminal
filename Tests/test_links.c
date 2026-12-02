/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_links.c
 * ZH: links 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for links.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_radio.h"
#include "app_wifi.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t sent[256];
static unsigned count;
static bool busy;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links 主机测试替身/断言：发送/提交（send）。
 * EN: Host test fixtures and assertions for links: send/submit (send).
 * 参数 / Parameters: void *ctx, const uint8_t *p, unsigned n
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert, memcpy
 */
static bool send(void *ctx, const uint8_t *p, unsigned n)
{
    (void)ctx;
    if (busy)
        return false;
    assert(n < sizeof(sent));
    memcpy(sent, p, n);
    sent[n] = 0;
    count = n;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links 主机测试替身/断言中的辅助函数 feed；具体数据流见下面的调用和返回分支。
 * EN: Helper feed in Host test fixtures and assertions for links; see calls and return branches for its data flow.
 * 参数 / Parameters: app_wifi_t *w, const char *line, uint32_t now
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_wifi_receive
 */
static void feed(app_wifi_t *w, const char *line, uint32_t now)
{
    while (*line)
        app_wifi_receive(w, (uint8_t)*line++, now);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: links 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for links: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: app_radio_init, assert, app_radio_message, app_radio_tick, memcpy, app_radio_receive, strcmp, app_wifi_power, app_wifi_tick, feed ...
 */
int main(void)
{
    app_radio_t a, b;
    app_wifi_t w;
    uint8_t packet[55];
    unsigned n, i;
    uint32_t now = 0;
    app_radio_init(&a);
    app_radio_init(&b);
    assert(app_radio_message(&a, (const uint8_t *)"hello", 5, 0));
    assert(!app_radio_message(&a, (const uint8_t *)"x", 1, 0));
    app_radio_tick(&a, 0, send, NULL);
    n = count;
    memcpy(packet, sent, n);
    for (i = 0; i < n; i++)
        app_radio_receive(&b, packet[i], 0);
    assert(b.received == 1 && !strcmp((char *)b.message, "hello"));
    for (i = 0; i < n; i++)
        app_radio_receive(&b, packet[i], 1);
    assert(b.received == 1);
    app_radio_tick(&b, 1, send, NULL);
    for (i = 0; i < count; i++)
        app_radio_receive(&a, sent[i], 1);
    assert(!a.waiting && a.acknowledged == 1);
    packet[6] ^= 1;
    for (i = 0; i < n; i++)
        app_radio_receive(&b, packet[i], 2);
    assert(b.crc_errors == 1 && b.received == 1);
    assert(app_radio_message(&a, (const uint8_t *)"retry", 5, UINT32_MAX - 50));
    for (i = 0; i < 5; i++)
        app_radio_tick(&a, UINT32_MAX - 50 + 2500U * i, send, NULL);
    assert(a.failed && !a.waiting);
    app_radio_receive(&b, 0xA5, 100);
    app_radio_receive(&b, 0x5A, 1200);
    assert(b.used == 0);
    app_wifi_power(&w, true, 0);
    app_wifi_tick(&w, 1500, send, NULL);
    assert(!strcmp((char *)sent, "AT\r\n"));
    for (i = 0; i < 7; i++)
    {
        feed(&w, "OK\r\n", 1600 + i);
        app_wifi_tick(&w, 1600 + i, send, NULL);
    }
    assert(w.state == APP_WIFI_READY);
    assert(!app_wifi_join(&w, "evil\nAT", "pw", 2000));
    assert(app_wifi_join(&w, "a,b", "pw\"", 2000));
    app_wifi_tick(&w, 2000, send, NULL);
    assert(strstr((char *)sent, "a\\,b"));
    feed(&w, "WIFI GOT IP\r\nOK\r\n", 2001);
    assert(w.state == APP_WIFI_ONLINE && w.command[0] == 0);
    app_wifi_tick(&w, 2002, send, NULL);
    assert(w.state == APP_WIFI_TIME_CONFIG && strstr((char *)sent, "CIPSNTPCFG"));
    feed(&w, "OK\r\n", 2003);
    app_wifi_tick(&w, 5003, send, NULL);
    assert(w.state == APP_WIFI_TIME_QUERY);
    feed(&w, "+CIPSNTPTIME:Mon Oct 05 23:14:09 2026\r\nOK\r\n", 5004);
    assert(w.state == APP_WIFI_ONLINE && w.time_valid && w.time_updated && w.time.year == 2026 &&
           w.time.weekday == 1);
    {
        app_datetime_t time;
        assert(app_datetime_parse_sntp("Tue Feb 29 12:00:00 2000", &time));
        assert(!app_datetime_parse_sntp("Tue Feb 29 12:00:00 2025", &time));
        assert(!app_datetime_parse_sntp("Tue Oct 05 24:00:00 2026", &time));
        assert(!app_datetime_parse_sntp("Tue Oct 05 12:00:00 2026 junk", &time));
    }
    feed(&w, "ready\r\n", 6000);
    assert(w.state == APP_WIFI_SETUP && !w.time_valid && !w.time_updated);
    w.state = APP_WIFI_ONLINE;
    feed(&w, "WIFI DISCONNECT\r\n", 2002);
    assert(w.state == APP_WIFI_READY);
    assert(app_wifi_join(&w, "ap", "pw", 3000));
    app_wifi_tick(&w, 3000, send, NULL);
    feed(&w, "FAIL\r\n", 3001);
    assert(w.state == APP_WIFI_ERROR && w.command[0] == 0);
    app_wifi_power(&w, true, UINT32_MAX - 1000U);
    now = 1000;
    busy = true;
    app_wifi_tick(&w, now, send, NULL);
    app_wifi_tick(&w, now + 4001, send, NULL);
    assert(w.state == APP_WIFI_ERROR);
    app_wifi_power(&w, false, 0);
    app_wifi_discontinuity(&w);
    assert(w.state == APP_WIFI_OFF);
    puts("PASS: LoRa ACK, duplicates, CRC, retry/wrap/timeout; ESP-AT setup, escaping, join, "
         "disconnect, timeout, secret cleanup");
    return 0;
}
