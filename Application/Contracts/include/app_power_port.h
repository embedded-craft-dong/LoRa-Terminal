/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_power_port.h
 * ZH: 活动、AOD、STOP和关机协调。用epoch和确认位图等待资源拥有者停稳；外接电源不自动休眠。
 * EN: Active, AOD, STOP and shutdown coordination.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_POWER_PORT_H
#define APP_POWER_PORT_H
#include <stdbool.h>
/* Called only after every resource owner acknowledges quiescence. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调：请求停止（app_power_port_stop）。
 * EN: Active, AOD, STOP and shutdown coordination: request stop (app_power_port_stop).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_power_port_stop(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调中的辅助函数 app_power_port_latch；具体数据流见下面的调用和返回分支。
 * EN: Helper app_power_port_latch in Active, AOD, STOP and shutdown coordination; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_power_port_latch(bool enabled);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调中的辅助函数 app_power_port_radio_sleep；具体数据流见下面的调用和返回分支。
 * EN: Helper app_power_port_radio_sleep in Active, AOD, STOP and shutdown coordination; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_power_port_radio_sleep(bool sleep);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调中的辅助函数 app_power_port_usb；具体数据流见下面的调用和返回分支。
 * EN: Helper app_power_port_usb in Active, AOD, STOP and shutdown coordination; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_power_port_usb(bool enabled);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调中的辅助函数 app_power_port_display；具体数据流见下面的调用和返回分支。
 * EN: Helper app_power_port_display in Active, AOD, STOP and shutdown coordination; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_power_port_display(bool sleep);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 活动、AOD、STOP和关机协调：判断空闲状态（app_power_port_idle）。
 * EN: Active, AOD, STOP and shutdown coordination: check idle state (app_power_port_idle).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_power_port_idle(void);
#endif
