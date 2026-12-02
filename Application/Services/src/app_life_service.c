/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_life_service.c
 * ZH: 笔记、提醒与通知记录。提醒状态和附件路径属于数据模型；界面不直接写SD。
 * EN: Notes, reminders and notifications.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_life.h"
#include "app_storage.h"
#include "app_runtime.h"
#include "app_platform.h"
#include "app_power.h"
#include "app_feedback.h"
#include <string.h>
typedef enum
{
    L_OPEN,
    L_READ,
    L_CLOSE,
    L_IDLE,
    S_OPEN,
    S_WRITE,
    S_SYNC,
    S_CLOSE,
    V_OPEN,
    V_READ,
    V_CLOSE
} phase_t;
static LifeStore s_store, s_io;
static LifeNote s_undo;
static unsigned s_undo_index;
static uint32_t s_undo_at;
static bool s_undo_valid;
static bool s_init, s_loaded, s_dirty, s_error, s_pending, s_seen, s_valid, s_failed;
static phase_t s_phase;
static unsigned s_revision, s_save_revision, s_slot, s_active_slot, s_offset;
static uint32_t s_generation, s_sequence, s_changed;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 changed；具体数据流见下面的调用和返回分支。
 * EN: Helper changed in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_platform_time_ms
 */
static void changed(void)
{
    s_dirty = true;
    ++s_revision;
    s_changed = app_platform_time_ms();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_loaded；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_loaded in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_life_loaded(void)
{
    return s_loaded;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_dirty；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_dirty in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_life_dirty(void)
{
    return s_dirty;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_error；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_error in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_life_error(void)
{
    return s_error;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_revision；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_revision in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 返回类型 / Return type: unsigned
 */
unsigned app_life_revision(void)
{
    return s_revision;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_note；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_note in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned index, LifeNote *note
 * 返回类型 / Return type: bool
 */
bool app_life_note(unsigned index, LifeNote *note)
{
    if (!s_loaded || index >= LIFE_NOTES || !note)
        return false;
    *note = s_store.notes[index];
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录：保存（app_life_save）。
 * EN: Notes, reminders and notifications: save (app_life_save).
 * 参数 / Parameters: unsigned index, const char *text, uint32_t due
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: strlen, memset, LifeCore_Text, changed
 */
bool app_life_save(unsigned index, const char *text, uint32_t due)
{
    LifeNote *n;
    if (!s_loaded || index >= LIFE_NOTES || !text || !*text ||
        strlen(text) >= sizeof(s_store.notes[0].text))
        return false;
    n = &s_store.notes[index];
    if (s_undo_valid && index == s_undo_index)
        s_undo_valid = false;
    /* Editing text must preserve a previously committed attachment. */
    if (!n->used)
        memset(n, 0, sizeof(*n));
    n->fired = 0;
    n->used = 1;
    n->due = due;
    LifeCore_Text(n->text, sizeof(n->text), text);
    changed();
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_attach；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_attach in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned index, const char *path, bool voice
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: strlen, app_storage_path_valid, strncmp, strcmp, strcpy, changed
 */
bool app_life_attach(unsigned index, const char *path, bool voice)
{
    LifeNote *note;
    size_t n;
    if (!s_loaded || index >= LIFE_NOTES || !path)
        return false;
    n = strlen(path);
    if (n >= sizeof(s_store.notes[0].path) || !app_storage_path_valid(path) ||
        (voice ? (strncmp(path, "voice/", 6) || n < 10 || strcmp(path + n - 4, ".wav"))
               : (strncmp(path, "books/", 6) || n < 10 || strcmp(path + n - 4, ".txt"))))
        return false;
    note = &s_store.notes[index];
    if (!note->used)
        return false;
    strcpy(note->path, path);
    note->kind = voice ? 1 : 0;
    if (s_undo_valid && index == s_undo_index)
        s_undo_valid = false;
    changed();
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_card；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_card in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 参数 / Parameters: bool landscape, unsigned slot
 * 返回类型 / Return type: unsigned
 */
unsigned app_life_card(bool landscape, unsigned slot)
{
    return slot < 4 ? s_store.layout[landscape ? 1 : 0][slot] : 0;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录：设置（app_life_set_card）。
 * EN: Notes, reminders and notifications: set (app_life_set_card).
 * 参数 / Parameters: bool landscape, unsigned slot, unsigned kind
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: changed
 */
bool app_life_set_card(bool landscape, unsigned slot, unsigned kind)
{
    if (!s_loaded || slot >= 4 || kind > 5)
        return false;
    s_store.layout[landscape ? 1 : 0][slot] = (uint8_t)kind;
    changed();
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_focus；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_focus in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned index, unsigned minutes, uint32_t now
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_life_save
 */
bool app_life_focus(unsigned index, unsigned minutes, uint32_t now)
{
    if (!now || !minutes || minutes > 240U || now > UINT32_MAX - minutes * 60U ||
        !app_life_save(index, minutes == 5U ? "休息结束" : "专注完成",
                       now + minutes * 60U))
        return false;
    s_store.notes[index].path[0] = 0;
    s_store.notes[index].kind = 2;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_delete；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_delete in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned index
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_platform_time_ms, memset, changed
 */
bool app_life_delete(unsigned index)
{
    if (!s_loaded || index >= LIFE_NOTES)
        return false;
    s_undo = s_store.notes[index];
    s_undo_index = index;
    s_undo_at = app_platform_time_ms();
    s_undo_valid = s_undo.used != 0;
    memset(&s_store.notes[index], 0, sizeof(LifeNote));
    changed();
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_undo；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_undo in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_platform_time_ms, changed
 */
bool app_life_undo(void)
{
    if (!s_loaded || !s_undo_valid || (uint32_t)(app_platform_time_ms() - s_undo_at) > 10000U ||
        s_store.notes[s_undo_index].used)
        return false;
    s_store.notes[s_undo_index] = s_undo;
    s_undo_valid = false;
    changed();
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_dnd；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_dnd in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_life_dnd(void)
{
    return s_loaded && s_store.dnd != 0;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录：设置（app_life_set_dnd）。
 * EN: Notes, reminders and notifications: set (app_life_set_dnd).
 * 参数 / Parameters: bool on
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: changed
 */
void app_life_set_dnd(bool on)
{
    if (s_loaded && s_store.dnd != (uint8_t)on)
    {
        s_store.dnd = (uint8_t)on;
        changed();
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_notify；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_notify in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned kind, uint32_t now, const char *text
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: LifeCore_Notify, changed
 */
void app_life_notify(unsigned kind, uint32_t now, const char *text)
{
    if (s_loaded && text)
    {
        LifeCore_Notify(&s_store, kind, now, text);
        changed();
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_messages；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_messages in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 返回类型 / Return type: unsigned
 */
unsigned app_life_messages(void)
{
    return s_loaded ? s_store.messages : 0;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_message；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_message in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned index, LifeMessage *m
 * 返回类型 / Return type: bool
 */
bool app_life_message(unsigned index, LifeMessage *m)
{
    if (!m || !s_loaded || index >= s_store.messages)
        return false;
    *m = s_store.message[index];
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录：读取（app_life_mark_read）。
 * EN: Notes, reminders and notifications: read (app_life_mark_read).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: changed
 */
void app_life_mark_read(void)
{
    unsigned i;
    if (!s_loaded)
        return;
    for (i = 0; i < s_store.messages; i++)
        s_store.message[i].unread = 0;
    changed();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录：判断空闲状态（app_life_idle）。
 * EN: Notes, reminders and notifications: check idle state (app_life_idle).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_runtime_storage_read
 */
bool app_life_idle(void)
{
    app_storage_snapshot_t sd;
    app_runtime_storage_read(&sd);
    return !s_pending && (sd.state != APP_STORAGE_READY || (s_phase == L_IDLE && !s_dirty));
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录：加载（next_load）。
 * EN: Notes, reminders and notifications: load (next_load).
 * 返回类型 / Return type: void
 */
static void next_load(void)
{
    if (!s_slot)
    {
        s_slot = 1;
        s_phase = L_OPEN;
    }
    else
    {
        s_loaded = true;
        s_phase = L_IDLE;
        ++s_revision;
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 saved；具体数据流见下面的调用和返回分支。
 * EN: Helper saved in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 参数 / Parameters: bool ok
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_platform_time_ms
 */
static void saved(bool ok)
{
    s_error = !ok;
    if (ok)
    {
        s_active_slot = s_slot;
        s_sequence = s_io.sequence;
        s_store.sequence = s_sequence;
        if (s_revision == s_save_revision)
            s_dirty = false;
    }
    s_changed = app_platform_time_ms();
    s_phase = L_IDLE;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录：推进一个状态机步骤（app_life_step）。
 * EN: Notes, reminders and notifications: advance one state-machine step (app_life_step).
 * 参数 / Parameters: uint32_t now_seconds
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: LifeCore_Init, LifeCore_Notify, changed, app_power_wake, app_feedback_pulse, app_runtime_storage_read, app_storage_take, next_load, memcpy, LifeCore_Valid ...
 * 异步 / Async: 入队成功不是磁盘成功；后续取回复才知道结果。 / Enqueue success is not disk completion; consume the reply.
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
void app_life_step(uint32_t now_seconds)
{
    app_storage_snapshot_t sd;
    app_file_request_t q;
    app_file_reply_t a;
    bool reply = false;
    unsigned i, n;
    if (!s_init)
    {
        LifeCore_Init(&s_store);
        s_init = true;
    }
    if (s_loaded && now_seconds)
    {
        for (i = 0; i < LIFE_NOTES; i++)
        {
            LifeNote *note = &s_store.notes[i];
            if (note->used && !note->fired && note->due && now_seconds >= note->due)
            {
                note->fired = 1;
                LifeCore_Notify(&s_store, 4, now_seconds, note->text);
                changed();
                if (!s_store.dnd)
                {
                    app_power_wake();
                    app_feedback_pulse(160U);
                }
            }
        }
    }
    app_runtime_storage_read(&sd);
    if (s_pending)
    {
        if (!app_storage_take(APP_STORAGE_LIFE, &a))
            return;
        s_pending = false;
        reply = true;
    }
    if (sd.state != APP_STORAGE_READY)
    {
        s_seen = false;
        return;
    }
    if (!s_seen || s_generation != sd.generation)
    {
        s_seen = true;
        s_generation = sd.generation;
        reply = false;
        if (s_dirty && s_loaded)
            s_phase = L_IDLE;
        else
        {
            s_loaded = false;
            s_phase = L_OPEN;
            s_slot = 0;
            s_active_slot = 1;
            s_valid = false;
            s_sequence = 0;
        }
    }
    if (reply)
    {
        bool ok = a.status == APP_FILE_OK;
        switch (s_phase)
        {
        case L_OPEN:
            s_offset = 0;
            s_failed = !ok || a.file_size_bytes != sizeof(s_io);
            if (!ok)
                next_load();
            else
                s_phase = s_failed ? L_CLOSE : L_READ;
            break;
        case L_READ:
            n = sizeof(s_io) - s_offset;
            if (n > 512)
                n = 512;
            if (!ok || a.size_bytes != n)
            {
                s_failed = true;
                s_phase = L_CLOSE;
            }
            else
            {
                memcpy((uint8_t *)&s_io + s_offset, a.data, n);
                s_offset += n;
                if (s_offset == sizeof(s_io))
                    s_phase = L_CLOSE;
            }
            break;
        case L_CLOSE:
            if (ok && !s_failed && LifeCore_Valid(&s_io) &&
                (!s_valid || (int32_t)(s_io.sequence - s_sequence) > 0))
            {
                s_store = s_io;
                s_sequence = s_io.sequence;
                s_valid = true;
                s_active_slot = s_slot;
            }
            next_load();
            break;
        case S_OPEN:
            s_offset = 0;
            if (!ok)
                saved(false);
            else
                s_phase = S_WRITE;
            break;
        case S_WRITE:
            n = sizeof(s_io) - s_offset;
            if (n > 512)
                n = 512;
            if (!ok || a.size_bytes != n)
            {
                s_failed = true;
                s_phase = S_CLOSE;
            }
            else
            {
                s_offset += n;
                if (s_offset == sizeof(s_io))
                    s_phase = S_SYNC;
            }
            break;
        case S_SYNC:
            s_failed = !ok;
            s_phase = S_CLOSE;
            break;
        case S_CLOSE:
            if (!ok || s_failed)
                saved(false);
            else
                s_phase = V_OPEN;
            break;
        case V_OPEN:
            s_offset = 0;
            if (!ok)
                saved(false);
            else if (a.file_size_bytes != sizeof(s_io))
            {
                s_failed = true;
                s_phase = V_CLOSE;
            }
            else
                s_phase = V_READ;
            break;
        case V_READ:
            n = sizeof(s_io) - s_offset;
            if (n > 512)
                n = 512;
            if (!ok || a.size_bytes != n || memcmp((uint8_t *)&s_io + s_offset, a.data, n))
            {
                s_failed = true;
                s_phase = V_CLOSE;
            }
            else
            {
                s_offset += n;
                if (s_offset == sizeof(s_io))
                    s_phase = V_CLOSE;
            }
            break;
        case V_CLOSE:
            saved(ok && !s_failed);
            break;
        default:
            break;
        }
    }
    if (s_phase == L_IDLE)
    {
        if (!s_dirty || (uint32_t)(app_platform_time_ms() - s_changed) < 2000U)
            return;
        s_io = s_store;
        s_io.sequence = s_sequence + 1;
        s_io.crc = LifeCore_CRC(&s_io);
        s_save_revision = s_revision;
        s_slot = s_active_slot ^ 1U;
        s_failed = false;
        s_phase = S_OPEN;
    }
    memset(&q, 0, sizeof(q));
    q.generation = s_generation;
    if (s_phase == L_OPEN || s_phase == S_OPEN || s_phase == V_OPEN)
    {
        strcpy(q.path, s_slot ? "lifeB.bin" : "lifeA.bin");
        q.operation = s_phase == S_OPEN ? APP_FILE_REPLACE : APP_FILE_OPEN_READ;
    }
    else if (s_phase == L_READ || s_phase == V_READ || s_phase == S_WRITE)
    {
        n = sizeof(s_io) - s_offset;
        if (n > 512)
            n = 512;
        q.size_bytes = (uint16_t)n;
        q.operation = s_phase == S_WRITE ? APP_FILE_WRITE : APP_FILE_READ;
        if (s_phase == S_WRITE)
            memcpy(q.data, (uint8_t *)&s_io + s_offset, n);
    }
    else
        q.operation = s_phase == S_SYNC ? APP_FILE_SYNC : APP_FILE_CLOSE;
    s_pending = app_storage_submit(APP_STORAGE_LIFE, &q);
}
