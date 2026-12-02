/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/app_health.c
 * ZH: 任务心跳健康判断。关注所有任务是否持续推进；使用无符号差值处理计时器回绕。
 * EN: Task heartbeat health checks.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_health.h" /* 声明健康状态布局和需要监督的任务数量；此算法不知道RTOS句柄，只认识任务编号和时间。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 任务心跳健康判断中的辅助函数 app_health_progress；具体数据流见下面的调用和返回分支。
 * EN: Helper app_health_progress in Task heartbeat health checks; see calls and return branches for its data flow.
 * 参数 / Parameters: app_health_state_t *state, unsigned task, uint32_t now_ms
 * 返回类型 / Return type: void
 */
void app_health_progress(app_health_state_t *state, unsigned task, uint32_t now_ms) /* 调用者给出共享状态、刚有进展的任务编号、当前毫秒；此函数不加锁，runtime包装层负责并发保护。 */
{
    if (task < APP_HEALTH_TASK_COUNT) /* 只允许合法任务下标写数组；越界任务被忽略，既不访问非法内存，也不设置超出范围的位。 */
    {
        state->last_progress_ms[task] = now_ms; /* 覆盖这个任务最后一次推进的时刻；它表示代码主动报告过进度，不自动证明任务产生了正确业务结果。 */
        state->seen_mask |= 1UL << task; /* 1UL左移task得到该任务专用位，再按位或进seen_mask。其他任务已经报告的位保留；第一次报告才把对应位从0置1。 */
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 任务心跳健康判断：检查（app_health_check）。
 * EN: Task heartbeat health checks: check (app_health_check).
 * 参数 / Parameters: const app_health_state_t *state, uint32_t now_ms, uint32_t timeout_ms
 * 返回类型 / Return type: bool
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
bool app_health_check(const app_health_state_t *state, uint32_t now_ms, uint32_t timeout_ms) /* 只读健康快照，输入当前时间和允许最长无进展时长，返回所有要求的任务是否同时满足条件。这里const约束不能通过state修改对象。 */
{
    unsigned task; /* 循环下标，后面逐个检查任务；不作为跨调用保留状态。 */
    if (state->seen_mask != ((1UL << APP_HEALTH_TASK_COUNT) - 1U)) /* 先要求所有任务都至少报告过一次。左移后减1生成低APP_HEALTH_TASK_COUNT位全1的掩码；实际mask必须等于它。 */
        return false; /* 只要缺一个任务首次报告就不健康；即使其他任务刚报告也不能代替它。 */
    for (task = 0; task < APP_HEALTH_TASK_COUNT; ++task) /* 遍历每个被监督的任务，从0到数量减1。这里只检查业务任务集合，不凭线程总数猜范围。 */
        if ((uint32_t)(now_ms - state->last_progress_ms[task]) > timeout_ms) /* 无符号相减得到距上次进展的毫秒。严格大于timeout才算过期，恰好等于门限仍通过；时间跨度须在可解释的回绕范围内。 */
            return false; /* 任一任务过期立即否决，不必继续检查剩余任务；调用者据false停止健康喂狗流程。 */
    return true; /* 走到这里说明已见过全部任务且没有一个超时，返回true；不是外设功能正确性的证明。 */
}
