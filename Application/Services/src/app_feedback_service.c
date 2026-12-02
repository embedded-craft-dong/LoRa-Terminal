/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_feedback_service.c
 * ZH: 振动反馈脉冲。有界脉冲和休眠取消，避免震动马达长期通电。
 * EN: Haptic feedback pulses.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_feedback.h" /* 定义反馈服务的启动、请求和推进接口。 */
#include "app_platform.h" /* 实际马达开关委托平台驱动。 */
#include "cmsis_os2.h" /* 多任务可请求振动，需要互斥锁保护待处理值。 */
static osMutexId_t s_lock; /* 静态互斥锁句柄初值NULL，启动后才可接受请求。 */
static unsigned s_pending; /* 只保留一个待处理脉冲时长，不是无限队列。 */
static bool s_on; /* 记录当前是否已打开马达，由step执行者维护，不由请求方直接改。 */
static uint32_t s_at, s_duration; /* s_at是当前脉冲开始毫秒，s_duration是当前脉冲持续毫秒。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 振动反馈脉冲：启动/初始化（app_feedback_start）。
 * EN: Haptic feedback pulses: start/initialize (app_feedback_start).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexNew
 */
bool app_feedback_start(void) /* 启动反馈服务，只创建同步资源，不立即振动。 */
{
    const osMutexAttr_t a = {.name = "feedback", .attr_bits = osMutexPrioInherit}; /* 锁命名feedback并启用优先级继承，降低低优先级持锁阻塞高优先级的影响。 */
    if (s_lock) /* 已有句柄说明已启动。 */
        return false; /* 重复启动返回false，不能将本函数当幂等ensure调用。 */
    s_lock = osMutexNew(&a); /* 创建互斥锁，NULL代表资源分配失败。 */
    return s_lock != 0; /* 以句柄是否非零报告启动结果。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 振动反馈脉冲中的辅助函数 app_feedback_pulse；具体数据流见下面的调用和返回分支。
 * EN: Helper app_feedback_pulse in Haptic feedback pulses; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned ms
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
void app_feedback_pulse(unsigned ms) /* 外部提交期望脉冲毫秒数，非阻塞并允许合并/丢弃。 */
{
    if (!s_lock || !ms) /* 没初始化或时长0都不处理。 */
        return; /* 直接返回，无错误码反馈给调用者。 */
    if (ms > 300U) /* 最长单次脉冲限300ms，避免普通请求无限振动。 */
        ms = 300U; /* 超限裁为300，不排多个300ms片段。 */
    if (osMutexAcquire(s_lock, 0) != osOK) /* 尝试立即拿锁，忙就不等待，减轻UI响应延迟。 */
        return; /* 拿不到锁本请求被丢弃；当前接口不承诺每个反馈必达。 */
    if (ms > s_pending) /* 只在新时长大于已有待处理时长时替换。 */
        s_pending = ms; /* 合并为最大时长，不累加，连续点击不会无限叠加振动时间。 */
    osMutexRelease(s_lock); /* 更新完待处理值立即释放锁。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 振动反馈脉冲：推进一个状态机步骤（app_feedback_step）。
 * EN: Haptic feedback pulses: advance one state-machine step (app_feedback_step).
 * 参数 / Parameters: uint32_t now, bool active
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease, app_platform_motor
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
void app_feedback_step(uint32_t now, bool active) /* 由输入任务周期推进，now单位毫秒，active决定是否允许振动。 */
{
    unsigned pending; /* 局部pending承接本轮取走的请求。 */
    if (!s_lock) /* 尚未初始化不能操作锁。 */
        return; /* 跳过本轮。 */
    osMutexAcquire(s_lock, osWaitForever); /* 等待锁取请求；这里未检查Acquire返回，依赖合法任务上下文与有效锁。 */
    pending = s_pending; /* 复制待处理时长。 */
    s_pending = 0; /* 立即清邮箱，表示本轮已消费，后续分支即使不用它也不会保留到下轮。 */
    osMutexRelease(s_lock); /* 释放共享锁，后面GPIO和计时操作不占此锁。 */
    if (!active || (s_on && (uint32_t)(now - s_at) >= s_duration)) /* 非活动或当前脉冲到期都进入关闭路径，使用无符号差处理时间回绕。 */
    {
        if (s_on) /* 仅当前记录为开启才写关闭GPIO。 */
            app_platform_motor(false); /* 平台将马达使能拉低。 */
        s_on = false; /* 软件也标关闭，与正常驱动动作保持一致。 */
        return; /* 本轮直接返回；刚取到的pending会被丢弃，不是自动接着振下一次。 */
    }
    if (!s_on && pending) /* 只有当前未振动且本轮有请求才开始新的脉冲；正在振动时取到的新请求也不会排队保留。 */
    {
        s_duration = pending; /* 保存这次脉冲时长，已经由pulse裁至最多300ms。 */
        s_at = now; /* 开始时刻取本轮now，实际结束精度受step调用周期影响。 */
        s_on = true; /* 先标软件开启。 */
        app_platform_motor(true); /* 再驱动马达使能；没有电流反馈，所以状态为true不证明马达实际转动。 */
    }
}
