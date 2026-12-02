/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/stubs/i2c/cmsis_os2.h
 * ZH: cmsis_os2 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for cmsis_os2.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef TEST_OS_H
#define TEST_OS_H
#include <stdint.h>
typedef void *osMutexId_t;
typedef void *osSemaphoreId_t;
typedef enum { osOK,osError,osErrorTimeout } osStatus_t;
typedef enum { osKernelInactive,osKernelRunning } osKernelState_t;
typedef struct { const char *name; uint32_t attr_bits; } osMutexAttr_t;
#define osMutexPrioInherit 1U
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: cmsis_os2 主机测试替身/断言中的辅助函数 osMutexNew；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexNew in Host test fixtures and assertions for cmsis_os2; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
osMutexId_t osMutexNew(const osMutexAttr_t*);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: cmsis_os2 主机测试替身/断言中的辅助函数 osSemaphoreNew；具体数据流见下面的调用和返回分支。
 * EN: Helper osSemaphoreNew in Host test fixtures and assertions for cmsis_os2; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
osSemaphoreId_t osSemaphoreNew(uint32_t,uint32_t,const void*);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: cmsis_os2 主机测试替身/断言中的辅助函数 osMutexAcquire；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexAcquire in Host test fixtures and assertions for cmsis_os2; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
osStatus_t osMutexAcquire(osMutexId_t,uint32_t);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: cmsis_os2 主机测试替身/断言中的辅助函数 osMutexRelease；具体数据流见下面的调用和返回分支。
 * EN: Helper osMutexRelease in Host test fixtures and assertions for cmsis_os2; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
osStatus_t osMutexRelease(osMutexId_t);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: cmsis_os2 主机测试替身/断言中的辅助函数 osSemaphoreAcquire；具体数据流见下面的调用和返回分支。
 * EN: Helper osSemaphoreAcquire in Host test fixtures and assertions for cmsis_os2; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
osStatus_t osSemaphoreAcquire(osSemaphoreId_t,uint32_t);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: cmsis_os2 主机测试替身/断言中的辅助函数 osSemaphoreRelease；具体数据流见下面的调用和返回分支。
 * EN: Helper osSemaphoreRelease in Host test fixtures and assertions for cmsis_os2; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
osStatus_t osSemaphoreRelease(osSemaphoreId_t);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: cmsis_os2 主机测试替身/断言：取得（osKernelGetState）。
 * EN: Host test fixtures and assertions for cmsis_os2: get (osKernelGetState).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
osKernelState_t osKernelGetState(void);
osStatus_t osDelay(uint32_t ticks);
#endif
