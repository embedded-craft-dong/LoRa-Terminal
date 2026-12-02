/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/pocket_tools.h
 * ZH: 口袋计算、单位和日期工具。纯算法与控件解耦；输入有效性属于算法边界。
 * EN: Pocket calculation, units and date tools.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef POCKET_TOOLS_H
#define POCKET_TOOLS_H
#include <stdint.h>
/* Bounded offline arithmetic: no script execution, allocation, or network. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 口袋计算、单位和日期工具中的辅助函数 Pocket_Calculate；具体数据流见下面的调用和返回分支。
 * EN: Helper Pocket_Calculate in Pocket calculation, units and date tools; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int Pocket_Calculate(const char *text, double *value);
/* Scientific expressions use explicit degree/radian mode; input remains bounded to 96 bytes. */
int Pocket_CalculateEx(const char *text, int degrees, double *value);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 口袋计算、单位和日期工具中的辅助函数 Pocket_U32；具体数据流见下面的调用和返回分支。
 * EN: Helper Pocket_U32 in Pocket calculation, units and date tools; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int Pocket_U32(const char *text, unsigned base, uint32_t *value);
/* mode: 0 expression, 1 C->F, 2 cm->inch, 3 kg->lb, 4 decimal bases,
 * 5 hex bases, 6 date difference (YYYY-MM-DD), 7 resistor (3 digits). */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 口袋计算、单位和日期工具中的辅助函数 Pocket_Tool；具体数据流见下面的调用和返回分支。
 * EN: Helper Pocket_Tool in Pocket calculation, units and date tools; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int Pocket_Tool(unsigned mode,const char *a,const char *b,char *out,unsigned capacity);
#endif
