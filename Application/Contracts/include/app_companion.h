/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_companion.h
 * ZH: 电脑配套命令分发。命令有长度边界；通过服务接口请求动作，不直接访问外设。
 * EN: Desktop companion command dispatch.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_COMPANION_H
#define APP_COMPANION_H
#include <stdbool.h>
/* UI owner, bounded explicit commands. Unknown commands return false. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 电脑配套命令分发中的辅助函数 app_companion_command；具体数据流见下面的调用和返回分支。
 * EN: Helper app_companion_command in Desktop companion command dispatch; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_companion_command(const char *line, char *reply, unsigned capacity);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 电脑配套命令分发中的辅助函数 app_companion_pc；具体数据流见下面的调用和返回分支。
 * EN: Helper app_companion_pc in Desktop companion command dispatch; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
const char *app_companion_pc(void);
#endif
