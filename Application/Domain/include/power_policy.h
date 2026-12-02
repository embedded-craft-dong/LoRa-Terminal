/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/power_policy.h
 * ZH: 低功耗策略纯函数。策略决定能否睡，平台负责怎样睡，便于穷举组合测试。
 * EN: Pure low-power policy.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef POWER_POLICY_H /* 防止纯电源策略枚举重复定义。 */
#define POWER_POLICY_H /* 设置头保护标志。 */
#include <stdint.h> /* 策略输入布尔量以uint8表达，时间为uint32。 */
typedef enum /* 定义纯策略选择的三个结果，和服务层含OFF/握手的状态不完全相同。 */
{
    POWER_ACTIVE, /* ACTIVE保持正常运行，是枚举值0。 */
    POWER_AOD, /* AOD表示低功耗显示策略，由上层实施具体外设关断。 */
    POWER_STOP /* STOP表示目标停止模式，返回该值并不直接执行CPU睡眠指令。 */
} PowerMode; /* 枚举类型名PowerMode，当前命名保留旧模块风格，不能宣称全工程已完全统一风格。 */
/* manual=0 automatic, 1 AOD, 2 STOP. A busy transaction always wins. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 低功耗策略纯函数中的辅助函数 PowerPolicy_Select；具体数据流见下面的调用和返回分支。
 * EN: Helper PowerPolicy_Select in Pure low-power policy; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
PowerMode PowerPolicy_Select(uint8_t external, uint8_t busy, uint8_t manual, uint8_t battery_stop, /* external/busy/manual/battery_stop输入外部供电、忙、手动模式请求及电池空闲选择。manual的具体编码需按实现阅读，不应仅由名字猜布尔。 */
                             uint32_t idle, uint32_t timeout); /* idle与timeout同单位，用于比较是否达到自动休眠门限；返回决策，不访问RTOS或寄存器。 */
#endif /* 结束策略头保护。 */
