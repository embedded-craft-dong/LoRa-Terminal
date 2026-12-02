/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/app_weather.c
 * ZH: 城市搜索和预报解析。校验坐标及字段范围；不把缺失或非法JSON数值显示为正常天气。
 * EN: City search and forecast parsing.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_weather.h"
#include "mini_json.h"
#include <string.h>
#include <stdio.h>
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 城市搜索和预报解析中的辅助函数 number；具体数据流见下面的调用和返回分支。
 * EN: Helper number in City search and forecast parsing; see calls and return branches for its data flow.
 * 参数 / Parameters: JsonValue object, const char *key, double *out
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: Json_Get, Json_Number
 */
static bool number(JsonValue object, const char *key, double *out)
{
    JsonValue v;
    return Json_Get(object, key, &v) && Json_Number(v, out);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 城市搜索和预报解析中的辅助函数 item_number；具体数据流见下面的调用和返回分支。
 * EN: Helper item_number in City search and forecast parsing; see calls and return branches for its data flow.
 * 参数 / Parameters: JsonValue object, const char *key, unsigned index, double *out
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: Json_Get, Json_At, Json_Number
 */
static bool item_number(JsonValue object, const char *key, unsigned index, double *out)
{
    JsonValue array, v;
    return Json_Get(object, key, &array) && Json_At(array, index, &v) && Json_Number(v, out);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 城市搜索和预报解析中的辅助函数 app_weather_cities；具体数据流见下面的调用和返回分支。
 * EN: Helper app_weather_cities in City search and forecast parsing; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *json, size_t length, app_city_t cities[5]
 * 返回类型 / Return type: unsigned
 * 阅读下游调用 / Follow calls: Json_Parse, Json_Get, Json_At, memset, Json_String, number
 */
unsigned app_weather_cities(const char *json, size_t length, app_city_t cities[5])
{
    JsonValue root, results, item, v;
    unsigned i, count = 0;
    if (!json || !cities || !Json_Parse(json, length, &root) ||
        !Json_Get(root, "results", &results))
        return 0;
    for (i = 0; i < 5 && Json_At(results, i, &item); i++)
    {
        app_city_t city;
        double latitude, longitude;
        memset(&city, 0, sizeof(city));
        if (!Json_Get(item, "name", &v) || !Json_String(v, city.name, sizeof(city.name)) ||
            !city.name[0] || !number(item, "latitude", &latitude) ||
            !number(item, "longitude", &longitude) ||
            !(latitude >= -90 && latitude <= 90 && longitude >= -180 && longitude <= 180))
            continue;
        city.latitude_e4 = (int32_t)(latitude * 10000.0 + (latitude >= 0 ? 0.5 : -0.5));
        city.longitude_e4 = (int32_t)(longitude * 10000.0 + (longitude >= 0 ? 0.5 : -0.5));
        cities[count++] = city;
    }
    return count;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 城市搜索和预报解析中的辅助函数 app_weather_search_path；具体数据流见下面的调用和返回分支。
 * EN: Helper app_weather_search_path in City search and forecast parsing; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *name, char *out, unsigned capacity
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: strlen, snprintf
 */
bool app_weather_search_path(const char *name, char *out, unsigned capacity)
{
    static const char hex[] = "0123456789ABCDEF";
    char encoded[94];
    unsigned i, n = 0;
    int bytes;
    if (!name || !*name || strlen(name) > 31 || !out || !capacity)
        return false;
    for (i = 0; name[i]; i++)
    {
        unsigned c = (unsigned char)name[i];
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
            encoded[n++] = (char)c;
        else
        {
            encoded[n++] = '%';
            encoded[n++] = hex[c >> 4];
            encoded[n++] = hex[c & 15];
        }
    }
    encoded[n] = 0;
    bytes = snprintf(out, capacity, "/v1/search?name=%s&count=5&language=en&format=json", encoded);
    return bytes > 0 && (unsigned)bytes < capacity;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 城市搜索和预报解析中的辅助函数 description；具体数据流见下面的调用和返回分支。
 * EN: Helper description in City search and forecast parsing; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned code
 * 返回类型 / Return type: const char *
 */
static const char *description(unsigned code)
{
    if (!code)
        return "Clear";
    if (code <= 3)
        return "Cloudy";
    if (code == 45 || code == 48)
        return "Fog";
    if (code >= 51 && code <= 57)
        return "Drizzle";
    if (code >= 61 && code <= 67)
        return "Rain";
    if ((code >= 71 && code <= 77) || code == 85 || code == 86)
        return "Snow";
    if (code >= 80 && code <= 82)
        return "Showers";
    if (code >= 95)
        return "Thunderstorm";
    return "Unknown";
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 城市搜索和预报解析：格式化（app_weather_format）。
 * EN: City search and forecast parsing: format (app_weather_format).
 * 参数 / Parameters: const char *json, size_t length, const char *name, char *out, unsigned capacity
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: Json_Parse, Json_Get, number, snprintf, description, Json_At, Json_String, item_number
 */
bool app_weather_format(const char *json, size_t length, const char *name, char *out,
                        unsigned capacity)
{
    JsonValue root, current, daily, array, value;
    double temperature, humidity, code, wind;
    unsigned used, i;
    int n;
    if (!json || !name || !out || !capacity || !Json_Parse(json, length, &root) ||
        !Json_Get(root, "current", &current) || !number(current, "temperature_2m", &temperature) ||
        !number(current, "relative_humidity_2m", &humidity) ||
        !number(current, "weather_code", &code) ||
        !(temperature >= -100 && temperature <= 100 && humidity >= 0 && humidity <= 100 &&
          code >= 0 && code <= 99))
        return false;
    n = snprintf(out, capacity, "%s\n%s / %.1f C\nHumidity: %.0f %%", name,
                 description((unsigned)code), temperature, humidity);
    if (n < 0 || (unsigned)n >= capacity)
        return false;
    used = (unsigned)n;
    if (number(current, "wind_speed_10m", &wind) && wind >= 0 && wind <= 500)
    {
        n = snprintf(out + used, capacity - used, "\nWind: %.1f km/h", wind);
        if (n < 0 || (unsigned)n >= capacity - used)
            return false;
        used += (unsigned)n;
    }
    if (Json_Get(root, "daily", &daily))
        for (i = 0; i < 3; i++)
        {
            double high, low, dcode;
            char date[16];
            if (!Json_Get(daily, "time", &array) || !Json_At(array, i, &value) ||
                !Json_String(value, date, sizeof(date)) ||
                !item_number(daily, "temperature_2m_max", i, &high) ||
                !item_number(daily, "temperature_2m_min", i, &low) ||
                !item_number(daily, "weather_code", i, &dcode) ||
                !(low >= -100 && high <= 100 && low <= high && dcode >= 0 && dcode <= 99))
                break;
            n = snprintf(out + used, capacity - used, "\n%s: %.0f~%.0f C %s", date, low, high,
                         description((unsigned)dcode));
            if (n < 0 || (unsigned)n >= capacity - used)
                return false;
            used += (unsigned)n;
        }
    n = snprintf(out + used, capacity - used, "\nOpen-Meteo / refresh to update");
    return n >= 0 && (unsigned)n < capacity - used;
}
