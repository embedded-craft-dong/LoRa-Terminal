/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/app_wifi.h
 * ZH: ESP-AT连接与校时状态机。命令响应可能跨多个DMA块；设置、连接、校时分阶段推进。
 * EN: ESP-AT connection and time state machine.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_WIFI_H
#define APP_WIFI_H
#include <stdbool.h>
#include <stdint.h>
#include "app_datetime.h"
typedef enum
{
    APP_WIFI_OFF,
    APP_WIFI_BOOT,
    APP_WIFI_SETUP,
    APP_WIFI_READY,
    APP_WIFI_JOIN,
    APP_WIFI_ONLINE,
    APP_WIFI_ERROR,
    APP_WIFI_TIME_CONFIG,
    APP_WIFI_TIME_QUERY,
    APP_WIFI_STATE_COUNT
} app_wifi_state_t;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT连接与校时状态机中的辅助函数 bool；具体数据流见下面的调用和返回分支。
 * EN: Helper bool in ESP-AT connection and time state machine; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
typedef bool (*app_wifi_send_fn)(void *, const uint8_t *, unsigned);
typedef struct
{
    app_wifi_state_t state;
    uint32_t entered_ms, errors, time_attempt_ms;
    app_datetime_t time;
    bool time_updated, time_valid;
    unsigned stage, used;
    bool sent;
    char line[256], command[224];
} app_wifi_t;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT连接与校时状态机中的辅助函数 app_wifi_power；具体数据流见下面的调用和返回分支。
 * EN: Helper app_wifi_power in ESP-AT connection and time state machine; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_wifi_power(app_wifi_t *wifi, bool on, uint32_t now_ms);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT连接与校时状态机中的辅助函数 app_wifi_join；具体数据流见下面的调用和返回分支。
 * EN: Helper app_wifi_join in ESP-AT connection and time state machine; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_wifi_join(app_wifi_t *wifi, const char *ssid, const char *password, uint32_t now_ms);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT连接与校时状态机：接收（app_wifi_receive）。
 * EN: ESP-AT connection and time state machine: receive (app_wifi_receive).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_wifi_receive(app_wifi_t *wifi, uint8_t byte, uint32_t now_ms);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT连接与校时状态机中的辅助函数 app_wifi_tick；具体数据流见下面的调用和返回分支。
 * EN: Helper app_wifi_tick in ESP-AT connection and time state machine; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_wifi_tick(app_wifi_t *wifi, uint32_t now_ms, app_wifi_send_fn send, void *context);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT连接与校时状态机中的辅助函数 app_wifi_discontinuity；具体数据流见下面的调用和返回分支。
 * EN: Helper app_wifi_discontinuity in ESP-AT connection and time state machine; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_wifi_discontinuity(app_wifi_t *wifi);
#endif
