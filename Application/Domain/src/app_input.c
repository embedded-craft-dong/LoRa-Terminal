/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/app_input.c
 * ZH: 实体按键与编码器输入。候选电平稳定后才改变按键状态；开机按住的键必须先释放。
 * EN: Physical key and encoder input.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_input.h" /* 引入本模块状态结构体与事件枚举，让实现和调用者共享同一接口；头文件不会主动采样按键。 */
#include <string.h> /* 为memset提供声明，用于把一份新按键历史清零；不能把它理解为初始化GPIO。 */
#define APP_KEY_DEBOUNCE_MS 30U /* 把消抖门限定义为30毫秒，U保证无符号常量。实际响应还受输入任务10tick采样节奏影响。 */
#define APP_KEY_LONG_MS 1800U /* 长按门限1800毫秒，从稳定按下时刻计，不是从第一次接触抖动计。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 实体按键与编码器输入：初始化（app_key_init）。
 * EN: Physical key and encoder input: initialize (app_key_init).
 * 参数 / Parameters: app_key_state_t *state, bool pressed, uint32_t now_ms
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memset
 */
void app_key_init(app_key_state_t *state, bool pressed, uint32_t now_ms) /* 初始化调用者提供的按键实例；pressed和now_ms是初始化瞬间真实电平与时间，state必须有效且独占。 */
{
    memset(state, 0, sizeof(*state)); /* 清零整份状态。sizeof(*state)取结构体字节数，不能换成仅指针大小的sizeof(state)；long_reported由此为false。 */
    state->candidate_pressed = pressed; /* 把最新候选值设置成实际启动电平，第一次update若没有变化便不应重开候选计时。 */
    state->stable_pressed = pressed; /* 同时把稳定值设为启动电平，不制造一次虚构的开机按下边沿；开机按住通过armed另外处理。 */
    state->candidate_since_ms = now_ms; /* 候选起点设为初始化时刻，后面发生反弹会重置它。 */
    state->pressed_since_ms = now_ms; /* 给按下起点一个确定值；普通新按下会覆盖它，开机按住受armed阻挡不直接产生LONG。 */
    /* 开机时按住的电源键，必须先松开才允许触发长按动作。 */
    state->armed = !pressed; /* 开机松开→armed=true；开机按住→false，要求先释放才准正常操作。它记录识别资格，不等同于当前GPIO电平。 */
    /*初始化时	pressed	armed	含义
    按键松开	false	true	可以正常识别后续操作
    按键按住	true	false	暂时禁止，先等松开*/
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 候选电平稳定30ms后提交变化；按下1800ms只报告一次长按，释放决定是否产生短按。
 * EN: Commit a level after 30 ms debounce; report a 1800 ms hold once and distinguish release from click.
 * 参数 / Parameters: app_key_state_t *state, bool pressed, uint32_t now_ms
 * 返回类型 / Return type: app_key_event_t
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
app_key_event_t app_key_update(app_key_state_t *state, bool pressed, uint32_t now_ms) /* 一次采样推进一步状态机，无等待；读写state中的历史，并返回本次新产生的事件。NONE不代表当前松开。 */
{
    if (pressed != state->candidate_pressed) /* 先看原始采样相对最新候选是否改变，不能直接用stable值判断反弹计时是否应重启。 */
    {
        state->candidate_pressed = pressed; /* 记住这次新候选电平；此刻尚未确认它是稳定按下/释放。 */
        state->candidate_since_ms = now_ms; /* 从本次变化重新计算连续稳定时间，每次反弹都会推迟确认，而不是等固定30ms后不管电平就接受。 */
    }
    if (pressed != state->stable_pressed && //本次与之前认为的稳定不一样 且消抖30ms /* 只有原始电平与已确认状态不同，才需要提交新边沿；持续稳定相同则不重复报DOWN/UP。下一行还要满足时间门限。 */
        (uint32_t)(now_ms - state->candidate_since_ms) >= APP_KEY_DEBOUNCE_MS) /* 候选保持至少30ms才提交；无符号差值允许一次计数回绕。条件与上一行用&&联合，任何一项不满足都跳过边沿分支。 */
    {
        state->stable_pressed = pressed;    //更新认为的稳定状态 /* 先更新确认状态；下面按pressed区分确认按下还是确认释放。后续再次采相同值就不会重复进入。 */
        if (pressed)                    //如果按下发生（true） /* true表示刚确认按下，因此要开始一次新的短/长按判定；false会跳到后面的释放处理。 */
        {                               //准备看看是不是长按还是单击
            state->pressed_since_ms = now_ms; /* 长按从这一刻计时，排除按下消抖的那30ms。 */
            state->long_reported = false; /* 新一轮按压尚未报告长按，把上一次按压留下的标志清掉，否则新按压永远不会再报LONG。 */
            return state->armed ? APP_KEY_DOWN : APP_KEY_NONE;  //通知按下 /* 有识别资格则报DOWN，没有则NONE；两者都return结束本次调用，不继续检查第三段长按条件。 */
        }
        if (!state->armed)          //如果按钮状态没有被物理按下，说明上一次（开机时候）被按下了 /* 能到这里已确认释放；此if检查是否正在结束开机按住状态，不能按你的旧旁注理解为它自己在检测物理松开。 */
        {                           //则允许下一次的操作
            state->armed = true; /* 第一次释放解锁，以后重新按下才能产生正常短/长按动作。 */
            return APP_KEY_UP;      //通知释放 /* 通知释放而非CLICK，防止开机按住松手就被当作一次普通点击。 */
        }
        //之前已经更新过stable_pressed了，如果还能进这个if说明抬起来了按键，如果之前到达过长按阈值则本次上报抬起，否则上报点击
        return state->long_reported ? APP_KEY_UP : APP_KEY_CLICK; /* 普通释放：发过LONG就只报UP，否则报CLICK；短按在释放确认时才成立，不在DOWN时执行点击功能。 */
        /*短按：DOWN → CLICK
          长按：DOWN → LONG → UP*/
    }
    /*state->armed	已经允许正常识别
    state->stable_pressed	已确认状态是按下
    pressed	这次最新采样也仍然是按下
    !state->long_reported	这次还没有通知过长按
    时间差 >= 1800	从确认按下起已过至少 1800ms
    */
    if (state->armed && state->stable_pressed && pressed && !state->long_reported && /* 长按需识别已允许、确认仍按下、本轮原始也按下、且尚未报告。stable和pressed都检查，是为了在释放抖动阶段不补发长按。 */
        (uint32_t)(now_ms - state->pressed_since_ms) >= APP_KEY_LONG_MS) /* 距稳定按下至少1800ms才允许LONG；结合上一行四个条件判断，不是单看时间到了。 */
    {
        state->long_reported = true; /* 先记为已报告，使下一轮持续按住不再满足!long_reported；状态必须在return前写。 */
        return APP_KEY_LONG;            //上报长按（!state->long_reported限制，so just上报一次） /* 本次通知一次长按，后续释放会因该标志变成UP而非CLICK。 */
    }
    return APP_KEY_NONE; /* 没有新边沿或长按事件则返回NONE；内部候选可能已经更新，因此NONE不等于函数什么都没做。 */
}
/*  时刻	本次输入	内部发生什么	返回
    0ms	松开，初始化	已确认松开，允许正常识别	初始化无返回值
    100ms	按下	候选变成按下，起点记为 100	NONE
    110ms	按下	只保持了 10ms，不确认	NONE
    120ms	按下	只保持了 20ms，不确认	NONE
    130ms	按下	保持 30ms，确认按下；长按起点记为 130	DOWN
    500ms	松开	候选变成松开，释放消抖开始	NONE
    530ms	松开	确认释放，且没有报告过长按	CLICK*/