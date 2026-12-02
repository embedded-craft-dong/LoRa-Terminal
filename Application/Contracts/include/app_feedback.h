/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_feedback.h
 * ZH: 振动反馈脉冲。有界脉冲和休眠取消，避免震动马达长期通电。
 * EN: Haptic feedback pulses.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_FEEDBACK_H /* 避免反馈接口头重复展开。 */
#define APP_FEEDBACK_H /* 设置头保护。 */
#include <stdbool.h> /* 启动与活动条件使用bool。 */
#include <stdint.h> /* step时间戳使用uint32毫秒。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 振动反馈脉冲：启动/初始化（app_feedback_start）。
 * EN: Haptic feedback pulses: start/initialize (app_feedback_start).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_feedback_start(void); /* 创建反馈锁，只应启动一次；false需要由启动流程处理。 */
/* Copied request, 1..300 ms; repeated calls coalesce, never prolong indefinitely. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 振动反馈脉冲中的辅助函数 app_feedback_pulse；具体数据流见下面的调用和返回分支。
 * EN: Helper app_feedback_pulse in Haptic feedback pulses; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_feedback_pulse(unsigned milliseconds); /* 提交期望振动时长；实现限300ms并以最大待处理值合并，忙时允许丢弃，返回void不保证每次兑现。 */
/* Input task owns motor output; low power always forces off. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 振动反馈脉冲：推进一个状态机步骤（app_feedback_step）。
 * EN: Haptic feedback pulses: advance one state-machine step (app_feedback_step).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_feedback_step(uint32_t now_ms, bool active); /* 由输入任务周期推进振动，非active会关闭并丢弃待处理反馈，时长精度受调用周期限制。 */
#endif /* 结束反馈头保护。 */
