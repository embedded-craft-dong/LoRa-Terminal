/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/app_wifi_session.c
 * ZH: Wi-Fi重连会话。只缓存成功的连接参数，限制重试次数；显式关闭会忘记RAM凭据。
 * EN: Wi-Fi reconnection sessions.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_wifi_session.h"
#include <string.h>
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: Wi-Fi重连会话中的辅助函数 app_wifi_session_forget；具体数据流见下面的调用和返回分支。
 * EN: Helper app_wifi_session_forget in Wi-Fi reconnection sessions; see calls and return branches for its data flow.
 * 参数 / Parameters: app_wifi_session_t *s
 * 返回类型 / Return type: void
 */
void app_wifi_session_forget(app_wifi_session_t *s)
{
    volatile unsigned char *p = (volatile unsigned char *)s;
    unsigned n = sizeof(*s);
    while (n--)
        *p++ = 0;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: Wi-Fi重连会话中的辅助函数 size；具体数据流见下面的调用和返回分支。
 * EN: Helper size in Wi-Fi reconnection sessions; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *p, unsigned cap
 * 返回类型 / Return type: unsigned
 */
static unsigned size(const char *p, unsigned cap)
{
    unsigned n = 0;
    if (!p)
        return cap;
    while (n < cap && p[n])
    {
        if ((unsigned char)p[n] < 32U || (unsigned char)p[n] == 127U)
            return cap;
        ++n;
    }
    return n;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: Wi-Fi重连会话中的辅助函数 app_wifi_session_remember；具体数据流见下面的调用和返回分支。
 * EN: Helper app_wifi_session_remember in Wi-Fi reconnection sessions; see calls and return branches for its data flow.
 * 参数 / Parameters: app_wifi_session_t *s, const char *ssid, const char *password
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: size, app_wifi_session_forget, memcpy
 */
bool app_wifi_session_remember(app_wifi_session_t *s, const char *ssid, const char *password)
{
    unsigned a = size(ssid, sizeof(s->ssid)), b = size(password, sizeof(s->password));
    if (!a || a >= sizeof(s->ssid) || b >= sizeof(s->password))
        return false;
    app_wifi_session_forget(s);
    memcpy(s->ssid, ssid, a + 1U);
    memcpy(s->password, password, b + 1U);
    s->saved = true;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: Wi-Fi重连会话中的辅助函数 app_wifi_session_resume；具体数据流见下面的调用和返回分支。
 * EN: Helper app_wifi_session_resume in Wi-Fi reconnection sessions; see calls and return branches for its data flow.
 * 参数 / Parameters: app_wifi_session_t *s
 * 返回类型 / Return type: void
 */
void app_wifi_session_resume(app_wifi_session_t *s)
{
    s->attempts = 0;
    s->phase = 0;
    s->scheduled = false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: Wi-Fi重连会话：推进一个状态机步骤（app_wifi_session_step）。
 * EN: Wi-Fi reconnection sessions: advance one state-machine step (app_wifi_session_step).
 * 参数 / Parameters: app_wifi_session_t *s, app_wifi_state_t state, uint32_t now, bool allow
 * 返回类型 / Return type: app_wifi_retry_t
 * 阅读下游调用 / Follow calls: app_wifi_session_resume
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
app_wifi_retry_t app_wifi_session_step(app_wifi_session_t *s, app_wifi_state_t state, uint32_t now,
                                       bool allow)
{
    static const uint32_t delays[] = {2000U, 10000U, 30000U};
    if (!s->saved)
        return APP_WIFI_RETRY_NONE;
    if (state == APP_WIFI_ONLINE || state == APP_WIFI_TIME_CONFIG || state == APP_WIFI_TIME_QUERY)
    {
        s->proven = true;
        app_wifi_session_resume(s);
        return APP_WIFI_RETRY_NONE;
    }
    if (!s->proven || state == APP_WIFI_OFF || !allow)
        return APP_WIFI_RETRY_NONE;
    if (s->phase == 1U)
    { /* Hardware reset issued, wait for complete AT configuration. */
        if (state == APP_WIFI_READY)
        {
            s->phase = 2U;
            return APP_WIFI_RETRY_JOIN;
        }
        if (state != APP_WIFI_ERROR)
            return APP_WIFI_RETRY_NONE;
        s->phase = 0;
        s->scheduled = false;
    }
    if (s->phase == 2U)
    {
        if (state == APP_WIFI_JOIN)
            return APP_WIFI_RETRY_NONE;
        if (state != APP_WIFI_READY && state != APP_WIFI_ERROR)
            return APP_WIFI_RETRY_NONE;
        s->phase = 0;
        s->scheduled = false;
    }
    if (state != APP_WIFI_READY && state != APP_WIFI_ERROR)
        return APP_WIFI_RETRY_NONE;
    if (s->attempts >= 3U)
        return APP_WIFI_RETRY_NONE;
    if (!s->scheduled)
    {
        s->since_ms = now;
        s->scheduled = true;
        return APP_WIFI_RETRY_NONE;
    }
    if ((uint32_t)(now - s->since_ms) < delays[s->attempts])
        return APP_WIFI_RETRY_NONE;
    ++s->attempts;
    s->scheduled = false;
    s->phase = state == APP_WIFI_ERROR ? 1U : 2U;
    return state == APP_WIFI_ERROR ? APP_WIFI_RETRY_RESET : APP_WIFI_RETRY_JOIN;
}
