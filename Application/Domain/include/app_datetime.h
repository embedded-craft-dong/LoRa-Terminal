/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/app_datetime.h
 * ZH: 日期有效性和文本解析。闰年和月份天数必须参与范围检查，不能只判断1到31。
 * EN: Date validation and parsing.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_DATETIME_H /* 日期类型头的重复包含保护。 */
#define APP_DATETIME_H /* 设置保护宏。 */
#include <stdbool.h> /* 解析/校验返回bool。 */
#include <stdint.h> /* 年份用16位，其余字段用8位。 */
typedef struct /* 定义业务日期时间，不直接暴露HAL的BCD字段。 */
{
    uint16_t year; /* 完整年份，如2026，不是RTC中的26。 */
    uint8_t month, day, hour, minute, second, weekday; /* 月份1～12、日依月份、小时0～23、分秒0～59、星期按1～7；只是类型本身不会阻止写入非法值，需valid校验。 */
} app_datetime_t; /* 日期时间结构名。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 日期有效性和文本解析：校验有效性（app_datetime_valid）。
 * EN: Date validation and parsing: validate (app_datetime_valid).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_datetime_valid(const app_datetime_t *value); /* 检查年月日时分秒；当前实现不检查weekday，RTC设时另查星期范围。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 日期有效性和文本解析：解析（app_datetime_parse_sntp）。
 * EN: Date validation and parsing: parse (app_datetime_parse_sntp).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_datetime_parse_sntp(const char *text, app_datetime_t *value); /* 解析英文SNTP时间文本，内部重新计算星期；成功才写输出，失败应保留旧时间。 */
#endif /* 结束日期头保护。 */
