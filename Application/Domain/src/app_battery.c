/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/app_battery.c
 * ZH: 电池换算与充电状态提示。充满及闪烁状态是估计/提示，不是专用充电故障寄存器读数。
 * EN: Battery conversion and charge-state hints.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_battery.h" /* 引入充电提示状态和电量寄存器解码接口；软件提示不替代硬件充电保护。 */
#include <string.h> /* 初次或长时间未采样时使用memset重置历史窗口。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 电池换算与充电状态提示：推进一个状态机步骤（app_charge_step）。
 * EN: Battery conversion and charge-state hints: advance one state-machine step (app_charge_step).
 * 参数 / Parameters: app_charge_state_t *s, uint32_t now, bool external, bool pin, bool valid, uint16_t mv, uint16_t soc
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memset
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
void app_charge_step(app_charge_state_t *s, uint32_t now, bool external, bool pin, bool valid, /* 周期提供当前时间、外接电源、归一化充电状态脚及电量读数是否有效；s保存去抖/窗口历史。 */
                     uint16_t mv, uint16_t soc) /* mv是毫伏，soc用百分比乘256的Q8值，不是0～100整数。 */
{
    if (!s) /* 空状态指针不能更新，避免非法写内存。 */
        return; /* 直接忽略本次调用。 */
    if (!s->initialized || (uint32_t)(now - s->sampled) > 5000U) /* 从未初始化或超过5秒没采样时重建窗口，旧边沿频率和稳定时间已不能连续解释。 */
    {
        memset(s, 0, sizeof(*s)); /* 清状态，包括此前充满估计和边沿计数，不把旧数据带到新观察窗口。 */
        s->initialized = true; /* 标初始化完成，之后在采样连续时不再清空。 */
        s->last_pin = pin; /* 用当前pin作初始参考，避免首次读取虚构一个边沿。 */
        s->window = now; /* 启动2秒边沿统计窗口。 */
        s->sampled = now - 100U; /* 将采样时刻设为now−100，使本次立刻满足100ms采样门限；无符号运算允许now很小时回绕。 */
    }
    if ((uint32_t)(now - s->sampled) < 100U) /* 距上次有效采样不足100ms就不推进计数，避免调用频率改变滤波含义。 */
        return; /* 保持原状态，等下一次达到采样间隔。 */
    s->sampled = now; /* 本次采样被接受，更新采样时刻。 */
    if (pin == s->last_pin) /* 状态脚与上次相同，累计稳定样本数。 */
    {
        if (s->stable < 3) /* 稳定计数最大3，避免无限增长/溢出。 */
            ++s->stable; /* 增加一次稳定确认，不是增加毫秒数。 */
    }
    else /* 电平变化时走新边沿分支。 */
    {
        s->last_pin = pin; /* 保存新电平供下一采样比较。 */
        s->stable = 0; /* 稳定计数从0重新开始，不能马上接受刚变化的状态。 */
        if (s->edges < 255) /* 边沿数最大255，饱和而不回绕。 */
            ++s->edges; /* 记录窗口里又发生一次跳变，用于识别状态脚快速变化提示。 */
    }
    if (s->stable >= 2) /* 至少两个相同后续样本后才更新charging，抑制单次抖动。 */
        s->charging = external && pin; /* 有外接电源且pin表示充电时才认为charging；无外接电即使pin有效也不算充电。 */
    if ((uint32_t)(now - s->window) >= 2000U) /* 到2秒窗口末才更新故障提示，避免每个边沿立即报警。 */
    {
        s->fault_hint = external && s->edges >= 5; /* 插电且2秒内至少5次边沿就给fault_hint；这只是异常跳变提示，不是已解码的硬件故障码。 */
        s->edges = 0; /* 清边沿累计，为下一窗口重新统计。 */
        s->window = now; /* 窗口起点移到现在。 */
    }
    if (s->charging) /* 一旦观察到稳定充电，就记曾充电，后面估计充满需要这个历史。 */
        s->seen_charge = true; /* seen_charge保留到拔电或重建状态，不随某次charging变false立即清除。 */
    if (!external) /* 拔掉外接电时撤销本次充电过程的全部充满判断。 */
    {
        s->charging = s->seen_charge = s->fault_hint = s->full_estimate = s->timing_full = false; /* 链式赋false同时清charging、seen_charge、fault_hint、full_estimate和timing_full，避免拔电后还显示充满流程。 */
        return; /* 拔电分支结束，不再检查后面的满电条件。 */
    }
    if (s->seen_charge && !s->charging && !s->fault_hint && valid && mv >= 4150 && /* 必须曾充电、当前不充、无异常提示、电量有效且电压≥4150mV，才开始考虑充满估计。 */
        soc >= 98U * 256U) /* 同时Q8电量≥98×256，即至少98%；它仍是软件估计条件而非充电IC终止判据。 */
    {
        if (!s->timing_full) /* 满足条件的连续区间若尚未开始，记录一次起点。 */
        {
            s->full_at = now; /* 开始充满候选计时，不把之前不满足条件的时间累计。 */
            s->timing_full = true; /* 标正在观察，下一轮继续用同一full_at。 */
        }
        s->full_estimate = (uint32_t)(now - s->full_at) >= 60000U; /* 条件连续保持至少60秒才把full_estimate设true；这不替代实测充电电流/终止状态。 */
    }
    else /* 任一充满候选条件不满足就撤销连续观察。 */
        s->full_estimate = s->timing_full = false; /* 同时清估计和计时标志，下次要重新连续满60秒。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 电池换算与充电状态提示：解码（app_battery_decode）。
 * EN: Battery conversion and charge-state hints: decode (app_battery_decode).
 * 参数 / Parameters: const uint8_t bytes[4], uint16_t *millivolts, uint16_t *soc_q8
 * 返回类型 / Return type: bool
 */
bool app_battery_decode(const uint8_t bytes[4], uint16_t *millivolts, uint16_t *soc_q8) /* 将4字节电量计寄存器数据转电压与SOC；当前接口没有NULL防护，调用者必须提供有效缓冲和输出地址。 */
{
    uint32_t raw = ((uint32_t)bytes[0] << 8) | bytes[1]; /* 前两个字节按高位在前拼电压原始码，用uint32承接后面乘法。 */
    uint16_t soc = (uint16_t)(((uint16_t)bytes[2] << 8) | bytes[3]); /* 后两个字节组SOC Q8码，保留小数部分。 */
    uint16_t mv = (uint16_t)(raw * 5U / 64U); /* raw乘5除64换算毫伏，整数除法会丢弃不足1mV部分。 */
    if (mv < 2500U || mv > 4500U) /* 电压小于2500或大于4500mV视作超出本单串电池应用的可信范围。 */
        return false; /* 不把异常电压写入输出，返回false供上层标无效。 */
    *millivolts = mv; /* 把已检查电压写出。 */
    *soc_q8 = soc > 25600U ? 25600U : soc; /* SOC最多夹到25600即100%，防寄存器估算略超100导致UI溢出；单位仍Q8。 */
    return true; /* 表示这组数据通过范围检查，不表示已做精密电池容量校准。 */
}
