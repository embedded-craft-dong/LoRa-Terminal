/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_personal.h
 * ZH: 联系人、待办、场景与个人设置。固定容量和双副本存储使资源可预算；密钥仅在用户明确保存时写入SD。
 * EN: Contacts, tasks, scenes and personal settings.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_PERSONAL_H
#define APP_PERSONAL_H
#include <stdbool.h>
#include <stdint.h>
#include "shortcut_config.h"
typedef struct
{
    uint32_t id;
    char name[24];
} app_contact_t;
typedef struct
{
    uint8_t brightness, volume, landscape, idle_mode, wifi, dnd, auto_rotate, reserved;
} app_scene_t;
typedef struct
{
    char text[80];
    uint8_t used, done;
} app_todo_t;
typedef struct
{
    uint32_t peer, id;
    char text[37];
    uint8_t unread, reserved[2];
} app_mail_t;
typedef struct
{
    uint32_t awake_s, audio_s, network_s, focus_s, xp, completed;
} app_usage_t;
/* UI-owner configuration. SD records include explicitly saved API keys in plaintext. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置：推进一个状态机步骤（app_personal_step）。
 * EN: Contacts, tasks, scenes and personal settings: advance one state-machine step (app_personal_step).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_personal_step(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置：判断空闲状态（app_personal_idle）。
 * EN: Contacts, tasks, scenes and personal settings: check idle state (app_personal_idle).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_personal_idle(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_loaded；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_loaded in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_personal_loaded(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_dirty；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_dirty in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_personal_dirty(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_revision；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_revision in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
unsigned app_personal_revision(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_contact；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_contact in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_personal_contact(unsigned index, app_contact_t *out);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置：设置（app_personal_set_contact）。
 * EN: Contacts, tasks, scenes and personal settings: set (app_personal_set_contact).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_personal_set_contact(unsigned index, uint32_t id, const char *name);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_peer；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_peer in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint32_t app_personal_peer(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_select；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_select in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_personal_select(unsigned index);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_scene；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_scene in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_personal_scene(unsigned index, app_scene_t *out);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置：设置（app_personal_set_scene）。
 * EN: Contacts, tasks, scenes and personal settings: set (app_personal_set_scene).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_personal_set_scene(unsigned index, const app_scene_t *scene);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_apply；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_apply in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_personal_apply(unsigned index);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_shortcut；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_shortcut in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_personal_shortcut(unsigned index, Shortcut *out);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置：设置（app_personal_set_shortcuts）。
 * EN: Contacts, tasks, scenes and personal settings: set (app_personal_set_shortcuts).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_personal_set_shortcuts(const char *six_lines);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_todo；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_todo in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_personal_todo(unsigned index, app_todo_t *out);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置：设置（app_personal_set_todo）。
 * EN: Contacts, tasks, scenes and personal settings: set (app_personal_set_todo).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_personal_set_todo(unsigned index, const char *text);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_toggle_todo；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_toggle_todo in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_personal_toggle_todo(unsigned index);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_usage；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_usage in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_personal_usage(app_usage_t *out);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置：设置（app_personal_key_set）。
 * EN: Contacts, tasks, scenes and personal settings: set (app_personal_key_set).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_personal_key_set(unsigned kind, const char *key);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置：取得（app_personal_key_get）。
 * EN: Contacts, tasks, scenes and personal settings: get (app_personal_key_get).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_personal_key_get(unsigned kind, char out[129]);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_mail_count；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_mail_count in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
unsigned app_personal_mail_count(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_mail；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_mail in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_personal_mail(unsigned index, app_mail_t *out);
/* 0 not available, 1 queued/dirty, 2 matching message durably saved. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置：接收（app_personal_receive_mail）。
 * EN: Contacts, tasks, scenes and personal settings: receive (app_personal_receive_mail).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
unsigned app_personal_receive_mail(uint32_t peer, uint32_t id, const char *text);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置：读取（app_personal_mail_read）。
 * EN: Contacts, tasks, scenes and personal settings: read (app_personal_mail_read).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_personal_mail_read(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 联系人、待办、场景与个人设置中的辅助函数 app_personal_next_mail_id；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_next_mail_id in Contacts, tasks, scenes and personal settings; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint32_t app_personal_next_mail_id(void);
#endif
