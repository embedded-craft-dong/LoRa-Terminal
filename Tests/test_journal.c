/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_journal.c
 * ZH: journal 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for journal.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_journal.h"
#include "app_runtime.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct
{
    uint32_t magic, seq;
    uint8_t body[1024];
    uint32_t sum;
} record_t;
static record_t value, copy;
static app_journal_t journal;
static uint8_t disk[2][sizeof(record_t)];
static unsigned sizes[2], slot, pos;
static bool pending, opened, corrupt, fail_sync;
static uint32_t tick;
static app_file_request_t request;
static app_storage_snapshot_t sd;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: journal 主机测试替身/断言中的辅助函数 app_platform_time_ms；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_time_ms in Host test fixtures and assertions for journal; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 */
uint32_t app_platform_time_ms(void)
{
    return tick;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: journal 主机测试替身/断言：读取（app_runtime_storage_read）。
 * EN: Host test fixtures and assertions for journal: read (app_runtime_storage_read).
 * 参数 / Parameters: app_storage_snapshot_t *v
 * 返回类型 / Return type: void
 */
void app_runtime_storage_read(app_storage_snapshot_t *v)
{
    *v = sd;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: journal 主机测试替身/断言：计算校验值（checksum）。
 * EN: Host test fixtures and assertions for journal: calculate checksum (checksum).
 * 参数 / Parameters: const record_t *v
 * 返回类型 / Return type: uint32_t
 */
static uint32_t checksum(const record_t *v)
{
    uint32_t s = v->magic ^ v->seq;
    unsigned i;
    for (i = 0; i < 1024; i++)
        s = s * 33 + v->body[i];
    return s;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: journal 主机测试替身/断言：校验有效性（valid）。
 * EN: Host test fixtures and assertions for journal: validate (valid).
 * 参数 / Parameters: const void *p
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: checksum
 */
static bool valid(const void *p)
{
    const record_t *v = p;
    return v->magic == 0x12345678 && v->sum == checksum(v);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: journal 主机测试替身/断言：补齐记录元数据和校验（seal）。
 * EN: Host test fixtures and assertions for journal: seal record metadata and checksum (seal).
 * 参数 / Parameters: void *p, uint32_t seq
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: checksum
 */
static void seal(void *p, uint32_t seq)
{
    record_t *v = p;
    v->magic = 0x12345678;
    v->seq = seq;
    v->sum = checksum(v);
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
    assert(c == APP_STORAGE_PERSONAL && !pending);
    request = *q;
    pending = true;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 只取走已完成邮箱中的回复，随后通道才重新可用。
 * EN: Consume a completed reply before the mailbox can be reused.
 * 参数 / Parameters: app_storage_client_t c, app_file_reply_t *a
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert, memset, memcpy
 */
bool app_storage_take(app_storage_client_t c, app_file_reply_t *a)
{
    unsigned n = request.size_bytes;
    assert(c == APP_STORAGE_PERSONAL);
    if (!pending)
        return false;
    pending = false;
    memset(a, 0, sizeof(*a));
    a->status = APP_FILE_OK;
    if (request.generation != sd.generation)
    {
        a->status = APP_FILE_STALE_MEDIA;
        return true;
    }
    switch (request.operation)
    {
    case APP_FILE_OPEN_READ:
    case APP_FILE_REPLACE:
        assert(!opened);
        slot = request.path[0] == 'b';
        pos = 0;
        opened = true;
        if (request.operation == APP_FILE_REPLACE)
            sizes[slot] = 0;
        a->file_size_bytes = sizes[slot];
        break;
    case APP_FILE_READ:
        assert(opened);
        if (n > sizes[slot] - pos)
            n = sizes[slot] - pos;
        memcpy(a->data, disk[slot] + pos, n);
        if (n && corrupt)
            a->data[0] ^= 1;
        pos += n;
        a->size_bytes = n;
        break;
    case APP_FILE_WRITE:
        assert(opened && pos + n <= sizeof(value));
        memcpy(disk[slot] + pos, request.data, n);
        pos += n;
        sizes[slot] = pos;
        a->size_bytes = n;
        break;
    case APP_FILE_SYNC:
        assert(opened);
        if (fail_sync)
            a->status = APP_FILE_BACKEND_ERROR;
        break;
    case APP_FILE_CLOSE:
        opened = false;
        break;
    default:
        assert(0);
    }
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: journal 主机测试替身/断言：初始化（init）。
 * EN: Host test fixtures and assertions for journal: initialize (init).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memset, app_journal_init
 */
static void init(void)
{
    memset(&value, 0, sizeof(value));
    app_journal_init(&journal, APP_STORAGE_PERSONAL, "a", "b", &value, &copy, sizeof(value), valid,
                     seal);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: journal 主机测试替身/断言中的辅助函数 pump；具体数据流见下面的调用和返回分支。
 * EN: Helper pump in Host test fixtures and assertions for journal; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned n
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_journal_step
 */
static void pump(unsigned n)
{
    while (n--)
        app_journal_step(&journal);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: journal 主机测试替身/断言：保存（save）。
 * EN: Host test fixtures and assertions for journal: save (save).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: pump
 */
static void save(void)
{
    tick += 2001;
    pump(100);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: journal 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for journal: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: init, pump, assert, save, app_journal_idle, app_journal_changed, seal, memcpy, puts
 */
int main(void)
{
    unsigned i;
    sd.state = APP_STORAGE_READY;
    sd.generation = 1;
    init();
    pump(100);
    assert(journal.loaded && journal.dirty);
    save();
    assert(journal.valid && !journal.dirty && app_journal_idle(&journal));
    value.body[0] = 7;
    app_journal_changed(&journal);
    tick += 2001;
    for (i = 0; i < 20; i++)
    {
        pump(1);
        if (pending && request.operation == APP_FILE_WRITE)
            break;
    }
    assert(i < 20);
    value.body[1] = 9;
    app_journal_changed(&journal);
    pump(100);
    assert(journal.dirty);
    save();
    assert(!journal.dirty);
    init();
    pump(100);
    assert(value.body[0] == 7 && value.body[1] == 9);
    value.body[2] = 11;
    app_journal_changed(&journal);
    corrupt = true;
    save();
    assert(journal.error && journal.dirty);
    corrupt = false;
    save();
    assert(!journal.error && !journal.dirty);
    value.body[3] = 12;
    app_journal_changed(&journal);
    fail_sync = true;
    save();
    assert(journal.error && journal.dirty);
    fail_sync = false;
    save();
    assert(!journal.dirty);
    /* Corrupt newest slot and recover previous complete revision. */
    disk[journal.active][0] ^= 1;
    init();
    pump(100);
    assert(journal.valid && value.body[2] == 11 && value.body[3] == 0);
    /* Removal while a request is outstanding: drain the stale reply, never apply it. */
    value.body[4] = 44;
    app_journal_changed(&journal);
    tick += 2001;
    pump(1);
    assert(pending);
    sd.state = APP_STORAGE_ABSENT;
    ++sd.generation;
    opened = false;
    pump(2);
    assert(journal.dirty && app_journal_idle(&journal));
    sd.state = APP_STORAGE_READY;
    save();
    assert(!journal.dirty && value.body[4] == 44);
    /* Sequence comparison works across wrap. */
    seal(&value, 0xffffffff);
    memcpy(disk[0], &value, sizeof(value));
    sizes[0] = sizeof(value);
    value.body[5] = 55;
    seal(&value, 0);
    memcpy(disk[1], &value, sizeof(value));
    sizes[1] = sizeof(value);
    init();
    pump(100);
    assert(value.body[5] == 55 && journal.sequence == 0);
    /* Debounce wraps safely too. */
    tick = 0xfffffff0;
    value.body[6] = 66;
    app_journal_changed(&journal);
    tick = 100;
    pump(20);
    assert(journal.dirty && !pending);
    tick = 2100;
    pump(100);
    assert(!journal.dirty);
    puts("PASS journal: blank card, 512-byte chunks, concurrent edit, readback/sync failure, CRC "
         "fallback, pending removal, sequence/tick wrap");
    return 0;
}
