/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/app_http_at.c
 * ZH: ESP-AT上的HTTPS事务。分片接收、内容长度、超时和背压都属于协议状态，不依赖一次收齐。
 * EN: HTTPS transactions over ESP-AT.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_http_at.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT上的HTTPS事务中的辅助函数 transition；具体数据流见下面的调用和返回分支。
 * EN: Helper transition in HTTPS transactions over ESP-AT; see calls and return branches for its data flow.
 * 参数 / Parameters: app_http_at_t *h, app_http_state_t state, uint32_t now
 * 返回类型 / Return type: void
 */
static void transition(app_http_at_t *h, app_http_state_t state, uint32_t now)
{
    h->state = state;
    h->entered_ms = now;
    h->sent = false;
    h->used = 0U;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT上的HTTPS事务中的辅助函数 fail；具体数据流见下面的调用和返回分支。
 * EN: Helper fail in HTTPS transactions over ESP-AT; see calls and return branches for its data flow.
 * 参数 / Parameters: app_http_at_t *h, uint32_t now
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: transition
 */
static void fail(app_http_at_t *h, uint32_t now)
{
    h->error = true;
    h->success = false;
    h->remaining = 0U;
    transition(h, APP_HTTP_CLOSE, now);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT上的HTTPS事务中的辅助函数 token；具体数据流见下面的调用和返回分支。
 * EN: Helper token in HTTPS transactions over ESP-AT; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *p, unsigned max, bool hostname
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: isalnum
 */
static bool token(const char *p, unsigned max, bool hostname)
{
    unsigned i;
    if (!p || !*p)
        return false;
    for (i = 0U; i <= max; ++i)
    {
        unsigned char c = (unsigned char)p[i];
        if (!c)
            return true;
        if (i == max || !(isalnum(c) || c == '-' || c == '_' || (hostname && c == '.')))
            return false;
    }
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT上的HTTPS事务中的辅助函数 app_http_begin；具体数据流见下面的调用和返回分支。
 * EN: Helper app_http_begin in HTTPS transactions over ESP-AT; see calls and return branches for its data flow.
 * 参数 / Parameters: app_http_at_t *h, const char *host, const char *path, const char *json, const char *key, uint32_t now
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: token, memset, strcpy, snprintf, strlen, Http_Init, transition
 */
bool app_http_begin(app_http_at_t *h, const char *host, const char *path, const char *json,
                    const char *key, uint32_t now)
{
    int n;
    unsigned i;
    if (!h || !token(host, 64U, true) || !path || path[0] != '/')
        return false;
    for (i = 0U; i <= 384U; ++i)
    {
        unsigned char c = (unsigned char)path[i];
        if (!c)
            break;
        if (i == 384U || c <= 32U || c >= 127U || c == '"' || c == '\\')
            return false;
    }
    if (json && !token(key, 128U, false))
        return false;
    memset(h, 0, sizeof(*h));
    strcpy(h->host, host);
    if (json)
        n = snprintf(h->request, sizeof(h->request),
                     "POST %s HTTP/1.1\r\nHost: %s\r\nAuthorization: Bearer %s\r\nContent-Type: "
                     "application/json\r\nContent-Length: %u\r\nConnection: "
                     "close\r\nAccept-Encoding: identity\r\n\r\n%s",
                     path, host, key, (unsigned)strlen(json), json);
    else
        n = snprintf(
            h->request, sizeof(h->request),
            "GET %s HTTP/1.1\r\nHost: %s\r\nConnection: close\r\nAccept-Encoding: identity\r\n\r\n",
            path, host);
    if (n < 0 || (unsigned)n >= sizeof(h->request))
    {
        memset(h, 0, sizeof(*h));
        return false;
    }
    h->request_bytes = (unsigned)n;
    h->started_ms = now;
    Http_Init(&h->parser, APP_HTTP_BODY_BYTES);
    transition(h, APP_HTTP_TLS_AUTH, now);
    return true;
}
static const char audio_tail[] = "\r\n--LoraTerminalWavBoundary--\r\n";
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT上的HTTPS事务中的辅助函数 app_http_begin_audio；具体数据流见下面的调用和返回分支。
 * EN: Helper app_http_begin_audio in HTTPS transactions over ESP-AT; see calls and return branches for its data flow.
 * 参数 / Parameters: app_http_at_t *h, const char *host, const char *path, const char *key, const char *model, uint32_t file_bytes, app_http_read_fn reader, void *context, uint32_t now
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: isalnum, app_http_begin, snprintf, memset
 */
bool app_http_begin_audio(app_http_at_t *h, const char *host, const char *path, const char *key,
                          const char *model, uint32_t file_bytes, app_http_read_fn reader,
                          void *context, uint32_t now)
{
    char prefix[320];
    unsigned i;
    int n, prefix_bytes;
    if (!reader || file_bytes < 44U || file_bytes > 2097152U || !model || !*model)
        return false;
    for (i = 0; model[i]; ++i)
        if (i >= 64U || !(isalnum((unsigned char)model[i]) || model[i] == '/' || model[i] == '-' ||
                          model[i] == '_' || model[i] == '.'))
            return false;
    if (!app_http_begin(h, host, path, "{}", key, now))
        return false;
    prefix_bytes = snprintf(
        prefix, sizeof(prefix),
        "--LoraTerminalWavBoundary\r\nContent-Disposition: form-data; name=\"model\"\r\n\r\n%s\r\n"
        "--LoraTerminalWavBoundary\r\nContent-Disposition: form-data; name=\"file\"; "
        "filename=\"voice.wav\"\r\n"
        "Content-Type: audio/wav\r\n\r\n",
        model);
    if (prefix_bytes < 0 || (unsigned)prefix_bytes >= sizeof(prefix))
        return false;
    n = snprintf(h->request, sizeof(h->request),
                 "POST %s HTTP/1.1\r\nHost: %s\r\nAuthorization: Bearer %s\r\n"
                 "Content-Type: multipart/form-data; boundary=LoraTerminalWavBoundary\r\n"
                 "Content-Length: %lu\r\nConnection: close\r\nAccept-Encoding: identity\r\n\r\n%s",
                 path, host, key,
                 (unsigned long)(file_bytes + (unsigned)prefix_bytes + sizeof(audio_tail) - 1U),
                 prefix);
    if (n < 0 || (unsigned)n >= sizeof(h->request))
    {
        memset(h, 0, sizeof(*h));
        return false;
    }
    h->header_bytes = (unsigned)n;
    h->upload_bytes = file_bytes;
    h->request_bytes = h->header_bytes + file_bytes + sizeof(audio_tail) - 1U;
    h->uploading = true;
    h->reader = reader;
    h->reader_context = context;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT上的HTTPS事务：请求取消（app_http_cancel）。
 * EN: HTTPS transactions over ESP-AT: request cancellation (app_http_cancel).
 * 参数 / Parameters: app_http_at_t *h, uint32_t now
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: fail
 */
void app_http_cancel(app_http_at_t *h, uint32_t now)
{
    if (h->state != APP_HTTP_IDLE && h->state != APP_HTTP_DONE)
        fail(h, now);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT上的HTTPS事务中的辅助函数 app_http_begin_stream；具体数据流见下面的调用和返回分支。
 * EN: Helper app_http_begin_stream in HTTPS transactions over ESP-AT; see calls and return branches for its data flow.
 * 参数 / Parameters: app_http_at_t *h, const char *host, const char *path, uint32_t limit, uint32_t now
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_http_begin, Http_Init
 */
bool app_http_begin_stream(app_http_at_t *h, const char *host, const char *path, uint32_t limit,
                           uint32_t now)
{
    if (!limit || limit > 2097152U || !app_http_begin(h, host, path, NULL, NULL, now))
        return false;
    h->streaming = true;
    Http_Init(&h->parser, limit);
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT上的HTTPS事务中的辅助函数 app_http_take_body；具体数据流见下面的调用和返回分支。
 * EN: Helper app_http_take_body in HTTPS transactions over ESP-AT; see calls and return branches for its data flow.
 * 参数 / Parameters: app_http_at_t *h, uint8_t *data, unsigned capacity
 * 返回类型 / Return type: unsigned
 * 阅读下游调用 / Follow calls: memcpy
 */
unsigned app_http_take_body(app_http_at_t *h, uint8_t *data, unsigned capacity)
{
    unsigned n;
    if (!h || !h->streaming || !data || h->remaining)
        return 0U;
    n = h->body_bytes;
    if (!n || capacity < n)
        return 0U;
    memcpy(data, h->body, n);
    h->body_bytes = 0U;
    h->body[0] = 0;
    return n;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT上的HTTPS事务中的辅助函数 line；具体数据流见下面的调用和返回分支。
 * EN: Helper line in HTTPS transactions over ESP-AT; see calls and return branches for its data flow.
 * 参数 / Parameters: app_http_at_t *h, uint32_t now
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: strcmp, fail, transition, Http_Close, strncmp
 */
static void line(app_http_at_t *h, uint32_t now)
{
    if (!strcmp(h->line, "WIFI DISCONNECT") || !strcmp(h->line, "ready"))
    {
        h->transport_lost = true;
        h->module_restarted = !strcmp(h->line, "ready");
        fail(h, now);
        return;
    }
    if (!strcmp(h->line, "CLOSED"))
    {
        if (h->state == APP_HTTP_CLOSE)
        {
            transition(h, APP_HTTP_DONE, now);
            return;
        }
        if (Http_Close(&h->parser))
        {
            h->success = !h->error;
            transition(h, APP_HTTP_DONE, now);
        }
        else
            fail(h, now);
        return;
    }
    if (!strcmp(h->line, "ERROR") || !strcmp(h->line, "FAIL") || !strncmp(h->line, "busy ", 5U))
    {
        if (h->state == APP_HTTP_CLOSE)
            transition(h, APP_HTTP_DONE, now);
        else if (h->state == APP_HTTP_PULL)
        {
            h->pull_ms = now;
            transition(h, APP_HTTP_RECEIVE, now);
        }
        else
            fail(h, now);
        return;
    }
    if (!strcmp(h->line, "SEND OK") && h->state == APP_HTTP_SEND)
    {
        h->request_sent += h->chunk_bytes;
        h->chunk_ready = false;
        transition(h, h->request_sent < h->request_bytes ? APP_HTTP_SIZE : APP_HTTP_RECEIVE, now);
        h->pull_ms = now - 50U;
        return;
    }
    if (strcmp(h->line, "OK") || !h->sent)
        return;
    switch (h->state)
    {
    case APP_HTTP_TLS_AUTH:
        transition(h, APP_HTTP_TLS_NAME, now);
        break;
    case APP_HTTP_TLS_NAME:
        transition(h, APP_HTTP_TLS_SNI, now);
        break;
    case APP_HTTP_TLS_SNI:
        transition(h, APP_HTTP_OPEN, now);
        break;
    case APP_HTTP_OPEN:
        transition(h, APP_HTTP_SIZE, now);
        break;
    case APP_HTTP_PULL:
        h->pull_ms = now;
        transition(h, h->parser.done ? APP_HTTP_CLOSE : APP_HTTP_RECEIVE, now);
        break;
    case APP_HTTP_CLOSE:
        transition(h, APP_HTTP_DONE, now);
        break;
    default:
        break;
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT上的HTTPS事务：接收（app_http_receive）。
 * EN: HTTPS transactions over ESP-AT: receive (app_http_receive).
 * 参数 / Parameters: app_http_at_t *h, uint8_t byte, uint32_t now
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: Http_Byte, fail, transition, line, strncmp
 */
void app_http_receive(app_http_at_t *h, uint8_t byte, uint32_t now)
{
    if (h->state == APP_HTTP_IDLE || h->state == APP_HTTP_DONE)
        return;
    if (h->remaining)
    {
        int result;
        --h->remaining;
        result = Http_Byte(&h->parser, byte);
        if (result < 0)
        {
            fail(h, now);
            return;
        }
        if (result > 0)
        {
            if (h->body_bytes == APP_HTTP_BODY_BYTES)
            {
                fail(h, now);
                return;
            }
            h->body[h->body_bytes++] = (char)byte;
            h->body[h->body_bytes] = 0;
        }
        if (h->parser.done)
            h->success = true;
        return;
    }
    if (byte == '>' && h->state == APP_HTTP_SIZE)
    {
        transition(h, APP_HTTP_SEND, now);
        return;
    }
    if (byte == '\r')
        return;
    if (byte == '\n')
    {
        h->line[h->used] = 0;
        line(h, now);
        h->used = 0U;
        return;
    }
    if (h->used + 1U >= sizeof(h->line))
    {
        fail(h, now);
        return;
    }
    h->line[h->used++] = (char)byte;
    h->line[h->used] = 0;
    if (h->state == APP_HTTP_PULL && byte == ',' && h->used > 13U &&
        !strncmp(h->line, "+CIPRECVDATA:", 13U))
    {
        unsigned n = 0U, i;
        for (i = 13U; i < h->used - 1U; ++i)
        {
            if (h->line[i] < '0' || h->line[i] > '9')
            {
                fail(h, now);
                return;
            }
            n = n * 10U + (unsigned)(h->line[i] - '0');
            if (n > 512U)
            {
                fail(h, now);
                return;
            }
        }
        h->remaining = n;
        h->used = 0U;
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT上的HTTPS事务中的辅助函数 app_http_tick；具体数据流见下面的调用和返回分支。
 * EN: Helper app_http_tick in HTTPS transactions over ESP-AT; see calls and return branches for its data flow.
 * 参数 / Parameters: app_http_at_t *h, uint32_t now, app_http_send_fn send, void *context
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memset, transition, fail, strcpy, snprintf, memcpy, reader, strlen, send
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
void app_http_tick(app_http_at_t *h, uint32_t now, app_http_send_fn send, void *context)
{
    const uint8_t *data;
    unsigned bytes;
    if (h->state == APP_HTTP_IDLE)
        return;
    if (h->state == APP_HTTP_DONE)
    {
        memset(h->request, 0, sizeof(h->request));
        return;
    }
    if (h->state == APP_HTTP_CLOSE && (uint32_t)(now - h->entered_ms) > 3000U)
    {
        transition(h, APP_HTTP_DONE, now);
        return;
    }
    if (h->state != APP_HTTP_CLOSE &&
        ((uint32_t)(now - h->started_ms) > ((h->streaming || h->uploading) ? 600000U : 90000U) ||
         (uint32_t)(now - h->entered_ms) > 20000U))
        fail(h, now);
    if (h->state == APP_HTTP_RECEIVE && (!h->streaming || !h->body_bytes) &&
        (uint32_t)(now - h->pull_ms) >= 50U)
        transition(h, APP_HTTP_PULL, now);
    if (h->sent)
        return;
    switch (h->state)
    {
    case APP_HTTP_TLS_AUTH:
        strcpy(h->command, "AT+CIPSSLCCONF=2,0,0\r\n");
        break;
    case APP_HTTP_TLS_NAME:
        snprintf(h->command, sizeof(h->command), "AT+CIPSSLCCN=\"%s\"\r\n", h->host);
        break;
    case APP_HTTP_TLS_SNI:
        snprintf(h->command, sizeof(h->command), "AT+CIPSSLCSNI=\"%s\"\r\n", h->host);
        break;
    case APP_HTTP_OPEN:
        snprintf(h->command, sizeof(h->command), "AT+CIPSTART=\"SSL\",\"%s\",443\r\n", h->host);
        break;
    case APP_HTTP_SIZE:
        if (h->uploading && !h->chunk_ready)
        {
            unsigned offset = h->request_sent, n;
            int got;
            if (offset < h->header_bytes)
            {
                n = h->header_bytes - offset;
                if (n > 512U)
                    n = 512U;
                memcpy(h->upload_chunk, h->request + offset, n);
            }
            else if (offset < h->header_bytes + h->upload_bytes)
            {
                offset -= h->header_bytes;
                n = h->upload_bytes - offset;
                if (n > 512U)
                    n = 512U;
                got = h->reader(h->reader_context, offset, h->upload_chunk, n);
                if (got == 0)
                    return;
                if (got < 0 || (unsigned)got != n)
                {
                    fail(h, now);
                    return;
                }
            }
            else
            {
                offset -= h->header_bytes + h->upload_bytes;
                n = sizeof(audio_tail) - 1U - offset;
                memcpy(h->upload_chunk, audio_tail + offset, n);
            }
            h->chunk_bytes = n;
            h->chunk_ready = true;
        }
        if (!h->uploading)
            h->chunk_bytes = h->request_bytes - h->request_sent;
        if (h->chunk_bytes > 512U)
            h->chunk_bytes = 512U;
        snprintf(h->command, sizeof(h->command), "AT+CIPSEND=%u\r\n", h->chunk_bytes);
        break;
    case APP_HTTP_SEND:
        break;
    case APP_HTTP_PULL:
        strcpy(h->command, "AT+CIPRECVDATA=512\r\n");
        break;
    case APP_HTTP_CLOSE:
        strcpy(h->command, "AT+CIPCLOSE\r\n");
        break;
    default:
        return;
    }
    data = h->state == APP_HTTP_SEND
               ? (h->uploading ? h->upload_chunk : (const uint8_t *)h->request + h->request_sent)
               : (const uint8_t *)h->command;
    bytes = h->state == APP_HTTP_SEND ? h->chunk_bytes : (unsigned)strlen(h->command);
    if (send(context, data, bytes))
        h->sent = true;
}
