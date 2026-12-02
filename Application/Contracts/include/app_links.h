/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_links.h
 * ZH: Wi-Fi和LoRa链路任务。串口解析、请求推进和重连由同一任务串行处理。
 * EN: Wi-Fi and LoRa link task.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_LINKS_H
#define APP_LINKS_H
#include <stdbool.h>
#include <stdint.h>
#include "app_wifi.h"
typedef struct
{
    app_wifi_state_t wifi_state;
    uint8_t wifi_retry_attempts;
    uint8_t radio_config, radio_config_error; /* E32状态码：6就绪，7失败；错误1 AUX/队列超时，2无响应，3读回不符。 */
    bool radio_waiting, radio_failed, esp_flashing;
    uint32_t radio_received, radio_acked, radio_crc_errors, radio_losses, wifi_losses, wifi_errors;
    char radio_message[49];
} app_links_snapshot_t;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: Wi-Fi和LoRa链路任务：启动/初始化（app_links_start）。
 * EN: Wi-Fi and LoRa link task: start/initialize (app_links_start).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_links_start(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: Wi-Fi和LoRa链路任务：发送/提交（app_links_send）。
 * EN: Wi-Fi and LoRa link task: send/submit (app_links_send).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_links_send(const char *message);
bool app_links_radio_retry(void);
/* Ten minutes EN held high, UART/AT/reconnect quiet; exits with Wi-Fi on/off. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: Wi-Fi和LoRa链路任务中的辅助函数 app_links_wifi_flash；具体数据流见下面的调用和返回分支。
 * EN: Helper app_links_wifi_flash in Wi-Fi and LoRa link task; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_links_wifi_flash(void);
/* Bounded asynchronous USB->ESP RPC. Only the links task touches UART/EN/BOOT. */
bool app_links_esp_submit(const char *command);
bool app_links_esp_reply(char *reply, unsigned capacity);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: Wi-Fi和LoRa链路任务中的辅助函数 app_links_wifi_power；具体数据流见下面的调用和返回分支。
 * EN: Helper app_links_wifi_power in Wi-Fi and LoRa link task; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_links_wifi_power(bool enabled);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: Wi-Fi和LoRa链路任务中的辅助函数 app_links_wifi_join；具体数据流见下面的调用和返回分支。
 * EN: Helper app_links_wifi_join in Wi-Fi and LoRa link task; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_links_wifi_join(const char *ssid, const char *password);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: Wi-Fi和LoRa链路任务：读取（app_links_read）。
 * EN: Wi-Fi and LoRa link task: read (app_links_read).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_links_read(app_links_snapshot_t *snapshot);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: Wi-Fi和LoRa链路任务：执行任务循环（app_links_task）。
 * EN: Wi-Fi and LoRa link task: run the task loop (app_links_task).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_links_task(void *argument);
#endif
