/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/touchpad.c
 * ZH: 触控板手势识别。点按、拖动、滚动通过状态和时间区分，需在失去触摸时释放鼠标键。
 * EN: Touchpad gesture recognition.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "touchpad.h"
#include <string.h>
#include <stdlib.h>
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 触控板手势识别中的辅助函数 Pad_Reset；具体数据流见下面的调用和返回分支。
 * EN: Helper Pad_Reset in Touchpad gesture recognition; see calls and return branches for its data flow.
 * 参数 / Parameters: Touchpad *p
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memset
 */
void Pad_Reset(Touchpad *p)
{
    memset(p, 0, sizeof(*p));
    p->release = 1;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 触控板手势识别中的辅助函数 Pad_Sample；具体数据流见下面的调用和返回分支。
 * EN: Helper Pad_Sample in Touchpad gesture recognition; see calls and return branches for its data flow.
 * 参数 / Parameters: Touchpad *p, uint32_t now, int valid, unsigned count, int x, int y, PadSend send
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: send, abs
 */
void Pad_Sample(Touchpad *p, uint32_t now, int valid, unsigned count, int x, int y, PadSend send)
{
    int dx, dy, steps;
    if (p->release)
    {
        if (!send(0, 0, 0, 0))
            return;
        p->release = 0;
        p->sent_buttons = 0;
    }
    if (!valid)
    {
        if (p->drag)
            p->release = 1;
        p->count = p->drag = p->valid = 0;
        return;
    }
    if (!count)
    {
        if (p->count)
        {
            if (p->drag)
                p->release = 1;
            else if (!p->was_two && !p->moved && now - p->down_at <= 250U)
            {
                if (send(1, 0, 0, 0))
                    p->release = 1;
            }
        }
        p->count = p->drag = 0;
        return;
    }
    if (!p->count)
    {
        p->down_at = now;
        p->start_x = x;
        p->start_y = y;
        p->moved = p->drag = p->was_two = 0;
        p->x = x;
        p->y = y;
        p->scroll = 0;
    }
    if (count != p->count)
    {
        if (p->drag)
        {
            p->release = 1;
            p->drag = 0;
        }
        p->x = x;
        p->y = y;
        p->scroll = 0;
        if (count == 2)
            p->was_two = 1;
    }
    p->count = (uint8_t)count;
    if (abs(x - p->start_x) > 8 || abs(y - p->start_y) > 8)
        p->moved = 1;
    dx = x - p->x;
    dy = y - p->y;
    /* Rejected implausible jumps never generate a click or long drag. */
    if (abs(dx) > 80 || abs(dy) > 80)
    {
        p->moved = 1;
        p->x = x;
        p->y = y;
        return;
    }
    if (count == 2)
    {
        p->scroll += dy;
        steps = p->scroll / 12; /* 双指向上对应正滚轮；12像素一个刻度。 */
        if (steps > 127) steps = 127;
        if (steps < -127) steps = -127; /* 队列拥塞的积累分批发送，不能被HID截断后丢失。 */
        if (steps && send(0, 0, 0, -steps))
            p->scroll -= steps * 12;
    }
    else if (!p->was_two)
    {
        if (!p->moved && now - p->down_at >= 450U)
            p->drag = 1;
        if (dx || dy || p->drag != p->sent_buttons)
            if (send(p->drag ? 1 : 0, dx * 2, dy * 2, 0))
                p->sent_buttons = p->drag;
    }
    p->x = x;
    p->y = y;
}
