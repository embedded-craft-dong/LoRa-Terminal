/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_log.h
 * ZH: 诊断和测量日志导出。固定长度环形历史限制内存；导出快照避免边读边改。
 * EN: Diagnostic and measurement log export.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_LOG_H
#define APP_LOG_H
#include <stdbool.h>
/* UI-owner telemetry, copied service snapshots only. No raw keys or user text. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 诊断和测量日志导出：推进一个状态机步骤（app_log_step）。
 * EN: Diagnostic and measurement log export: advance one state-machine step (app_log_step).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_log_step(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 诊断和测量日志导出：启动/初始化（app_log_start）。
 * EN: Diagnostic and measurement log export: start/initialize (app_log_start).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_log_start(bool measurement);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 诊断和测量日志导出：请求停止（app_log_stop）。
 * EN: Diagnostic and measurement log export: request stop (app_log_stop).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_log_stop(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 诊断和测量日志导出：判断忙状态（app_log_busy）。
 * EN: Diagnostic and measurement log export: check busy state (app_log_busy).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_log_busy(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 诊断和测量日志导出中的辅助函数 app_log_status；具体数据流见下面的调用和返回分支。
 * EN: Helper app_log_status in Diagnostic and measurement log export; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
const char *app_log_status(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 诊断和测量日志导出中的辅助函数 app_log_path；具体数据流见下面的调用和返回分支。
 * EN: Helper app_log_path in Diagnostic and measurement log export; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
const char *app_log_path(void);
#endif
