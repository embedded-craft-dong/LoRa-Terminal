/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_weather_cache.h
 * ZH: 最近天气的离线缓存。缓存标记为非实时；双CRC记录用于损坏回退，不保存所有城市历史。
 * EN: Offline cache of the latest forecast.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_WEATHER_CACHE_H
#define APP_WEATHER_CACHE_H
#include <stdbool.h>
#include <stdint.h>
/* UI-owned last successful forecast, redundant CRC SD records. No secrets. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 最近天气的离线缓存：推进一个状态机步骤（app_weather_cache_step）。
 * EN: Offline cache of the latest forecast: advance one state-machine step (app_weather_cache_step).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_weather_cache_step(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 最近天气的离线缓存：判断空闲状态（app_weather_cache_idle）。
 * EN: Offline cache of the latest forecast: check idle state (app_weather_cache_idle).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_weather_cache_idle(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 最近天气的离线缓存：读取（app_weather_cache_read）。
 * EN: Offline cache of the latest forecast: read (app_weather_cache_read).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_weather_cache_read(char *out, unsigned capacity, uint32_t *saved_seconds);
#endif
