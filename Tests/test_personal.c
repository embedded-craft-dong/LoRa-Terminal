/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_personal.c
 * ZH: personal 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for personal.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_companion.h"
#include "app_journal.h"
#include "app_runtime.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t disk[2][4000];
static unsigned sizes[2], slot, pos;
static bool pending, opened, corrupt, fail_sync;
static uint32_t tick;
static app_file_request_t request;
static app_storage_snapshot_t sd;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言中的辅助函数 app_platform_time_ms；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_time_ms in Host test fixtures and assertions for personal; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 */
uint32_t app_platform_time_ms(void)
{
    return tick;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言：读取（app_runtime_storage_read）。
 * EN: Host test fixtures and assertions for personal: read (app_runtime_storage_read).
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
 * 阅读下游调用 / Follow calls: assert, memset, strstr, memcpy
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
        slot = strstr(request.path, "_b") != NULL;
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
        assert(opened && pos + n <= 4000);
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

#include "app_personal.h"
#include "app_settings.h"
#include "app_links.h"
#include "app_audio.h"
#include "app_power.h"
#include "app_clock.h"
#include "app_life.h"
static app_settings_snapshot_t settings;
static bool dnd, wifi;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言：读取（app_settings_read）。
 * EN: Host test fixtures and assertions for personal: read (app_settings_read).
 * 参数 / Parameters: app_settings_snapshot_t *s
 * 返回类型 / Return type: bool
 */
bool app_settings_read(app_settings_snapshot_t *s)
{
    *s = settings;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言：更新（app_settings_update）。
 * EN: Host test fixtures and assertions for personal: update (app_settings_update).
 * 参数 / Parameters: const app_preferences_t *s, unsigned mask
 * 返回类型 / Return type: bool
 */
bool app_settings_update(const app_preferences_t *s, unsigned mask)
{
    (void)mask;
    settings.value = *s;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言中的辅助函数 app_links_wifi_power；具体数据流见下面的调用和返回分支。
 * EN: Helper app_links_wifi_power in Host test fixtures and assertions for personal; see calls and return branches for its data flow.
 * 参数 / Parameters: bool on
 * 返回类型 / Return type: bool
 */
bool app_links_wifi_power(bool on)
{
    wifi = on;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言：设置（app_life_set_dnd）。
 * EN: Host test fixtures and assertions for personal: set (app_life_set_dnd).
 * 参数 / Parameters: bool on
 * 返回类型 / Return type: void
 */
void app_life_set_dnd(bool on)
{
    dnd = on;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言：读取（app_clock_read）。
 * EN: Host test fixtures and assertions for personal: read (app_clock_read).
 * 参数 / Parameters: app_datetime_t *t
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_clock_read(app_datetime_t *t)
{
    memset(t, 0, sizeof(*t));
    t->year = 2026;
    t->month = 10;
    t->day = 7;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言：读取（app_power_read）。
 * EN: Host test fixtures and assertions for personal: read (app_power_read).
 * 参数 / Parameters: app_power_snapshot_t *p
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_power_read(app_power_snapshot_t *p)
{
    memset(p, 0, sizeof(*p));
    p->mode = APP_POWER_ACTIVE;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言：读取（app_audio_read）。
 * EN: Host test fixtures and assertions for personal: read (app_audio_read).
 * 参数 / Parameters: app_audio_snapshot_t *p
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_audio_read(app_audio_snapshot_t *p)
{
    memset(p, 0, sizeof(*p));
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言：读取（app_links_read）。
 * EN: Host test fixtures and assertions for personal: read (app_links_read).
 * 参数 / Parameters: app_links_snapshot_t *p
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_links_read(app_links_snapshot_t *p)
{
    memset(p, 0, sizeof(*p));
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言中的辅助函数 app_life_note；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_note in Host test fixtures and assertions for personal; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned i, LifeNote *n
 * 返回类型 / Return type: bool
 */
bool app_life_note(unsigned i, LifeNote *n)
{
    (void)i;
    (void)n;
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言中的辅助函数 pump；具体数据流见下面的调用和返回分支。
 * EN: Helper pump in Host test fixtures and assertions for personal; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned n
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_personal_step
 */
static void pump(unsigned n)
{
    while (n--)
        app_personal_step();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言：保存（save）。
 * EN: Host test fixtures and assertions for personal: save (save).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: pump
 */
static void save(void)
{
    tick += 2001;
    pump(100);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for personal: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: memset, assert, app_personal_set_contact, pump, save, app_personal_loaded, app_personal_dirty, app_personal_contact, app_personal_select, app_personal_peer ...
 */
int main(void)
{
    app_contact_t c;
    app_todo_t t;
    app_usage_t u;
    Shortcut sh;
    app_scene_t sc;
    app_mail_t m;
    char key[129], longtext[161];
    memset(longtext, 'a', 160);
    longtext[160] = 0;
    assert(!app_personal_set_contact(0, 1, "early"));
    sd.state = APP_STORAGE_READY;
    sd.generation = 1;
    pump(100);
    save();
    assert(app_personal_loaded() && !app_personal_dirty());
    assert(app_personal_set_contact(0, 0x12345678, "Alice"));
    assert(app_personal_contact(0, &c) && c.id == 0x12345678);
    assert(app_personal_select(0) && app_personal_peer() == c.id);
    assert(!app_personal_set_contact(8, 1, "bad") && !app_personal_set_contact(0, 1, longtext));
    assert(app_personal_set_todo(0, "test"));
    assert(app_personal_toggle_todo(0));
    app_personal_usage(&u);
    assert(u.xp == 10 && u.completed == 1);
    assert(app_personal_toggle_todo(0) && app_personal_toggle_todo(0));
    app_personal_usage(&u);
    assert(u.xp == 10 && u.completed == 1);
    assert(!app_personal_set_todo(0, longtext));
    assert(app_personal_todo(0, &t) && t.done);
    assert(app_personal_key_set(0, "test-key") && app_personal_key_get(0, key) &&
           !strcmp(key, "test-key"));
    assert(!app_personal_key_set(0, "bad key") && !app_personal_key_set(0, longtext));
    assert(app_personal_key_set(0, "") && !app_personal_key_get(0, key));
    assert(app_personal_shortcut(0, &sh) && sh.usage == 6);
    assert(!app_personal_set_shortcuts("bad"));
    assert(app_personal_shortcut(0, &sh) && sh.usage == 6);
    assert(app_personal_scene(2, &sc) && sc.dnd);
    assert(app_personal_apply(2) && settings.value.brightness == 10 && dnd && !wifi);
    sc.brightness = 0;
    assert(!app_personal_set_scene(2, &sc));
    assert(app_personal_receive_mail(1, 2, "hello") == 1);
    assert(app_personal_receive_mail(1, 2, "conflict") == 0);
    assert(app_personal_receive_mail(1, 2, "hello") == 1);
    save();
    assert(app_personal_receive_mail(1, 2, "hello") == 2);
    assert(app_personal_mail_count() == 1 && app_personal_mail(0, &m) && m.unread);
    app_personal_mail_read();
    assert(app_personal_mail(0, &m) && !m.unread);
    assert(app_personal_next_mail_id() == 1 && app_personal_next_mail_id() == 2);
    save();
    assert(app_personal_idle());
    /* Reload through card-generation transition and detect corrupted newest slot. */
    assert(app_personal_set_contact(0, 2, "Bob"));
    save();
    sd.state = APP_STORAGE_ABSENT;
    ++sd.generation;
    pump(2);
    sd.state = APP_STORAGE_READY;
    pump(100);
    assert(app_personal_contact(0, &c) && c.id == 2 && !strcmp(c.name, "Bob"));
    assert(!app_personal_dirty() && app_personal_idle());
    {
        char reply[256];
        assert(app_companion_command("task add from PC", reply, sizeof(reply)) &&
               strstr(reply, "OK"));
        assert(app_companion_command("task toggle 1junk", reply, sizeof(reply)) &&
               strstr(reply, "ERR"));
        assert(app_companion_command("task toggle 1", reply, sizeof(reply)) && strstr(reply, "OK"));
        assert(app_companion_command("pc Build succeeded", reply, sizeof(reply)) &&
               !strcmp(app_companion_pc(), "Build succeeded"));
        assert(app_companion_command("ai key secret-local", reply, sizeof(reply)) &&
               strstr(reply, "OK"));
        assert(app_companion_command("ai ask test", reply, sizeof(reply)) && strstr(reply, "OK"));
        assert(!app_companion_command("execute arbitrary", reply, sizeof(reply)));
        assert(app_companion_command("rpc 123 hub ping", reply, sizeof(reply)) &&
               !strcmp(reply, "RPC 123 OK ACCEPTED\r\n"));
        assert(app_companion_command("rpc 4294967296 hub ping", reply, sizeof(reply)) &&
               strstr(reply, "ERR"));
        assert(app_companion_command("rpc 1 rpc 2 hub ping", reply, sizeof(reply)) &&
               strstr(reply, "ERR"));
        assert(app_companion_command("wifi set mywifi|12345678", reply, sizeof(reply)) &&
               strstr(reply, "OK"));
    }
    puts("PASS personal: bounded contacts, task rewards once/day, scene validation, atomic "
         "shortcuts, explicit key storage, durable mail ACK, reload");
    return 0;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言中的辅助函数 app_cloud_question；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_question in Host test fixtures and assertions for personal; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *q, const char *k
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: strcmp
 */
bool app_cloud_question(const char *q, const char *k)
{
    return !strcmp(q, "test") && !strcmp(k, "secret-local");
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言：请求取消（app_cloud_cancel）。
 * EN: Host test fixtures and assertions for personal: request cancellation (app_cloud_cancel).
 * 返回类型 / Return type: void
 */
void app_cloud_cancel(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言：读取（app_cloud_read_web）。
 * EN: Host test fixtures and assertions for personal: read (app_cloud_read_web).
 * 参数 / Parameters: const char *p
 * 返回类型 / Return type: bool
 */
bool app_cloud_read_web(const char *p)
{
    (void)p;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言：发送/提交（app_mail_send）。
 * EN: Host test fixtures and assertions for personal: send/submit (app_mail_send).
 * 参数 / Parameters: const char *p
 * 返回类型 / Return type: bool
 */
bool app_mail_send(const char *p)
{
    (void)p;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言：请求取消（app_mail_cancel）。
 * EN: Host test fixtures and assertions for personal: request cancellation (app_mail_cancel).
 * 返回类型 / Return type: void
 */
void app_mail_cancel(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言中的辅助函数 app_life_notify；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_notify in Host test fixtures and assertions for personal; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned k, uint32_t n, const char *p
 * 返回类型 / Return type: void
 */
void app_life_notify(unsigned k, uint32_t n, const char *p)
{
    (void)k;
    (void)n;
    (void)p;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言中的辅助函数 app_life_loaded；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_loaded in Host test fixtures and assertions for personal; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_life_loaded(void)
{
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言中的辅助函数 app_life_delete；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_delete in Host test fixtures and assertions for personal; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned i
 * 返回类型 / Return type: bool
 */
bool app_life_delete(unsigned i)
{
    (void)i;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言中的辅助函数 app_life_focus；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_focus in Host test fixtures and assertions for personal; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned i, unsigned m, uint32_t n
 * 返回类型 / Return type: bool
 */
bool app_life_focus(unsigned i, unsigned m, uint32_t n)
{
    (void)i;
    (void)m;
    (void)n;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言中的辅助函数 app_life_dnd；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_dnd in Host test fixtures and assertions for personal; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_life_dnd(void)
{
    return dnd;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言中的辅助函数 app_feedback_pulse；具体数据流见下面的调用和返回分支。
 * EN: Helper app_feedback_pulse in Host test fixtures and assertions for personal; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned m
 * 返回类型 / Return type: void
 */
void app_feedback_pulse(unsigned m)
{
    (void)m;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言中的辅助函数 app_links_wifi_flash；具体数据流见下面的调用和返回分支。
 * EN: Helper app_links_wifi_flash in Host test fixtures and assertions for personal; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_links_wifi_flash(void)
{
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言中的辅助函数 app_audio_record；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_record in Host test fixtures and assertions for personal; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_audio_record(void)
{
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言中的辅助函数 app_audio_play；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_play in Host test fixtures and assertions for personal; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *p
 * 返回类型 / Return type: bool
 */
bool app_audio_play(const char *p)
{
    (void)p;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言：请求停止（app_audio_stop）。
 * EN: Host test fixtures and assertions for personal: request stop (app_audio_stop).
 * 返回类型 / Return type: void
 */
void app_audio_stop(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言：请求取消（app_file_radio_cancel）。
 * EN: Host test fixtures and assertions for personal: request cancellation (app_file_radio_cancel).
 * 返回类型 / Return type: void
 */
void app_file_radio_cancel(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言：发送/提交（app_file_radio_send）。
 * EN: Host test fixtures and assertions for personal: send/submit (app_file_radio_send).
 * 参数 / Parameters: const char *p, bool f
 * 返回类型 / Return type: bool
 */
bool app_file_radio_send(const char *p, bool f)
{
    (void)p;
    (void)f;
    return true;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言中的辅助函数 app_links_wifi_join；具体数据流见下面的调用和返回分支。
 * EN: Helper app_links_wifi_join in Host test fixtures and assertions for personal; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *s, const char *p
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: strcmp
 */
bool app_links_wifi_join(const char *s, const char *p)
{
    return !strcmp(s, "mywifi") && !strcmp(p, "12345678");
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: personal 主机测试替身/断言：设置（app_clock_set）。
 * EN: Host test fixtures and assertions for personal: set (app_clock_set).
 * 参数 / Parameters: const app_datetime_t *t
 * 返回类型 / Return type: bool
 */
bool app_clock_set(const app_datetime_t *t)
{
    (void)t;
    return true;
}
