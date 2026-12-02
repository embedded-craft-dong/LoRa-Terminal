/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/power_policy.c
 * ZH: 低功耗策略纯函数。策略决定能否睡，平台负责怎样睡，便于穷举组合测试。
 * EN: Pure low-power policy.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "power_policy.h"
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 低功耗策略纯函数中的辅助函数 PowerPolicy_Select；具体数据流见下面的调用和返回分支。
 * EN: Helper PowerPolicy_Select in Pure low-power policy; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t external, uint8_t busy, uint8_t manual, uint8_t battery_stop, uint32_t idle, uint32_t timeout
 * 返回类型 / Return type: PowerMode
 */
//详解策略文件：只回答“选哪个模式”   给我六个条件，我返回一个建议的电源模式。
/*参数	            含义
external	    是否有外接电源
busy	        是否有不适合被休眠打断的工作
manual	        手动选择：0 自动，1 AOD，2 STOP
battery_stop	自动休眠时，是否选择 STOP
idle	        已经空闲了多久
timeout	        允许空闲多久后自动休眠*/
PowerMode PowerPolicy_Select(uint8_t external, uint8_t busy, uint8_t manual, uint8_t battery_stop,
                             uint32_t idle, uint32_t timeout)
{
    if (busy)           // 忙的时候，不睡
        return POWER_ACTIVE;
    if (manual == 1)        //手动要求 AOD
        return POWER_AOD;       //如果用户手动选择了 1，就返回 AOD。
    if (manual == 2)            //手动要求 STOP
        return POWER_STOP;      //用户手动选择了 2，就返回 STOP。
    if (external || idle < timeout)     //有外接电源，或者还没空闲够，就继续工作
        return POWER_ACTIVE;
    return battery_stop ? POWER_STOP : POWER_AOD;       // 剩下的情况，选择自动休眠模式  所以这里只需要决定：自动休眠究竟用 STOP，还是 AOD？
}
