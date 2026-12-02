/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_life.h
 * ZH: 笔记、提醒与通知记录。提醒状态和附件路径属于数据模型；界面不直接写SD。
 * EN: Notes, reminders and notifications.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_LIFE_H
#define APP_LIFE_H
#include "life_core.h"
#include <stdbool.h>
/* UI-owner service: callbacks enqueue copied file operations; never call FatFs. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录：推进一个状态机步骤（app_life_step）。
 * EN: Notes, reminders and notifications: advance one state-machine step (app_life_step).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_life_step(uint32_t now_seconds);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录：判断空闲状态（app_life_idle）。
 * EN: Notes, reminders and notifications: check idle state (app_life_idle).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_life_idle(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_loaded；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_loaded in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_life_loaded(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_dirty；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_dirty in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_life_dirty(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_error；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_error in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_life_error(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_revision；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_revision in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
unsigned app_life_revision(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_note；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_note in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_life_note(unsigned index, LifeNote *note);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录：保存（app_life_save）。
 * EN: Notes, reminders and notifications: save (app_life_save).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_life_save(unsigned index, const char *text, uint32_t due);
/* Attach only after the producer has closed a complete file. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_attach；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_attach in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_life_attach(unsigned index, const char *path, bool voice);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_card；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_card in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
unsigned app_life_card(bool landscape, unsigned slot);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录：设置（app_life_set_card）。
 * EN: Notes, reminders and notifications: set (app_life_set_card).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_life_set_card(bool landscape, unsigned slot, unsigned kind);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_focus；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_focus in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_life_focus(unsigned index, unsigned minutes, uint32_t now_seconds);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_delete；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_delete in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_life_delete(unsigned index);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_undo；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_undo in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_life_undo(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_dnd；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_dnd in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_life_dnd(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录：设置（app_life_set_dnd）。
 * EN: Notes, reminders and notifications: set (app_life_set_dnd).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_life_set_dnd(bool on);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_notify；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_notify in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_life_notify(unsigned kind, uint32_t now, const char *text);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_messages；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_messages in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
unsigned app_life_messages(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录中的辅助函数 app_life_message；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_message in Notes, reminders and notifications; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_life_message(unsigned index, LifeMessage *message);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 笔记、提醒与通知记录：读取（app_life_mark_read）。
 * EN: Notes, reminders and notifications: read (app_life_mark_read).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_life_mark_read(void);
#endif
