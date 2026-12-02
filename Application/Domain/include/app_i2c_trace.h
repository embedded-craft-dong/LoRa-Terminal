#ifndef APP_I2C_TRACE_H
#define APP_I2C_TRACE_H
#include <stdbool.h>
#include <stdint.h>

typedef enum {
    APP_TRACE_START, APP_TRACE_RESTART, APP_TRACE_STOP, APP_TRACE_ADDRESS,
    APP_TRACE_DATA, APP_TRACE_HEADER10, APP_TRACE_PARTIAL
} app_i2c_trace_kind_t;
enum {
    APP_TRACE_ACK = 1U, APP_TRACE_READ = 2U, APP_TRACE_TEN_BIT = 4U,
    APP_TRACE_UNKNOWN_ADDRESS = 8U, APP_TRACE_HEADER_ACK = 16U
};
typedef struct {
    uint32_t sample; /* 帧内原始采样位置；字节事件标记第一个数据位的上升沿。 */
    uint16_t value;
    uint8_t kind, flags;
} app_i2c_trace_event_t;
typedef void (*app_i2c_trace_emit_t)(void *user, const app_i2c_trace_event_t *event);
typedef struct {
    uint32_t index, byte_start;
    uint16_t address10, prefix10;
    uint8_t scl_mask, sda_mask, previous, bits, byte, phase;
    bool configured, seen, active, finished, have10, header_ack;
} app_i2c_trace_t; /* 仅CPU状态；跨分块解析，无动态分配、无硬件或RTOS依赖。 */
bool app_i2c_trace_begin(app_i2c_trace_t *trace, uint8_t scl_channel, uint8_t sda_channel);
bool app_i2c_trace_feed(app_i2c_trace_t *trace, const uint8_t *levels, uint16_t count,
                        app_i2c_trace_emit_t emit, void *user);
void app_i2c_trace_finish(app_i2c_trace_t *trace, app_i2c_trace_emit_t emit, void *user);
#endif
