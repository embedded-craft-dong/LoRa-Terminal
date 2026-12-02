/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_storage_backend.c
 * ZH: storage_backend 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for storage_backend.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_storage_port.h"
#include "ff.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
FATFS SDFatFS;
char SDPath[] = "0:";
static bool short_write, close_error, chinese, bulk_mode;
static unsigned read_calls, read_limit, read_fail_at;
static uint8_t *borrowed;
static uint32_t file_position;
static unsigned file_length = 100U;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage_backend 主机测试替身/断言中的辅助函数 ff_convert；具体数据流见下面的调用和返回分支。
 * EN: Helper ff_convert in Host test fixtures and assertions for storage_backend; see calls and return branches for its data flow.
 * 参数 / Parameters: WCHAR c, UINT direction
 * 返回类型 / Return type: WCHAR
 */
WCHAR ff_convert(WCHAR c, UINT direction)
{
    if (c < 128U)
        return c;
    if (direction == 0U && c == 0x4E2DU)
        return 0xD6D0U;
    if (direction == 1U && c == 0xD6D0U)
        return 0x4E2DU;
    return 0U;
}
static unsigned resets, syncs, seeks;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage_backend 主机测试替身/断言中的辅助函数 f_opendir；具体数据流见下面的调用和返回分支。
 * EN: Helper f_opendir in Host test fixtures and assertions for storage_backend; see calls and return branches for its data flow.
 * 参数 / Parameters: DIR *d, const char *p
 * 返回类型 / Return type: FRESULT
 */
FRESULT f_opendir(DIR *d, const char *p)
{
    (void)d;
    (void)p;
    return FR_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage_backend 主机测试替身/断言中的辅助函数 f_readdir；具体数据流见下面的调用和返回分支。
 * EN: Helper f_readdir in Host test fixtures and assertions for storage_backend; see calls and return branches for its data flow.
 * 参数 / Parameters: DIR *d, FILINFO *i
 * 返回类型 / Return type: FRESULT
 * 阅读下游调用 / Follow calls: strcpy
 */
FRESULT f_readdir(DIR *d, FILINFO *i)
{
    (void)d;
    strcpy(i->fname, chinese ? "\xD6\xD0.txt" : "test.r56");
    i->fattrib = 0;
    return FR_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage_backend 主机测试替身/断言中的辅助函数 f_closedir；具体数据流见下面的调用和返回分支。
 * EN: Helper f_closedir in Host test fixtures and assertions for storage_backend; see calls and return branches for its data flow.
 * 参数 / Parameters: DIR *d
 * 返回类型 / Return type: FRESULT
 */
FRESULT f_closedir(DIR *d)
{
    (void)d;
    return FR_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage_backend 主机测试替身/断言中的辅助函数 app_sd_transport_reset；具体数据流见下面的调用和返回分支。
 * EN: Helper app_sd_transport_reset in Host test fixtures and assertions for storage_backend; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 */
void app_sd_transport_reset(void)
{
    resets++;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage_backend 主机测试替身/断言中的辅助函数 f_mount；具体数据流见下面的调用和返回分支。
 * EN: Helper f_mount in Host test fixtures and assertions for storage_backend; see calls and return branches for its data flow.
 * 参数 / Parameters: FATFS *f, const char *p, BYTE m
 * 返回类型 / Return type: FRESULT
 */
FRESULT f_mount(FATFS *f, const char *p, BYTE m)
{
    (void)f;
    (void)p;
    (void)m;
    return FR_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage_backend 主机测试替身/断言：打开（f_open）。
 * EN: Host test fixtures and assertions for storage_backend: open (f_open).
 * 参数 / Parameters: FIL *f, const char *p, BYTE m
 * 返回类型 / Return type: FRESULT
 * 阅读下游调用 / Follow calls: assert, strcmp
 */
FRESULT f_open(FIL *f, const char *p, BYTE m)
{
    assert(!strcmp(p, chinese ? "0:/books/\xD6\xD0.txt" : "0:/voice/test.wav"));
    (void)m;
    f->size = file_length;
    file_position = 0U;
    return FR_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage_backend 主机测试替身/断言：关闭/释放（f_close）。
 * EN: Host test fixtures and assertions for storage_backend: close/release (f_close).
 * 参数 / Parameters: FIL *f
 * 返回类型 / Return type: FRESULT
 */
FRESULT f_close(FIL *f)
{
    (void)f;
    return close_error ? FR_DISK_ERR : FR_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage_backend 主机测试替身/断言：读取（f_read）。
 * EN: Host test fixtures and assertions for storage_backend: read (f_read).
 * 参数 / Parameters: FIL *f, void *d, UINT n, UINT *c
 * 返回类型 / Return type: FRESULT
 */
FRESULT f_read(FIL *f, void *d, UINT n, UINT *c)
{
    (void)f;
    if (bulk_mode) {
        unsigned i, amount = n;
        ++read_calls;
        assert(d != borrowed); /* Aligned CPU-only destination must use SRAM reply scratch. */
        assert(n <= APP_STORAGE_BLOCK_BYTES);
        if (read_fail_at && read_calls == read_fail_at) { *c = 0; return FR_DISK_ERR; }
        if (read_limit && amount > read_limit) amount = read_limit;
        for (i = 0; i < amount; ++i) ((uint8_t *)d)[i] = (uint8_t)(file_position++);
        *c = amount;
        return FR_OK;
    }
    *(uint8_t *)d = 42;
    *c = 1;
    return FR_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage_backend 主机测试替身/断言：写入（f_write）。
 * EN: Host test fixtures and assertions for storage_backend: write (f_write).
 * 参数 / Parameters: FIL *f, const void *d, UINT n, UINT *c
 * 返回类型 / Return type: FRESULT
 */
FRESULT f_write(FIL *f, const void *d, UINT n, UINT *c)
{
    (void)f;
    (void)d;
    *c = short_write ? n - 1 : n;
    return FR_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage_backend 主机测试替身/断言中的辅助函数 f_lseek；具体数据流见下面的调用和返回分支。
 * EN: Helper f_lseek in Host test fixtures and assertions for storage_backend; see calls and return branches for its data flow.
 * 参数 / Parameters: FIL *f, uint32_t p
 * 返回类型 / Return type: FRESULT
 */
FRESULT f_lseek(FIL *f, uint32_t p)
{
    (void)f;
    file_position = p;
    seeks++;
    return FR_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage_backend 主机测试替身/断言中的辅助函数 f_sync；具体数据流见下面的调用和返回分支。
 * EN: Helper f_sync in Host test fixtures and assertions for storage_backend; see calls and return branches for its data flow.
 * 参数 / Parameters: FIL *f
 * 返回类型 / Return type: FRESULT
 */
FRESULT f_sync(FIL *f)
{
    (void)f;
    syncs++;
    return FR_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage_backend 主机测试替身/断言中的辅助函数 f_mkdir；具体数据流见下面的调用和返回分支。
 * EN: Helper f_mkdir in Host test fixtures and assertions for storage_backend; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *p
 * 返回类型 / Return type: FRESULT
 */
FRESULT f_mkdir(const char *p)
{
    (void)p;
    return FR_EXIST;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage_backend 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for storage_backend: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: assert, app_storage_port_mount, strcpy, app_storage_port_execute, app_storage_port_unmount, strcmp, puts
 */
int main(void)
{
    app_file_request_t q = {0};
    app_file_reply_t a = {0};
    assert(!app_storage_port_mount());
    strcpy(q.path, "voice/test.wav");
    q.operation = APP_FILE_OPEN_READ;
    app_storage_port_execute(APP_STORAGE_MEDIA, &q, &a);
    assert(a.status == APP_FILE_OK && a.file_size_bytes == 100);
    app_storage_port_execute(APP_STORAGE_MEDIA, &q, &a);
    assert(a.status == APP_FILE_BACKEND_ERROR);
    q.operation = APP_FILE_SYNC;
    app_storage_port_execute(APP_STORAGE_MEDIA, &q, &a);
    assert(a.status == APP_FILE_OK && syncs == 0);
    q.operation = APP_FILE_READ;
    q.size_bytes = 2;
    app_storage_port_execute(APP_STORAGE_MEDIA, &q, &a);
    assert(a.size_bytes == 1 && a.data[0] == 42);
    q.operation = APP_FILE_SEEK;
    q.offset_bytes = 101;
    app_storage_port_execute(APP_STORAGE_MEDIA, &q, &a);
    assert(a.status == APP_FILE_BACKEND_ERROR && seeks == 0);
    q.offset_bytes = 100;
    app_storage_port_execute(APP_STORAGE_MEDIA, &q, &a);
    assert(a.status == APP_FILE_OK && seeks == 1);
    q.operation = APP_FILE_CLOSE;
    close_error = true;
    app_storage_port_execute(APP_STORAGE_MEDIA, &q, &a);
    assert(a.status == APP_FILE_BACKEND_ERROR);
    close_error = false;
    q.operation = APP_FILE_READ;
    app_storage_port_execute(APP_STORAGE_MEDIA, &q, &a);
    assert(a.status == APP_FILE_BACKEND_ERROR);
    q.operation = APP_FILE_CREATE_NEW;
    app_storage_port_execute(APP_STORAGE_AUDIO, &q, &a);
    assert(a.status == APP_FILE_OK);
    q.operation = APP_FILE_WRITE;
    short_write = true;
    app_storage_port_execute(APP_STORAGE_AUDIO, &q, &a);
    assert(a.status == APP_FILE_BACKEND_ERROR && a.size_bytes == 1);
    q.operation = APP_FILE_SYNC;
    app_storage_port_execute(APP_STORAGE_AUDIO, &q, &a);
    assert(syncs == 1);
    app_storage_port_unmount();
    assert(resets == 2);
    q.operation = APP_FILE_WRITE;
    app_storage_port_execute(APP_STORAGE_AUDIO, &q, &a);
    assert(a.status == APP_FILE_BACKEND_ERROR);
    q.operation = APP_FILE_MKDIR;
    app_storage_port_execute(APP_STORAGE_AUDIO, &q, &a);
    assert(a.status == APP_FILE_EXISTS);
    q.operation = APP_FILE_DIR_OPEN;
    app_storage_port_execute(APP_STORAGE_MEDIA, &q, &a);
    assert(a.status == APP_FILE_OK);
    q.operation = APP_FILE_DIR_NEXT;
    app_storage_port_execute(APP_STORAGE_MEDIA, &q, &a);
    assert(a.size_bytes == 8 && !a.directory && !strcmp((char *)a.data, "test.r56"));
    q.operation = APP_FILE_DIR_CLOSE;
    app_storage_port_execute(APP_STORAGE_MEDIA, &q, &a);
    assert(a.status == APP_FILE_OK);
    q.operation = APP_FILE_DIR_NEXT;
    app_storage_port_execute(APP_STORAGE_MEDIA, &q, &a);
    assert(a.status != APP_FILE_OK);
    chinese = true;
    strcpy(q.path, "books/\xE4\xB8\xAD.txt");
    q.operation = APP_FILE_OPEN_READ;
    app_storage_port_execute(APP_STORAGE_MEDIA, &q, &a);
    assert(a.status == APP_FILE_OK);
    q.operation = APP_FILE_CLOSE;
    app_storage_port_execute(APP_STORAGE_MEDIA, &q, &a);
    q.operation = APP_FILE_DIR_OPEN;
    app_storage_port_execute(APP_STORAGE_MEDIA, &q, &a);
    q.operation = APP_FILE_DIR_NEXT;
    app_storage_port_execute(APP_STORAGE_MEDIA, &q, &a);
    assert(a.status == APP_FILE_OK && !strcmp((char *)a.data, "\xE4\xB8\xAD.txt"));
    q.operation = APP_FILE_OPEN_READ;
    strcpy(q.path, "books/\xC0\xAF.txt");
    app_storage_port_execute(APP_STORAGE_MEDIA, &q, &a);
    assert(a.status == APP_FILE_INVALID);
    strcpy(q.path, "books/\xF0\x9F\x98\x80.txt");
    app_storage_port_execute(APP_STORAGE_MEDIA, &q, &a);
    assert(a.status == APP_FILE_INVALID);
    {
        uint32_t aligned[APP_STORAGE_BULK_BYTES / 4U];
        unsigned i;
        chinese = false;
        file_length = 10000U;
        strcpy(q.path, "voice/test.wav");
        q.operation = APP_FILE_OPEN_READ;
        app_storage_port_execute(APP_STORAGE_MEDIA, &q, &a);
        assert(a.status == APP_FILE_OK);
        q.operation = APP_FILE_READ_AT_BULK;
        q.offset_bytes = 37U;
        q.size_bytes = APP_STORAGE_BULK_BYTES;
        q.read_buffer = borrowed = (uint8_t *)aligned;
        bulk_mode = true;
        app_storage_port_execute(APP_STORAGE_MEDIA, &q, &a);
        assert(a.status == APP_FILE_OK && a.size_bytes == 4096U && read_calls == 8U);
        for (i = 0; i < 4096U; ++i) assert(borrowed[i] == (uint8_t)(37U + i));
        q.operation = APP_FILE_READ_BULK;
        read_calls = 0U; read_limit = 17U;
        app_storage_port_execute(APP_STORAGE_MEDIA, &q, &a);
        assert(a.status == APP_FILE_OK && a.size_bytes == 17U && read_calls == 1U);
        read_limit = 0U; read_calls = 0U; read_fail_at = 3U;
        app_storage_port_execute(APP_STORAGE_MEDIA, &q, &a);
        assert(a.status == APP_FILE_BACKEND_ERROR && a.size_bytes == 1024U);
        read_fail_at = 0U;
        q.size_bytes = APP_STORAGE_BULK_BYTES + 1U;
        app_storage_port_execute(APP_STORAGE_MEDIA, &q, &a);
        assert(a.status == APP_FILE_BACKEND_ERROR && a.size_bytes == 0U);
        q.size_bytes = 1U; q.read_buffer = NULL;
        app_storage_port_execute(APP_STORAGE_MEDIA, &q, &a);
        assert(a.status == APP_FILE_BACKEND_ERROR && a.size_bytes == 0U);
    }
    puts("PASS: FatFs bounded bulk CPU bounce/exact bytes/short read/partial failure, adapter short write, channel ownership, close error invalidation, removal, "
         "seek bounds, readonly sync");
    return 0;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: storage_backend 主机测试替身/断言中的辅助函数 f_rename；具体数据流见下面的调用和返回分支。
 * EN: Helper f_rename in Host test fixtures and assertions for storage_backend; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *a, const char *b
 * 返回类型 / Return type: FRESULT
 */
FRESULT f_rename(const char *a, const char *b)
{
    (void)a;
    (void)b;
    return FR_OK;
}
