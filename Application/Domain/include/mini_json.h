/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/mini_json.h
 * ZH: 有界JSON值扫描。引用原始文本切片，限制递归深度；切片并不自动以零字符结尾。
 * EN: Bounded JSON value scanning.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef MINI_JSON_H
#define MINI_JSON_H
#include <stddef.h>
typedef struct
{
    const char *begin, *end;
} JsonValue;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 有界JSON值扫描：解析（Json_Parse）。
 * EN: Bounded JSON value scanning: parse (Json_Parse).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int Json_Parse(const char *text, size_t length, JsonValue *out);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 有界JSON值扫描：取得（Json_Get）。
 * EN: Bounded JSON value scanning: get (Json_Get).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int Json_Get(JsonValue object, const char *key, JsonValue *out);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 有界JSON值扫描中的辅助函数 Json_At；具体数据流见下面的调用和返回分支。
 * EN: Helper Json_At in Bounded JSON value scanning; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int Json_At(JsonValue array, unsigned index, JsonValue *out);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 有界JSON值扫描中的辅助函数 Json_Number；具体数据流见下面的调用和返回分支。
 * EN: Helper Json_Number in Bounded JSON value scanning; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int Json_Number(JsonValue value, double *out);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 有界JSON值扫描中的辅助函数 Json_String；具体数据流见下面的调用和返回分支。
 * EN: Helper Json_String in Bounded JSON value scanning; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int Json_String(JsonValue value, char *out, size_t capacity);
#endif
