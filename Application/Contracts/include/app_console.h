/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_console.h
 * ZH: USB串口命令和回复。接收分片先组行；输入过长后重新同步，不把截断内容当有效命令。
 * EN: USB serial commands and replies.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_CONSOLE_H
#define APP_CONSOLE_H
#include <stdbool.h>
/* UI owner: settings and power commands are serialized with touch interaction. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB串口命令和回复：轮询推进（app_console_poll）。
 * EN: USB serial commands and replies: poll/advance (app_console_poll).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_console_poll(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB串口命令和回复中的辅助函数 app_console_quiesce；具体数据流见下面的调用和返回分支。
 * EN: Helper app_console_quiesce in USB serial commands and replies; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_console_quiesce(void);
#endif
