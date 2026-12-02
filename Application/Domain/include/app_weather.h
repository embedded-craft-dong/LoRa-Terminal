/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/app_weather.h
 * ZH: 城市搜索和预报解析。校验坐标及字段范围；不把缺失或非法JSON数值显示为正常天气。
 * EN: City search and forecast parsing.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_WEATHER_H
#define APP_WEATHER_H
#include "app_preferences.h"
#include <stddef.h>
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 城市搜索和预报解析中的辅助函数 app_weather_cities；具体数据流见下面的调用和返回分支。
 * EN: Helper app_weather_cities in City search and forecast parsing; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
unsigned app_weather_cities(const char *json, size_t length, app_city_t cities[5]);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 城市搜索和预报解析：格式化（app_weather_format）。
 * EN: City search and forecast parsing: format (app_weather_format).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_weather_format(const char *json, size_t length, const char *name, char *out,
                        unsigned capacity);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 城市搜索和预报解析中的辅助函数 app_weather_search_path；具体数据流见下面的调用和返回分支。
 * EN: Helper app_weather_search_path in City search and forecast parsing; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_weather_search_path(const char *name, char *out, unsigned capacity);
#endif
