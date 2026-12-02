/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/app_text_page.h
 * ZH: UTF-8分页边界。多字节字符不能在中间截断；需要保留跨页字节。
 * EN: UTF-8 page boundaries.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_TEXT_PAGE_H
#define APP_TEXT_PAGE_H
#include <stddef.h>
#include <stdbool.h>
/* Read 483 bytes at page*480. Lookahead preserves UTF-8 across fixed byte pages. */
#define APP_TEXT_PAGE_BYTES 480U
#define APP_TEXT_READ_BYTES 483U
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: UTF-8分页边界中的辅助函数 app_text_page；具体数据流见下面的调用和返回分支。
 * EN: Helper app_text_page in UTF-8 page boundaries; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
size_t app_text_page(const unsigned char *data, size_t size, bool first, char *out, size_t cap);
#endif
