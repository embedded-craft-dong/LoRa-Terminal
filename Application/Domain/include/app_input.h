/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/app_input.h
 * ZH: 实体按键与编码器输入。候选电平稳定后才改变按键状态；开机按住的键必须先释放。
 * EN: Physical key and encoder input.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_INPUT_H /* 避免按键事件/状态类型重复定义。 */
#define APP_INPUT_H /* 设置包含保护。 */
#include <stdbool.h> /* 原始/稳定按下状态使用bool。 */
#include <stdint.h> /* 去抖、长按都按uint32毫秒时间计算。 */
/** 单个按键状态机；调用者持有实例。时间为单调毫秒，支持 uint32_t 回绕。 */
typedef enum /* 定义一次更新最多返回的事件种类。 */
{
    APP_KEY_NONE, /* NONE表示本轮没有新事件，枚举默认从0开始。 */
    APP_KEY_DOWN, /* DOWN表示确认按下边沿，非持续每周期重复上报。 */
    APP_KEY_UP, /* UP用于需要报告的释放边沿，与CLICK的业务含义不同，具体分支见update。 */
    APP_KEY_CLICK, /* CLICK是一次合格短按完成，不等于刚检测到按下。 */
    APP_KEY_LONG /* LONG表示长按阈值达到；实现用long_reported防持续按住反复触发。 */
} app_key_event_t; /* 给枚举命名app_key_event_t，调用方据此映射不同键的动作。 */
typedef struct /* 每个实体按键要有独立状态对象，不能多个键共用一个去抖历史。 */
{
    uint32_t candidate_since_ms; /* 原始候选电平从何时开始保持不变，用于去抖时间判断。 */
    uint32_t pressed_since_ms; /* 稳定按下从何时开始，用于长按时间判断。 */
    bool candidate_pressed; /* candidate_pressed保存最新候选原始电平，不保证已通过去抖。 */
    bool stable_pressed; /* stable_pressed保存已通过去抖的状态。 */
    bool long_reported; /* 本次按住是否已发过LONG，释放时据此避免再发短按。 */
    bool armed; /* armed表示是否允许本次按键形成事件，主要防上电已按住的电源键误动作；不是“物理按下”的同义词。 */
} app_key_state_t; /* 结束按键状态类型。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 实体按键与编码器输入：初始化（app_key_init）。
 * EN: Physical key and encoder input: initialize (app_key_init).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_key_init(app_key_state_t *state, bool pressed, uint32_t now_ms); /* 初始化时接收当前真实按下状态与时间；不能总传false，否则上电长按会被当新按键。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 候选电平稳定30ms后提交变化；按下1800ms只报告一次长按，释放决定是否产生短按。
 * EN: Commit a level after 30 ms debounce; report a 1800 ms hold once and distinguish release from click.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
app_key_event_t app_key_update(app_key_state_t *state, bool pressed, uint32_t now_ms); /* 每周期提供原始pressed和当前时间，原地推进state并返回这轮事件；调用间隔影响可观察的边沿精度。 */
#endif /* 结束按键头保护。 */
