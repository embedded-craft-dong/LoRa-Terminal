#include "app_i2c_trace.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint8_t samples[8192];
static unsigned used;
typedef struct { app_i2c_trace_event_t events[128]; unsigned count; } output_t;
static void level(unsigned clock, unsigned data, unsigned count)
{
    while (count--) { assert(used < sizeof(samples)); samples[used++] = (uint8_t)(4U | clock | (data << 1)); }
}
static void start(void) { level(1,1,3); level(1,0,3); }
static void restart(void) { level(0,1,3); level(1,1,3); level(1,0,3); }
static void stop(void) { level(0,0,3); level(1,0,3); level(1,1,3); }
static void byte(unsigned value, bool ack)
{
    unsigned i;
    for(i=0; i<8; ++i) {
        unsigned bit = (value >> (7U-i)) & 1U;
        level(0,bit,i==3 ? 23U : 3U); /* 中途延长低电平，模拟时钟拉伸。 */
        level(1,bit,3);
    }
    level(0,!ack,3); level(1,!ack,3); level(0,!ack,3);
}
static void collect(void *user, const app_i2c_trace_event_t *event)
{
    output_t *out = user;
    assert(out->count < 128);
    out->events[out->count++] = *event;
}
static output_t decode(unsigned chunk, unsigned scl, unsigned sda, bool finish)
{
    app_i2c_trace_t trace;
    output_t out = {{{0}},0};
    unsigned at;
    assert(app_i2c_trace_begin(&trace,(uint8_t)scl,(uint8_t)sda));
    for(at=0; at<used; at+=chunk) {
        unsigned n = used-at < chunk ? used-at : chunk;
        assert(app_i2c_trace_feed(&trace,samples+at,(uint16_t)n,collect,&out));
    }
    if(finish) {
        app_i2c_trace_finish(&trace,collect,&out);
        app_i2c_trace_finish(&trace,collect,&out); /* finish幂等，不能重复添加截断事件。 */
        assert(!app_i2c_trace_feed(&trace,samples,1,collect,&out));
    }
    return out;
}
static void kind(output_t *out, unsigned i, unsigned type, unsigned value, unsigned flags)
{
    assert(i<out->count);
    assert(out->events[i].kind==type && out->events[i].value==value && out->events[i].flags==flags);
}
int main(void)
{
    output_t out, split;
    unsigned chunks[]={1,2,3,7,64,257}, i;
    app_i2c_trace_t trace;
    used=0; start(); byte(0x88,true); byte(0xAA,true); byte(0x5A,false); stop();
    out=decode(8192,0,1,true);
    assert(out.count==5);
    kind(&out,0,APP_TRACE_START,0,0);
    kind(&out,1,APP_TRACE_ADDRESS,0x44,APP_TRACE_ACK);
    kind(&out,2,APP_TRACE_DATA,0xAA,APP_TRACE_ACK);
    kind(&out,3,APP_TRACE_DATA,0x5A,0);
    kind(&out,4,APP_TRACE_STOP,0,0);
    for(i=0;i<sizeof(chunks)/sizeof(chunks[0]);++i) {
        split=decode(chunks[i],0,1,true);
        assert(split.count==out.count && !memcmp(split.events,out.events,out.count*sizeof(out.events[0])));
    }
    for(i=0;i<used;++i) samples[i]=(uint8_t)(((samples[i]&1U)<<3)|((samples[i]&2U)<<1)|3U);
    split=decode(7,3,2,true);
    assert(split.count==out.count && !memcmp(split.events,out.events,out.count*sizeof(out.events[0])));

    used=0; start(); byte(0x88,true); byte(2,true); restart(); byte(0x89,true);
    byte(0x54,true); byte(0x49,false); stop();
    out=decode(13,0,1,true);
    assert(out.count==8);
    kind(&out,3,APP_TRACE_RESTART,0,0);
    kind(&out,4,APP_TRACE_ADDRESS,0x44,APP_TRACE_ACK|APP_TRACE_READ);
    kind(&out,6,APP_TRACE_DATA,0x49,0);
    kind(&out,7,APP_TRACE_STOP,0,0);

    used=0; start(); byte(0xF4,true); byte(0xAA,true); byte(0x12,true);
    restart(); byte(0xF5,true); byte(0x34,false); stop();
    out=decode(1,0,1,true);
    assert(out.count==8);
    kind(&out,1,APP_TRACE_HEADER10,0xF4,APP_TRACE_ACK|APP_TRACE_TEN_BIT);
    kind(&out,2,APP_TRACE_ADDRESS,0x2AA,APP_TRACE_ACK|APP_TRACE_TEN_BIT|APP_TRACE_HEADER_ACK);
    kind(&out,5,APP_TRACE_ADDRESS,0x2AA,APP_TRACE_ACK|APP_TRACE_TEN_BIT|APP_TRACE_READ);
    kind(&out,7,APP_TRACE_STOP,0,0);
    used=0; start(); byte(0xF5,true); byte(0xFF,false); stop();
    out=decode(3,0,1,true);
    kind(&out,1,APP_TRACE_ADDRESS,0x200,APP_TRACE_ACK|APP_TRACE_TEN_BIT|APP_TRACE_READ|APP_TRACE_UNKNOWN_ADDRESS);

    used=0; start(); byte(0xA0,false); stop();
    out=decode(8,0,1,true);
    assert(out.count==3); kind(&out,1,APP_TRACE_ADDRESS,0x50,0);
    used=0; start(); byte(0x88,true); /* 完整地址但没有STOP，也须明确帧尾截断。 */
    out=decode(3,0,1,true);
    assert(out.count==3); kind(&out,2,APP_TRACE_PARTIAL,0,0);
    used=0; start();
    for(i=0;i<8;++i) { level(0,0,2); level(1,0,2); }
    out=decode(2,0,1,true);
    assert(out.count==2); kind(&out,1,APP_TRACE_PARTIAL,8,0); /* 无ACK就不发布完整地址。 */
    used=0; start(); byte(0xF4,true); restart(); byte(0xA0,true); stop();
    out=decode(3,0,1,true);
    assert(out.count==6); kind(&out,2,APP_TRACE_PARTIAL,1,0);

    used=0; byte(0x88,true); byte(0xAA,true); stop(); /* 从帧中途开始，不允许猜测地址。 */
    out=decode(2,0,1,true); assert(out.count==0);
    start(); byte(0,true); stop();
    out=decode(2,0,1,true); assert(out.count==3); kind(&out,1,APP_TRACE_ADDRESS,0,APP_TRACE_ACK);
    used=0; level(1,1,100); out=decode(17,0,1,true); assert(out.count==0);

    assert(!app_i2c_trace_begin(&trace,1,1));
    assert(!app_i2c_trace_feed(&trace,samples,1,collect,&out));
    assert(!app_i2c_trace_begin(&trace,4,1));
    assert(app_i2c_trace_begin(&trace,0,1));
    assert(app_i2c_trace_feed(&trace,NULL,0,collect,&out));
    assert(!app_i2c_trace_feed(&trace,NULL,1,collect,&out));
    trace.index=UINT32_MAX;
    assert(!app_i2c_trace_feed(&trace,samples,1,collect,&out));
    puts("PASS I2C trace: 7/10-bit address, repeated START, read/write, ACK/NACK, stretch, split chunks, channel map, missing prefix and truncated tail");
    return 0;
}
