/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_companion_service.c
 * ZH: 电脑配套命令分发。命令有长度边界；通过服务接口请求动作，不直接访问外设。
 * EN: Desktop companion command dispatch.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_companion.h"
#include "app_personal.h"
#include "app_mail.h"
#include "app_life.h"
#include "app_cloud.h"
#include "app_clock.h"
#include "app_audio.h"
#include "app_feedback.h"
#include "app_settings.h"
#include "app_links.h"
#include "app_file_radio.h"
#include <stdio.h>
#include <string.h>
static char s_pc[80];
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 电脑配套命令分发中的辅助函数 app_companion_pc；具体数据流见下面的调用和返回分支。
 * EN: Helper app_companion_pc in Desktop companion command dispatch; see calls and return branches for its data flow.
 * 返回类型 / Return type: const char *
 */
const char *app_companion_pc(void)
{
    return s_pc;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 电脑配套命令分发中的辅助函数 seconds；具体数据流见下面的调用和返回分支。
 * EN: Helper seconds in Desktop companion command dispatch; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 * 阅读下游调用 / Follow calls: app_clock_read, LifeCore_Time
 */
static uint32_t seconds(void)
{
    app_datetime_t t;
    if (!app_clock_read(&t))
        return 0;
    return LifeCore_Time(t.year, t.month, t.day, t.hour, t.minute, t.second);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 电脑配套命令分发中的辅助函数 index；具体数据流见下面的调用和返回分支。
 * EN: Helper index in Desktop companion command dispatch; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *s, unsigned limit, unsigned *n
 * 返回类型 / Return type: bool
 */
static bool index(const char *s, unsigned limit, unsigned *n)
{
    unsigned v = 0;
    if (!*s)
        return false;
    while (*s)
    {
        if (*s < '0' || *s > '9' || v > limit / 10)
            return false;
        v = v * 10 + (unsigned)(*s++ - '0');
        if (v > limit)
            return false;
    }
    *n = v;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 电脑配套命令分发中的辅助函数 dispatch；具体数据流见下面的调用和返回分支。
 * EN: Helper dispatch in Desktop companion command dispatch; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *c, char *out, unsigned cap
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: strcmp, strncmp, app_personal_key_set, memset, app_personal_key_get, app_cloud_question, app_cloud_cancel, app_personal_todo, app_personal_set_todo, index ...
 */
static bool dispatch(const char *c, char *out, unsigned cap)
{
    unsigned i, n;
    bool ok = false;
    char key[129];
    app_todo_t task;
    app_settings_snapshot_t settings;
    if (!c || !out || cap < 32)
        return false;
    if (!strcmp(c, "hub ping"))
        ok = true;
    else if (!strncmp(c, "ai key ", 7))
        ok = app_personal_key_set(0, c + 7);
    else if (!strncmp(c, "ai speechkey ", 13))
        ok = app_personal_key_set(1, c + 13);
    else if (!strncmp(c, "ai ask ", 7))
    {
        memset(key, 0, sizeof(key));
        ok = app_personal_key_get(0, key) && app_cloud_question(c + 7, key);
        memset(key, 0, sizeof(key));
    }
    else if (!strcmp(c, "ai cancel"))
    {
        app_cloud_cancel();
        ok = true;
    }
    else if (!strncmp(c, "task add ", 9))
    {
        for (i = 0; i < 8; i++)
            if (app_personal_todo(i, &task) && !task.used)
                break;
        ok = i < 8 && c[9] && app_personal_set_todo(i, c + 9);
    }
    else if (!strncmp(c, "task toggle ", 12))
        ok = index(c + 12, 7, &i) && app_personal_toggle_todo(i);
    else if (!strncmp(c, "task delete ", 12))
        ok = index(c + 12, 7, &i) && app_personal_set_todo(i, "");
    else if (!strcmp(c, "task list"))
    {
        n = 0;
        for (i = 0; i < 8; i++)
            if (app_personal_todo(i, &task) && task.used)
                n++;
        snprintf(out, cap, "TASKS %u\r\n", n);
        return true;
    }
    else if (!strncmp(c, "timer ", 6))
    {
        LifeNote note;
        if (index(c + 6, 240, &n) && app_life_loaded())
        {
            if (!n)
            {
                for (i = 0; i < LIFE_NOTES; i++)
                    if (app_life_note(i, &note) && note.used && note.kind == 2)
                        app_life_delete(i);
                ok = true;
            }
            else
            {
                for (i = 0; i < LIFE_NOTES; i++)
                    if (app_life_note(i, &note) && (!note.used || (note.kind == 2 && note.fired)))
                        break;
                ok = i < LIFE_NOTES && app_life_focus(i, n, seconds());
            }
        }
    }
    else if (!strncmp(c, "mail peer ", 10))
    {
        char name[24], extra;
        unsigned id;
        if (sscanf(c + 10, "%8x %23s %c", &id, name, &extra) == 2 && id)
        {
            ok = app_personal_set_contact(0, id, name) && app_personal_select(0);
        }
    }
    else if (!strncmp(c, "mail send ", 10))
        ok = app_mail_send(c + 10);
    else if (!strcmp(c, "mail list"))
    {
        app_mail_t mail;
        n = app_personal_mail_count();
        if (n && app_personal_mail(n - 1, &mail))
            snprintf(out, cap, "MAIL %u %08lX %s\r\n", n, (unsigned long)mail.peer, mail.text);
        else
            snprintf(out, cap, "MAIL 0\r\n");
        return true;
    }
    else if (!strncmp(c, "pc ", 3))
    {
        if (strlen(c + 3) < sizeof(s_pc))
        {
            strcpy(s_pc, c + 3);
            ok = true;
        }
    }
    else if (!strncmp(c, "notify ", 7))
    {
        if (c[7] && strlen(c + 7) < 82 && app_life_loaded())
        {
            app_life_notify(1, seconds(), c + 7);
            if (!app_life_dnd())
                app_feedback_pulse(80);
            ok = true;
        }
    }
    else if (!strncmp(c, "rotate ", 7))
    {
        if (app_settings_read(&settings))
        {
            if (!strcmp(c + 7, "auto"))
            {
                settings.value.auto_rotate = 1;
                ok = true;
            }
            else if (!strcmp(c + 7, "portrait") || !strcmp(c + 7, "landscape"))
            {
                settings.value.auto_rotate = 0;
                settings.value.landscape = !strcmp(c + 7, "landscape");
                ok = true;
            }
            if (ok)
                ok = app_settings_update(&settings.value,
                                         APP_SETTING_AUTO_ROTATE | APP_SETTING_ORIENTATION);
        }
    }
    else if (!strncmp(c, "wifi set ", 9))
    {
        const char *split = strchr(c + 9, '|');
        char ssid[33];
        unsigned length = split ? (unsigned)(split - (c + 9)) : 0;
        if (length && length < sizeof(ssid) && strlen(split + 1) <= 64)
        {
            memcpy(ssid, c + 9, length);
            ssid[length] = 0;
            ok = app_links_wifi_join(ssid, split + 1);
        }
    }
    else if (!strncmp(c, "time ", 5))
    {
        app_datetime_t t;
        unsigned year, month, day, hour, minute, second;
        int used = 0;
        if (sscanf(c + 5, "%4u-%2u-%2u %2u:%2u:%2u%n", &year, &month, &day, &hour, &minute, &second,
                   &used) == 6 &&
            !c[5 + used])
        {
            memset(&t, 0, sizeof(t));
            t.year = (uint16_t)year;
            t.month = (uint8_t)month;
            t.day = (uint8_t)day;
            t.hour = (uint8_t)hour;
            t.minute = (uint8_t)minute;
            t.second = (uint8_t)second;
            {
                uint32_t at = LifeCore_Time(year, month, day, hour, minute, second);
                if (at || (year == 2000 && month == 1 && day == 1 && hour == 0 && minute == 0 &&
                           second == 0))
                {
                    t.weekday = (uint8_t)((at / 86400U + 5U) % 7U + 1U);
                    ok = app_clock_set(&t);
                }
            }
        }
        else if (sscanf(c + 5, "%2u:%2u:%2u%n", &hour, &minute, &second, &used) == 3 &&
                 !c[5 + used] && app_clock_read(&t))
        {
            t.hour = (uint8_t)hour;
            t.minute = (uint8_t)minute;
            t.second = (uint8_t)second;
            ok = app_clock_set(&t);
        }
    }
    else if (!strcmp(c, "wifi on"))
        ok = app_links_wifi_power(true);
    else if (!strcmp(c, "wifi off"))
        ok = app_links_wifi_power(false);
    else if (!strcmp(c, "esp flash"))
        ok = app_links_wifi_flash();
    else if (!strcmp(c, "record"))
        ok = app_audio_record();
    else if (!strcmp(c, "play"))
    {
        app_audio_snapshot_t a;
        ok = app_audio_read(&a) && app_audio_play(a.path);
    }
    else if (!strcmp(c, "stop"))
    {
        app_audio_stop();
        app_cloud_cancel();
        app_file_radio_cancel();
        app_mail_cancel();
        ok = true;
    }
    else if (!strcmp(c, "sendvoice"))
    {
        app_audio_snapshot_t a;
        ok = app_audio_read(&a) && a.state == APP_AUDIO_IDLE && app_file_radio_send(a.path, false);
    }
    else if (!strncmp(c, "web ", 4))
        ok = app_cloud_read_web(c + 4);
    else
        return false;
    snprintf(out, cap, ok ? "OK ACCEPTED\r\n" : "ERR INVALID_OR_BUSY\r\n");
    return true;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 电脑配套命令分发中的辅助函数 app_companion_command；具体数据流见下面的调用和返回分支。
 * EN: Helper app_companion_command in Desktop companion command dispatch; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *c, char *out, unsigned cap
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: strncmp, dispatch, snprintf, strlen, memmove, memcpy
 */
bool app_companion_command(const char *c, char *out, unsigned cap)
{
    uint32_t id = 0;
    const char *p;
    char prefix[24];
    unsigned count = 0, n, length;
    if (!c || !out)
        return false;
    if (strncmp(c, "rpc ", 4))
        return dispatch(c, out, cap);
    if (cap < 64)
        return false;
    p = c + 4;
    while (*p >= '0' && *p <= '9')
    {
        unsigned digit = (unsigned)(*p++ - '0');
        if (id > (UINT32_MAX - digit) / 10U || ++count > 10)
        {
            snprintf(out, cap, "ERR rpc id\r\n");
            return true;
        }
        id = id * 10U + digit;
    }
    if (!count || *p != ' ' || !p[1] || !strncmp(p + 1, "rpc ", 4))
    {
        snprintf(out, cap, "ERR rpc syntax\r\n");
        return true;
    }
    n = (unsigned)snprintf(prefix, sizeof(prefix), "RPC %lu ", (unsigned long)id);
    if (!dispatch(p + 1, out, cap - n))
        snprintf(out, cap - n, "ERR unsupported\r\n");
    length = (unsigned)strlen(out);
    memmove(out + n, out, length + 1U);
    memcpy(out, prefix, n);
    return true;
}
