/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_http_at.c
 * ZH: http_at 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for http_at.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_http_at.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static char sent[1600];
static bool available = true;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: http_at 主机测试替身/断言：发送/提交（send）。
 * EN: Host test fixtures and assertions for http_at: send/submit (send).
 * 参数 / Parameters: void *ctx, const uint8_t *p, unsigned n
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert, memcpy
 */
static bool send(void *ctx, const uint8_t *p, unsigned n)
{
    (void)ctx;
    if (!available)
        return false;
    assert(n < sizeof(sent));
    memcpy(sent, p, n);
    sent[n] = 0;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: http_at 主机测试替身/断言中的辅助函数 feed；具体数据流见下面的调用和返回分支。
 * EN: Helper feed in Host test fixtures and assertions for http_at; see calls and return branches for its data flow.
 * 参数 / Parameters: app_http_at_t *h, const char *p, uint32_t now
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_http_receive
 */
static void feed(app_http_at_t *h, const char *p, uint32_t now)
{
    while (*p)
        app_http_receive(h, (uint8_t)*p++, now);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: http_at 主机测试替身/断言中的辅助函数 streamed_file；具体数据流见下面的调用和返回分支。
 * EN: Helper streamed_file in Host test fixtures and assertions for http_at; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: sprintf, assert, app_http_begin_stream, snprintf, feed, app_http_receive, app_http_tick, app_http_take_body
 */
static void streamed_file(void)
{
    app_http_at_t h;
    uint8_t response[17000], block[512];
    char prefix[48];
    unsigned head, n, offset = 0, total = 0, i, now = 1;
    head = (unsigned)sprintf((char *)response, "HTTP/1.1 200 OK\r\nContent-Length: 16384\r\n\r\n");
    for (i = 0; i < 16384; i++)
        response[head + i] = (uint8_t)i;
    assert(app_http_begin_stream(&h, "example.com", "/firmware.ltu", 20000U, 0));
    available = true;
    while (offset < head + 16384)
    {
        h.state = APP_HTTP_PULL;
        h.sent = true;
        n = head + 16384 - offset;
        if (n > 512)
            n = 512;
        snprintf(prefix, sizeof(prefix), "+CIPRECVDATA:%u,", n);
        feed(&h, prefix, now);
        for (i = 0; i < n; i++)
            app_http_receive(&h, response[offset + i], now);
        feed(&h, "\r\nOK\r\n", now);
        if (!h.parser.done)
        {
            assert(h.state == APP_HTTP_RECEIVE);
            app_http_tick(&h, now + 100, send, NULL);
            assert(h.state == APP_HTTP_RECEIVE);
        }
        assert(h.body_bytes && !app_http_take_body(&h, block, h.body_bytes - 1));
        n = app_http_take_body(&h, block, sizeof(block));
        assert(n);
        for (i = 0; i < n; i++)
            assert(block[i] == (uint8_t)(total + i));
        total += n;
        offset += (head + 16384 - offset > 512) ? 512 : head + 16384 - offset;
        now += 200;
    }
    assert(total == 16384 && h.success && !h.error);
    app_http_tick(&h, now, send, NULL);
    feed(&h, "OK\r\n", now + 1);
    assert(h.state == APP_HTTP_DONE);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: http_at 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for http_at: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: assert, app_http_begin, app_http_tick, strstr, feed, snprintf, strlen, strcmp, streamed_file, puts
 */
int main(void)
{
    app_http_at_t h;
    unsigned i;
    char prefix[64];
    const char *response = "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhello";
    assert(!app_http_begin(&h, "bad\"host", "/", NULL, NULL, 0));
    assert(app_http_begin(&h, "example.com", "/", NULL, NULL, 0));
    app_http_tick(&h, 0, send, NULL);
    assert(strstr(sent, "CIPSSLCCONF=2"));
    for (i = 0; i < 4; i++)
    {
        feed(&h, "OK\r\n", i + 1);
        app_http_tick(&h, i + 1, send, NULL);
    }
    assert(h.state == APP_HTTP_SIZE);
    feed(&h, ">", 10);
    app_http_tick(&h, 10, send, NULL);
    assert(strstr(sent, "GET / HTTP/1.1"));
    feed(&h, "SEND OK\r\n", 11);
    app_http_tick(&h, 62, send, NULL);
    assert(h.state == APP_HTTP_PULL);
    snprintf(prefix, sizeof(prefix), "+CIPRECVDATA:%u,", (unsigned)strlen(response));
    feed(&h, prefix, 63);
    feed(&h, response, 63);
    feed(&h, "\r\nOK\r\n", 63);
    assert(h.state == APP_HTTP_CLOSE && h.success);
    app_http_tick(&h, 64, send, NULL);
    feed(&h, "OK\r\n", 65);
    app_http_tick(&h, 65, send, NULL);
    assert(h.state == APP_HTTP_DONE && !strcmp(h.body, "hello") && h.request[0] == 0);
    assert(app_http_begin(&h, "example.com", "/", "{}", "secret", 0));
    app_http_tick(&h, 0, send, NULL);
    feed(&h, "ERROR\r\n", 1);
    assert(h.error && !h.success && h.state == APP_HTTP_CLOSE);
    app_http_tick(&h, 3002, send, NULL);
    app_http_tick(&h, 3003, send, NULL);
    assert(h.state == APP_HTTP_DONE && h.request[0] == 0);
    assert(app_http_begin(&h, "example.com", "/", NULL, NULL, UINT32_MAX - 5));
    available = false;
    app_http_tick(&h, 90001, send, NULL);
    assert(h.error);
    app_http_tick(&h, 94002, send, NULL);
    assert(h.state == APP_HTTP_DONE);
    assert(app_http_begin(&h, "example.com", "/", NULL, NULL, 0));
    h.state = APP_HTTP_PULL;
    feed(&h, "+CIPRECVDATA:999,", 1);
    assert(h.error);
    assert(app_http_begin(&h, "example.com", "/", NULL, NULL, 0));
    feed(&h, "WIFI DISCONNECT\r\n", 1);
    assert(h.transport_lost && !h.module_restarted && h.error);
    assert(app_http_begin(&h, "example.com", "/", NULL, NULL, 0));
    feed(&h, "ready\r\n", 1);
    assert(h.transport_lost && h.module_restarted);
    assert(app_http_begin(&h, "example.com", "/", NULL, NULL, 0));
    h.state = APP_HTTP_PULL;
    response = "HTTP/1.1 200 OK\r\nContent-Length: 17\r\n\r\nWIFI DISCONNECT\r\n";
    snprintf(prefix, sizeof(prefix), "+CIPRECVDATA:%u,", (unsigned)strlen(response));
    feed(&h, prefix, 2);
    feed(&h, response, 2);
    assert(!h.transport_lost && !h.error && h.success);
    streamed_file();
    puts("PASS: HTTPS streaming 16KiB binary/backpressure, verified TLS commands, fragmented "
         "passive RX, body completion, credential "
         "cleanup, TLS failure, oversized block and timeout/wrap");
    return 0;
}
