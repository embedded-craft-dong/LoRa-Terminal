/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_transfer.h
 * ZH: 升级下载接收缓冲与背压。生产者不能覆盖尚未消费的块；接收结束后仍需等待持久化结果。
 * EN: Update download buffering and backpressure.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_TRANSFER_H
#define APP_TRANSFER_H
#include <stdbool.h>
#include <stdint.h>
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级下载接收缓冲与背压：启动/初始化（app_transfer_start）。
 * EN: Update download buffering and backpressure: start/initialize (app_transfer_start).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_transfer_start(void);
/* Five minute explicit receive window; no unsolicited overwrite of SD firmware. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级下载接收缓冲与背压：更新（app_transfer_arm_update）。
 * EN: Update download buffering and backpressure: update (app_transfer_arm_update).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_transfer_arm_update(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级下载接收缓冲与背压：判断忙状态（app_transfer_busy）。
 * EN: Update download buffering and backpressure: check busy state (app_transfer_busy).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_transfer_busy(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级下载接收缓冲与背压中的辅助函数 app_transfer_armed；具体数据流见下面的调用和返回分支。
 * EN: Helper app_transfer_armed in Update download buffering and backpressure; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_transfer_armed(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级下载接收缓冲与背压：请求取消（app_transfer_cancel）。
 * EN: Update download buffering and backpressure: request cancellation (app_transfer_cancel).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_transfer_cancel(void);
#endif
