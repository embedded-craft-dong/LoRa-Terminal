/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/text_reader.h
 * ZH: 文本和编码读取辅助。编码边界与显示页大小不同，不能简单按字符指针随意截断。
 * EN: Text and encoding helpers.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef TEXT_READER_H
#define TEXT_READER_H
#include <stddef.h>
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 文本和编码读取辅助中的辅助函数 Text_Extract；具体数据流见下面的调用和返回分支。
 * EN: Helper Text_Extract in Text and encoding helpers; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
size_t Text_Extract(const char *input, size_t length, char *output, size_t capacity);
#endif
