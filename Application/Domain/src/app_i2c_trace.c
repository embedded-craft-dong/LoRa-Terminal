#include "app_i2c_trace.h"
#include <string.h>

static void event(app_i2c_trace_emit_t emit, void *user, uint8_t kind,
                  uint32_t sample, uint16_t value, uint8_t flags)
{
    app_i2c_trace_event_t out;
    out.sample = sample; out.value = value; out.kind = kind; out.flags = flags;
    emit(user, &out); /* 回调同步消费，不能保存这个栈对象的指针。 */
}

bool app_i2c_trace_begin(app_i2c_trace_t *trace, uint8_t scl_channel, uint8_t sda_channel)
{
    if (!trace) return false;
    memset(trace, 0, sizeof(*trace));
    if (scl_channel >= 4U || sda_channel >= 4U || scl_channel == sda_channel) return false;
    trace->scl_mask = (uint8_t)(1U << scl_channel);
    trace->sda_mask = (uint8_t)(1U << sda_channel);
    trace->configured = true;
    return true;
}

static void byte_complete(app_i2c_trace_t *trace, bool ack, app_i2c_trace_emit_t emit, void *user)
{
    uint8_t flags = ack ? APP_TRACE_ACK : 0U;
    if (trace->phase == 0U) { /* 每个START后第一个字节是地址，未见START的前缀不会进入这里。 */
        if ((trace->byte & 0xF8U) == 0xF0U) {
            uint16_t high = (uint16_t)((trace->byte & 6U) << 7);
            flags |= APP_TRACE_TEN_BIT;
            if (trace->byte & 1U) {
                flags |= APP_TRACE_READ;
                if (!trace->have10 || (trace->address10 & 0x300U) != high)
                    flags |= APP_TRACE_UNKNOWN_ADDRESS; /* 缺少先前低8位时明确未知，不能猜地址。 */
                event(emit, user, APP_TRACE_ADDRESS, trace->byte_start,
                      flags & APP_TRACE_UNKNOWN_ADDRESS ? high : trace->address10, flags);
                trace->phase = 2U;
            } else {
                trace->prefix10 = high;
                trace->header_ack = ack;
                trace->have10 = false;
                event(emit, user, APP_TRACE_HEADER10, trace->byte_start, trace->byte, flags);
                trace->phase = 1U; /* 10位写地址还需要第二个地址字节及其ACK。 */
            }
        } else {
            if (trace->byte & 1U) flags |= APP_TRACE_READ;
            event(emit, user, APP_TRACE_ADDRESS, trace->byte_start, trace->byte >> 1, flags);
            trace->have10 = false;
            trace->phase = 2U;
        }
    } else if (trace->phase == 1U) {
        trace->address10 = trace->prefix10 | trace->byte;
        trace->have10 = true;
        flags |= APP_TRACE_TEN_BIT;
        if (trace->header_ack) flags |= APP_TRACE_HEADER_ACK;
        event(emit, user, APP_TRACE_ADDRESS, trace->byte_start, trace->address10, flags);
        trace->phase = 2U;
    } else {
        event(emit, user, APP_TRACE_DATA, trace->byte_start, trace->byte, flags);
    }
    trace->bits = trace->byte = 0U; /* 第9个时钟已经消费，不把ACK误放进下一字节。 */
}

bool app_i2c_trace_feed(app_i2c_trace_t *trace, const uint8_t *levels, uint16_t count,
                        app_i2c_trace_emit_t emit, void *user)
{
    uint16_t i;
    if (!trace || !trace->configured || trace->finished || !emit || (!levels && count) ||
        trace->index > UINT32_MAX-count) return false;
    for (i = 0U; i < count; ++i, ++trace->index) {
        uint8_t current = levels[i];
        bool clock_high = (current & trace->scl_mask) != 0U;
        bool data_high = (current & trace->sda_mask) != 0U;
        bool old_clock, old_data;
        if (!trace->seen) { trace->previous = current; trace->seen = true; continue; }
        old_clock = (trace->previous & trace->scl_mask) != 0U;
        old_data = (trace->previous & trace->sda_mask) != 0U;
        if (old_clock && clock_high && old_data != data_high) {
            if (!data_high) {
                /* STOP/重复START的准备过程会多出一个SCL上升沿，这一个位不是残缺字节。 */
                if (trace->active && (trace->bits > 1U || trace->phase == 1U))
                    event(emit, user, APP_TRACE_PARTIAL, trace->index, trace->bits, 0U);
                event(emit, user, trace->active ? APP_TRACE_RESTART : APP_TRACE_START, trace->index, 0U, 0U);
                trace->active = true;
                trace->bits = trace->byte = trace->phase = 0U;
            } else if (trace->active) {
                if (trace->bits > 1U || trace->phase == 1U)
                    event(emit, user, APP_TRACE_PARTIAL, trace->index, trace->bits, 0U);
                event(emit, user, APP_TRACE_STOP, trace->index, 0U, 0U);
                trace->active = trace->have10 = false;
                trace->bits = trace->byte = 0U;
            }
        } else if (trace->active && !old_clock && clock_high) {
            if (trace->bits < 8U) {
                if (!trace->bits) trace->byte_start = trace->index;
                trace->byte = (uint8_t)((trace->byte << 1) | (data_high ? 1U : 0U));
                ++trace->bits;
            } else byte_complete(trace, !data_high, emit, user);
        }
        trace->previous = current;
    }
    return true;
}

void app_i2c_trace_finish(app_i2c_trace_t *trace, app_i2c_trace_emit_t emit, void *user)
{
    if (!trace || !trace->configured || trace->finished || !emit) return;
    if (trace->active)
        event(emit, user, APP_TRACE_PARTIAL, trace->index, trace->bits, 0U); /* 未见STOP，不能宣称整个事务完整。 */
    trace->finished = true;
}
