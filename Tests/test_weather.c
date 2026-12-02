/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_weather.c
 * ZH: weather 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for weather.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_weather.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: weather 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for weather: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: assert, app_weather_format, strlen, strstr, app_weather_cities, strcmp, app_weather_search_path, puts
 */
int main(void)
{
    app_city_t cities[5];
    char output[512], path[192];
    const char *json = "{\"current\":{\"temperature_2m\":23.5,\"relative_humidity_2m\":60,"
                       "\"weather_code\":1,\"wind_speed_10m\":12.3},\"daily\":{\"time\":[\"2026-10-"
                       "07\",\"2026-10-08\",\"2026-10-09\"],\"temperature_2m_max\":[25,26,27],"
                       "\"temperature_2m_min\":[15,16,17],\"weather_code\":[0,61,95]}}";
    const char *search = "{\"results\":[{\"name\":\"Tianjin\",\"latitude\":39.2,\"longitude\":117."
                         "13},{\"name\":\"invalid\",\"latitude\":91,\"longitude\":0},{\"name\":"
                         "\"South\",\"latitude\":-33.8,\"longitude\":151.2}]}";
    assert(app_weather_format(json, strlen(json), "Beichen", output, sizeof(output)));
    assert(strstr(output, "23.5 C") && strstr(output, "2026-10-09: 17~27 C Thunderstorm") &&
           strstr(output, "12.3 km/h"));
    assert(!app_weather_format(json, strlen(json), "Beichen", output, 8));
    assert(!app_weather_format("{}", 2, "City", output, sizeof(output)));
    assert(app_weather_cities(search, strlen(search), cities) == 2);
    assert(!strcmp(cities[0].name, "Tianjin") && cities[1].latitude_e4 == -338000);
    assert(app_weather_search_path("A &B", path, sizeof(path)) && strstr(path, "A%20%26B"));
    assert(!app_weather_search_path("City", path, 4));
    assert(app_weather_cities("{}", 2, cities) == 0);
    puts("PASS weather: city bounds/filter, URL escaping, three-day forecast, descriptions and "
         "output capacity");
    return 0;
}
