/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_note_export_service.c
 * ZH: 云回复导出为笔记附件。绑定云回复revision及笔记revision，避免导出期间编辑造成错误关联。
 * EN: Cloud result export to note attachments.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_note_export.h"
#include "app_cloud.h"
#include "app_life.h"
#include "app_media.h"
#include "app_runtime.h"
#include "app_platform.h"
#include <string.h>
#include <stdio.h>

typedef enum
{
    IDLE,
    DIRECTORY,
    OPEN,
    WRITE,
    SYNC,
    CLOSE,
    RENAME
} phase_t;
static phase_t s_phase;
static bool s_pending, s_open, s_failed, s_cancel;
static unsigned s_note, s_note_revision, s_total, s_offset, s_chunk, s_attempt;
static uint32_t s_generation, s_cloud_revision, s_name, s_started;
static char s_path[32];
static const char *s_status = "No text export";
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云回复导出为笔记附件中的辅助函数 finish；具体数据流见下面的调用和返回分支。
 * EN: Helper finish in Cloud result export to note attachments; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *status
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_media_release
 */
static void finish(const char *status)
{
    s_status = status;
    s_phase = IDLE;
    app_media_release(APP_MEDIA_ATTACHMENTS);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云回复导出为笔记附件：判断忙状态（app_note_export_busy）。
 * EN: Cloud result export to note attachments: check busy state (app_note_export_busy).
 * 返回类型 / Return type: bool
 */
bool app_note_export_busy(void)
{
    return s_phase != IDLE;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云回复导出为笔记附件中的辅助函数 app_note_export_status；具体数据流见下面的调用和返回分支。
 * EN: Helper app_note_export_status in Cloud result export to note attachments; see calls and return branches for its data flow.
 * 返回类型 / Return type: const char *
 */
const char *app_note_export_status(void)
{
    return s_status;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云回复导出为笔记附件：请求取消（app_note_export_cancel）。
 * EN: Cloud result export to note attachments: request cancellation (app_note_export_cancel).
 * 返回类型 / Return type: void
 */
void app_note_export_cancel(void)
{
    s_cancel = true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云回复导出为笔记附件：启动/初始化（app_note_export_start）。
 * EN: Cloud result export to note attachments: start/initialize (app_note_export_start).
 * 参数 / Parameters: unsigned index
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_life_note, app_cloud_copy, app_runtime_storage_read, app_media_acquire, app_life_revision, app_platform_time_ms
 */
bool app_note_export_start(unsigned index)
{
    app_storage_snapshot_t sd;
    LifeNote note;
    uint32_t revision = 0;
    unsigned total;
    bool transcript;
    char text[2];
    if (s_phase != IDLE || !app_life_note(index, &note) || !note.used ||
        !app_cloud_copy(&revision, 0, text, sizeof(text), &total, &transcript) || !total)
        return false;
    app_runtime_storage_read(&sd);
    if (sd.state != APP_STORAGE_READY || !app_media_acquire(APP_MEDIA_ATTACHMENTS))
        return false;
    s_note = index;
    s_note_revision = app_life_revision();
    s_cloud_revision = revision;
    s_total = total;
    s_generation = sd.generation;
    s_offset = s_attempt = 0;
    s_pending = s_open = s_failed = s_cancel = false;
    s_started = app_platform_time_ms();
    /* CREATE_NEW, including collisions after reboot; never overwrite an existing export. */
    s_name = s_started;
    s_phase = DIRECTORY;
    s_status = "Saving completed cloud text...";
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云回复导出为笔记附件：推进一个状态机步骤（app_note_export_step）。
 * EN: Cloud result export to note attachments: advance one state-machine step (app_note_export_step).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_runtime_storage_read, app_platform_time_ms, app_storage_take, finish, app_life_revision, snprintf, app_life_attach, memset, strcpy, app_cloud_copy ...
 * 异步 / Async: 入队成功不是磁盘成功；后续取回复才知道结果。 / Enqueue success is not disk completion; consume the reply.
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
void app_note_export_step(void)
{
    app_storage_snapshot_t sd;
    app_file_request_t q;
    app_file_reply_t a;
    bool transcript;
    unsigned total;
    if (s_phase == IDLE)
        return;
    app_runtime_storage_read(&sd);
    if ((uint32_t)(app_platform_time_ms() - s_started) >= 30000U)
        s_cancel = true;
    if (s_pending)
    {
        if (!app_storage_take(APP_STORAGE_MEDIA, &a))
            return;
        s_pending = false;
        if (s_phase == OPEN && a.status == APP_FILE_OK)
            s_open = true;
        if (s_phase == CLOSE)
            s_open = false;
        if (sd.state != APP_STORAGE_READY || sd.generation != s_generation)
        {
            /* Storage owner invalidates all handles on generation change. */
            finish("SD changed; note unchanged");
            return;
        }
        switch (s_phase)
        {
        case DIRECTORY:
            if (a.status != APP_FILE_OK && a.status != APP_FILE_EXISTS)
                s_failed = true;
            s_phase = OPEN;
            break;
        case OPEN:
            if (a.status == APP_FILE_EXISTS && ++s_attempt < 32U)
            {
                ++s_name;
                break;
            }
            if (a.status != APP_FILE_OK)
                s_failed = true;
            s_phase = WRITE;
            break;
        case WRITE:
            if (a.status != APP_FILE_OK || a.size_bytes != s_chunk)
                s_failed = true;
            else
                s_offset += s_chunk;
            if (s_offset == s_total)
                s_phase = SYNC;
            break;
        case SYNC:
            if (a.status != APP_FILE_OK)
                s_failed = true;
            s_phase = CLOSE;
            break;
        case CLOSE:
            if (a.status != APP_FILE_OK)
                s_failed = true;
            s_phase = RENAME;
            break;
        case RENAME:
            if (a.status == APP_FILE_OK && !s_cancel && app_life_revision() == s_note_revision)
            {
                snprintf(s_path, sizeof(s_path), "books/AI%08lX.txt", (unsigned long)s_name);
                finish(app_life_attach(s_note, s_path, false)
                           ? "Text file saved; note journal saving"
                           : "File saved; note changed");
            }
            else
                finish("Export not attached; note unchanged");
            return;
        default:
            break;
        }
    }
    if (sd.state != APP_STORAGE_READY || sd.generation != s_generation)
    {
        finish("SD changed; note unchanged");
        return;
    }
    if (app_life_revision() != s_note_revision)
        s_cancel = true;
    if (s_failed || s_cancel)
    {
        if (s_open)
            s_phase = CLOSE;
        else
        {
            finish(s_failed ? "Export failed; note unchanged" : "Export cancelled; note unchanged");
            return;
        }
    }
    memset(&q, 0, sizeof(q));
    q.generation = s_generation;
    switch (s_phase)
    {
    case DIRECTORY:
        q.operation = APP_FILE_MKDIR;
        strcpy(q.path, "books");
        break;
    case OPEN:
        q.operation = APP_FILE_CREATE_NEW;
        snprintf(s_path, sizeof(s_path), "books/AI%08lX.part", (unsigned long)s_name);
        strcpy(q.path, s_path);
        break;
    case WRITE:
        if (!app_cloud_copy(&s_cloud_revision, s_offset, (char *)q.data, sizeof(q.data), &total,
                            &transcript) ||
            total != s_total)
        {
            s_cancel = true;
            return;
        }
        s_chunk = s_total - s_offset;
        if (s_chunk > sizeof(q.data) - 1)
            s_chunk = sizeof(q.data) - 1;
        q.operation = APP_FILE_WRITE;
        q.size_bytes = (uint16_t)s_chunk;
        break;
    case SYNC:
        q.operation = APP_FILE_SYNC;
        break;
    case CLOSE:
        q.operation = APP_FILE_CLOSE;
        break;
    case RENAME:
        q.operation = APP_FILE_RENAME;
        strcpy(q.path, s_path);
        snprintf((char *)q.data, sizeof(q.data), "books/AI%08lX.txt", (unsigned long)s_name);
        q.size_bytes = (uint16_t)(strlen((char *)q.data) + 1U);
        break;
    default:
        return;
    }
    s_pending = app_storage_submit(APP_STORAGE_MEDIA, &q);
}
