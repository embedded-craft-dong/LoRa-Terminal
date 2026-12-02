/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_clock.h
 * ZH: RTC时间读写。读取一致快照，校验后设置日期；备份寄存器的用途不能冲突。
 * EN: RTC time access.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_CLOCK_H
#define APP_CLOCK_H
#include "app_datetime.h"
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: RTC时间读写：启动/初始化（app_clock_start）。
 * EN: RTC time access: start/initialize (app_clock_start).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_clock_start(void);
/* 平台内部串行化RTC读写。读无等待，未校时/锁忙返回false；日期单位为北京时间。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: RTC时间读写：读取（app_clock_read）。
 * EN: RTC time access: read (app_clock_read).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_clock_read(app_datetime_t *time);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: RTC时间读写：设置（app_clock_set）。
 * EN: RTC time access: set (app_clock_set).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_clock_set(const app_datetime_t *time);
#endif
