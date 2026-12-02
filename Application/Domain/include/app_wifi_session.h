/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/app_wifi_session.h
 * ZH: Wi-Fi重连会话。只缓存成功的连接参数，限制重试次数；显式关闭会忘记RAM凭据。
 * EN: Wi-Fi reconnection sessions.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_WIFI_SESSION_H
#define APP_WIFI_SESSION_H
#include "app_wifi.h"
typedef enum
{
    APP_WIFI_RETRY_NONE,
    APP_WIFI_RETRY_JOIN,
    APP_WIFI_RETRY_RESET
} app_wifi_retry_t;
typedef struct
{
    char ssid[33], password[65];
    uint32_t since_ms;
    unsigned attempts, phase;
    bool saved, proven, scheduled;
} app_wifi_session_t;
/* RAM-only credentials. A new manual profile must connect successfully before retries. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: Wi-Fi重连会话中的辅助函数 app_wifi_session_remember；具体数据流见下面的调用和返回分支。
 * EN: Helper app_wifi_session_remember in Wi-Fi reconnection sessions; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_wifi_session_remember(app_wifi_session_t *, const char *, const char *);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: Wi-Fi重连会话中的辅助函数 app_wifi_session_forget；具体数据流见下面的调用和返回分支。
 * EN: Helper app_wifi_session_forget in Wi-Fi reconnection sessions; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_wifi_session_forget(app_wifi_session_t *);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: Wi-Fi重连会话中的辅助函数 app_wifi_session_resume；具体数据流见下面的调用和返回分支。
 * EN: Helper app_wifi_session_resume in Wi-Fi reconnection sessions; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_wifi_session_resume(app_wifi_session_t *);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: Wi-Fi重连会话：推进一个状态机步骤（app_wifi_session_step）。
 * EN: Wi-Fi reconnection sessions: advance one state-machine step (app_wifi_session_step).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
app_wifi_retry_t app_wifi_session_step(app_wifi_session_t *, app_wifi_state_t, uint32_t, bool);
#endif
