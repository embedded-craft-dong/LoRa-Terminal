/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_feedback.c
 * ZH: feedback 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for feedback.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_feedback.h"
#include "cmsis_os2.h"
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
static bool locked, motor;
static unsigned on_count;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: feedback 主机测试替身/断言中的辅助函数 osMutexNew；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexNew in Host test fixtures and assertions for feedback; see calls and return branches for its data flow.
 * 参数 / Parameters: const osMutexAttr_t *a
 * 返回类型 / Return type: osMutexId_t
 */
osMutexId_t osMutexNew(const osMutexAttr_t *a)
{
    (void)a;
    return &locked;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: feedback 主机测试替身/断言中的辅助函数 osMutexAcquire；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexAcquire in Host test fixtures and assertions for feedback; see calls and return branches for its data flow.
 * 参数 / Parameters: osMutexId_t l, uint32_t t
 * 返回类型 / Return type: osStatus_t
 * 阅读下游调用 / Follow calls: assert
 */
osStatus_t osMutexAcquire(osMutexId_t l, uint32_t t)
{
    (void)l;
    (void)t;
    assert(!locked);
    locked = true;
    return osOK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: feedback 主机测试替身/断言中的辅助函数 osMutexRelease；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexRelease in Host test fixtures and assertions for feedback; see calls and return branches for its data flow.
 * 参数 / Parameters: osMutexId_t l
 * 返回类型 / Return type: osStatus_t
 * 阅读下游调用 / Follow calls: assert
 */
osStatus_t osMutexRelease(osMutexId_t l)
{
    (void)l;
    assert(locked);
    locked = false;
    return osOK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: feedback 主机测试替身/断言中的辅助函数 app_platform_motor；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_motor in Host test fixtures and assertions for feedback; see calls and return branches for its data flow.
 * 参数 / Parameters: bool on
 * 返回类型 / Return type: void
 */
void app_platform_motor(bool on)
{
    motor = on;
    if (on)
        on_count++;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: feedback 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for feedback: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: assert, app_feedback_start, app_feedback_pulse, app_feedback_step, puts
 */
int main(void)
{
    assert(app_feedback_start());
    app_feedback_pulse(9999);
    app_feedback_step(0, true);
    assert(motor);
    app_feedback_pulse(300);
    app_feedback_step(299, true);
    assert(motor);
    app_feedback_step(300, true);
    assert(!motor);
    app_feedback_pulse(20);
    app_feedback_step(0xfffffff0, true);
    assert(motor);
    app_feedback_step(10, true);
    assert(!motor);
    app_feedback_pulse(30);
    app_feedback_step(20, false);
    app_feedback_step(30, true);
    assert(!motor);
    app_feedback_pulse(50);
    app_feedback_step(40, true);
    app_feedback_step(41, false);
    assert(!motor && on_count == 3);
    puts("PASS feedback: pulse cap, no extension, tick wrap, pending/in-progress sleep "
         "cancellation");
    return 0;
}
