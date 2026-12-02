#include "app_sensors.h"
#include "app_i2c.h"
#include "app_measure.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../Application/Services/src/app_sensor_meter.inc"

static unsigned actual = 0x44U, reads, writes, write_address, write_value;
static int fail_reg = -1;
static bool wrong_manufacturer, wrong_chip, fail_write;
static uint16_t bus_word = 4000U, shunt_word = 0xFFF0U, die_word = 0x2260U;
app_io_result_t app_i2c_read(app_i2c_bus_t bus, uint8_t address, uint8_t reg, void *data, uint16_t count)
{
    uint16_t value;
    uint8_t *bytes = data;
    assert(bus == APP_I2C_SENSORS && address >= 0x40U && address <= 0x4FU && count == 2U);
    ++reads;
    if (address != actual || reg == fail_reg) return APP_IO_ERROR;
    switch(reg) {
    case 0xFE: value = wrong_manufacturer ? 0 : 0x5449U; break;
    case 0xFF: value = wrong_chip ? 0x2190U : die_word; break;
    case 2: value = bus_word; break;
    case 1: value = shunt_word; break;
    default: assert(0); value=0;
    }
    bytes[0]=(uint8_t)(value>>8);bytes[1]=(uint8_t)value;return APP_IO_OK;
}
app_io_result_t app_i2c_write(app_i2c_bus_t bus, uint8_t address, uint8_t reg, const void *data, uint16_t count)
{
    const uint8_t *bytes=data;
    assert(bus==APP_I2C_SENSORS && address==actual && reg==0 && count==2);
    ++writes;write_address=address;write_value=(unsigned)bytes[0]*256U+bytes[1];
    return fail_write ? APP_IO_ERROR : APP_IO_OK;
}
int main(void)
{
    app_sensor_meter_t meter={.address=0x40U};
    app_sensor_snapshot_t snapshot={0};
    unsigned i, before;
    for(i=0;i<4;++i) {
        app_sensor_meter_step(&meter,&snapshot,i*200U);
        assert(!meter.ready && !writes && meter.address==0x41U+i);
    }
    app_sensor_meter_step(&meter,&snapshot,800U);
    assert(meter.ready && writes==1 && write_address==0x44 && write_value==0x4127 && !snapshot.measurement_valid);
    before=reads;app_sensor_meter_step(&meter,&snapshot,1799U);assert(reads==before);
    app_sensor_meter_step(&meter,&snapshot,1800U);
    assert(snapshot.measurement_valid && snapshot.measurement_sample_ms==1800 && snapshot.bus_microvolts==5000000 && snapshot.current_microamps==-2000);
    app_sensor_meter_park(&meter,&snapshot);
    assert(!snapshot.measurement_valid && !meter.ready && write_address==0x44 && write_value==0x4120);
    app_sensor_meter_step(&meter,&snapshot,1801U);
    assert(meter.ready && meter.address==0x44 && write_value==0x4127);
    fail_reg=1;before=snapshot.measurement_sample_ms;
    app_sensor_meter_step(&meter,&snapshot,2801U);
    assert(!meter.ready && !snapshot.measurement_valid && snapshot.measurement_sample_ms==before);
    fail_reg=-1;app_sensor_meter_step(&meter,&snapshot,3001U);assert(meter.ready);
    bus_word=0x8000;app_sensor_meter_step(&meter,&snapshot,4001U);
    assert(!meter.ready && !snapshot.measurement_valid);bus_word=4000;
    puts("PASS INA discovery: 0x44 identity before write, 1Hz signed samples, actual-address powerdown/wake, read failure and invalid data revoke validity");

    actual=0xFF;meter=(app_sensor_meter_t){.address=0x40};before=reads;
    for(i=0;i<16;++i) app_sensor_meter_step(&meter,&snapshot,i*200U);
    assert(reads==before+16 && meter.address==0x40 && meter.delay==5000U);
    before=reads;app_sensor_meter_step(&meter,&snapshot,7999U);assert(reads==before);
    actual=0x40;app_sensor_meter_step(&meter,&snapshot,8000U);assert(meter.ready);
    puts("PASS INA discovery: one address per step, absent-module backoff and later reconnect");

    for(i=0;i<4;++i) {
        meter=(app_sensor_meter_t){.address=0x40};wrong_manufacturer=i==0;wrong_chip=i==1;
        fail_reg=i==2?0xFF:-1;fail_write=i==3;before=writes;
        app_sensor_meter_step(&meter,&snapshot,0);
        assert(!meter.ready && meter.address==0x41 && writes==before+(i==3));
        before=writes;app_sensor_meter_park(&meter,&snapshot);assert(writes==before);
    }
    wrong_manufacturer=wrong_chip=fail_write=false;fail_reg=-1;die_word=0x2261;
    meter=(app_sensor_meter_t){.address=0x40};app_sensor_meter_step(&meter,&snapshot,0xFFFFFF00U);
    assert(meter.ready);before=reads;
    app_sensor_meter_step(&meter,&snapshot,0x000002E7U);assert(reads==before);
    app_sensor_meter_step(&meter,&snapshot,0x000002E8U);assert(snapshot.measurement_valid);
    actual=0x4F;meter=(app_sensor_meter_t){.address=0x4F};app_sensor_meter_step(&meter,&snapshot,0);assert(meter.ready);
    actual=0x40;app_sensor_meter_step(&meter,&snapshot,1000);assert(!meter.ready);
    app_sensor_meter_step(&meter,&snapshot,1200);assert(meter.address==0x40 && !meter.ready);
    app_sensor_meter_step(&meter,&snapshot,1400);assert(meter.ready && meter.address==0x40);
    puts("PASS INA discovery: foreign identity rejected, ID/config failures, no unknown-address writes, revision acceptance, tick/address wrap and changed-address recovery");
    shunt_word=4U; /* 500uA稳定空载偏移。只允许每200ms一个新转换进入均值。 */
    app_sensor_meter_step(&meter,&snapshot,2400U);
    app_sensor_meter_zero(&meter,&snapshot,2400U,false);
    assert(snapshot.zero_status==APP_ZERO_SAMPLING && snapshot.zero_samples==0U);
    for(i=0;i<8U;++i) {
        before=reads;app_sensor_meter_step(&meter,&snapshot,2599U+i*200U);
        assert(reads==before && snapshot.zero_samples==i);
        app_sensor_meter_step(&meter,&snapshot,2600U+i*200U);
        assert(snapshot.zero_samples==i+1U);
    }
    assert(snapshot.zero_status==APP_ZERO_APPLIED && snapshot.zero_microamps==500 &&
           snapshot.raw_current_microamps==500 && snapshot.current_microamps==0);
    shunt_word=2U;app_sensor_meter_step(&meter,&snapshot,5000U);
    assert(snapshot.current_microamps==-250 && snapshot.raw_current_microamps==250);
    bus_word+=100U;app_sensor_meter_step(&meter,&snapshot,6000U);
    assert(snapshot.zero_status==APP_ZERO_VOLTAGE_CHANGED && !snapshot.zero_microamps && snapshot.current_microamps==250);
    app_sensor_meter_zero(&meter,&snapshot,6000U,true);
    assert(snapshot.zero_status==APP_ZERO_NONE && !snapshot.zero_samples);
    app_sensor_meter_zero(&meter,&snapshot,6000U,false);
    fail_reg=1;app_sensor_meter_step(&meter,&snapshot,6200U);
    assert(snapshot.zero_status==APP_ZERO_UNAVAILABLE && !snapshot.measurement_valid);
    fail_reg=-1;app_sensor_meter_zero(&meter,&snapshot,6200U,false);
    assert(snapshot.zero_status==APP_ZERO_UNAVAILABLE);
    app_sensor_meter_zero(&meter,&snapshot,6200U,true);
    assert(snapshot.zero_status==APP_ZERO_NONE);
    puts("PASS sensor zero: fresh samples only, signed correction, voltage change, reset and disconnected module");
    return 0;
}
