/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/key_mapping.h
 * ZH: 输入事件到界面动作映射。把物理键编号与业务动作分开，换引脚不会影响界面行为。
 * EN: Input-event to UI-action mapping.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef KEY_MAPPING_H
#define KEY_MAPPING_H
#include <stdint.h>
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 输入事件到界面动作映射中的辅助函数 KeyMapping；具体数据流见下面的调用和返回分支。
 * EN: Helper KeyMapping in Input-event to UI-action mapping; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int KeyMapping(const char *label, uint8_t *modifier, uint8_t *usage);
#endif
