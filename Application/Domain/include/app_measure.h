/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/app_measure.h
 * ZH: INA226寄存器到物理量换算。有符号电流和溢出范围必须保留；数字采样不能冒充模拟示波器。
 * EN: INA226 register-to-physical-unit conversion.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_MEASURE_H /* 避免测量解码接口头重复包含。 */
#define APP_MEASURE_H /* 登记头已展开。 */
#include <stdbool.h> /* 转换用bool报告寄存器/参数是否可接受。 */
#include <stdint.h> /* 电压用无符号32位，电流可反向所以用有符号32位。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: INA226寄存器到物理量换算：解码（app_measure_decode）。
 * EN: INA226 register-to-physical-unit conversion: decode (app_measure_decode).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_measure_decode(const uint8_t bus[2], const uint8_t shunt[2], uint32_t shunt_microohms, /* bus和shunt各提供2字节寄存器值；shunt_microohms是分流电阻微欧值，例如20mΩ应传20000，不能传20。 */
                        uint32_t *bus_microvolts, int32_t *current_microamps); /* 输出单位分别为微伏和微安，电流允许为负；bool不能替代电气校准和量程验证。 */
typedef enum {
    APP_ZERO_NONE, APP_ZERO_SAMPLING, APP_ZERO_APPLIED, APP_ZERO_VOLTAGE_CHANGED,
    APP_ZERO_UNSTABLE, APP_ZERO_TOO_LARGE, APP_ZERO_UNAVAILABLE, APP_ZERO_TIMEOUT
} app_measure_zero_status_t;
typedef struct {
    uint32_t started_ms, reference_uv;
    int32_t sum, minimum, maximum, offset_ua;
    uint8_t count, status;
} app_measure_zero_t; /* 调用方持有；不写Flash，不把小电流强制钳成0。 */
void app_measure_zero_reset(app_measure_zero_t *zero);
void app_measure_zero_begin(app_measure_zero_t *zero, uint32_t now_ms, uint32_t bus_uv);
void app_measure_zero_poll(app_measure_zero_t *zero, uint32_t now_ms);
void app_measure_zero_feed(app_measure_zero_t *zero, bool valid, uint32_t bus_uv, int32_t raw_ua);
int32_t app_measure_zero_apply(const app_measure_zero_t *zero, int32_t raw_ua);
#endif /* 结束测量头保护。 */
