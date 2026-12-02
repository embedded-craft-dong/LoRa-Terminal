/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_upload_source.c
 * ZH: 语音上传的分块文件源。使用独立CLOUD文件通道，取消后仍消费在途回复再关闭。
 * EN: Chunked file source for voice upload.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_upload_source.h"
#include "app_storage.h"
#include "app_runtime.h"
#include "app_wav.h"
#include <string.h>
typedef enum
{
    IDLE,
    OPEN,
    HEADER,
    READY,
    READING,
    CLOSING
} phase_t;
static phase_t s_phase;
static bool s_pending, s_cancel, s_failed;
static uint32_t s_generation, s_size, s_offset;
static unsigned s_count;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 语音上传的分块文件源中的辅助函数 submit；具体数据流见下面的调用和返回分支。
 * EN: Helper submit in Chunked file source for voice upload; see calls and return branches for its data flow.
 * 参数 / Parameters: app_file_operation_t op, uint32_t offset, unsigned bytes, const char *path
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset, strcpy, app_storage_submit
 * 异步 / Async: 入队成功不是磁盘成功；后续取回复才知道结果。 / Enqueue success is not disk completion; consume the reply.
 */
static bool submit(app_file_operation_t op, uint32_t offset, unsigned bytes, const char *path)
{
    app_file_request_t q;
    memset(&q, 0, sizeof(q));
    q.operation = op;
    q.generation = s_generation;
    q.offset_bytes = offset;
    q.size_bytes = (uint16_t)bytes;
    if (path)
        strcpy(q.path, path);
    s_pending = app_storage_submit(APP_STORAGE_CLOUD, &q);
    return s_pending;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 语音上传的分块文件源中的辅助函数 app_upload_begin；具体数据流见下面的调用和返回分支。
 * EN: Helper app_upload_begin in Chunked file source for voice upload; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *path
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_storage_path_valid, app_runtime_storage_read, submit
 */
bool app_upload_begin(const char *path)
{
    app_storage_snapshot_t card;
    if (s_phase != IDLE || !path || !app_storage_path_valid(path))
        return false;
    app_runtime_storage_read(&card);
    if (card.state != APP_STORAGE_READY)
        return false;
    s_generation = card.generation;
    s_size = 0;
    s_failed = s_cancel = false;
    if (!submit(APP_FILE_OPEN_READ, 0, 0, path))
        return false;
    s_phase = OPEN;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 语音上传的分块文件源：请求取消（app_upload_cancel）。
 * EN: Chunked file source for voice upload: request cancellation (app_upload_cancel).
 * 返回类型 / Return type: void
 */
void app_upload_cancel(void)
{
    if (s_phase != IDLE)
        s_cancel = true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 语音上传的分块文件源：判断忙状态（app_upload_busy）。
 * EN: Chunked file source for voice upload: check busy state (app_upload_busy).
 * 返回类型 / Return type: bool
 */
bool app_upload_busy(void)
{
    return s_phase != IDLE;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 语音上传的分块文件源中的辅助函数 app_upload_failed；具体数据流见下面的调用和返回分支。
 * EN: Helper app_upload_failed in Chunked file source for voice upload; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_upload_failed(void)
{
    return s_failed;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 语音上传的分块文件源中的辅助函数 app_upload_size；具体数据流见下面的调用和返回分支。
 * EN: Helper app_upload_size in Chunked file source for voice upload; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 */
uint32_t app_upload_size(void)
{
    return s_phase == READY ? s_size : 0;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 语音上传的分块文件源：推进一个状态机步骤（app_upload_step）。
 * EN: Chunked file source for voice upload: advance one state-machine step (app_upload_step).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_runtime_storage_read, app_storage_take, submit, app_wav_pcm16_mono
 */
void app_upload_step(void)
{
    app_storage_snapshot_t card;
    app_file_reply_t reply;
    uint32_t rate, bytes, data_offset;
    if (s_phase == IDLE)
        return;
    app_runtime_storage_read(&card);
    if (card.state != APP_STORAGE_READY || card.generation != s_generation)
    {
        s_failed = s_cancel = true;
        if (s_pending && !app_storage_take(APP_STORAGE_CLOUD, &reply))
            return;
        s_pending = false;
        s_phase = IDLE;
        return;
    }
    if (s_cancel)
    {
        if (s_pending && !app_storage_take(APP_STORAGE_CLOUD, &reply))
            return;
        s_pending = false;
        if (s_phase == CLOSING)
        {
            s_phase = IDLE;
            return;
        }
        if (submit(APP_FILE_CLOSE, 0, 0, NULL))
            s_phase = CLOSING;
        return;
    }
    if (s_phase == READY || s_phase == READING)
        return;
    if (s_pending)
    {
        if (!app_storage_take(APP_STORAGE_CLOUD, &reply))
            return;
        s_pending = false;
        if (reply.status != APP_FILE_OK)
        {
            s_failed = s_cancel = true;
            return;
        }
        if (s_phase == OPEN)
        {
            s_size = reply.file_size_bytes;
            if (s_size < 46U || s_size > 2097152U)
            {
                s_failed = s_cancel = true;
                return;
            }
            s_phase = HEADER;
        }
        else if (s_phase == HEADER)
        {
            if (reply.size_bytes > sizeof(reply.data) ||
                !app_wav_parse_pcm16_mono(reply.data, reply.size_bytes, s_size,
                                         &rate, &bytes, &data_offset))
                s_failed = s_cancel = true;
            else
                s_phase = READY;
            return;
        }
    }
    if (s_phase == HEADER)
        submit(APP_FILE_READ_AT, 0, APP_STORAGE_BLOCK_BYTES, NULL); /* 校验新旧WAV前缀；上传仍包含完整文件头。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 语音上传的分块文件源：读取（app_upload_read）。
 * EN: Chunked file source for voice upload: read (app_upload_read).
 * 参数 / Parameters: void *context, uint32_t offset, uint8_t *dst, unsigned bytes
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: app_storage_take, memcpy, submit
 */
int app_upload_read(void *context, uint32_t offset, uint8_t *dst, unsigned bytes)
{
    app_file_reply_t reply;
    (void)context;
    if (s_cancel || s_failed || !dst || !bytes || bytes > 512U || offset > s_size ||
        bytes > s_size - offset)
        return -1;
    if (s_phase == READING)
    {
        if (offset != s_offset || bytes != s_count)
            return -1;
        if (!app_storage_take(APP_STORAGE_CLOUD, &reply))
            return 0;
        s_pending = false;
        if (reply.status != APP_FILE_OK || reply.size_bytes != bytes)
        {
            s_failed = s_cancel = true;
            return -1;
        }
        memcpy(dst, reply.data, bytes);
        s_phase = READY;
        return (int)bytes;
    }
    if (s_phase != READY)
        return -1;
    if (submit(APP_FILE_READ_AT, offset, bytes, NULL))
    {
        s_offset = offset;
        s_count = bytes;
        s_phase = READING;
    }
    return 0;
}
