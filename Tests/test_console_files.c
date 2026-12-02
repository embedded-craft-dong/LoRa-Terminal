/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_console_files.c
 * ZH: console_files 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for console_files.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_console_files.h"
#include "app_storage.h"
#include "app_runtime.h"
#include "app_audio.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t disk[1024];
static unsigned length, pos, dir_index;
static bool pending, opened, dir, renamed, fail_write, fail_sync, hold;
static uint32_t tick;
static app_file_request_t q;
static app_storage_snapshot_t sd = {APP_STORAGE_READY, 1, 0};
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console_files 主机测试替身/断言中的辅助函数 app_platform_time_ms；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_time_ms in Host test fixtures and assertions for console_files; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 */
uint32_t app_platform_time_ms(void)
{
    return tick;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console_files 主机测试替身/断言：读取（app_runtime_storage_read）。
 * EN: Host test fixtures and assertions for console_files: read (app_runtime_storage_read).
 * 参数 / Parameters: app_storage_snapshot_t *s
 * 返回类型 / Return type: void
 */
void app_runtime_storage_read(app_storage_snapshot_t *s)
{
    *s = sd;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console_files 主机测试替身/断言：读取（app_audio_read）。
 * EN: Host test fixtures and assertions for console_files: read (app_audio_read).
 * 参数 / Parameters: app_audio_snapshot_t *s
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset, strcpy
 */
bool app_audio_read(app_audio_snapshot_t *s)
{
    memset(s, 0, sizeof(*s));
    strcpy(s->path, "voice/REC0001.wav");
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 复制文件请求到空闲邮箱；成功仅表示入队，不表示文件操作完成。
 * EN: Copy a request into an idle mailbox; acceptance does not mean file I/O completed.
 * 参数 / Parameters: app_storage_client_t c, const app_file_request_t *r
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert
 */
bool app_storage_submit(app_storage_client_t c, const app_file_request_t *r)
{
    assert(c == APP_STORAGE_PC && !pending);
    q = *r;
    pending = true;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 只取走已完成邮箱中的回复，随后通道才重新可用。
 * EN: Consume a completed reply before the mailbox can be reused.
 * 参数 / Parameters: app_storage_client_t c, app_file_reply_t *r
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert, memset, memcpy, strcpy
 */
bool app_storage_take(app_storage_client_t c, app_file_reply_t *r)
{
    unsigned n = q.size_bytes;
    assert(c == APP_STORAGE_PC);
    if (!pending || hold)
        return false;
    pending = false;
    memset(r, 0, sizeof(*r));
    r->status = APP_FILE_OK;
    if (q.generation != sd.generation)
    {
        r->status = APP_FILE_STALE_MEDIA;
        return true;
    }
    switch (q.operation)
    {
    case APP_FILE_MKDIR:
        r->status = APP_FILE_EXISTS;
        break;
    case APP_FILE_REPLACE:
        assert(!opened);
        opened = true;
        pos = length = 0;
        renamed = false;
        break;
    case APP_FILE_OPEN_READ:
        assert(!opened);
        opened = true;
        pos = 0;
        r->file_size_bytes = length;
        break;
    case APP_FILE_WRITE:
        assert(opened && pos + n <= 1024);
        if (fail_write)
        {
            r->status = APP_FILE_BACKEND_ERROR;
            break;
        }
        memcpy(disk + pos, q.data, n);
        pos += n;
        length = pos;
        r->size_bytes = n;
        break;
    case APP_FILE_SYNC:
        assert(opened);
        if (fail_sync)
            r->status = APP_FILE_BACKEND_ERROR;
        break;
    case APP_FILE_CLOSE:
        assert(opened);
        opened = false;
        break;
    case APP_FILE_READ_AT:
        assert(opened && q.offset_bytes <= length);
        pos = q.offset_bytes;
        if (n > length - pos)
            n = length - pos;
        memcpy(r->data, disk + pos, n);
        r->size_bytes = n;
        break;
    case APP_FILE_RENAME:
        assert(!opened);
        if (renamed)
            r->status = APP_FILE_EXISTS;
        else
            renamed = true;
        break;
    case APP_FILE_DIR_OPEN:
        assert(!dir);
        dir = true;
        dir_index = 0;
        break;
    case APP_FILE_DIR_NEXT:
        assert(dir);
        if (dir_index++ < 3)
        {
            strcpy((char *)r->data, "test.txt");
            r->size_bytes = 8;
        }
        break;
    case APP_FILE_DIR_CLOSE:
        assert(dir);
        dir = false;
        break;
    default:
        assert(0);
    }
    return true;
}
static char reply[256];
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console_files 主机测试替身/断言中的辅助函数 run；具体数据流见下面的调用和返回分支。
 * EN: Helper run in Host test fixtures and assertions for console_files; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *s
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: assert, app_console_files_command, app_console_files_step, app_console_files_reply
 */
static void run(const char *s)
{
    unsigned i;
    assert(app_console_files_command(s));
    reply[0] = 0;
    for (i = 0; i < 100; i++)
    {
        app_console_files_step();
        if (app_console_files_reply(reply, sizeof(reply)))
            return;
    }
    assert(0);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console_files 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for console_files: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: assert, app_console_files_command, run, strcmp, strstr, memcmp, app_console_files_step, app_console_files_reply, app_console_files_quiesce, puts
 */
int main(void)
{
    unsigned i;
    assert(!app_console_files_command("PING"));
    run("file begin test.txt 5 3610a686");
    assert(!strcmp(reply, "OK 0\r\n"));
    run("file chunk 0 68656c6c6f");
    assert(!strcmp(reply, "OK 5\r\n") && opened);
    run("file chunk 0 68656c6c6f");
    assert(strstr(reply, "offset 5"));
    run("file end");
    assert(!strcmp(reply, "OK saved\r\n") && renamed && !opened && length == 5 &&
           !memcmp(disk, "hello", 5));
    run("file read test.txt 0");
    assert(strstr(reply, "DATA 5 0 68656c6c6f") && !opened);
    run("file read test.txt 6");
    assert(strstr(reply, "ERR") && !opened);
    run("file list");
    assert(strstr(reply, "FILES|test.txt") && !dir);
    run("file begin ../bad 4 0");
    assert(strstr(reply, "ERR") && !opened);
    run("file begin bad.txt 5 0");
    run("file chunk 0 68656c6c6f");
    run("file end");
    assert(strstr(reply, "CRC") && !opened && !renamed);
    run("file begin short.txt 1 0");
    fail_write = true;
    run("file chunk 0 ff");
    assert(strstr(reply, "write") && !opened);
    fail_write = false;
    run("file begin sync.txt 1 0");
    fail_sync = true;
    run("file chunk 0 ff");
    assert(strstr(reply, "sync") && !opened);
    fail_sync = false;
    run("file begin timeout.txt 1 0");
    tick += 30001;
    for (i = 0; i < 10; i++)
        app_console_files_step();
    assert(app_console_files_reply(reply, sizeof(reply)) && strstr(reply, "timeout") && !opened);
    assert(app_console_files_command("file begin cancel.txt 1 0"));
    app_console_files_step();
    hold = true;
    assert(!app_console_files_quiesce());
    hold = false;
    for (i = 0; i < 10; i++)
        if (app_console_files_quiesce())
            break;
    assert(i < 10 && !opened && !dir);
    app_console_files_reply(reply, sizeof(reply));
    run("file begin card.txt 1 0");
    assert(app_console_files_command("file chunk 0 ff"));
    app_console_files_step();
    ++sd.generation;
    opened = false;
    app_console_files_step();
    assert(app_console_files_reply(reply, sizeof(reply)) && strstr(reply, "card"));
    puts("PASS USB files: async copied chunks/sync/CRC/rename, bounded read/list, traversal "
         "rejection, short/error writes, timeout, pending cancellation, card generation");
    return 0;
}
