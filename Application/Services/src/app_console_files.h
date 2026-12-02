/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_console_files.h
 * ZH: USB串口文件传输状态机。偏移、长度、CRC都要核对；临时文件同步关闭后才发布。
 * EN: USB serial file-transfer state machine.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_CONSOLE_FILES_H
#define APP_CONSOLE_FILES_H
#include <stdbool.h>
/* UI owner. True means handled; result is taken after copied SD requests complete. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB串口文件传输状态机中的辅助函数 app_console_files_command；具体数据流见下面的调用和返回分支。
 * EN: Helper app_console_files_command in USB serial file-transfer state machine; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_console_files_command(const char *line);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB串口文件传输状态机：推进一个状态机步骤（app_console_files_step）。
 * EN: USB serial file-transfer state machine: advance one state-machine step (app_console_files_step).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_console_files_step(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB串口文件传输状态机中的辅助函数 app_console_files_reply；具体数据流见下面的调用和返回分支。
 * EN: Helper app_console_files_reply in USB serial file-transfer state machine; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_console_files_reply(char *out, unsigned cap);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB串口文件传输状态机中的辅助函数 app_console_files_quiesce；具体数据流见下面的调用和返回分支。
 * EN: Helper app_console_files_quiesce in USB serial file-transfer state machine; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_console_files_quiesce(void);
#endif
