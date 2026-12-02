/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/app_boot_health.c
 * ZH: 新镜像健康观察窗口。只有持续健康且活动的运行窗口才能确认试运行镜像。
 * EN: New-image health observation window.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_boot_health.h" /* 引入试启动健康观察状态；该模块只决定什么时候应尝试确认新镜像，不直接写Flash。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 新镜像健康观察窗口中的辅助函数 app_boot_health_observe；具体数据流见下面的调用和返回分支。
 * EN: Helper app_boot_health_observe in New-image health observation window; see calls and return branches for its data flow.
 * 参数 / Parameters: app_boot_health_t *s, uint32_t now, bool healthy_active
 * 返回类型 / Return type: bool
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
bool app_boot_health_observe(app_boot_health_t *s, uint32_t now, bool healthy_active) /* 接收状态实例、当前毫秒以及调用方给出的“健康且活动”条件；返回true只在应执行一次镜像确认时出现。 */
{
    if (s->attempted) /* 已经尝试过确认就不再重复触发，避免每轮都写确认元数据。 */
        return false; /* false在这里不是健康失败，而是本次没有新的确认动作；调用方必须理解此函数的事件式返回语义。 */
    if (!healthy_active) /* 只要当前不满足健康且活动，就不能把这段时间累计为可确认的新固件运行时间。 */
    {
        s->observing = false; /* 取消正在观察的连续健康区间；下次恢复健康要重新计满30秒，不把碎片时间加起来。 */
        return false; /* 本次不发确认请求，保留attempted原值；异常后仍允许未来重新开始观察。 */
    }
    if (!s->observing) /* 健康条件成立但还没开始一个连续区间，才初始化区间起点；否则不能每轮重置计时。 */
    {
        s->observing = true; /* 标记观察已开始，让后续健康调用保留同一个healthy_since。 */
        s->healthy_since = now; /* 把本轮now记作连续健康的起点；不是MCU启动时间，也不是累计健康时长。 */
    }
    if ((uint32_t)(now - s->healthy_since) < 30000U) /* 连续健康不足30000毫秒就继续等；使用差值处理计数回绕，在门限恰好达到时进入确认路径。 */
        return false; /* 时间不够，暂不确认镜像，下一次周期调用继续观察。 */
    s->attempted = true; /* 先标记已经尝试，再通知调用方执行确认；如果底层确认失败，runtime进入故障路径，不在这里无限重写。 */
    return true; /* 唯一触发确认的返回点；意思是“现在应尝试确认”，不是“Flash确认已成功”。 */
}
