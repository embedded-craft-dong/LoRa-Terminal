/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/app_http_at.h
 * ZH: ESP-AT上的HTTPS事务。分片接收、内容长度、超时和背压都属于协议状态，不依赖一次收齐。
 * EN: HTTPS transactions over ESP-AT.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_HTTP_AT_H
#define APP_HTTP_AT_H
#include <stdbool.h>
#include <stdint.h>
#include "http_stream.h"
#define APP_HTTP_BODY_BYTES 8192U
/* Reader returns exact requested bytes, 0 while pending, or -1 on failure. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT上的HTTPS事务中的辅助函数 int；具体数据流见下面的调用和返回分支。
 * EN: Helper int in HTTPS transactions over ESP-AT; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
typedef int (*app_http_read_fn)(void *, uint32_t, uint8_t *, unsigned);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT上的HTTPS事务中的辅助函数 bool；具体数据流见下面的调用和返回分支。
 * EN: Helper bool in HTTPS transactions over ESP-AT; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
typedef bool (*app_http_send_fn)(void *, const uint8_t *, unsigned);
typedef enum
{
    APP_HTTP_IDLE,
    APP_HTTP_TLS_AUTH,
    APP_HTTP_TLS_NAME,
    APP_HTTP_TLS_SNI,
    APP_HTTP_OPEN,
    APP_HTTP_SIZE,
    APP_HTTP_SEND,
    APP_HTTP_RECEIVE,
    APP_HTTP_PULL,
    APP_HTTP_CLOSE,
    APP_HTTP_DONE
} app_http_state_t;
typedef struct
{
    app_http_state_t state;
    HttpStream parser;
    uint32_t entered_ms, started_ms, pull_ms;
    unsigned used, remaining, request_bytes, request_sent, chunk_bytes, body_bytes;
    bool sent, success, error;
    bool transport_lost, module_restarted; /* AT notifications, never HTTP body bytes. */
    bool streaming, uploading, chunk_ready;
    unsigned header_bytes, upload_bytes;
    app_http_read_fn reader;
    void *reader_context;
    uint8_t upload_chunk[512];
    char host[65], line[128], command[256], request[1536], body[APP_HTTP_BODY_BYTES + 1U];
} app_http_at_t;
/* 仅HTTPS，服务器证书验证必须由ESP-AT CA槽0提供；不降级为明文或关闭验证。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT上的HTTPS事务中的辅助函数 app_http_begin；具体数据流见下面的调用和返回分支。
 * EN: Helper app_http_begin in HTTPS transactions over ESP-AT; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_http_begin(app_http_at_t *http, const char *host, const char *path, const char *json,
                    const char *key, uint32_t now_ms);
/* Streaming GET retains at most one passive receive block. Consumer must drain
 * it before another pull; body length is bounded independently of RAM size. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT上的HTTPS事务中的辅助函数 app_http_begin_stream；具体数据流见下面的调用和返回分支。
 * EN: Helper app_http_begin_stream in HTTPS transactions over ESP-AT; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_http_begin_stream(app_http_at_t *http, const char *host, const char *path, uint32_t limit,
                           uint32_t now_ms);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT上的HTTPS事务中的辅助函数 app_http_take_body；具体数据流见下面的调用和返回分支。
 * EN: Helper app_http_take_body in HTTPS transactions over ESP-AT; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
unsigned app_http_take_body(app_http_at_t *http, uint8_t *data, unsigned capacity);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT上的HTTPS事务中的辅助函数 app_http_begin_audio；具体数据流见下面的调用和返回分支。
 * EN: Helper app_http_begin_audio in HTTPS transactions over ESP-AT; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_http_begin_audio(app_http_at_t *http, const char *host, const char *path, const char *key,
                          const char *model, uint32_t file_bytes, app_http_read_fn reader,
                          void *context, uint32_t now_ms);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT上的HTTPS事务：接收（app_http_receive）。
 * EN: HTTPS transactions over ESP-AT: receive (app_http_receive).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_http_receive(app_http_at_t *http, uint8_t byte, uint32_t now_ms);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT上的HTTPS事务中的辅助函数 app_http_tick；具体数据流见下面的调用和返回分支。
 * EN: Helper app_http_tick in HTTPS transactions over ESP-AT; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_http_tick(app_http_at_t *http, uint32_t now_ms, app_http_send_fn send, void *context);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ESP-AT上的HTTPS事务：请求取消（app_http_cancel）。
 * EN: HTTPS transactions over ESP-AT: request cancellation (app_http_cancel).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_http_cancel(app_http_at_t *http, uint32_t now_ms);
#endif
