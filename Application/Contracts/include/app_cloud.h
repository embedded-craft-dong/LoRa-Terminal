/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_cloud.h
 * ZH: 云端问答、转写、天气和HTTPS作业。请求复制输入并串行执行；语音转写不会自动成为发送给AI的问题。
 * EN: Cloud questions, transcription, weather and HTTPS jobs.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_CLOUD_H
#define APP_CLOUD_H
#include <stdbool.h>
#include <stdint.h>
#include "app_preferences.h"
typedef enum
{
    APP_CLOUD_IDLE,
    APP_CLOUD_WAITING,
    APP_CLOUD_RUNNING,
    APP_CLOUD_DONE,
    APP_CLOUD_ERROR
} app_cloud_state_t;
typedef struct
{
    app_cloud_state_t state;
    uint32_t revision;
    bool transcript; /* DONE text is editable ASR output, never automatically sent. */
    char text[4096];
} app_cloud_snapshot_t;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业：启动/初始化（app_cloud_start）。
 * EN: Cloud questions, transcription, weather and HTTPS jobs: start/initialize (app_cloud_start).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_cloud_start(void);
/* 密钥与问题按值复制，仅保留到本次请求结束；不写日志、不自动存卡。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业中的辅助函数 app_cloud_transcribe；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_transcribe in Cloud questions, transcription, weather and HTTPS jobs; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_cloud_transcribe(const char *wav_path, const char *asr_key);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业中的辅助函数 app_cloud_question；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_question in Cloud questions, transcription, weather and HTTPS jobs; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_cloud_question(const char *question, const char *key);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业中的辅助函数 app_cloud_weather；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_weather in Cloud questions, transcription, weather and HTTPS jobs; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_cloud_weather(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业中的辅助函数 app_cloud_search_city；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_search_city in Cloud questions, transcription, weather and HTTPS jobs; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_cloud_search_city(const char *name);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业中的辅助函数 app_cloud_city_result；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_city_result in Cloud questions, transcription, weather and HTTPS jobs; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_cloud_city_result(unsigned index, app_city_t *out);
/* HTTPS URL to SD update.ltu; download completion is not installation approval. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业：读取（app_cloud_read_web）。
 * EN: Cloud questions, transcription, weather and HTTPS jobs: read (app_cloud_read_web).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_cloud_read_web(const char *https_url);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业中的辅助函数 app_cloud_download；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_download in Cloud questions, transcription, weather and HTTPS jobs; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_cloud_download(const char *url);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业中的辅助函数 app_cloud_weather_at；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_weather_at in Cloud questions, transcription, weather and HTTPS jobs; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_cloud_weather_at(const app_city_t *city);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业：读取（app_cloud_read）。
 * EN: Cloud questions, transcription, weather and HTTPS jobs: read (app_cloud_read).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_cloud_read(app_cloud_snapshot_t *view);
/* Atomic bounded copy; only a successful weather result, never AI/ASR text. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 只复制成功的天气结果并同时返回revision；不会把AI回复或转写当天气缓存。
 * EN: Atomically copy a completed weather result and its revision, excluding AI or ASR results.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_cloud_weather_copy(uint32_t *revision, char *out, unsigned capacity);
/* Revision-checked bounded copy of a completed result; no 4 KB stack snapshot.
 * revision=0 selects current result, subsequent chunks require the same revision. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业：复制（app_cloud_copy）。
 * EN: Cloud questions, transcription, weather and HTTPS jobs: copy (app_cloud_copy).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_cloud_copy(uint32_t *revision, unsigned offset, char *out, unsigned capacity,
                    unsigned *total, bool *transcript);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业：请求取消（app_cloud_cancel）。
 * EN: Cloud questions, transcription, weather and HTTPS jobs: request cancellation (app_cloud_cancel).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_cloud_cancel(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业：判断忙状态（app_cloud_busy）。
 * EN: Cloud questions, transcription, weather and HTTPS jobs: check busy state (app_cloud_busy).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_cloud_busy(void);
#endif
