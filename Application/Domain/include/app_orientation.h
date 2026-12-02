/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/app_orientation.h
 * ZH: 屏幕方向判定和防抖。方向需稳定一段时间；触摸时不突然改变坐标系统。
 * EN: Display orientation and debounce.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_ORIENTATION_H /* 防方向判断状态结构重复定义。 */
#define APP_ORIENTATION_H /* 设置头保护。 */
#include <stdint.h> /* 加速度输入是int16，状态时间是uint32。 */
#include <stdbool.h> /* valid、touching、横屏结果等均用bool。 */
typedef struct /* 定义方向候选的跨周期状态，用来抑制一晃就旋转。 */
{
    uint32_t since; /* 候选方向开始成立的时刻，不是上一次任意采样时刻。 */
    uint8_t candidate; /* 保存待确认方向编号，含义由step实现规定。 */
    bool pending; /* 标是否正在等待候选稳定，false时since不能当有效候选起点。 */
} app_orientation_t; /* 类型名app_orientation_t，调用者需要持续持有实例。 */
/* Raw board axes: X lies along screen width, Y along height. Flat/diagonal
 * placement holds the last orientation. Returns true only after stable dwell. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕方向判定和防抖：推进一个状态机步骤（app_orientation_step）。
 * EN: Display orientation and debounce: advance one state-machine step (app_orientation_step).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_orientation_step(app_orientation_t *s, int16_t x, int16_t y, int16_t z, bool valid, /* 输入三轴加速度和数据有效标志；单位/比例必须与step内阈值匹配，不能把任意IMU原始码直接代入。 */
                          bool touching, bool current, uint32_t now, bool *next); /* touching抑制触摸中旋转，current是现横屏状态，now提供计时，next只在函数报告变化时作为新方向使用。 */
#endif /* 结束方向头保护。 */
