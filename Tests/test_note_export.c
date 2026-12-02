/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_note_export.c
 * ZH: note_export 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for note_export.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_note_export.h"
#include "app_life.h"
#include "app_media.h"
#include "app_cloud.h"
#include "app_runtime.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static app_storage_snapshot_t sd;
static app_file_request_t request;
static bool held, pending, file, fail_write, hold, changed;
static unsigned revision = 1, note_revision = 1, attached, length, collisions, published;
static uint32_t tick;
static char content[1401], disk[1500];
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: note_export 主机测试替身/断言中的辅助函数 app_platform_time_ms；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_time_ms in Host test fixtures and assertions for note_export; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 */
uint32_t app_platform_time_ms(void)
{
    return tick;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: note_export 主机测试替身/断言：读取（app_runtime_storage_read）。
 * EN: Host test fixtures and assertions for note_export: read (app_runtime_storage_read).
 * 参数 / Parameters: app_storage_snapshot_t *out
 * 返回类型 / Return type: void
 */
void app_runtime_storage_read(app_storage_snapshot_t *out)
{
    *out = sd;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: note_export 主机测试替身/断言中的辅助函数 app_media_acquire；具体数据流见下面的调用和返回分支。
 * EN: Helper app_media_acquire in Host test fixtures and assertions for note_export; see calls and return branches for its data flow.
 * 参数 / Parameters: app_media_owner_t owner
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert
 */
bool app_media_acquire(app_media_owner_t owner)
{
    assert(owner == APP_MEDIA_ATTACHMENTS);
    if (held)
        return false;
    held = true;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: note_export 主机测试替身/断言中的辅助函数 app_media_release；具体数据流见下面的调用和返回分支。
 * EN: Helper app_media_release in Host test fixtures and assertions for note_export; see calls and return branches for its data flow.
 * 参数 / Parameters: app_media_owner_t owner
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: assert
 */
void app_media_release(app_media_owner_t owner)
{
    assert(owner == APP_MEDIA_ATTACHMENTS && held && !pending);
    held = false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: note_export 主机测试替身/断言中的辅助函数 app_life_note；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_note in Host test fixtures and assertions for note_export; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned index, LifeNote *out
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_life_note(unsigned index, LifeNote *out)
{
    memset(out, 0, sizeof(*out));
    out->used = 1;
    return index < 8;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: note_export 主机测试替身/断言中的辅助函数 app_life_revision；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_revision in Host test fixtures and assertions for note_export; see calls and return branches for its data flow.
 * 返回类型 / Return type: unsigned
 */
unsigned app_life_revision(void)
{
    return note_revision;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: note_export 主机测试替身/断言中的辅助函数 app_life_attach；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_attach in Host test fixtures and assertions for note_export; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned index, const char *path, bool voice
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert, strstr
 */
bool app_life_attach(unsigned index, const char *path, bool voice)
{
    assert(index < 8 && !voice && !file && published && strstr(path, ".txt"));
    ++attached;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: note_export 主机测试替身/断言：复制（app_cloud_copy）。
 * EN: Host test fixtures and assertions for note_export: copy (app_cloud_copy).
 * 参数 / Parameters: uint32_t *rev, unsigned offset, char *out, unsigned cap, unsigned *total, bool *transcript
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memcpy
 */
bool app_cloud_copy(uint32_t *rev, unsigned offset, char *out, unsigned cap, unsigned *total,
                    bool *transcript)
{
    unsigned n = sizeof(content) - 1;
    if (changed || (*rev && *rev != revision) || offset > n)
        return false;
    *rev = revision;
    *total = n;
    *transcript = false;
    n -= offset;
    if (n >= cap)
        n = cap - 1;
    memcpy(out, content + offset, n);
    out[n] = 0;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 复制文件请求到空闲邮箱；成功仅表示入队，不表示文件操作完成。
 * EN: Copy a request into an idle mailbox; acceptance does not mean file I/O completed.
 * 参数 / Parameters: app_storage_client_t client, const app_file_request_t *q
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert
 */
bool app_storage_submit(app_storage_client_t client, const app_file_request_t *q)
{
    assert(client == APP_STORAGE_MEDIA && held && !pending);
    request = *q;
    pending = true;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 只取走已完成邮箱中的回复，随后通道才重新可用。
 * EN: Consume a completed reply before the mailbox can be reused.
 * 参数 / Parameters: app_storage_client_t client, app_file_reply_t *out
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert, memset, strstr, memcpy, memcmp
 */
bool app_storage_take(app_storage_client_t client, app_file_reply_t *out)
{
    assert(client == APP_STORAGE_MEDIA);
    if (!pending || hold)
        return false;
    pending = false;
    memset(out, 0, sizeof(*out));
    out->status = APP_FILE_OK;
    if (request.generation != sd.generation)
    {
        file = false;
        out->status = APP_FILE_STALE_MEDIA;
        return true;
    }
    switch (request.operation)
    {
    case APP_FILE_MKDIR:
        out->status = APP_FILE_EXISTS;
        break;
    case APP_FILE_CREATE_NEW:
        assert(!file && strstr(request.path, ".part"));
        if (collisions)
        {
            --collisions;
            out->status = APP_FILE_EXISTS;
        }
        else
        {
            file = true;
            length = 0;
        }
        break;
    case APP_FILE_WRITE:
        assert(file && length + request.size_bytes < sizeof(disk));
        if (fail_write)
            out->status = APP_FILE_BACKEND_ERROR;
        else
        {
            memcpy(disk + length, request.data, request.size_bytes);
            length += request.size_bytes;
            out->size_bytes = request.size_bytes;
        }
        break;
    case APP_FILE_SYNC:
        assert(file);
        break;
    case APP_FILE_CLOSE:
        assert(file);
        file = false;
        break;
    case APP_FILE_RENAME:
        assert(!file && length == sizeof(content) - 1 && !memcmp(disk, content, length));
        ++published;
        break;
    default:
        assert(0);
    }
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: note_export 主机测试替身/断言中的辅助函数 pump；具体数据流见下面的调用和返回分支。
 * EN: Helper pump in Host test fixtures and assertions for note_export; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_note_export_busy, app_note_export_step, assert
 */
static void pump(void)
{
    unsigned i;
    for (i = 0; i < 200 && app_note_export_busy(); ++i)
        app_note_export_step();
    assert(!app_note_export_busy() && !held && !pending && !file);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: note_export 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for note_export: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: memset, assert, app_note_export_start, pump, app_note_export_step, app_note_export_cancel, app_note_export_busy, puts
 */
int main(void)
{
    unsigned i;
    memset(content, 'a', sizeof(content) - 1);
    sd.state = APP_STORAGE_READY;
    sd.generation = 1;
    collisions = 2;
    assert(app_note_export_start(0));
    assert(!app_note_export_start(1));
    pump();
    assert(attached == 1 && published == 1);
    fail_write = true;
    assert(app_note_export_start(1));
    pump();
    assert(attached == 1 && published == 1);
    fail_write = false;
    assert(app_note_export_start(1));
    for (i = 0; i < 4; ++i)
        app_note_export_step();
    changed = true;
    pump();
    changed = false;
    assert(attached == 1 && published == 1);
    assert(app_note_export_start(1));
    app_note_export_step();
    hold = true;
    app_note_export_cancel();
    app_note_export_step();
    assert(app_note_export_busy() && held);
    hold = false;
    pump();
    assert(attached == 1);
    assert(app_note_export_start(1));
    app_note_export_step();
    ++sd.generation;
    pump();
    assert(attached == 1);
    assert(app_note_export_start(1));
    ++note_revision;
    pump();
    assert(attached == 1);
    tick = UINT32_MAX - 15000;
    assert(app_note_export_start(1));
    tick += 30001U;
    pump();
    assert(attached == 1);
    puts("PASS note export: chunk consistency, collision, close-before-publish, errors, changing "
         "cloud/note, pending cancellation, card generation and timeout wrap");
    return 0;
}
