/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/shortcut_config.h
 * ZH: USB快捷键配置解析。整份校验后再替换，避免半份有效配置改变键盘行为。
 * EN: USB shortcut configuration parsing.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef SHORTCUT_CONFIG_H
#define SHORTCUT_CONFIG_H
#include <stdint.h>
typedef struct
{
    char label[20];
    uint8_t modifiers, usage;
} Shortcut;
/* Six lines: label|modifier decimal|USB HID usage decimal. Strict atomic parse. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB快捷键配置解析：解析（Shortcuts_Parse）。
 * EN: USB shortcut configuration parsing: parse (Shortcuts_Parse).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int Shortcuts_Parse(const char *text, Shortcut out[6]);
#endif
