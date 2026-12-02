/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_power.h
 * ZH: 活动、AOD、STOP和关机协调。用epoch和确认位图等待资源拥有者停稳；外接电源不自动休眠。
 * EN: Active, AOD, STOP and shutdown coordination.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_POWER_H
#define APP_POWER_H
#include "app_runtime.h"
typedef enum
{
    APP_POWER_ACTIVE,
    APP_POWER_AOD,
    APP_POWER_STOP,
    APP_POWER_OFF /* Quiesce, release latch; STOP fallback if USB still supplies power. */
} app_power_mode_t;
typedef struct
{
    app_power_mode_t mode;
    uint32_t epoch, acknowledged;
    bool transition_failed;
} app_power_snapshot_t;
/*成员	                含义
mode	            当前要求的电源模式
epoch	            当前休眠/唤醒过程的轮次编号
acknowledged	    哪些任务已经确认准备好了
transition_failed	上次切换是否发生了失败   */
#define APP_POWER_ALL_TASKS 0x3FU       //11 1111
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调：启动/初始化（app_power_start）。
 * EN: Active, AOD, STOP and shutdown coordination: start/initialize (app_power_start).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_power_start(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调：读取（app_power_read）。
 * EN: Active, AOD, STOP and shutdown coordination: read (app_power_read).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_power_read(app_power_snapshot_t *view);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调中的辅助函数 app_power_request；具体数据流见下面的调用和返回分支。
 * EN: Helper app_power_request in Active, AOD, STOP and shutdown coordination; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_power_request(app_power_mode_t mode);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调中的辅助函数 app_power_activity；具体数据流见下面的调用和返回分支。
 * EN: Helper app_power_activity in Active, AOD, STOP and shutdown coordination; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_power_activity(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调中的辅助函数 app_power_wake；具体数据流见下面的调用和返回分支。
 * EN: Helper app_power_wake in Active, AOD, STOP and shutdown coordination; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_power_wake(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 仅接受本轮epoch的任务确认，并把任务编号对应位置1。
 * EN: Accept an acknowledgement only for the current epoch and set the task bit.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_power_ack(app_task_id_t task, uint32_t epoch);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 监督休眠握手和超时回退；必要资源确认后才调用平台低功耗动作。
 * EN: Supervise the sleep handshake and timeout recovery before entering platform low-power states.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_power_supervise(void);
#endif
