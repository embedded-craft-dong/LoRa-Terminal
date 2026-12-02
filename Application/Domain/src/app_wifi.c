/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/app_wifi.c
 * ZH: ESP-AT连接与校时状态机。命令响应可能跨多个DMA块；设置、连接、校时分阶段推进。
 * EN: ESP-AT connection and time state machine.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_wifi.h"
#include <string.h>
#include <stdio.h>
static const char *const s_setup[] = {
    "AT\r\n",          "ATE0\r\n",          "AT+SYSSTORE=0\r\n",   "AT+CWMODE=1\r\n",
    "AT+CIPMUX=0\r\n", "AT+CIPDINFO=0\r\n", "AT+CIPRECVTYPE=1\r\n"};
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT连接与校时状态机中的辅助函数 transition；具体数据流见下面的调用和返回分支。
 * EN: Helper transition in ESP-AT connection and time state machine; see calls and return branches for its data flow.
 * 参数 / Parameters: app_wifi_t *w, app_wifi_state_t state, uint32_t now
 * 返回类型 / Return type: void
 */
static void transition(app_wifi_t *w, app_wifi_state_t state, uint32_t now)
{
    w->state = state;
    w->entered_ms = now;
    w->sent = false;
    w->used = 0U;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT连接与校时状态机中的辅助函数 fail；具体数据流见下面的调用和返回分支。
 * EN: Helper fail in ESP-AT connection and time state machine; see calls and return branches for its data flow.
 * 参数 / Parameters: app_wifi_t *w
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memset
 */
static void fail(app_wifi_t *w)
{
    ++w->errors;
    w->state = APP_WIFI_ERROR;
    w->used = 0U;
    w->sent = false;
    memset(w->command, 0, sizeof(w->command));
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT连接与校时状态机中的辅助函数 app_wifi_power；具体数据流见下面的调用和返回分支。
 * EN: Helper app_wifi_power in ESP-AT connection and time state machine; see calls and return branches for its data flow.
 * 参数 / Parameters: app_wifi_t *w, bool on, uint32_t now
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memset, transition
 */
void app_wifi_power(app_wifi_t *w, bool on, uint32_t now)
{
    memset(w, 0, sizeof(*w));
    transition(w, on ? APP_WIFI_BOOT : APP_WIFI_OFF, now);
    w->time_attempt_ms = now - 300000U;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT连接与校时状态机中的辅助函数 escape；具体数据流见下面的调用和返回分支。
 * EN: Helper escape in ESP-AT connection and time state machine; see calls and return branches for its data flow.
 * 参数 / Parameters: char *out, unsigned capacity, const char *in, unsigned max
 * 返回类型 / Return type: bool
 */
static bool escape(char *out, unsigned capacity, const char *in, unsigned max)
{
    unsigned n = 0U, i;
    if (!in)
        return false;
    for (i = 0U; i <= max; ++i)
    {
        unsigned char c = (unsigned char)in[i];
        if (!c)
        {
            out[n] = 0;
            return true;
        }
        if (i == max || c < 32U || c == 127U)
            return false;
        if (c == '"' || c == '\\' || c == ',')
        {
            if (n + 1U >= capacity)
                return false;
            out[n++] = '\\';
        }
        if (n + 1U >= capacity)
            return false;
        out[n++] = (char)c;
    }
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT连接与校时状态机中的辅助函数 app_wifi_join；具体数据流见下面的调用和返回分支。
 * EN: Helper app_wifi_join in ESP-AT connection and time state machine; see calls and return branches for its data flow.
 * 参数 / Parameters: app_wifi_t *w, const char *ssid, const char *password, uint32_t now
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: escape, snprintf, memset, transition
 */
bool app_wifi_join(app_wifi_t *w, const char *ssid, const char *password, uint32_t now)
{
    char a[65], b[129];
    if ((w->state != APP_WIFI_READY && w->state != APP_WIFI_ONLINE) || !ssid || !ssid[0] ||
        !escape(a, sizeof(a), ssid, 32U) || !escape(b, sizeof(b), password, 64U))
        return false;
    (void)snprintf(w->command, sizeof(w->command), "AT+CWJAP=\"%s\",\"%s\"\r\n", a, b);
    memset(b, 0, sizeof(b));
    transition(w, APP_WIFI_JOIN, now);
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT连接与校时状态机中的辅助函数 app_wifi_discontinuity；具体数据流见下面的调用和返回分支。
 * EN: Helper app_wifi_discontinuity in ESP-AT connection and time state machine; see calls and return branches for its data flow.
 * 参数 / Parameters: app_wifi_t *w
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: fail
 */
void app_wifi_discontinuity(app_wifi_t *w)
{
    if (w->state != APP_WIFI_OFF)
        fail(w);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT连接与校时状态机：接收（app_wifi_receive）。
 * EN: ESP-AT connection and time state machine: receive (app_wifi_receive).
 * 参数 / Parameters: app_wifi_t *w, uint8_t b, uint32_t now
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: fail, strcmp, transition, memset, strncmp, app_datetime_parse_sntp
 */
void app_wifi_receive(app_wifi_t *w, uint8_t b, uint32_t now)
{
    if (w->state == APP_WIFI_OFF)
        return;
    if (b == '\r')
        return;
    if (b != '\n')
    {
        if (w->used + 1U >= sizeof(w->line))
        {
            fail(w);
            return;
        }
        w->line[w->used++] = (char)b;
        return;
    }
    w->line[w->used] = 0;
    w->used = 0U;
    if (!strcmp(w->line, "WIFI DISCONNECT"))
    {
        if (w->state == APP_WIFI_ONLINE || w->state == APP_WIFI_TIME_CONFIG ||
            w->state == APP_WIFI_TIME_QUERY)
            transition(w, APP_WIFI_READY, now);
    }
    else if (!strcmp(w->line, "ready"))
    {
        w->time_valid = w->time_updated = false;
        w->time_attempt_ms = now - 300000U;
        w->stage = 0U;
        memset(w->command, 0, sizeof(w->command));
        transition(w, APP_WIFI_SETUP, now);
    }
    else if (w->state == APP_WIFI_TIME_QUERY && !strncmp(w->line, "+CIPSNTPTIME:", 13U))
    {
        if (app_datetime_parse_sntp(w->line + 13U, &w->time))
        {
            w->time_updated = true;
            w->time_valid = true;
        }
    }
    else if ((!strcmp(w->line, "ERROR") || !strcmp(w->line, "FAIL")) && w->sent)
    {
        if (w->state == APP_WIFI_TIME_CONFIG || w->state == APP_WIFI_TIME_QUERY)
        {
            ++w->errors;
            transition(w, APP_WIFI_ONLINE, now);
        }
        else
            fail(w);
    }
    else if (!strcmp(w->line, "OK") && w->sent)
    {
        if (w->state == APP_WIFI_TIME_CONFIG)
            transition(w, APP_WIFI_TIME_QUERY, now);
        else if (w->state == APP_WIFI_TIME_QUERY)
        {
            if (!w->time_valid)
                w->time_attempt_ms = now - 290000U;
            transition(w, APP_WIFI_ONLINE, now);
        }
        else if (w->state == APP_WIFI_SETUP)
        {
            ++w->stage;
            transition(w,
                       w->stage == sizeof(s_setup) / sizeof(s_setup[0]) ? APP_WIFI_READY
                                                                        : APP_WIFI_SETUP,
                       now);
        }
        else if (w->state == APP_WIFI_JOIN)
        {
            memset(w->command, 0, sizeof(w->command));
            transition(w, APP_WIFI_ONLINE, now);
        }
    }
    /* 模块可能启用回显，命令包含凭据，任何完整行均不进入公开状态/日志。 */
    memset(w->line, 0, sizeof(w->line));
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT连接与校时状态机中的辅助函数 app_wifi_tick；具体数据流见下面的调用和返回分支。
 * EN: Helper app_wifi_tick in ESP-AT connection and time state machine; see calls and return branches for its data flow.
 * 参数 / Parameters: app_wifi_t *w, uint32_t now, app_wifi_send_fn send, void *context
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: transition, fail, send, strlen
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
void app_wifi_tick(app_wifi_t *w, uint32_t now, app_wifi_send_fn send, void *context)
{
    const char *command;
    if (w->state == APP_WIFI_BOOT && (uint32_t)(now - w->entered_ms) >= 1500U)
    {
        w->stage = 0U;
        transition(w, APP_WIFI_SETUP, now);
    }
    if (w->state == APP_WIFI_ONLINE && (uint32_t)(now - w->time_attempt_ms) >= 300000U)
    {
        w->time_attempt_ms = now;
        transition(w, APP_WIFI_TIME_CONFIG, now);
    }
    if (w->state != APP_WIFI_SETUP && w->state != APP_WIFI_JOIN &&
        w->state != APP_WIFI_TIME_CONFIG && w->state != APP_WIFI_TIME_QUERY)
        return;
    if ((uint32_t)(now - w->entered_ms) > (w->state == APP_WIFI_JOIN         ? 25000U
                                           : w->state == APP_WIFI_TIME_QUERY ? 8000U
                                                                             : 4000U))
    {
        if (w->state == APP_WIFI_TIME_CONFIG || w->state == APP_WIFI_TIME_QUERY)
        {
            ++w->errors;
            transition(w, APP_WIFI_ONLINE, now);
        }
        else
            fail(w);
        return;
    }
    command = w->state == APP_WIFI_SETUP ? s_setup[w->stage] : w->command;
    if (w->state == APP_WIFI_TIME_CONFIG)
        command = "AT+CIPSNTPCFG=1,8,\"ntp.aliyun.com\",\"ntp.tencent.com\"\r\n";
    else if (w->state == APP_WIFI_TIME_QUERY)
        command = "AT+CIPSNTPTIME?\r\n";
    if (w->state == APP_WIFI_TIME_QUERY && (uint32_t)(now - w->entered_ms) < 3000U)
        return;
    if (!w->sent && send(context, (const uint8_t *)command, (unsigned)strlen(command)))
        w->sent = true;
}
