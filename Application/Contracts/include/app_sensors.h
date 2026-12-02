/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_sensors.h
 * ZH: 传感器服务接口。界面读取副本而不是直接访问I2C或正在更新的数据。
 * EN: Sensor service interface.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_SENSORS_H
#define APP_SENSORS_H
#include <stdbool.h>
#include <stdint.h>
typedef struct
{
    uint32_t battery_sample_ms;
    uint32_t acceleration_sample_ms;
    uint16_t battery_mv;
    uint16_t state_of_charge_q8;
    uint16_t ambient_raw;
    int16_t acceleration_x, acceleration_y, acceleration_z;
    bool battery_valid;
    bool acceleration_valid;
    bool ambient_valid;
    bool external_power;
    bool charging;
    bool charge_fault_hint, battery_full_estimate;
    bool measurement_valid;
    uint32_t measurement_sample_ms, bus_microvolts;
    int32_t current_microamps;
    int32_t raw_current_microamps, zero_microamps; /* 原始值与当前实际减去的零点；单位均为微安。 */
    uint8_t zero_status, zero_samples; /* 状态值见app_measure_zero_status_t；样本数0..8。 */
} app_sensor_snapshot_t;
bool app_sensors_zero_request(bool reset); /* false：用户已确认空载，开始采样；true：恢复原值。 */
/* LIS2DW12缓存诊断；samples为成功读次数，XYZ保持左对齐原始码，±2g约16384码/g。 */
typedef struct {
    uint32_t sample_ms, samples, failures;
    int16_t x, y, z;
    uint8_t who, ctrl1, ctrl2, ctrl6;
    bool valid;
} app_sensor_diag_t;
bool app_sensors_diag_read(app_sensor_diag_t *out); /* 同锁复制，不从console发起I2C访问。 */
/** 只读复制；失败时返回false，不暴露可变结构地址。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 传感器服务接口：读取（app_sensors_read）。
 * EN: Sensor service interface: read (app_sensors_read).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_sensors_read(app_sensor_snapshot_t *snapshot);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 传感器服务接口：执行任务循环（app_sensors_task）。
 * EN: Sensor service interface: run the task loop (app_sensors_task).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_sensors_task(void *argument);
#endif
