/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/app_boot_health.h
 * ZH: 新镜像健康观察窗口。只有持续健康且活动的运行窗口才能确认试运行镜像。
 * EN: New-image health observation window.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_BOOT_HEALTH_H /* 防止试运行确认状态类型重复定义。 */
#define APP_BOOT_HEALTH_H /* 设置保护标记。 */
#include <stdbool.h> /* 使用bool表示观察状态和确认触发。 */
#include <stdint.h> /* 健康窗口用32位时间。 */
typedef struct /* 定义升级后健康观察的跨周期状态。 */
{
    uint32_t healthy_since; /* 保存连续健康区间起点；只有observing为真时才有对应意义。 */
    bool observing; /* 表示正在累计连续健康时间，健康中断时要撤销。 */
    bool attempted; /* 记录是否已发出过一次确认尝试，避免每个监督周期重复写Flash。 */
} app_boot_health_t; /* 命名这个小状态机，和IWDG任务心跳状态不同。 */
/* One confirmation attempt only after 30 continuous seconds of healthy active
 * operation. Sleeping and unhealthy intervals do not qualify a trial image. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 新镜像健康观察窗口中的辅助函数 app_boot_health_observe；具体数据流见下面的调用和返回分支。
 * EN: Helper app_boot_health_observe in New-image health observation window; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_boot_health_observe(app_boot_health_t *state, uint32_t now, bool healthy_active); /* 输入当前时间与是否健康且活动；输出是否到了该尝试确认镜像的时刻，函数本身不写Flash。 */
#endif /* 结束头保护。 */
