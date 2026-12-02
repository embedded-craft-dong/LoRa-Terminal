/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_cloud.c
 * ZH: cloud 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for cloud.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_cloud.h"
#include "app_cloud_internal.h"
#include "app_update.h"
static app_update_snapshot_t update_view;
static unsigned downloaded_bytes;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: cloud 主机测试替身/断言：接收（app_update_receive_begin）。
 * EN: Host test fixtures and assertions for cloud: receive (app_update_receive_begin).
 * 返回类型 / Return type: bool
 */
bool app_update_receive_begin(void)
{
    update_view.state = APP_UPDATE_DOWNLOADING;
    update_view.busy = true;
    downloaded_bytes = 0;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: cloud 主机测试替身/断言：接收（app_update_receive_ready）。
 * EN: Host test fixtures and assertions for cloud: receive (app_update_receive_ready).
 * 返回类型 / Return type: bool
 */
bool app_update_receive_ready(void)
{
    return update_view.state == APP_UPDATE_DOWNLOADING;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: cloud 主机测试替身/断言：写入（app_update_receive_write）。
 * EN: Host test fixtures and assertions for cloud: write (app_update_receive_write).
 * 参数 / Parameters: const uint8_t *data, unsigned n
 * 返回类型 / Return type: bool
 */
bool app_update_receive_write(const uint8_t *data, unsigned n)
{
    (void)data;
    downloaded_bytes += n;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: cloud 主机测试替身/断言：接收（app_update_receive_end）。
 * EN: Host test fixtures and assertions for cloud: receive (app_update_receive_end).
 * 返回类型 / Return type: void
 */
void app_update_receive_end(void)
{
    update_view.state = APP_UPDATE_DOWNLOADED;
    update_view.busy = false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: cloud 主机测试替身/断言：读取（app_update_read）。
 * EN: Host test fixtures and assertions for cloud: read (app_update_read).
 * 参数 / Parameters: app_update_snapshot_t *v
 * 返回类型 / Return type: bool
 */
bool app_update_read(app_update_snapshot_t *v)
{
    *v = update_view;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: cloud 主机测试替身/断言：请求取消（app_update_cancel）。
 * EN: Host test fixtures and assertions for cloud: request cancellation (app_update_cancel).
 * 返回类型 / Return type: void
 */
void app_update_cancel(void)
{
    update_view.state = APP_UPDATE_ERROR;
    update_view.busy = false;
}
#include "cmsis_os2.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static bool locked;
static char command[1600];
static unsigned command_bytes;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: cloud 主机测试替身/断言中的辅助函数 osMutexNew；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexNew in Host test fixtures and assertions for cloud; see calls and return branches for its data flow.
 * 参数 / Parameters: const osMutexAttr_t *a
 * 返回类型 / Return type: osMutexId_t
 */
osMutexId_t osMutexNew(const osMutexAttr_t *a)
{
    (void)a;
    return &locked;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: cloud 主机测试替身/断言中的辅助函数 osMutexAcquire；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexAcquire in Host test fixtures and assertions for cloud; see calls and return branches for its data flow.
 * 参数 / Parameters: osMutexId_t id, uint32_t n
 * 返回类型 / Return type: osStatus_t
 * 阅读下游调用 / Follow calls: assert
 */
osStatus_t osMutexAcquire(osMutexId_t id, uint32_t n)
{
    (void)id;
    (void)n;
    assert(!locked);
    locked = true;
    return osOK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: cloud 主机测试替身/断言中的辅助函数 osMutexRelease；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexRelease in Host test fixtures and assertions for cloud; see calls and return branches for its data flow.
 * 参数 / Parameters: osMutexId_t id
 * 返回类型 / Return type: osStatus_t
 * 阅读下游调用 / Follow calls: assert
 */
osStatus_t osMutexRelease(osMutexId_t id)
{
    (void)id;
    assert(locked);
    locked = false;
    return osOK;
}
#include "app_storage.h"
#include "app_runtime.h"
#include "app_audio.h"
#include "app_upload_source.h"
static uint8_t wav[1068], wire[4096];
static unsigned wire_bytes, closed;
static bool file_open, storage_pending, storage_hold, storage_fail;
static app_file_request_t storage_request;
static app_storage_snapshot_t card = {APP_STORAGE_READY, 1, 0};
static app_audio_state_t audio_state = APP_AUDIO_IDLE;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: cloud 主机测试替身/断言：读取（app_audio_read）。
 * EN: Host test fixtures and assertions for cloud: read (app_audio_read).
 * 参数 / Parameters: app_audio_snapshot_t *v
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_audio_read(app_audio_snapshot_t *v)
{
    memset(v, 0, sizeof(*v));
    v->state = audio_state;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: cloud 主机测试替身/断言：读取（app_runtime_storage_read）。
 * EN: Host test fixtures and assertions for cloud: read (app_runtime_storage_read).
 * 参数 / Parameters: app_storage_snapshot_t *v
 * 返回类型 / Return type: void
 */
void app_runtime_storage_read(app_storage_snapshot_t *v)
{
    *v = card;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: cloud 主机测试替身/断言：校验有效性（app_storage_path_valid）。
 * EN: Host test fixtures and assertions for cloud: validate (app_storage_path_valid).
 * 参数 / Parameters: const char *p
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: strcmp
 */
bool app_storage_path_valid(const char *p)
{
    return p && !strcmp(p, "voice/REC0001.wav");
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 复制文件请求到空闲邮箱；成功仅表示入队，不表示文件操作完成。
 * EN: Copy a request into an idle mailbox; acceptance does not mean file I/O completed.
 * 参数 / Parameters: app_storage_client_t c, const app_file_request_t *q
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert
 */
bool app_storage_submit(app_storage_client_t c, const app_file_request_t *q)
{
    assert(c == APP_STORAGE_CLOUD);
    if (storage_pending)
        return false;
    storage_request = *q;
    storage_pending = true;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 只取走已完成邮箱中的回复，随后通道才重新可用。
 * EN: Consume a completed reply before the mailbox can be reused.
 * 参数 / Parameters: app_storage_client_t c, app_file_reply_t *v
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert, memset, memcpy
 */
bool app_storage_take(app_storage_client_t c, app_file_reply_t *v)
{
    assert(c == APP_STORAGE_CLOUD);
    if (!storage_pending || storage_hold)
        return false;
    memset(v, 0, sizeof(*v));
    storage_pending = false;
    v->generation = card.generation;
    if (storage_request.generation != card.generation || card.state != APP_STORAGE_READY)
    {
        file_open = false;
        v->status = APP_FILE_STALE_MEDIA;
        return true;
    }
    if (storage_fail && storage_request.operation == APP_FILE_READ_AT)
    {
        v->status = APP_FILE_BACKEND_ERROR;
        return true;
    }
    switch (storage_request.operation)
    {
    case APP_FILE_OPEN_READ:
        assert(!file_open);
        file_open = true;
        v->file_size_bytes = sizeof(wav);
        break;
    case APP_FILE_READ_AT:
        assert(file_open);
        assert(storage_request.offset_bytes + storage_request.size_bytes <= sizeof(wav));
        memcpy(v->data, wav + storage_request.offset_bytes, storage_request.size_bytes);
        v->size_bytes = storage_request.size_bytes;
        break;
    case APP_FILE_CLOSE:
        file_open = false;
        ++closed;
        break;
    default:
        assert(0);
    }
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: cloud 主机测试替身/断言中的辅助函数 put32；具体数据流见下面的调用和返回分支。
 * EN: Helper put32 in Host test fixtures and assertions for cloud; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned offset, unsigned n
 * 返回类型 / Return type: void
 */
static void put32(unsigned offset, unsigned n)
{
    unsigned i;
    for (i = 0; i < 4; ++i)
        wav[offset + i] = (uint8_t)(n >> (8 * i));
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: cloud 主机测试替身/断言：发送/提交（send）。
 * EN: Host test fixtures and assertions for cloud: send/submit (send).
 * 参数 / Parameters: void *ctx, const uint8_t *p, unsigned n
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memcpy
 */
static bool send(void *ctx, const uint8_t *p, unsigned n)
{
    (void)ctx;
    memcpy(command, p, n);
    command[n] = 0;
    command_bytes = n;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: cloud 主机测试替身/断言中的辅助函数 feed；具体数据流见下面的调用和返回分支。
 * EN: Helper feed in Host test fixtures and assertions for cloud; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *p, uint32_t now
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_cloud_receive
 */
static void feed(const char *p, uint32_t now)
{
    while (*p)
        app_cloud_receive((uint8_t)*p++, now);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: cloud 主机测试替身/断言中的辅助函数 exchange；具体数据流见下面的调用和返回分支。
 * EN: Helper exchange in Host test fixtures and assertions for cloud; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *body
 * 返回类型 / Return type: app_cloud_snapshot_t
 * 阅读下游调用 / Follow calls: memset, app_cloud_step, assert, app_cloud_read, memcpy, feed, strncmp, snprintf, strlen
 */
static app_cloud_snapshot_t exchange(const char *body)
{
    app_cloud_snapshot_t view;
    uint32_t now = 100;
    unsigned i;
    bool payload = false;
    char response[1024], prefix[64];
    wire_bytes = 0;
    memset(wire, 0, sizeof(wire));
    for (i = 0; i < 200; i++)
    {
        command_bytes = 0;
        app_cloud_step(true, true, now, send);
        assert(app_cloud_read(&view));
        if (view.state == APP_CLOUD_DONE || view.state == APP_CLOUD_ERROR)
            return view;
        if (command_bytes)
        {
            if (payload)
            {
                assert(wire_bytes + command_bytes < sizeof(wire));
                memcpy(wire + wire_bytes, command, command_bytes);
                wire_bytes += command_bytes;
                payload = false;
                feed("SEND OK\r\n", now);
            }
            else if (!strncmp(command, "AT+CIPSEND=", 11))
            {
                payload = true;
                feed(">", now);
            }
            else if (!strncmp(command, "AT+CIPRECVDATA=", 15))
            {
                snprintf(response, sizeof(response),
                         "HTTP/1.1 200 OK\r\nContent-Length: %u\r\n\r\n%s", (unsigned)strlen(body),
                         body);
                snprintf(prefix, sizeof(prefix), "+CIPRECVDATA:%u,", (unsigned)strlen(response));
                feed(prefix, now);
                feed(response, now);
                feed("\r\nOK\r\n", now);
            }
            else
                feed("OK\r\n", now);
        }
        now += 100;
    }
    assert(0);
    return view;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: cloud 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for cloud: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: assert, app_cloud_start, app_cloud_question, exchange, strcmp, app_cloud_weather, strstr, app_cloud_weather_copy, app_cloud_step, app_cloud_read ...
 */
int main(void)
{
    app_cloud_snapshot_t view;
    assert(app_cloud_start());
    assert(app_cloud_question("test \" question", "sk-test"));
    assert(!app_cloud_question("x", "sk-test"));
    view = exchange("{\"choices\":[{\"message\":{\"content\":\"answer\"}}]}");
    assert(view.state == APP_CLOUD_DONE && !strcmp(view.text, "answer"));
    assert(app_cloud_weather());
    view = exchange(
        "{\"current\":{\"temperature_2m\":23.5,\"relative_humidity_2m\":60,\"weather_code\":1}}");
    assert(view.state == APP_CLOUD_DONE && strstr(view.text, "23.5"));
    {
        uint32_t rev = 0;
        char text[384];
        assert(app_cloud_weather_copy(&rev, text, sizeof(text)) && rev == view.revision &&
               strstr(text, "23.5"));
        assert(!app_cloud_weather_copy(&rev, text, 2));
    }
    assert(app_cloud_question("test", "sk-test"));
    {
        uint32_t rev = 0;
        char text[384];
        assert(!app_cloud_weather_copy(&rev, text, sizeof(text)));
    }
    app_cloud_step(false, false, 0, send);
    assert(app_cloud_read(&view) && view.state == APP_CLOUD_WAITING);
    app_cloud_step(false, false, 45001, send);
    assert(app_cloud_read(&view) && view.state == APP_CLOUD_ERROR);
    assert(app_cloud_weather());
    app_cloud_cancel();
    app_cloud_step(false, false, 1, send);
    assert(app_cloud_read(&view) && view.state == APP_CLOUD_ERROR &&
           !strcmp(view.text, "Cancelled"));
    assert(app_cloud_weather());
    app_cloud_step(true, true, 100, send);
    app_cloud_transport_lost();
    assert(!app_cloud_active());
    assert(app_cloud_read(&view) && view.state == APP_CLOUD_ERROR);
    assert(!app_cloud_download("http://example.com/update.ltu"));
    assert(app_cloud_download("https://example.com/update.ltu"));
    view = exchange("test streamed firmware");
    assert(view.state == APP_CLOUD_DONE && downloaded_bytes == 22 &&
           update_view.state == APP_UPDATE_DOWNLOADED);
    {
        unsigned i;
        char *body;
        unsigned content;
        memcpy(wav, "RIFF", 4);
        put32(4, sizeof(wav) - 8);
        memcpy(wav + 8, "WAVEfmt ", 8);
        put32(16, 16);
        wav[20] = 1;
        wav[22] = 1;
        put32(24, 16000);
        put32(28, 32000);
        wav[32] = 2;
        wav[34] = 16;
        memcpy(wav + 36, "data", 4);
        put32(40, sizeof(wav) - 44);
        for (i = 44; i < sizeof(wav); ++i)
            wav[i] = (uint8_t)i;
        audio_state = APP_AUDIO_RECORDING;
        assert(!app_cloud_transcribe("voice/REC0001.wav", "sk-asr"));
        audio_state = APP_AUDIO_IDLE;
        assert(app_cloud_transcribe("voice/REC0001.wav", "sk-asr"));
        view = exchange("{\"text\":\"hello voice\"}");
        assert(view.transcript && view.state == APP_CLOUD_DONE &&
               !strcmp(view.text, "hello voice"));
        body = strstr((char *)wire, "\r\n\r\n");
        assert(body);
        body += 4;
        assert(sscanf(strstr((char *)wire, "Content-Length:"), "Content-Length: %u", &content) ==
               1);
        assert(content == wire_bytes - (unsigned)(body - (char *)wire));
        body = strstr(body, "Content-Type: audio/wav\r\n\r\n");
        assert(body);
        body += strlen("Content-Type: audio/wav\r\n\r\n");
        assert(!memcmp(body, wav, sizeof(wav)));
        assert(!app_cloud_question("auto forbidden while file closing", "sk-test"));
        for (i = 0; i < 8; ++i)
            app_cloud_step(false, false, 30000 + i, send);
        assert(!app_upload_busy() && !file_open && closed == 1 && !app_cloud_busy());
        assert(app_cloud_transcribe("voice/REC0001.wav", "sk-asr"));
        storage_hold = true;
        app_cloud_step(true, true, 0, send);
        assert(storage_pending);
        app_cloud_cancel();
        app_cloud_step(false, false, 1, send);
        assert(app_cloud_busy());
        storage_hold = false;
        for (i = 0; i < 8; ++i)
            app_cloud_step(false, false, 2 + i, send);
        assert(!storage_pending && !file_open && !app_cloud_busy());
        assert(app_cloud_transcribe("voice/REC0001.wav", "sk-asr"));
        storage_fail = true;
        view = exchange("{}");
        assert(view.state == APP_CLOUD_ERROR);
        for (i = 0; i < 8; ++i)
            app_cloud_step(false, false, 30000 + i, send);
        assert(!app_cloud_busy() && !file_open);
        storage_fail = false;
        assert(app_cloud_transcribe("voice/REC0001.wav", "sk-asr"));
        app_cloud_step(true, true, 0, send);
        ++card.generation;
        app_cloud_step(true, true, 1, send);
        assert(app_cloud_read(&view) && view.state == APP_CLOUD_ERROR);
        for (i = 0; i < 8; ++i)
            app_cloud_step(false, false, 2 + i, send);
        assert(!app_cloud_busy() && !file_open);
    }
    assert(app_cloud_search_city("Tianjin"));
    view =
        exchange("{\"results\":[{\"name\":\"Tianjin\",\"latitude\":39.2,\"longitude\":117.13}]}");
    {
        app_city_t city;
        assert(view.state == APP_CLOUD_DONE && app_cloud_city_result(0, &city) &&
               !strcmp(city.name, "Tianjin"));
        assert(!app_cloud_city_result(1, &city));
    }
    assert(app_cloud_read_web("https://example.com/text"));
    view = exchange("<h1>Hello &amp; world</h1><script>ignore()</script><p>Useful text</p>");
    assert(view.state == APP_CLOUD_DONE && !view.transcript &&
           !strcmp(view.text, "Hello & world Useful text"));
    {
        uint32_t revision = 0;
        unsigned total;
        bool transcript;
        char part[9];
        assert(app_cloud_copy(&revision, 0, part, sizeof(part), &total, &transcript));
        assert(!strcmp(part, "Hello & ") && total == strlen(view.text) && !transcript);
        assert(app_cloud_copy(&revision, 8, part, sizeof(part), &total, &transcript));
        assert(!strcmp(part, "world Us"));
        assert(!app_cloud_copy(&revision, total + 1, part, sizeof(part), &total, &transcript));
        ++revision;
        assert(!app_cloud_copy(&revision, 0, part, sizeof(part), &total, &transcript));
    }
    puts("PASS: real asynchronous ASR upload/multipart bytes, transcript without automatic "
         "question, pending read cancellation/removal/error/close, HTTPS firmware sink, cloud "
         "question JSON to HTTPS to parsed answer; weather "
         "parsing; request "
         "backpressure, cancellation, offline timeout at tick zero, disconnect");
    return 0;
}
