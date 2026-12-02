/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/touchpad.h
 * ZH: 触控板手势识别。点按、拖动、滚动通过状态和时间区分，需在失去触摸时释放鼠标键。
 * EN: Touchpad gesture recognition.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef TOUCHPAD_H
#define TOUCHPAD_H
#include <stdint.h>
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 触控板手势识别中的辅助函数 int；具体数据流见下面的调用和返回分支。
 * EN: Helper int in Touchpad gesture recognition; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
typedef int (*PadSend)(uint8_t buttons, int x, int y, int wheel);
typedef struct
{
    uint32_t down_at;
    int16_t x, y, start_x, start_y, scroll;
    uint8_t count, moved, drag, valid, release, was_two, sent_buttons;
} Touchpad;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 触控板手势识别中的辅助函数 Pad_Reset；具体数据流见下面的调用和返回分支。
 * EN: Helper Pad_Reset in Touchpad gesture recognition; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void Pad_Reset(Touchpad *p);
/* valid=0 cancels without click; coordinates use centroid for two fingers. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 触控板手势识别中的辅助函数 Pad_Sample；具体数据流见下面的调用和返回分支。
 * EN: Helper Pad_Sample in Touchpad gesture recognition; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void Pad_Sample(Touchpad *p, uint32_t now, int valid, unsigned count, int x, int y, PadSend send);
#endif
