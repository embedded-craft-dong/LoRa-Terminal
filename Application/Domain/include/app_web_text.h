/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/app_web_text.h
 * ZH: 网页有限正文提取。只提取文字，不执行JavaScript，也不实现完整浏览器。
 * EN: Bounded web text extraction.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_WEB_TEXT_H
#define APP_WEB_TEXT_H
#include <stdbool.h>
/* Bounded display-only extraction. No script, navigation, downloads or actions. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 网页有限正文提取中的辅助函数 app_web_text；具体数据流见下面的调用和返回分支。
 * EN: Helper app_web_text in Bounded web text extraction; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_web_text(const char *input, unsigned bytes, char *out, unsigned capacity);
#endif
