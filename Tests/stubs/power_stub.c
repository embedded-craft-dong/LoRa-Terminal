/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/stubs/power_stub.c
 * ZH: power_stub 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for power_stub.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_power.h"
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: power_stub 主机测试替身/断言：判断忙状态（app_update_busy）。
 * EN: Host test fixtures and assertions for power_stub: check busy state (app_update_busy).
 * 返回类型 / Return type: bool
 */
bool app_update_busy(void){return false;}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: power_stub 主机测试替身/断言：读取（app_power_read）。
 * EN: Host test fixtures and assertions for power_stub: read (app_power_read).
 * 参数 / Parameters: app_power_snapshot_t *p
 * 返回类型 / Return type: bool
 */
bool app_power_read(app_power_snapshot_t *p){(void)p;return false;}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 仅接受本轮epoch的任务确认，并把任务编号对应位置1。
 * EN: Accept an acknowledgement only for the current epoch and set the task bit.
 * 参数 / Parameters: app_task_id_t t,uint32_t epoch
 * 返回类型 / Return type: void
 */
void app_power_ack(app_task_id_t t,uint32_t epoch){(void)t;(void)epoch;}
