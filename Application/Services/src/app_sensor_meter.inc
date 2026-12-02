/* 由sensors任务持有状态；每步最多探测一个地址，不占用新的全局DMA SRAM。
 * INA226地址由A1/A0决定，不能把图纸上的0x40当成所有实板的实际地址。
 * 身份寄存器依据TI SBOS547C：FE=5449，FF高12位=226，低4位为修订号。 */
typedef struct {
    uint32_t at, delay;
    uint8_t address, searched;
    bool ready, started;
    app_measure_zero_t zero; /* 仅由传感器任务修改，界面通过请求邮箱操作。 */
} app_sensor_meter_t;

static void app_sensor_meter_publish_zero(app_sensor_meter_t *meter, app_sensor_snapshot_t *snapshot)
{
    snapshot->zero_status = meter->zero.status;
    snapshot->zero_samples = meter->zero.count;
    snapshot->zero_microamps = meter->zero.status == APP_ZERO_APPLIED ? meter->zero.offset_ua : 0;
    snapshot->current_microamps = app_measure_zero_apply(&meter->zero, snapshot->raw_current_microamps);
}

static void app_sensor_meter_zero(app_sensor_meter_t *meter, app_sensor_snapshot_t *snapshot,
                                  uint32_t now, bool reset)
{
    app_measure_zero_reset(&meter->zero);
    if (!reset) {
        if (meter->ready && snapshot->measurement_valid &&
            (uint32_t)(now-snapshot->measurement_sample_ms) < 3000U) {
            app_measure_zero_begin(&meter->zero, now, snapshot->bus_microvolts);
            meter->at = now; meter->delay = 200U; /* 等下一次新转换，不重复计入当前快照。 */
        } else meter->zero.status = APP_ZERO_UNAVAILABLE;
    }
    app_sensor_meter_publish_zero(meter, snapshot);
}

static bool app_sensor_meter_identity(uint8_t address)
{
    uint8_t bytes[2];
    if (app_i2c_read(APP_I2C_SENSORS, address, 0xFEU, bytes, 2U) != APP_IO_OK ||
        bytes[0] != 0x54U || bytes[1] != 0x49U) return false;
    return app_i2c_read(APP_I2C_SENSORS, address, 0xFFU, bytes, 2U) == APP_IO_OK &&
           bytes[0] == 0x22U && (bytes[1] & 0xF0U) == 0x60U;
}

static void app_sensor_meter_park(app_sensor_meter_t *meter, app_sensor_snapshot_t *snapshot)
{
    const uint8_t off[2] = {0x41U, 0x20U};
    if (meter->ready) /* 仅向已识别的器件发送掉电配置，不能对扫描中的未知地址写入。 */
        (void)app_i2c_write(APP_I2C_SENSORS, meter->address, 0U, off, 2U);
    snapshot->measurement_valid = false;
    app_measure_zero_feed(&meter->zero, false, 0U, 0);
    app_sensor_meter_publish_zero(meter, snapshot);
    meter->ready = meter->started = false;
    meter->searched = 0U; /* 唤醒后优先重新识别最后地址，不沿用休眠前的有效性。 */
}

static void app_sensor_meter_step(app_sensor_meter_t *meter, app_sensor_snapshot_t *snapshot,
                                  uint32_t now)
{
    uint8_t bus[2], shunt[2];
    const uint8_t on[2] = {0x41U, 0x27U};
    app_measure_zero_poll(&meter->zero, now);
    app_sensor_meter_publish_zero(meter, snapshot);
    if (meter->started && (uint32_t)(now - meter->at) < meter->delay) return;
    meter->started = true;
    meter->at = now;
    snapshot->measurement_valid = false; /* 本次失败不能将旧读数继续标成有效。 */
    if (!meter->ready) {
        if (app_sensor_meter_identity(meter->address) &&
            app_i2c_write(APP_I2C_SENSORS, meter->address, 0U, on, 2U) == APP_IO_OK) {
            meter->ready = true;
            meter->searched = 0U;
            meter->delay = 1000U; /* 允许转换完成，再按原有1Hz频率发布测量。 */
            return;
        }
        meter->address = (uint8_t)(0x40U | ((meter->address + 1U) & 15U));
        meter->delay = 200U; /* 逐地址推进；不会一口气阻塞触摸共用总线。 */
        if (++meter->searched == 16U) {
            meter->searched = 0U;
            meter->delay = 5000U; /* 未插小板时降低重试频率；仍可自动发现后续接回的小板。 */
        }
        return;
    }
    meter->delay = 1000U;
    if (app_i2c_read(APP_I2C_SENSORS, meter->address, 2U, bus, 2U) == APP_IO_OK &&
        app_i2c_read(APP_I2C_SENSORS, meter->address, 1U, shunt, 2U) == APP_IO_OK &&
        app_measure_decode(bus, shunt, 20000U, &snapshot->bus_microvolts,
                            &snapshot->raw_current_microamps)) {
        snapshot->measurement_valid = true;
        snapshot->measurement_sample_ms = now;
        app_measure_zero_feed(&meter->zero, true, snapshot->bus_microvolts,
                               snapshot->raw_current_microamps);
        app_sensor_meter_publish_zero(meter, snapshot);
        if (meter->zero.status == APP_ZERO_SAMPLING) meter->delay = 200U;
        return;
    }
    meter->ready = false;
    app_measure_zero_feed(&meter->zero, false, 0U, 0);
    app_sensor_meter_publish_zero(meter, snapshot);
    meter->searched = 0U;
    meter->delay = 200U; /* 掉线或异常原始值后先重验身份，再恢复采样。 */
}
