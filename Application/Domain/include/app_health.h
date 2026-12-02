/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/app_health.h
 * ZH: 任务心跳健康判断。关注所有任务是否持续推进；使用无符号差值处理计时器回绕。
 * EN: Task heartbeat health checks.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_HEALTH_H /* 避免健康状态类型重复定义。 */
#define APP_HEALTH_H /* 设置头包含标记。 */
#include <stdbool.h> /* 健康检查返回bool。 */
#include <stdint.h> /* 毫秒时间戳和位图需要uint32。 */
#define APP_HEALTH_TASK_COUNT 6U /* 监督6个业务任务；此数与任务枚举/位掩码必须一致，新增任务不能只改某一处。 */
/** 纯逻辑状态，由 Runtime 临界区保护；不引用 HAL/RTOS/LVGL。 */
typedef struct /* 定义与RTOS无关的健康状态，可在主机单元测试中直接构造。 */
{
    uint32_t last_progress_ms[APP_HEALTH_TASK_COUNT]; /* 数组每一项保存对应任务最近一次真实进展时间，不是累计运行时长。 */
    uint32_t seen_mask; /* seen_mask记录哪些任务至少报告过一次，防上电时零时间戳被误认为已经健康。 */
} app_health_state_t; /* 健康状态类型名，实例由运行时持有并负责并发保护。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 任务心跳健康判断中的辅助函数 app_health_progress；具体数据流见下面的调用和返回分支。
 * EN: Helper app_health_progress in Task heartbeat health checks; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_health_progress(app_health_state_t *state, unsigned task, uint32_t now_ms); /* task是数组索引，now_ms更新该任务进展；函数只改状态，不喂硬件狗。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 任务心跳健康判断：检查（app_health_check）。
 * EN: Task heartbeat health checks: check (app_health_check).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_health_check(const app_health_state_t *state, uint32_t now_ms, uint32_t timeout_ms); /* 检查是否全部见过且均未超过timeout_ms；此纯判断不等于确认每个任务业务结果正确。 */
#endif /* 结束健康头保护。 */
