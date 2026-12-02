/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/app_orientation.c
 * ZH: 屏幕方向判定和防抖。方向需稳定一段时间；触摸时不突然改变坐标系统。
 * EN: Display orientation and debounce.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_orientation.h" /* 引入方向候选的历史状态，函数只判定是否应旋转，不直接调用LCD。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 屏幕方向判定和防抖：推进一个状态机步骤（app_orientation_step）。
 * EN: Display orientation and debounce: advance one state-machine step (app_orientation_step).
 * 参数 / Parameters: app_orientation_t *s, int16_t x, int16_t y, int16_t z, bool valid, bool touching, bool current, uint32_t now, bool *next
 * 返回类型 / Return type: bool
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
bool app_orientation_step(app_orientation_t *s, int16_t x, int16_t y, int16_t z, bool valid, /* 输入三轴原始值与传感器有效性，s保存跨调用的候选历史。 */
                          bool touching, bool current, uint32_t now, bool *next) /* touching阻止触摸过程中换坐标；current是现有横竖屏，now为毫秒，next只在返回true时给出新方向。 */
{
    int32_t a = x < 0 ? -(int32_t)x : x, b = y < 0 ? -(int32_t)y : y, c = z < 0 ? -(int32_t)z : z; /* 分别取三轴绝对值，先转int32再取负避免int16最小值−32768无法在int16中表示正值。这里只比较轴大小，不区分正反握持。 */
    int candidate = -1; /* −1表示没有可靠候选，与0竖屏、1横屏区分。 */
    if (!s || !next) /* 状态和输出指针都必须有效，后续才可解引用。 */
        return false; /* 参数不合法，不报告方向切换。 */
    if (valid && !touching) /* 传感器有效且没有触摸时才形成候选，避免手指拖动中界面旋转。 */
    {
        if (a > 2048 && a * 5 > b * 7 && a * 5 > c * 6) /* X绝对值超过2048且比Y大1.4倍、比Z大1.2倍，才认为横向足够明确；整数乘法避免浮点除法，阈值依赖原始量程。 */
            candidate = 1; /* 选横屏候选1，还没立即执行旋转。 */
        else if (b > 2048 && b * 5 > a * 7 && b * 5 > c * 6) /* 否则若Y同样显著占优，选择竖屏；斜放和平放不强行判断。 */
            candidate = 0; /* 选竖屏候选0。 */
    }
    if (candidate < 0 || candidate == (int)current) /* 无候选或候选已等于当前方向，不需要继续等待一次无意义切换。 */
    {
        s->pending = false; /* 取消之前待定计时；触摸/不稳定中断会让恢复后重新稳定800ms。 */
        return false; /* 返回没有新方向事件，调用者保持原方向。 */
    }
    if (!s->pending || s->candidate != (uint8_t)candidate) /* 首次候选或方向改变时，要重新建立稳定计时基线。 */
    {
        s->pending = true; /* 标有待定方向，后面不再每轮重置since。 */
        s->candidate = (uint8_t)candidate; /* 记录候选0/1，后续比较确认没有来回变化。 */
        s->since = now; /* 从当前时刻开始要求800ms稳定。 */
        return false; /* 新候选第一轮不触发，避免瞬时倾斜就旋屏。 */
    }
    if ((uint32_t)(now - s->since) < 800U) /* 候选未变但持续时间仍不足800ms，继续等待。 */
        return false; /* 本次不写next，调用者不能在false时读取它当新结果。 */
    *next = candidate != 0; /* 把候选整数转成bool输出，1为横屏。 */
    s->pending = false; /* 消费这次待定状态；旋转失败时上层保持current，下次会重新候选计时。 */
    return true; /* 表示现在建议执行方向切换，不表示LCD旋转命令已成功。 */
}
