/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_sensor_service.c
 * ZH: 传感器采样与有效性快照。采样失败不能继续把旧值当新值；单位在服务边界统一。
 * EN: Sensor sampling and validity snapshots.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_sensors.h"
#include "app_audio.h" /* 仅短时录音对照暂停传感器通信，不触碰音频codec所属I2C。 */
#include "app_i2c.h"
#include "app_runtime.h"
#include "app_platform.h"
#include "app_power.h"
#include "app_measure.h"
#include "app_battery.h"
#include "cmsis_os2.h"
#include <string.h>
#include "app_sensor_meter.inc"
#define APP_SENSOR_TIMEOUT_MS 5000U
static osMutexId_t s_snapshot_lock;
static app_sensor_snapshot_t s_snapshot;
static app_sensor_diag_t s_accel_diag; /* sensors任务发布，console仅取缓存。 */
static uint8_t s_zero_request; /* 与快照同锁；1开始，2撤销，0无请求。 */
bool app_sensors_zero_request(bool reset)
{
    app_power_snapshot_t power;
    bool accepted;
    if (!app_power_read(&power) || power.mode != APP_POWER_ACTIVE ||
        !s_snapshot_lock || osMutexAcquire(s_snapshot_lock, 0U) != osOK) return false;
    accepted = !s_zero_request && (reset ||
        (s_snapshot.measurement_valid &&
         (uint32_t)(app_platform_time_ms()-s_snapshot.measurement_sample_ms) < 3000U &&
         s_snapshot.zero_status != APP_ZERO_SAMPLING));
    if (accepted) s_zero_request = reset ? 2U : 1U;
    (void)osMutexRelease(s_snapshot_lock);
    return accepted;
}
bool app_sensors_diag_read(app_sensor_diag_t *out)
{
    if (!out || !s_snapshot_lock || osMutexAcquire(s_snapshot_lock, 0U) != osOK) return false;
    *out = s_accel_diag;
    (void)osMutexRelease(s_snapshot_lock);
    return true;
}
static bool acceleration_setup(app_sensor_diag_t *d)
{
    uint8_t v, config[6];
    if (app_i2c_read(APP_I2C_SENSORS, 0x18U, 0x0FU, &v, 1U) != APP_IO_OK) return false;
    d->who = v;
    if (v != 0x44U) return false; /* 不能把其他同地址芯片当作LIS2DW12。 */
    v = 0x0CU; /* CTRL2 bit3=BDU，bit2=IF_ADD_INC；0x08会关掉连续地址递增。 */
    if (app_i2c_write(APP_I2C_SENSORS, 0x18U, 0x21U, &v, 1U) != APP_IO_OK) return false;
    v = 0U; /* CTRL6：明确±2g量程，保持原低通配置，供原始码比例与倾斜算法使用。 */
    if (app_i2c_write(APP_I2C_SENSORS, 0x18U, 0x25U, &v, 1U) != APP_IO_OK) return false;
    v = 0x30U; /* 25Hz，低功耗mode1，12bit输出左对齐。 */
    if (app_i2c_write(APP_I2C_SENSORS, 0x18U, 0x20U, &v, 1U) != APP_IO_OK) return false;
    if (app_i2c_read(APP_I2C_SENSORS, 0x18U, 0x20U, config, 6U) != APP_IO_OK) return false;
    d->ctrl1 = config[0]; d->ctrl2 = config[1]; d->ctrl6 = config[5];
    return d->ctrl1 == 0x30U && d->ctrl2 == 0x0CU && d->ctrl6 == 0U; /* 实际读回一致才开始采集。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 传感器采样与有效性快照：读取（app_sensors_read）。
 * EN: Sensor sampling and validity snapshots: read (app_sensors_read).
 * 参数 / Parameters: app_sensor_snapshot_t *snapshot
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_sensors_read(app_sensor_snapshot_t *snapshot)
{
    if (!snapshot || !s_snapshot_lock || osMutexAcquire(s_snapshot_lock, 0U) != osOK)
        return false;
    *snapshot = s_snapshot;
    (void)osMutexRelease(s_snapshot_lock);
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 传感器采样与有效性快照中的辅助函数 app_sensor_signed_word；具体数据流见下面的调用和返回分支。
 * EN: Helper app_sensor_signed_word in Sensor sampling and validity snapshots; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t low, uint8_t high
 * 返回类型 / Return type: int16_t
 */
static int16_t app_sensor_signed_word(uint8_t low, uint8_t high)
{
    uint16_t value = (uint16_t)(((uint16_t)high << 8) | low);
    return value <= 32767U ? (int16_t)value : (int16_t)((int32_t)value - 65536);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 传感器采样与有效性快照：执行任务循环（app_sensors_task）。
 * EN: Sensor sampling and validity snapshots: run the task loop (app_sensors_task).
 * 参数 / Parameters: void *argument
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osMutexNew, app_platform_fault, app_platform_time_ms, app_power_read, app_i2c_write, app_power_ack, app_runtime_progress, osDelay, app_i2c_read, app_measure_decode ...
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
void app_sensors_task(void *argument)
{
    app_sensor_snapshot_t snapshot = {0};
    app_sensor_diag_t diagnostic = {0};
    const osMutexAttr_t attributes = {.name = "sensor_snapshot", .attr_bits = osMutexPrioInherit};
    uint32_t battery_at = 0U, setup_at = 0U, light_at = 0U;
    bool acceleration_ready = false, light_ready = false;
    app_charge_state_t charge = {0};
    bool parked = false;
    app_sensor_meter_t meter = {.address = 0x40U}; /* 从图纸地址开始，身份不符时逐一发现实际地址。 */
    (void)argument;
    s_snapshot_lock = osMutexNew(&attributes);
    if (!s_snapshot_lock)
        app_platform_fault(0x4001U);
    for (;;)
    {
        uint8_t bytes[6];
        uint32_t now_ms = app_platform_time_ms();
        app_power_snapshot_t power;
        if (app_power_read(&power) && power.mode != APP_POWER_ACTIVE)
        {
            if (!parked)
            {
                bytes[0] = 0U;
                (void)app_i2c_write(APP_I2C_SENSORS, 0x18U, 0x20U, bytes, 1U);
                bytes[0] = 1U;
                bytes[1] = 0U;
                (void)app_i2c_write(APP_I2C_SENSORS, 0x10U, 0U, bytes, 2U);
                acceleration_ready = light_ready = false;
                snapshot.acceleration_valid = diagnostic.valid = false;
                app_sensor_meter_park(&meter, &snapshot);
                if (osMutexAcquire(s_snapshot_lock, 5U) == osOK) {
                    s_zero_request = 0U; /* 休眠不能留下在唤醒后自动执行的调零请求。 */
                    s_snapshot = snapshot; s_accel_diag = diagnostic; /* 休眠立即撤销有效性。 */
                    (void)osMutexRelease(s_snapshot_lock);
                }
                setup_at = 0U;
                app_power_ack(APP_TASK_SENSORS, power.epoch);
                parked = true;
            }
            app_power_ack(APP_TASK_SENSORS, power.epoch);
            app_runtime_progress(APP_TASK_SENSORS);
            osDelay(40U);
            continue;
        }
        if (app_audio_record_quiet() & 2U)
        {
            app_runtime_progress(APP_TASK_SENSORS); /* 有界主动停车，健康监督仍有效；不伪造新采样时间。 */
            osDelay(40U);
            continue;
        }
        parked = false;
        if (osMutexAcquire(s_snapshot_lock, 5U) == osOK) {
            uint8_t request = s_zero_request;
            s_zero_request = 0U;
            (void)osMutexRelease(s_snapshot_lock);
            if (request) app_sensor_meter_zero(&meter, &snapshot, now_ms, request == 2U);
        }
        app_sensor_meter_step(&meter, &snapshot, now_ms);
        if ((uint32_t)(now_ms - setup_at) >= 5000U || setup_at == 0U)
        {
            setup_at = now_ms ? now_ms : 1U;
            if (!acceleration_ready)
            {
                acceleration_ready = acceleration_setup(&diagnostic);
                if (!acceleration_ready) ++diagnostic.failures;
            }
            if (!light_ready)
            {
                bytes[0] = 0U;
                bytes[1] = 0U; /* VEML7700: x1, 100ms */
                light_ready = app_i2c_write(APP_I2C_SENSORS, 0x10U, 0U, bytes, 2U) == APP_IO_OK;
            }
        }
        if (acceleration_ready)
        {
            if (app_i2c_read(APP_I2C_SENSORS, 0x18U, 0x28U, bytes, 6U) == APP_IO_OK)
            {
                snapshot.acceleration_x = app_sensor_signed_word(bytes[0], bytes[1]);
                snapshot.acceleration_y = app_sensor_signed_word(bytes[2], bytes[3]);
                snapshot.acceleration_z = app_sensor_signed_word(bytes[4], bytes[5]);
                snapshot.acceleration_sample_ms = app_platform_time_ms();
                snapshot.acceleration_valid = true;
                ++diagnostic.samples;
            }
            else
            {
                acceleration_ready = false;
                snapshot.acceleration_valid = false;
                ++diagnostic.failures;
            }
        }
        if ((uint32_t)(now_ms - battery_at) >= 1000U || battery_at == 0U)
        {
            battery_at = now_ms ? now_ms : 1U;
            if (app_i2c_read(APP_I2C_SENSORS, 0x36U, 2U, bytes, 4U) == APP_IO_OK)
            {
                snapshot.battery_valid =
                    app_battery_decode(bytes, &snapshot.battery_mv, &snapshot.state_of_charge_q8);
                if (snapshot.battery_valid)
                    snapshot.battery_sample_ms = app_platform_time_ms();
            }
        }
        if ((uint32_t)(app_platform_time_ms() - snapshot.battery_sample_ms) > APP_SENSOR_TIMEOUT_MS)
            snapshot.battery_valid = false;
        if (light_ready && (uint32_t)(now_ms - light_at) >= 1000U)
        {
            light_at = now_ms;
            snapshot.ambient_valid =
                app_i2c_read(APP_I2C_SENSORS, 0x10U, 4U, bytes, 2U) == APP_IO_OK;
            if (snapshot.ambient_valid)
                snapshot.ambient_raw = (uint16_t)(((uint16_t)bytes[1] << 8) | bytes[0]);
            else
                light_ready = false;
        }
        snapshot.external_power = app_platform_external_power();
        app_charge_step(&charge, now_ms, snapshot.external_power, app_platform_charging(),
                        snapshot.battery_valid, snapshot.battery_mv, snapshot.state_of_charge_q8);
        snapshot.charging = charge.charging;
        snapshot.charge_fault_hint = charge.fault_hint;
        snapshot.battery_full_estimate = charge.full_estimate;
        if (osMutexAcquire(s_snapshot_lock, 5U) == osOK)
        {
            s_snapshot = snapshot;
            diagnostic.x = snapshot.acceleration_x;
            diagnostic.y = snapshot.acceleration_y;
            diagnostic.z = snapshot.acceleration_z;
            diagnostic.sample_ms = snapshot.acceleration_sample_ms;
            diagnostic.valid = snapshot.acceleration_valid;
            s_accel_diag = diagnostic;
            (void)osMutexRelease(s_snapshot_lock);
        }
        app_runtime_progress(APP_TASK_SENSORS);
        osDelay(40U);
    }
}
