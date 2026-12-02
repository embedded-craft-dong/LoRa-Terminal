/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_cloud_internal.h
 * ZH: 云端问答、转写、天气和HTTPS作业。请求复制输入并串行执行；语音转写不会自动成为发送给AI的问题。
 * EN: Cloud questions, transcription, weather and HTTPS jobs.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_CLOUD_INTERNAL_H
#define APP_CLOUD_INTERNAL_H
#include "app_http_at.h"
/* link任务独占网络状态机，UI只能使用app_cloud.h。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业中的辅助函数 app_cloud_active；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_active in Cloud questions, transcription, weather and HTTPS jobs; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_cloud_active(void);
/* Link owner consumes notifications before advancing/completing HTTP. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业：响应事件（app_cloud_transport_event）。
 * EN: Cloud questions, transcription, weather and HTTPS jobs: handle an event (app_cloud_transport_event).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
unsigned app_cloud_transport_event(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业：接收（app_cloud_receive）。
 * EN: Cloud questions, transcription, weather and HTTPS jobs: receive (app_cloud_receive).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_cloud_receive(uint8_t byte, uint32_t now_ms);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业：推进一个状态机步骤（app_cloud_step）。
 * EN: Cloud questions, transcription, weather and HTTPS jobs: advance one state-machine step (app_cloud_step).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_cloud_step(bool online, bool time_valid, uint32_t now_ms, app_http_send_fn send);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业中的辅助函数 app_cloud_transport_lost；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_transport_lost in Cloud questions, transcription, weather and HTTPS jobs; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_cloud_transport_lost(void);
#endif
