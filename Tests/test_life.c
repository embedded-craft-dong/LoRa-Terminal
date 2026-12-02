/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_life.c
 * ZH: life 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for life.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_life.h"
#include "app_storage.h"
#include "app_runtime.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static uint8_t disk[2][sizeof(LifeStore)];
static unsigned lengths[2], slot, offset, wakes, feedback_pulses;
static bool pending, opened, corrupt_read;
static uint32_t tick;
static app_file_request_t request;
static app_storage_snapshot_t sd;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: life 主机测试替身/断言中的辅助函数 app_platform_time_ms；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_time_ms in Host test fixtures and assertions for life; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 */
uint32_t app_platform_time_ms(void)
{
    return tick;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: life 主机测试替身/断言中的辅助函数 app_power_wake；具体数据流见下面的调用和返回分支。
 * EN: Helper app_power_wake in Host test fixtures and assertions for life; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 */
void app_power_wake(void)
{
    wakes++;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: life 主机测试替身/断言：读取（app_runtime_storage_read）。
 * EN: Host test fixtures and assertions for life: read (app_runtime_storage_read).
 * 参数 / Parameters: app_storage_snapshot_t *v
 * 返回类型 / Return type: void
 */
void app_runtime_storage_read(app_storage_snapshot_t *v)
{
    *v = sd;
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
    assert(client == APP_STORAGE_LIFE && !pending);
    request = *q;
    pending = true;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 只取走已完成邮箱中的回复，随后通道才重新可用。
 * EN: Consume a completed reply before the mailbox can be reused.
 * 参数 / Parameters: app_storage_client_t client, app_file_reply_t *a
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert, memset, memcpy
 */
bool app_storage_take(app_storage_client_t client, app_file_reply_t *a)
{
    unsigned n = request.size_bytes;
    assert(client == APP_STORAGE_LIFE);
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
        slot = request.path[4] == 'B';
        offset = 0;
        opened = true;
        if (request.operation == APP_FILE_REPLACE)
            lengths[slot] = 0;
        a->file_size_bytes = lengths[slot];
        break;
    case APP_FILE_READ:
        assert(opened);
        if (n > lengths[slot] - offset)
            n = lengths[slot] - offset;
        memcpy(a->data, disk[slot] + offset, n);
        if (n && corrupt_read)
            a->data[0] ^= 1;
        offset += n;
        a->size_bytes = n;
        break;
    case APP_FILE_WRITE:
        assert(opened && offset + n <= sizeof(LifeStore));
        memcpy(disk[slot] + offset, request.data, n);
        offset += n;
        lengths[slot] = offset;
        a->size_bytes = n;
        break;
    case APP_FILE_SYNC:
        assert(opened);
        break;
    case APP_FILE_CLOSE:
        assert(opened);
        opened = false;
        break;
    default:
        assert(0);
    }
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: life 主机测试替身/断言中的辅助函数 pump；具体数据流见下面的调用和返回分支。
 * EN: Helper pump in Host test fixtures and assertions for life; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned n, uint32_t now
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_life_step
 */
static void pump(unsigned n, uint32_t now)
{
    while (n--)
        app_life_step(now);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: life 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for life: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: LifeCore_Init, strcpy, LifeCore_CRC, memcpy, assert, app_life_save, pump, app_life_loaded, app_life_idle, app_life_note ...
 */
int main(void)
{
    LifeStore seed;
    LifeNote note;
    unsigned i;
    LifeCore_Init(&seed);
    seed.sequence = 7;
    seed.notes[0].used = 1;
    strcpy(seed.notes[0].text, "old note");
    seed.crc = LifeCore_CRC(&seed);
    memcpy(disk[0], &seed, sizeof(seed));
    lengths[0] = sizeof(seed);
    seed.sequence = 8;
    strcpy(seed.notes[0].text, "corrupted newer");
    seed.crc = 0;
    memcpy(disk[1], &seed, sizeof(seed));
    lengths[1] = sizeof(seed);
    sd.state = APP_STORAGE_READY;
    sd.generation = 1;
    assert(!app_life_save(0, "before load", 0));
    pump(100, 0);
    assert(app_life_loaded() && app_life_idle());
    assert(app_life_note(0, &note) && !strcmp(note.text, "old note"));
    assert(app_life_save(0, "new note", 100));
    tick = 2001;
    for (i = 0; i < 80; i++)
    {
        app_life_step(0);
        if (pending && request.operation == APP_FILE_WRITE)
            break;
    }
    assert(i < 80);
    assert(app_life_save(1, "edited during save", 0));
    pump(100, 0);
    assert(app_life_dirty());
    tick += 2001;
    pump(100, 0);
    assert(app_life_idle() && !app_life_error());
    memcpy(&seed, disk[0], sizeof(seed));
    assert(LifeCore_Valid(&seed) && !strcmp(seed.notes[1].text, "edited during save"));
    assert(app_life_save(2, "readback failure", 0));
    tick += 2001;
    corrupt_read = true;
    pump(100, 0);
    assert(app_life_dirty() && app_life_error());
    corrupt_read = false;
    tick += 2001;
    pump(100, 0);
    assert(app_life_idle());
    sd.state = APP_STORAGE_ABSENT;
    ++sd.generation;
    pump(2, 101);
    assert(wakes == 1 && app_life_messages() == 1);
    pump(10, 102);
    assert(wakes == 1);
    assert(app_life_note(0, &note) && note.fired);
    assert(app_life_dirty());
    sd.state = APP_STORAGE_READY;
    tick += 2001;
    pump(100, 102);
    assert(app_life_idle());
    assert(app_life_attach(0, "voice/REC0001.wav", true));
    assert(app_life_save(0, "edited attached note", 0));
    assert(app_life_note(0, &note) && !strcmp(note.path, "voice/REC0001.wav") && note.kind == 1);
    assert(!app_life_attach(0, "../wrong.wav", true));
    assert(!app_life_attach(0, "books/wrong.wav", true));
    assert(app_life_attach(0, "books/answer.txt", false));
    assert(app_life_focus(0, 5, 102));
    assert(app_life_note(0, &note) && !note.path[0] && note.kind == 2);
    assert(app_life_delete(0));
    tick += 2001;
    pump(100, 102);
    assert(app_life_note(0, &note) && !note.used);
    assert(app_life_undo());
    assert(app_life_note(0, &note) && note.used);
    assert(app_life_delete(0));
    tick += 10001;
    assert(!app_life_undo());
    assert(app_life_delete(1));
    assert(app_life_save(1, "reused", 0));
    assert(!app_life_undo());
    assert(app_life_set_card(false, 0, 5));
    assert(app_life_card(false, 0) == 5 && app_life_card(true, 0) == 0);
    assert(!app_life_set_card(false, 4, 0) && !app_life_set_card(true, 0, 6));
    app_life_set_dnd(true);
    assert(app_life_dnd());
    assert(app_life_save(3, "silent reminder", 110));
    pump(2, 111);
    assert(wakes == 1);
    app_life_set_dnd(false);
    assert(!app_life_dnd());
    {
        unsigned before=wakes, pulses=feedback_pulses, messages=app_life_messages();
        assert(!app_life_focus(4,0,1000)&&!app_life_focus(4,241,1000));
        assert(!app_life_focus(4,1,UINT32_MAX-59));
        assert(app_life_focus(4,1,1000));
        assert(app_life_note(4,&note)&&note.due==1060&&note.kind==2&&!strcmp(note.text,"专注完成"));
        pump(5,1059);assert(wakes==before&&feedback_pulses==pulses);
        pump(5,1060);assert(wakes==before+1&&feedback_pulses==pulses+1&&app_life_messages()==messages+1);
        pump(5,1061);assert(wakes==before+1);
        tick+=2001;pump(100,1061);assert(app_life_idle());
        ++sd.generation;pump(100,1062);assert(app_life_loaded());
        assert(app_life_note(4,&note)&&note.fired);pump(5,1100);assert(wakes==before+1);
        assert(app_life_focus(5,1,2000));assert(app_life_delete(5));pump(5,2060);assert(wakes==before+1);
        app_life_set_dnd(true);assert(app_life_focus(5,5,3000));pump(5,3300);
        assert(app_life_note(5,&note)&&note.fired&&!strcmp(note.text,"休息结束"));
        assert(wakes==before+1&&feedback_pulses==pulses+1);
        app_life_set_dnd(false);pump(5,3301);assert(wakes==before+1);
    }
    puts("PASS focus: duration bounds, exact deadline, one-shot wake/pulse, persisted completion, cancel, break and silent mode");
    puts("PASS notebook: undo deadline/reused slot and silent reminder,  legacy CRC fallback, "
         "chunked dual-slot save/readback, edits during save "
         "preserved, readback failure/retry, removal, one-shot reminder wake, delete");
    return 0;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: life 主机测试替身/断言中的辅助函数 app_feedback_pulse；具体数据流见下面的调用和返回分支。
 * EN: Helper app_feedback_pulse in Host test fixtures and assertions for life; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned ms
 * 返回类型 / Return type: void
 */
void app_feedback_pulse(unsigned ms)
{
    assert(ms==160U);feedback_pulses++;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: life 主机测试替身/断言：校验有效性（app_storage_path_valid）。
 * EN: Host test fixtures and assertions for life: validate (app_storage_path_valid).
 * 参数 / Parameters: const char *p
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: strstr
 */
bool app_storage_path_valid(const char *p)
{
    return p && *p && !strstr(p, "..");
}
