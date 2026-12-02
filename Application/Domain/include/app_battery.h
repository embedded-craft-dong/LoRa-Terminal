/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/app_battery.h
 * ZH: 电池换算与充电状态提示。充满及闪烁状态是估计/提示，不是专用充电故障寄存器读数。
 * EN: Battery conversion and charge-state hints.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_BATTERY_H /* 避免重复声明充电状态结构。 */
#define APP_BATTERY_H /* 设置包含保护标志。 */
#include <stdbool.h> /* 状态字段和返回值使用bool。 */
#include <stdint.h> /* 时间戳和电量寄存器使用固定宽度无符号整数。 */
/** MAX17048 VCELL/SOC 的纯解码，不执行总线访问。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 电池换算与充电状态提示：解码（app_battery_decode）。
 * EN: Battery conversion and charge-state hints: decode (app_battery_decode).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_battery_decode(const uint8_t bytes[4], uint16_t *millivolts, uint16_t *soc_q8); /* 输入4字节电量计数据，输出毫伏和百分比×256的SOC；调用方提供有效指针，false表示数据范围不可信。 */
typedef struct /* 定义充电观察状态，跨多次采样保留历史。 */
{
    uint32_t sampled, window, full_at; /* sampled是上次采样时刻，window是边沿统计窗口起点，full_at是连续满足充满估计条件的起点；均为毫秒时间戳，不是时长。 */
    uint8_t stable, edges; /* stable统计连续稳定样本，edges统计窗口内跳变；均8位且实现里采用饱和计数。 */
    bool initialized, last_pin, seen_charge, timing_full; /* initialized防重复初始化，last_pin存上次电平，seen_charge记本轮曾充电，timing_full标正在连续观察满电条件。 */
    bool charging, fault_hint, full_estimate; /* charging为去抖后的充电提示，fault_hint为频繁跳变提示，full_estimate为软件估计充满；后两者不是充电IC的精确状态解码。 */
} app_charge_state_t; /* 给跨周期状态命名app_charge_state_t，调用者持有实例。 */
/* STAT blink and near-full indications, not a diagnosis of a charger IC fault. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 电池换算与充电状态提示：推进一个状态机步骤（app_charge_step）。
 * EN: Battery conversion and charge-state hints: advance one state-machine step (app_charge_step).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_charge_step(app_charge_state_t *state, uint32_t now, bool external, bool stat_active, /* 原地推进状态；external表示外部供电，stat_active要求调用者先归一化硬件有效电平。 */
                     bool battery_valid, uint16_t mv, uint16_t soc_q8); /* 只有battery_valid为真才可用mv和soc_q8辅助判断，防把失败读数当真实电量。 */
#endif /* 结束包含保护。 */
