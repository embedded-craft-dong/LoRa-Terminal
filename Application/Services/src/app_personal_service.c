/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_personal_service.c
 * ZH: 联系人、待办、场景与个人设置。固定容量和双副本存储使资源可预算；密钥仅在用户明确保存时写入SD。
 * EN: Contacts, tasks, scenes and personal settings.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_personal.h"
#include "app_journal.h"
#include "app_settings.h"
#include "app_links.h"
#include "app_audio.h"
#include "app_clock.h"
#include "app_power.h"
#include "app_life.h"
#include "app_platform.h"
#include "life_core.h"
#include <string.h>
#include <stddef.h>
typedef struct
{
    uint32_t magic, sequence, peer, next_mail, mail_count, reward_day;
    uint8_t reward_mask, reward_reserved[3];
    app_contact_t contact[8];
    app_scene_t scene[3];
    Shortcut shortcut[6];
    app_todo_t todo[8];
    app_mail_t mail[8];
    app_usage_t usage;
    char key[2][129];
    uint8_t reserved[2];
    uint32_t crc;
} record_t;
/* These CPU-only records live in CCM via the linker; storage copies every request. */
static record_t s_personal_value, s_personal_copy;
static app_journal_t s_journal;
static bool s_init;
static uint32_t s_tick, s_stats_flush;
typedef char record_size_budget[(sizeof(record_t) * 2U + sizeof(app_journal_t) <= 4000U) ? 1 : -1];
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置：计算循环冗余校验（crc）。
 * EN: Contacts, tasks, scenes and personal settings: calculate CRC (crc).
 * 参数 / Parameters: const record_t *r
 * 返回类型 / Return type: uint32_t
 * 阅读下游调用 / Follow calls: offsetof
 */
static uint32_t crc(const record_t *r)
{
    const uint8_t *p = (const uint8_t *)r;
    uint32_t c = 0xffffffffU;
    unsigned n = offsetof(record_t, crc), i;
    while (n--)
    {
        c ^= *p++;
        for (i = 0; i < 8; ++i)
            c = (c >> 1) ^ ((c & 1) ? 0xedb88320U : 0);
    }
    return ~c;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置：校验有效性（scene_valid）。
 * EN: Contacts, tasks, scenes and personal settings: validate (scene_valid).
 * 参数 / Parameters: const app_scene_t *s
 * 返回类型 / Return type: bool
 */
static bool scene_valid(const app_scene_t *s)
{
    return s->brightness >= 5 && s->brightness <= 100 && s->volume <= 100 && s->landscape <= 1 &&
           s->idle_mode >= 1 && s->idle_mode <= 2 && s->wifi <= 1 && s->dnd <= 1 &&
           s->auto_rotate <= 1;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置：校验有效性（valid）。
 * EN: Contacts, tasks, scenes and personal settings: validate (valid).
 * 参数 / Parameters: const void *p
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: crc, memchr, scene_valid
 */
static bool valid(const void *p)
{
    const record_t *r = p;
    unsigned i;
    if (r->magic != 0x50525331U || r->crc != crc(r) || r->mail_count > 8)
        return false;
    for (i = 0; i < 8; ++i)
        if (!memchr(r->contact[i].name, 0, 24) || !memchr(r->todo[i].text, 0, 80) ||
            r->todo[i].used > 1 || r->todo[i].done > 1 || !memchr(r->mail[i].text, 0, 37) ||
            r->mail[i].unread > 1)
            return false;
    for (i = 0; i < 3; ++i)
        if (!scene_valid(&r->scene[i]))
            return false;
    for (i = 0; i < 6; ++i)
        if (!memchr(r->shortcut[i].label, 0, 20) || !r->shortcut[i].usage)
            return false;
    for (i = 0; i < 2; ++i)
        if (!memchr(r->key[i], 0, 129))
            return false;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置：补齐记录元数据和校验（seal）。
 * EN: Contacts, tasks, scenes and personal settings: seal record metadata and checksum (seal).
 * 参数 / Parameters: void *p, uint32_t sequence
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: crc
 */
static void seal(void *p, uint32_t sequence)
{
    record_t *r = p;
    r->magic = 0x50525331U;
    r->sequence = sequence;
    r->crc = crc(r);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 changed；具体数据流见下面的调用和返回分支。
 * EN: Helper changed in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_journal_changed
 */
static void changed(void)
{
    app_journal_changed(&s_journal);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_loaded；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_loaded in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_personal_loaded(void)
{
    return s_init && s_journal.loaded;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_dirty；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_dirty in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_personal_dirty(void)
{
    return s_init && s_journal.dirty;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置：判断空闲状态（app_personal_idle）。
 * EN: Contacts, tasks, scenes and personal settings: check idle state (app_personal_idle).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_journal_idle
 */
bool app_personal_idle(void)
{
    return !s_init || app_journal_idle(&s_journal);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_revision；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_revision in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 返回类型 / Return type: unsigned
 */
unsigned app_personal_revision(void)
{
    return s_journal.revision;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_contact；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_contact in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned i, app_contact_t *out
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_personal_loaded
 */
bool app_personal_contact(unsigned i, app_contact_t *out)
{
    if (!out || i >= 8 || !app_personal_loaded())
        return false;
    *out = s_personal_value.contact[i];
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置：设置（app_personal_set_contact）。
 * EN: Contacts, tasks, scenes and personal settings: set (app_personal_set_contact).
 * 参数 / Parameters: unsigned i, uint32_t id, const char *name
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: strlen, app_personal_loaded, memset, strcpy, changed
 */
bool app_personal_set_contact(unsigned i, uint32_t id, const char *name)
{
    if (i >= 8 || !name || strlen(name) >= 24 || !app_personal_loaded())
        return false;
    memset(&s_personal_value.contact[i], 0, sizeof(app_contact_t));
    s_personal_value.contact[i].id = id;
    strcpy(s_personal_value.contact[i].name, name);
    changed();
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_peer；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_peer in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 */
uint32_t app_personal_peer(void)
{
    return s_personal_value.peer;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_select；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_select in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned i
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_personal_loaded, changed
 */
bool app_personal_select(unsigned i)
{
    if (!app_personal_loaded() || i >= 8)
        return false;
    s_personal_value.peer = s_personal_value.contact[i].id;
    changed();
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_scene；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_scene in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned i, app_scene_t *out
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_personal_loaded
 */
bool app_personal_scene(unsigned i, app_scene_t *out)
{
    if (!out || i >= 3 || !app_personal_loaded())
        return false;
    *out = s_personal_value.scene[i];
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置：设置（app_personal_set_scene）。
 * EN: Contacts, tasks, scenes and personal settings: set (app_personal_set_scene).
 * 参数 / Parameters: unsigned i, const app_scene_t *scene
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_personal_loaded, scene_valid, changed
 */
bool app_personal_set_scene(unsigned i, const app_scene_t *scene)
{
    if (!scene || i >= 3 || !app_personal_loaded() || !scene_valid(scene))
        return false;
    s_personal_value.scene[i] = *scene;
    changed();
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_apply；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_apply in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned i
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_personal_loaded, app_settings_read, app_settings_update, app_life_set_dnd, app_links_wifi_power
 */
bool app_personal_apply(unsigned i)
{
    app_settings_snapshot_t settings;
    app_scene_t *s;
    if (i >= 3 || !app_personal_loaded() || !app_settings_read(&settings))
        return false;
    s = &s_personal_value.scene[i];
    settings.value.brightness = s->brightness;
    settings.value.volume = s->volume;
    settings.value.landscape = s->landscape;
    settings.value.idle_mode = s->idle_mode;
    settings.value.auto_rotate = s->auto_rotate;
    if (!app_settings_update(&settings.value, APP_SETTING_BRIGHTNESS | APP_SETTING_VOLUME |
                                                  APP_SETTING_ORIENTATION | APP_SETTING_IDLE_MODE |
                                                  APP_SETTING_AUTO_ROTATE))
        return false;
    app_life_set_dnd(s->dnd != 0);
    return app_links_wifi_power(s->wifi != 0);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_shortcut；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_shortcut in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned i, Shortcut *out
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_personal_loaded
 */
bool app_personal_shortcut(unsigned i, Shortcut *out)
{
    if (!out || i >= 6 || !app_personal_loaded())
        return false;
    *out = s_personal_value.shortcut[i];
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置：设置（app_personal_set_shortcuts）。
 * EN: Contacts, tasks, scenes and personal settings: set (app_personal_set_shortcuts).
 * 参数 / Parameters: const char *text
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_personal_loaded, Shortcuts_Parse, memcpy, changed
 */
bool app_personal_set_shortcuts(const char *text)
{
    Shortcut list[6];
    if (!app_personal_loaded() || !text || !Shortcuts_Parse(text, list))
        return false;
    memcpy(s_personal_value.shortcut, list, sizeof(list));
    changed();
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_todo；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_todo in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned i, app_todo_t *out
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_personal_loaded
 */
bool app_personal_todo(unsigned i, app_todo_t *out)
{
    if (!out || i >= 8 || !app_personal_loaded())
        return false;
    *out = s_personal_value.todo[i];
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置：设置（app_personal_set_todo）。
 * EN: Contacts, tasks, scenes and personal settings: set (app_personal_set_todo).
 * 参数 / Parameters: unsigned i, const char *text
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: strlen, app_personal_loaded, memset, strcpy, changed
 */
bool app_personal_set_todo(unsigned i, const char *text)
{
    if (i >= 8 || !text || strlen(text) >= 80 || !app_personal_loaded())
        return false;
    memset(&s_personal_value.todo[i], 0, sizeof(app_todo_t));
    strcpy(s_personal_value.todo[i].text, text);
    s_personal_value.todo[i].used = *text != 0;
    changed();
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_toggle_todo；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_toggle_todo in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned i
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_personal_loaded, app_clock_read, LifeCore_Time, changed
 */
bool app_personal_toggle_todo(unsigned i)
{
    if (i >= 8 || !app_personal_loaded() || !s_personal_value.todo[i].used)
        return false;
    s_personal_value.todo[i].done ^= 1U;
    if (s_personal_value.todo[i].done)
    {
        app_datetime_t t;
        uint32_t day = 0;
        if (app_clock_read(&t))
            day = LifeCore_Time(t.year, t.month, t.day, 0, 0, 0) / 86400U;
        if (day && day != s_personal_value.reward_day)
        {
            s_personal_value.reward_day = day;
            s_personal_value.reward_mask = 0;
        }
        if (!(s_personal_value.reward_mask & (1U << i)))
        {
            s_personal_value.reward_mask |= (uint8_t)(1U << i);
            if (s_personal_value.usage.xp < UINT32_MAX - 10)
                s_personal_value.usage.xp += 10;
            if (s_personal_value.usage.completed < UINT32_MAX)
                ++s_personal_value.usage.completed;
        }
    }
    changed();
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_usage；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_usage in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 参数 / Parameters: app_usage_t *out
 * 返回类型 / Return type: void
 */
void app_personal_usage(app_usage_t *out)
{
    if (out)
        *out = s_personal_value.usage;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置：设置（app_personal_key_set）。
 * EN: Contacts, tasks, scenes and personal settings: set (app_personal_key_set).
 * 参数 / Parameters: unsigned kind, const char *key
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_personal_loaded, strlen, memset, strcpy, changed
 */
bool app_personal_key_set(unsigned kind, const char *key)
{
    unsigned i;
    if (kind >= 2 || !key || !app_personal_loaded() || strlen(key) > 128)
        return false;
    for (i = 0; key[i]; ++i)
        if ((unsigned char)key[i] <= 32 || (unsigned char)key[i] >= 127)
            return false;
    memset(s_personal_value.key[kind], 0, 129);
    strcpy(s_personal_value.key[kind], key);
    changed();
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置：取得（app_personal_key_get）。
 * EN: Contacts, tasks, scenes and personal settings: get (app_personal_key_get).
 * 参数 / Parameters: unsigned kind, char out[129]
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_personal_loaded, memcpy
 */
bool app_personal_key_get(unsigned kind, char out[129])
{
    if (!out)
        return false;
    out[0] = 0;
    if (kind >= 2 || !app_personal_loaded() || !s_personal_value.key[kind][0])
        return false;
    memcpy(out, s_personal_value.key[kind], 129);
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_mail_count；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_mail_count in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 返回类型 / Return type: unsigned
 * 阅读下游调用 / Follow calls: app_personal_loaded
 */
unsigned app_personal_mail_count(void)
{
    return app_personal_loaded() ? s_personal_value.mail_count : 0;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_mail；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_mail in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned i, app_mail_t *out
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_personal_mail_count
 */
bool app_personal_mail(unsigned i, app_mail_t *out)
{
    if (!out || i >= app_personal_mail_count())
        return false;
    *out = s_personal_value.mail[i];
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置：接收（app_personal_receive_mail）。
 * EN: Contacts, tasks, scenes and personal settings: receive (app_personal_receive_mail).
 * 参数 / Parameters: uint32_t peer, uint32_t id, const char *text
 * 返回类型 / Return type: unsigned
 * 阅读下游调用 / Follow calls: strlen, app_personal_loaded, strcmp, memmove, memset, strcpy, changed
 */
unsigned app_personal_receive_mail(uint32_t peer, uint32_t id, const char *text)
{
    unsigned i;
    app_mail_t *m;
    if (!peer || !id || !text || !*text || strlen(text) > 36 || !app_personal_loaded())
        return 0;
    for (i = 0; i < s_personal_value.mail_count; ++i)
        if (s_personal_value.mail[i].peer == peer && s_personal_value.mail[i].id == id)
        {
            if (strcmp(s_personal_value.mail[i].text, text))
                return 0;
            return !s_journal.dirty && s_journal.valid && !s_journal.error ? 2 : 1;
        }
    if (s_personal_value.mail_count == 8)
    {
        memmove(s_personal_value.mail, s_personal_value.mail + 1, 7 * sizeof(app_mail_t));
        i = 7;
    }
    else
        i = s_personal_value.mail_count++;
    m = &s_personal_value.mail[i];
    memset(m, 0, sizeof(*m));
    m->peer = peer;
    m->id = id;
    m->unread = 1;
    strcpy(m->text, text);
    changed();
    return 1;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置：读取（app_personal_mail_read）。
 * EN: Contacts, tasks, scenes and personal settings: read (app_personal_mail_read).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_personal_loaded, changed
 */
void app_personal_mail_read(void)
{
    unsigned i;
    if (!app_personal_loaded())
        return;
    for (i = 0; i < s_personal_value.mail_count; ++i)
        s_personal_value.mail[i].unread = 0;
    changed();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_next_mail_id；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_next_mail_id in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 * 阅读下游调用 / Follow calls: app_personal_loaded, changed
 */
uint32_t app_personal_next_mail_id(void)
{
    if (!app_personal_loaded())
        return 0;
    if (s_personal_value.next_mail == UINT32_MAX)
        return 0; /* Never reuse an ID that peers may have durably recorded. */
    ++s_personal_value.next_mail;
    changed();
    return s_personal_value.next_mail;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 add；具体数据流见下面的调用和返回分支。
 * EN: Helper add in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 参数 / Parameters: uint32_t *v, uint32_t n
 * 返回类型 / Return type: void
 */
static void add(uint32_t *v, uint32_t n)
{
    *v = UINT32_MAX - *v < n ? UINT32_MAX : *v + n;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置：推进一个状态机步骤（app_personal_step）。
 * EN: Contacts, tasks, scenes and personal settings: advance one state-machine step (app_personal_step).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_platform_time_ms, memset, strcpy, app_journal_init, app_journal_step, app_power_read, add, app_audio_read, app_links_read, app_life_note ...
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
void app_personal_step(void)
{
    uint32_t tick = app_platform_time_ms(), elapsed;
    app_power_snapshot_t power;
    app_audio_snapshot_t audio;
    app_links_snapshot_t links;
    unsigned i;
    LifeNote note;
    if (!s_init)
    {
        static const char *names[] = {"Copy", "Paste", "Cut", "Save", "Undo", "Find"};
        static const uint8_t codes[] = {6, 25, 27, 22, 29, 9};
        memset(&s_personal_value, 0, sizeof(s_personal_value));
        for (i = 0; i < 6; ++i)
        {
            strcpy(s_personal_value.shortcut[i].label, names[i]);
            s_personal_value.shortcut[i].modifiers = 1;
            s_personal_value.shortcut[i].usage = codes[i];
        }
        for (i = 0; i < 3; ++i)
        {
            s_personal_value.scene[i].brightness = i == 0 ? 80 : i == 1 ? 40 : 10;
            s_personal_value.scene[i].volume = i == 0 ? 60 : i == 1 ? 50 : 20;
            s_personal_value.scene[i].idle_mode = i == 1 ? 2 : 1;
            s_personal_value.scene[i].wifi = i == 0;
            s_personal_value.scene[i].dnd = i == 2;
        }
        app_journal_init(&s_journal, APP_STORAGE_PERSONAL, "personal_a.bin", "personal_b.bin",
                         &s_personal_value, &s_personal_copy, sizeof(s_personal_value), valid,
                         seal);
        s_tick = s_stats_flush = tick;
        s_init = true;
    }
    app_journal_step(&s_journal);
    elapsed = (uint32_t)(tick - s_tick) / 1000U;
    if (elapsed && s_journal.loaded)
    {
        s_tick = tick;
        if (elapsed > 60U)
            elapsed = 1U;
        if (app_power_read(&power) && power.mode == APP_POWER_ACTIVE)
            add(&s_personal_value.usage.awake_s, elapsed);
        if (app_audio_read(&audio) &&
            (audio.state == APP_AUDIO_PLAYING || audio.state == APP_AUDIO_RECORDING))
            add(&s_personal_value.usage.audio_s, elapsed);
        if (app_links_read(&links) && links.wifi_state == APP_WIFI_ONLINE)
            add(&s_personal_value.usage.network_s, elapsed);
        for (i = 0; i < LIFE_NOTES; ++i)
            if (app_life_note(i, &note) && note.used && note.kind == 2 && !note.fired)
            {
                add(&s_personal_value.usage.focus_s, elapsed);
                break;
            }
        if ((uint32_t)(tick - s_stats_flush) >= 60000U)
        {
            s_stats_flush = tick;
            changed();
        }
    }
}
