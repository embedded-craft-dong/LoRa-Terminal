/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/app_datetime.c
 * ZH: 日期有效性和文本解析。闰年和月份天数必须参与范围检查，不能只判断1到31。
 * EN: Date validation and parsing.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_datetime.h" /* 引入本工程日期结构和校验/解析接口。 */
#include <stdio.h> /* 用sscanf解析ESP提供的日期文本，并非直接解析二进制NTP数据包。 */
#include <string.h> /* strcmp用于英文月份名匹配。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 日期有效性和文本解析中的辅助函数 days_in_month；具体数据流见下面的调用和返回分支。
 * EN: Helper days_in_month in Date validation and parsing; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned year, unsigned month
 * 返回类型 / Return type: unsigned
 */
static unsigned days_in_month(unsigned year, unsigned month) /* 文件内部辅助，返回给定月的天数；支持范围由上层限制在2000～2099。 */
{
    static const uint8_t days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}; /* 普通年份12个月天数查表，数组下标0对应1月，static const避免每次调用在栈上重建。 */
    if (!month || month > 12U) /* 月份0或大于12不能作为查表下标。 */
        return 0U; /* 无效月返回0，调用者用它拒绝非法日期。 */
    return days[month - 1U] + (month == 2U && year % 4U == 0U ? 1U : 0U); /* month−1选正常天数；2月且年能被4整除时加1。只在当前2000～2099范围内足够，拓展到2100等世纪年需完整百年/四百年规则。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 日期有效性和文本解析：校验有效性（app_datetime_valid）。
 * EN: Date validation and parsing: validate (app_datetime_valid).
 * 参数 / Parameters: const app_datetime_t *v
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: days_in_month
 */
bool app_datetime_valid(const app_datetime_t *v) /* 验证年月日时分秒范围，不修改输入。 */
{
    return v && v->year >= 2000U && v->year <= 2099U && v->month >= 1U && v->month <= 12U && /* 先判指针，再限定年份2000～2099和月1～12；&&短路防空指针及非法月份进入后续查表。 */
           v->day >= 1U && v->day <= days_in_month(v->year, v->month) && v->hour < 24U && /* 日期至少1且不超过当月实际天数，小时0～23，故能拒绝2月30日而不只是拒绝大于31。 */
           v->minute < 60U && v->second < 60U; /* 分钟/秒都小于60，字段无符号无须额外判负；不接受闰秒60，也没有检查weekday字段。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 日期有效性和文本解析：解析（app_datetime_parse_sntp）。
 * EN: Date validation and parsing: parse (app_datetime_parse_sntp).
 * 参数 / Parameters: const char *text, app_datetime_t *value
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: sscanf, strcmp, app_datetime_valid, days_in_month
 */
bool app_datetime_parse_sntp(const char *text, app_datetime_t *value) /* 把形如英文星期、月份、日、时分秒、年的文本解析为日期，成功才提交输出。 */
{
    static const char *const months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", /* 前半英文月份表，两个const分别约束字符串内容和数组里的指针。 */
                                         "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"}; /* 补齐后半年，整个数组索引0～11与月份1～12对应。 */
    unsigned year, day, hour, minute, second, month = 0U, days = 0U, i; /* 暂用unsigned接收扫描数值，范围验证后再缩窄类型；month初值0表示尚未匹配，days从0累计距离2000年元旦的天数。 */
    char weekday[4], name[4], extra; /* 星期和月名各最多3字节加结束零；extra用于捕捉尾部多余非空白字符，不是保存日期的一部分。 */
    app_datetime_t v; /* 局部候选v，避免解析中途就改变调用者现有时间。 */
    if (!text || !value || /* 文本和输出都必须非空，否则不执行扫描。 */
        sscanf(text, "%3s %3s %u %u:%u:%u %u %c", weekday, name, &day, &hour, &minute, &second, /* %3s限制短字符串长度防数组溢出；%u接收无符号数，冒号匹配时分秒分隔。格式末尾空白会跳过尾部空白。 */
               &year, &extra) != 7) /* 恰好7个赋值才接受；第8个extra若读到则返回8而拒绝尾随内容。标准sscanf不是带数值溢出诊断的严格解析器，极端长数字输入需额外审查。 */
        return false; /* 字段不足/尾随非空白等格式异常返回false。 */
    for (i = 0U; i < 12U; ++i) /* 按12个已知英文月份逐个比较。 */
        if (!strcmp(name, months[i])) /* strcmp返回0表示完全相同，因此!表示匹配。 */
        {
            month = i + 1U; /* 查表下标加1得到业务月份。 */
            break; /* 找到后停止查找，不再覆盖。 */
        }
    if (year > 2099U || year < 2000U || day > 31U || hour > 23U || minute > 59U || second > 59U || /* 先拒绝年超硬件范围、日大于31和时分秒超范围，避免随后缩窄转换截断成貌似合法值。 */
        !month) /* 月份没匹配也拒绝；星期字符串虽然扫描到了，却不参与有效性判断。 */
        return false; /* 基本范围不符退出。 */
    v.year = (uint16_t)year; /* 已经限制年份才转uint16。 */
    v.month = (uint8_t)month; /* 月份1～12可安全转uint8。 */
    v.day = (uint8_t)day; /* 日期转单字节，此时day=0仍可能存在，下一步完整校验会拒绝。 */
    v.hour = (uint8_t)hour; /* 小时存入候选。 */
    v.minute = (uint8_t)minute; /* 分钟存入候选。 */
    v.second = (uint8_t)second; /* 秒存入候选。 */
    if (!app_datetime_valid(&v)) /* 再检查具体月份天数和日期至少1，捕获4月31、非闰年2月29等。 */
        return false; /* 完整日期非法不输出。 */
    for (i = 2000U; i < year; ++i) /* 累计从2000到目标年前一年的整年天数，目标年不在此循环中加整年。 */
        days += i % 4U ? 365U : 366U; /* 余数非0加365，整除4加366；依赖已限制的世纪范围。 */
    for (i = 1U; i < month; ++i) /* 再累计当前年中目标月之前各月。 */
        days += days_in_month(year, i); /* 调用同一月份天数函数，闰年2月会多加一天。 */
    days += day - 1U; /* 加本月已过天数day−1，使1日增加0而非1。 */
    v.weekday = (uint8_t)((days + 5U) % 7U + 1U); /* 2000-01-01为星期六，在星期一=1约定下用(days+5)%7+1得到星期；所以不信输入英文星期而自行计算。 */
    *value = v; /* 完整结构赋值一次性提交，包含刚计算的星期。 */
    return true; /* 表示文本已解析为合法本地表示；函数本身没有网络取时、时区换算或RTC写入。 */
}
