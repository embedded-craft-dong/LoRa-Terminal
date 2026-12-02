/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Platform/STM32/src/app_clock_stm32.c
 * ZH: RTC时间读写。读取一致快照，校验后设置日期；备份寄存器的用途不能冲突。
 * EN: RTC time access.
 * 上下文 / Context: 此层连接HAL/寄存器；任务函数与中断回调上下文不同。 / This layer connects HAL/registers; task functions and ISR callbacks differ.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_clock.h" /* 实现统一时钟接口，日期合法性规则来自领域层。 */
#include "rtc.h" /* 通过CubeMX生成的hrtc访问片上RTC，不自行再建第二个句柄。 */
#include "cmsis_os2.h" /* RTC多寄存器读写用互斥锁保护。 */
static osMutexId_t s_lock; /* 文件私有RTC锁，必须start成功后才读写。 */
#define CLOCK_VALID_MAGIC 0x54494D45U /* TIME魔数表示RTC曾被本程序成功设定；不等于实时校准精度合格。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: RTC时间读写：启动/初始化（app_clock_start）。
 * EN: RTC time access: start/initialize (app_clock_start).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexNew
 */
bool app_clock_start(void) /* 初始化访问锁，不在此把日期设成默认值。 */
{
    const osMutexAttr_t attr = {.name = "rtc_access", .attr_bits = osMutexPrioInherit}; /* 命名rtc_access并使用优先级继承，保护成对时间/日期操作。 */
    if (s_lock) /* 锁已存在说明重复启动。 */
        return false; /* 返回false，不再次创建泄漏旧锁。 */
    s_lock = osMutexNew(&attr); /* 分配互斥锁。 */
    return s_lock != NULL; /* 返回资源创建是否成功。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: RTC时间读写：设置（app_clock_set）。
 * EN: RTC time access: set (app_clock_set).
 * 参数 / Parameters: const app_datetime_t *v
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_datetime_valid, osMutexAcquire, HAL_RTCEx_BKUPWrite, HAL_RTC_SetTime, HAL_RTC_SetDate, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_clock_set(const app_datetime_t *v) /* 将一份有效日期时间写入RTC并设置有效标记。 */
{
    RTC_TimeTypeDef time = {0}; /* RTC时间结构清零，所有未显式字段从确定值开始。 */
    RTC_DateTypeDef date = {0}; /* 日期结构同样清零。 */
    bool ok; /* ok保存两个HAL设置操作整体结果。 */
    if (!s_lock || !app_datetime_valid(v) || v->weekday < 1U || v->weekday > 7U || /* 要求锁已建、日期有效且星期1～7；日期校验负责NULL短路，星期单独限定RTC约定。 */
        osMutexAcquire(s_lock, 100U) != osOK) /* 最多等100个内核tick拿锁，不能无条件解释为100ms。 */
        return false; /* 前置条件或锁失败时不写RTC。 */
    time.Hours = v->hour; /* 小时取业务结构hour。 */
    time.Minutes = v->minute; /* 分钟取minute。 */
    time.Seconds = v->second; /* 秒取second。 */
    time.DayLightSaving = RTC_DAYLIGHTSAVING_NONE; /* 不使用RTC硬件夏令时增减功能。 */
    time.StoreOperation = RTC_STOREOPERATION_RESET; /* 复位存储操作标志，按普通设时处理。 */
    date.Year = (uint8_t)(v->year - 2000U); /* RTC只存两位年，业务年份减2000；要求业务合法性检查把年限制在硬件可表达范围。 */
    date.Month = v->month; /* 填月份。 */
    date.Date = v->day; /* 填当月日期。 */
    date.WeekDay = v->weekday; /* 填星期，调用者提供的星期是否与日期一致要看上层计算，单纯范围检查不能证明。 */
    HAL_RTCEx_BKUPWrite(&hrtc, RTC_BKP_DR3, 0U); /* 先清备份有效标记，若只写成功时间却写失败日期，后续读取不会把半更新值当完整时间。 */
    ok = HAL_RTC_SetTime(&hrtc, &time, RTC_FORMAT_BIN) == HAL_OK && /* 按二进制格式写时分秒，不要求调用者先转BCD；失败会短路下一项。 */
         HAL_RTC_SetDate(&hrtc, &date, RTC_FORMAT_BIN) == HAL_OK; /* 写日期也成功才令ok=true；这两步并非硬件原子事务。 */
    if (ok) /* 只有整体成功才重新标时间有效。 */
        HAL_RTCEx_BKUPWrite(&hrtc, RTC_BKP_DR3, CLOCK_VALID_MAGIC); /* 将TIME魔数写BKP_DR3，与故障记录用的寄存器分开。 */
    osMutexRelease(s_lock); /* 无论成功失败都释放已获得的锁。 */
    return ok; /* 向调用方反馈是否完整写入。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: RTC时间读写：读取（app_clock_read）。
 * EN: RTC time access: read (app_clock_read).
 * 参数 / Parameters: app_datetime_t *v
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexAcquire, HAL_RTCEx_BKUPRead, HAL_RTC_GetTime, HAL_RTC_GetDate, app_datetime_valid, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_clock_read(app_datetime_t *v) /* 读取RTC为业务结构，成功才可用于显示；锁忙时本次可能失败。 */
{
    RTC_TimeTypeDef time; /* 临时保存HAL时间字段。 */
    RTC_DateTypeDef date; /* 临时保存HAL日期字段。 */
    bool ok; /* 保存多项读取/校验整体结果。 */
    if (!v || !s_lock || osMutexAcquire(s_lock, 0U) != osOK) /* 输出不能为空、锁须存在且立即获取成功；避免UI为了时间显示长时间等待。 */
        return false; /* 不满足时返回false，本次无新有效时间。 */
    ok = HAL_RTCEx_BKUPRead(&hrtc, RTC_BKP_DR3) == CLOCK_VALID_MAGIC && /* 先验证曾成功设时的魔数，不默认上电寄存器就是准确日期。 */
         HAL_RTC_GetTime(&hrtc, &time, RTC_FORMAT_BIN) == HAL_OK && /* 先GetTime获取时间，遵守RTC影子寄存器读取顺序。 */
         HAL_RTC_GetDate(&hrtc, &date, RTC_FORMAT_BIN) == HAL_OK; /* 接着GetDate完成配对读取和释放影子锁定；不能只读取时间而永远不读日期。 */
    if (ok) /* 三个步骤均成功后才填业务输出。 */
    {
        v->year = (uint16_t)(2000U + date.Year); /* 将两位年补回2000，存为uint16。 */
        v->month = date.Month; /* 复制月份。 */
        v->day = date.Date; /* 复制日期。 */
        v->weekday = date.WeekDay; /* 复制星期。 */
        v->hour = time.Hours; /* 复制小时。 */
        v->minute = time.Minutes; /* 复制分钟。 */
        v->second = time.Seconds; /* 复制秒。 */
        ok = app_datetime_valid(v); /* 对读出结构做业务范围校验；若失败此时v已被填入数据，所以调用者必须检查返回值，不能以“输出发生变化”判断成功。 */
    }
    osMutexRelease(s_lock); /* 已获取的锁在所有后续路径都释放。 */
    return ok; /* 返回读与业务校验的最终状态，不代表网络校时已完成。 */
}
