/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_cloud_service.c
 * ZH: 云端问答、转写、天气和HTTPS作业。请求复制输入并串行执行；语音转写不会自动成为发送给AI的问题。
 * EN: Cloud questions, transcription, weather and HTTPS jobs.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_cloud.h"
#include "app_cloud_internal.h"
#include "mini_json.h"
#include "cmsis_os2.h"
#include "app_update.h"
#include "update_format.h"
#include "app_upload_source.h"
#include "app_audio.h"
#include "app_web_text.h"
#include "app_weather.h"
#include <string.h>
#include <stdio.h>
static osMutexId_t s_lock;
static app_cloud_snapshot_t s_view;
static app_http_at_t s_http;
static bool s_pending, s_cancel, s_active, s_wait_started;
static unsigned s_kind;
static char s_question[449], s_key[129];
static bool s_sink_owned, s_download_finishing;
static uint32_t s_wait_ms;
static bool s_upload_owned;
static app_city_t s_city, s_city_results[5];
static unsigned s_city_count;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业中的辅助函数 length；具体数据流见下面的调用和返回分支。
 * EN: Helper length in Cloud questions, transcription, weather and HTTPS jobs; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *p, unsigned limit
 * 返回类型 / Return type: unsigned
 */
static unsigned length(const char *p, unsigned limit)
{
    unsigned n = 0U;
    if (!p)
        return limit;
    while (n < limit && p[n])
        ++n;
    return n;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业：启动/初始化（app_cloud_start）。
 * EN: Cloud questions, transcription, weather and HTTPS jobs: start/initialize (app_cloud_start).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexNew
 */
bool app_cloud_start(void)
{
    const osMutexAttr_t attr = {.name = "cloud_request", .attr_bits = osMutexPrioInherit};
    if (s_lock)
        return false;
    s_lock = osMutexNew(&attr);
    return s_lock != NULL;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业中的辅助函数 enqueue；具体数据流见下面的调用和返回分支。
 * EN: Helper enqueue in Cloud questions, transcription, weather and HTTPS jobs; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned kind, const char *question, const char *key, const app_city_t *city
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: length, osMutexAcquire, memcpy, strcpy, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
static bool enqueue(unsigned kind, const char *question, const char *key, const app_city_t *city)
{
    unsigned n = length(question, sizeof(s_question)), k = length(key, sizeof(s_key));
    bool accepted = false;
    if (n >= sizeof(s_question) || k >= sizeof(s_key) || (kind == 1U && (!n || n > 256U || !k)) ||
        !s_lock || osMutexAcquire(s_lock, 0U) != osOK)
        return false;
    if (s_view.state != APP_CLOUD_WAITING && s_view.state != APP_CLOUD_RUNNING && !s_upload_owned)
    {
        memcpy(s_question, question, n + 1U);
        memcpy(s_key, key, k + 1U);
        s_kind = kind;
        s_view.transcript = kind == 4U;
        if (city)
            s_city = *city;
        s_pending = true;
        s_cancel = false;
        s_wait_started = false;
        s_view.state = APP_CLOUD_WAITING;
        ++s_view.revision;
        strcpy(s_view.text, "Waiting for Wi-Fi and time synchronization");
        accepted = true;
    }
    osMutexRelease(s_lock);
    return accepted;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业中的辅助函数 app_cloud_question；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_question in Cloud questions, transcription, weather and HTTPS jobs; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *question, const char *key
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: enqueue
 */
bool app_cloud_question(const char *question, const char *key)
{
    return enqueue(1U, question, key, NULL);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业中的辅助函数 app_cloud_transcribe；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_transcribe in Cloud questions, transcription, weather and HTTPS jobs; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *path, const char *key
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: length, app_audio_read, enqueue
 */
bool app_cloud_transcribe(const char *path, const char *key)
{
    app_audio_snapshot_t audio;
    if (!path || !*path || length(path, 32U) >= 32U || !key || !*key || !app_audio_read(&audio) ||
        (audio.state != APP_AUDIO_IDLE && audio.state != APP_AUDIO_ERROR))
        return false;
    return enqueue(4U, path, key, NULL);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业：读取（app_cloud_read_web）。
 * EN: Cloud questions, transcription, weather and HTTPS jobs: read (app_cloud_read_web).
 * 参数 / Parameters: const char *url
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: strncmp, enqueue
 */
bool app_cloud_read_web(const char *url)
{
    if (!url || strncmp(url, "https://", 8U))
        return false;
    return enqueue(5U, url, "", NULL);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业中的辅助函数 app_cloud_download；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_download in Cloud questions, transcription, weather and HTTPS jobs; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *url
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: strncmp, enqueue
 */
bool app_cloud_download(const char *url)
{
    if (!url || strncmp(url, "https://", 8U))
        return false;
    return enqueue(3U, url, "", NULL);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业中的辅助函数 app_cloud_search_city；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_search_city in Cloud questions, transcription, weather and HTTPS jobs; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *name
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: strlen, enqueue
 */
bool app_cloud_search_city(const char *name)
{
    if (!name || !*name || strlen(name) > 31)
        return false;
    return enqueue(6U, name, "", NULL);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业中的辅助函数 app_cloud_city_result；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_city_result in Cloud questions, transcription, weather and HTTPS jobs; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned index, app_city_t *out
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_cloud_city_result(unsigned index, app_city_t *out)
{
    bool ok = false;
    if (!out || !s_lock || osMutexAcquire(s_lock, 0U) != osOK)
        return false;
    if (s_kind == 6U && s_view.state == APP_CLOUD_DONE && index < s_city_count)
    {
        *out = s_city_results[index];
        ok = true;
    }
    osMutexRelease(s_lock);
    return ok;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业中的辅助函数 app_cloud_weather；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_weather in Cloud questions, transcription, weather and HTTPS jobs; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_preferences_defaults, app_cloud_weather_at
 */
bool app_cloud_weather(void)
{
    app_preferences_t defaults;
    app_preferences_defaults(&defaults);
    return app_cloud_weather_at(&defaults.cities[0]);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业中的辅助函数 app_cloud_weather_at；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_weather_at in Cloud questions, transcription, weather and HTTPS jobs; see calls and return branches for its data flow.
 * 参数 / Parameters: const app_city_t *city
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_preferences_defaults, app_preferences_valid, enqueue
 */
bool app_cloud_weather_at(const app_city_t *city)
{
    app_preferences_t check;
    if (!city)
        return false;
    app_preferences_defaults(&check);
    check.cities[0] = *city;
    if (!app_preferences_valid(&check))
        return false;
    return enqueue(2U, "", "", city);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 只复制成功的天气结果并同时返回revision；不会把AI回复或转写当天气缓存。
 * EN: Atomically copy a completed weather result and its revision, excluding AI or ASR results.
 * 参数 / Parameters: uint32_t *revision, char *out, unsigned capacity
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexAcquire, strlen, memcpy, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_cloud_weather_copy(uint32_t *revision, char *out, unsigned capacity)
{
    bool ok = false;
    unsigned n;
    if (!revision || !out || !capacity || !s_lock || osMutexAcquire(s_lock, 0U) != osOK)
        return false;
    n = (unsigned)strlen(s_view.text);
    if (s_kind == 2U && s_view.state == APP_CLOUD_DONE && n < capacity)
    {
        memcpy(out, s_view.text, n + 1);
        *revision = s_view.revision;
        ok = true;
    }
    osMutexRelease(s_lock);
    return ok;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业：读取（app_cloud_read）。
 * EN: Cloud questions, transcription, weather and HTTPS jobs: read (app_cloud_read).
 * 参数 / Parameters: app_cloud_snapshot_t *view
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_cloud_read(app_cloud_snapshot_t *view)
{
    if (!view || !s_lock || osMutexAcquire(s_lock, 0U) != osOK)
        return false;
    *view = s_view;
    osMutexRelease(s_lock);
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业：复制（app_cloud_copy）。
 * EN: Cloud questions, transcription, weather and HTTPS jobs: copy (app_cloud_copy).
 * 参数 / Parameters: uint32_t *revision, unsigned offset, char *out, unsigned capacity, unsigned *total, bool *transcript
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexAcquire, strlen, memcpy, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_cloud_copy(uint32_t *revision, unsigned offset, char *out, unsigned capacity,
                    unsigned *total, bool *transcript)
{
    unsigned n, count;
    bool ok = false;
    if (!revision || !out || !capacity || capacity > 512 || !total || !transcript || !s_lock ||
        osMutexAcquire(s_lock, 0U) != osOK)
        return false;
    n = (unsigned)strlen(s_view.text);
    if (s_view.state == APP_CLOUD_DONE && (!*revision || *revision == s_view.revision) &&
        offset <= n)
    {
        count = n - offset;
        if (count >= capacity)
            count = capacity - 1;
        memcpy(out, s_view.text + offset, count);
        out[count] = 0;
        *total = n;
        *revision = s_view.revision;
        *transcript = s_view.transcript;
        ok = true;
    }
    osMutexRelease(s_lock);
    return ok;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业：请求取消（app_cloud_cancel）。
 * EN: Cloud questions, transcription, weather and HTTPS jobs: request cancellation (app_cloud_cancel).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
void app_cloud_cancel(void)
{
    if (!s_lock)
        return;
    osMutexAcquire(s_lock, osWaitForever);
    s_cancel = true;
    osMutexRelease(s_lock);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业：判断忙状态（app_cloud_busy）。
 * EN: Cloud questions, transcription, weather and HTTPS jobs: check busy state (app_cloud_busy).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_cloud_busy(void)
{
    bool busy;
    if (!s_lock || osMutexAcquire(s_lock, 0U) != osOK)
        return true;
    busy = s_view.state == APP_CLOUD_WAITING || s_view.state == APP_CLOUD_RUNNING || s_upload_owned;
    osMutexRelease(s_lock);
    return busy;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业中的辅助函数 app_cloud_active；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_active in Cloud questions, transcription, weather and HTTPS jobs; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_cloud_active(void)
{
    return s_active;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业：响应事件（app_cloud_transport_event）。
 * EN: Cloud questions, transcription, weather and HTTPS jobs: handle an event (app_cloud_transport_event).
 * 返回类型 / Return type: unsigned
 */
unsigned app_cloud_transport_event(void)
{
    return !s_http.transport_lost ? 0U : (s_http.module_restarted ? 2U : 1U);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业：接收（app_cloud_receive）。
 * EN: Cloud questions, transcription, weather and HTTPS jobs: receive (app_cloud_receive).
 * 参数 / Parameters: uint8_t byte, uint32_t now
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_http_receive
 */
void app_cloud_receive(uint8_t byte, uint32_t now)
{
    if (s_active)
        app_http_receive(&s_http, byte, now);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业：处理完成（complete）。
 * EN: Cloud questions, transcription, weather and HTTPS jobs: handle completion (complete).
 * 参数 / Parameters: const char *error
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osMutexAcquire, strcpy, app_web_text, Json_Parse, Json_Get, Json_At, Json_String, app_weather_cities, snprintf, app_weather_format ...
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
static void complete(const char *error)
{
    JsonValue root, a, b, c;
    bool ok = false;
    osMutexAcquire(s_lock, osWaitForever);
    if (s_kind == 3U && !error)
    {
        ok = true;
        strcpy(s_view.text, "Downloaded update.ltu. Check its signature before installing.");
    }
    else if (s_kind == 5U && !error)
    {
        ok = app_web_text(s_http.body, s_http.body_bytes, s_view.text, sizeof(s_view.text));
    }
    else if (!error && Json_Parse(s_http.body, s_http.body_bytes, &root))
    {
        if (s_kind == 1U)
        {
            ok = Json_Get(root, "choices", &a) && Json_At(a, 0U, &b) &&
                 Json_Get(b, "message", &c) && Json_Get(c, "content", &a) &&
                 Json_String(a, s_view.text, sizeof(s_view.text));
        }
        else if (s_kind == 4U)
        {
            ok = Json_Get(root, "text", &a) && Json_String(a, s_view.text, sizeof(s_view.text));
        }
        else if (s_kind == 6U)
        {
            unsigned i, used = 0;
            s_city_count = app_weather_cities(s_http.body, s_http.body_bytes, s_city_results);
            ok = true;
            if (!s_city_count)
                strcpy(s_view.text, "No city found; try city name in English");
            for (i = 0; i < s_city_count; i++)
                used += (unsigned)snprintf(s_view.text + used, sizeof(s_view.text) - used,
                                           "%u: %s (%.4f, %.4f)\n", i + 1, s_city_results[i].name,
                                           (double)s_city_results[i].latitude_e4 / 10000.0,
                                           (double)s_city_results[i].longitude_e4 / 10000.0);
        }
        else
            ok = app_weather_format(s_http.body, s_http.body_bytes, s_city.name, s_view.text,
                                    sizeof(s_view.text));
    }
    if (error || !ok)
        snprintf(s_view.text, sizeof(s_view.text), "%s",
                 error ? error : "Response format unsupported or answer exceeds buffer");
    s_view.state = !error && ok ? APP_CLOUD_DONE : APP_CLOUD_ERROR;
    ++s_view.revision;
    memset(s_key, 0, sizeof(s_key));
    memset(s_question, 0, sizeof(s_question));
    s_pending = false;
    if (s_upload_owned)
        app_upload_cancel();
    osMutexRelease(s_lock);
    if (s_sink_owned && error)
        app_update_cancel();
    s_sink_owned = s_download_finishing = false;
    memset(&s_http, 0, sizeof(s_http));
    s_active = false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业中的辅助函数 app_cloud_transport_lost；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_transport_lost in Cloud questions, transcription, weather and HTTPS jobs; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease, complete
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
void app_cloud_transport_lost(void)
{
    bool pending;
    osMutexAcquire(s_lock, osWaitForever);
    pending = s_pending;
    osMutexRelease(s_lock);
    if (s_active || pending)
        complete("Network interrupted; retry after reconnecting");
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业中的辅助函数 make_json；具体数据流见下面的调用和返回分支。
 * EN: Helper make_json in Cloud questions, transcription, weather and HTTPS jobs; see calls and return branches for its data flow.
 * 参数 / Parameters: char *out, unsigned cap, const char *question
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: strlen, memcpy
 */
static bool make_json(char *out, unsigned cap, const char *question)
{
    unsigned n = 0U;
    const char *prefix = "{\"model\":\"deepseek-chat\",\"max_tokens\":256,\"stream\":false,"
                         "\"messages\":[{\"role\":\"user\",\"content\":\"";
    n = (unsigned)strlen(prefix);
    if (n >= cap)
        return false;
    memcpy(out, prefix, n);
    while (*question)
    {
        unsigned char c = (unsigned char)*question++;
        if (n + 10U >= cap)
            return false;
        if (c == '"' || c == '\\')
        {
            out[n++] = '\\';
            out[n++] = (char)c;
        }
        else if (c == '\n' || c == '\r' || c == '\t')
        {
            out[n++] = '\\';
            out[n++] = c == '\n' ? 'n' : c == '\r' ? 'r' : 't';
        }
        else if (c < 32U)
            return false;
        else
            out[n++] = (char)c;
    }
    memcpy(out + n, "\"}]}", 5U);
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云端问答、转写、天气和HTTPS作业：推进一个状态机步骤（app_cloud_step）。
 * EN: Cloud questions, transcription, weather and HTTPS jobs: advance one state-machine step (app_cloud_step).
 * 参数 / Parameters: bool online, bool time_valid, uint32_t now, app_http_send_fn send
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_upload_step, osMutexAcquire, app_upload_busy, osMutexRelease, app_http_cancel, complete, make_json, app_http_begin, memset, app_upload_begin ...
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
void app_cloud_step(bool online, bool time_valid, uint32_t now, app_http_send_fn send)
{
    bool pending, cancel;
    char json[768];
    app_upload_step();
    osMutexAcquire(s_lock, osWaitForever);
    if (s_upload_owned && !app_upload_busy() && !s_pending && !s_active)
        s_upload_owned = false;
    osMutexRelease(s_lock);
    osMutexAcquire(s_lock, osWaitForever);
    pending = s_pending;
    cancel = s_cancel;
    s_cancel = false;
    osMutexRelease(s_lock);
    if (cancel)
    {
        if (s_active)
            app_http_cancel(&s_http, now);
        else if (pending)
        {
            complete("Cancelled");
            return;
        }
    }
    if (pending && !s_active)
    {
        if (!s_wait_started)
        {
            s_wait_ms = now;
            s_wait_started = true;
        }
        if ((uint32_t)(now - s_wait_ms) > 45000U)
        {
            complete("Wi-Fi or network time is unavailable");
            return;
        }
        if (!online || !time_valid)
            return;
        if (s_kind == 1U)
        {
            if (!make_json(json, sizeof(json), s_question) ||
                !app_http_begin(&s_http, "api.deepseek.com", "/chat/completions", json, s_key, now))
            {
                complete("Invalid question or API key");
                return;
            }
            memset(json, 0, sizeof(json));
        }
        else if (s_kind == 4U)
        {
            uint32_t bytes;
            if (!s_upload_owned)
            {
                if (!app_upload_begin(s_question))
                {
                    complete("Recording unavailable or SD busy");
                    return;
                }
                osMutexAcquire(s_lock, osWaitForever);
                s_upload_owned = true;
                osMutexRelease(s_lock);
            }
            if (app_upload_failed())
            {
                complete("Recording read failed or card removed");
                return;
            }
            bytes = app_upload_size();
            if (!bytes)
                return;
            if (!app_http_begin_audio(&s_http, "api.siliconflow.cn", "/v1/audio/transcriptions",
                                      s_key, "FunAudioLLM/SenseVoiceSmall", bytes, app_upload_read,
                                      NULL, now))
            {
                complete("Invalid ASR key or recording");
                return;
            }
        }
        else if (s_kind == 6U)
        {
            char path[192];
            if (!app_weather_search_path(s_question, path, sizeof(path)) ||
                !app_http_begin(&s_http, "geocoding-api.open-meteo.com", path, NULL, NULL, now))
            {
                complete("Invalid city search");
                return;
            }
        }
        else if (s_kind == 3U || s_kind == 5U)
        {
            char host[65];
            const char *path = strchr(s_question + 8, '/');
            unsigned n = path ? (unsigned)(path - (s_question + 8)) : 0U;
            if (!n || n >= sizeof(host))
            {
                complete("HTTPS URL must include host and /path");
                return;
            }
            memcpy(host, s_question + 8, n);
            host[n] = 0;
            if (s_kind == 5U
                    ? !app_http_begin(&s_http, host, path, NULL, NULL, now)
                    : (!app_http_begin_stream(&s_http, host, path,
                                              UPDATE_MAX_IMAGE + UPDATE_HEADER_SIZE, now) ||
                       !app_update_receive_begin()))
            {
                complete("Invalid URL or update/storage busy");
                return;
            }
            s_sink_owned = s_kind == 3U;
            s_download_finishing = false;
        }
        else
        {
            char path[384];
            snprintf(path, sizeof(path),
                     "/v1/"
                     "forecast?latitude=%.4f&longitude=%.4f&current=temperature_2m,relative_"
                     "humidity_2m,weather_code,wind_speed_10m&daily=weather_code,temperature_2m_"
                     "max,temperature_2m_min&timezone=Asia%%2FShanghai&forecast_days=3",
                     (double)s_city.latitude_e4 / 10000.0, (double)s_city.longitude_e4 / 10000.0);
            if (!app_http_begin(&s_http, "api.open-meteo.com", path, NULL, NULL, now))
            {
                complete("Invalid weather request");
                return;
            }
        }
        osMutexAcquire(s_lock, osWaitForever);
        s_pending = false;
        s_active = true;
        s_view.state = APP_CLOUD_RUNNING;
        ++s_view.revision;
        strcpy(s_view.text, "Requesting HTTPS service...");
        memset(s_key, 0, sizeof(s_key));
        memset(s_question, 0, sizeof(s_question));
        osMutexRelease(s_lock);
    }
    if (s_active)
    {
        if (s_kind == 4U && app_upload_failed())
        {
            app_http_cancel(&s_http, now);
        }
        app_http_tick(&s_http, now, send, NULL);
        if (s_kind == 3U)
        {
            app_update_snapshot_t update;
            if (!app_update_read(&update) || update.state == APP_UPDATE_ERROR)
            {
                complete("Download stopped: SD/write error or cancelled");
                return;
            }
            if (s_http.body_bytes && app_update_receive_ready())
            {
                uint8_t block[512];
                unsigned n = app_http_take_body(&s_http, block, sizeof(block));
                if (n && !app_update_receive_write(block, n))
                {
                    complete("Download sink unavailable");
                    return;
                }
            }
            if (s_http.state == APP_HTTP_DONE)
            {
                if (!s_http.success || s_http.error)
                {
                    complete("HTTPS download failed; partial package cannot be installed");
                    return;
                }
                if (!s_http.body_bytes && !s_download_finishing && app_update_receive_ready())
                {
                    app_update_receive_end();
                    s_download_finishing = true;
                }
                if (s_download_finishing && update.state == APP_UPDATE_DOWNLOADED)
                    complete(NULL);
            }
            return;
        }
        if (s_http.state == APP_HTTP_DONE)
            complete(s_http.success && !s_http.error
                         ? NULL
                         : "HTTPS request failed: check Wi-Fi, ESP CA slot 0, time, API key and "
                           "service response");
    }
}
