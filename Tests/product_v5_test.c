/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/product_v5_test.c
 * ZH: product_v5_test 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for product_v5_test.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "power_policy.h"
#include "key_mapping.h"
#include "audio_envelope.h"
#include "shortcut_config.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: product_v5_test 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for product_v5_test: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: assert, PowerPolicy_Select, memset, Envelope_Feed, Shortcuts_Parse, memcpy, memcmp, KeyMapping, puts
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
int main(void) {
    uint8_t modifier,key;
    unsigned external,busy,manual,stop;AudioEnvelope e={0};int16_t samples[1024];Shortcut s[6],saved[6];
    for(external=0;external<2;external++)for(busy=0;busy<2;busy++)for(manual=0;manual<3;manual++)for(stop=0;stop<2;stop++) {
        PowerMode expected=busy?POWER_ACTIVE:manual==1?POWER_AOD:manual==2?POWER_STOP:external?POWER_ACTIVE:stop?POWER_STOP:POWER_AOD;
        assert(PowerPolicy_Select(external,busy,manual,stop,90000,90000)==expected);
    }
    assert(PowerPolicy_Select(0,0,0,1,89999,90000)==POWER_ACTIVE);
    assert(PowerPolicy_Select(1,0,0,1,0xFFFFFFFFU,90000)==POWER_ACTIVE);
    /* uint32 subtraction remains valid across timer wrap. */
    assert(PowerPolicy_Select(0,0,0,0,(uint32_t)(100U-0xFFFFFF00U),90000)==POWER_ACTIVE);
    memset(samples,0,sizeof(samples));samples[0]=-32768;samples[1023]=32767;
    Envelope_Feed(&e,samples,1024);assert(e.peak==32768 && e.low[0]==-32768 && e.high[63]==32767);
    samples[0]=123;Envelope_Feed(&e,samples,1);assert(e.low[63]==123 && e.high[63]==123);
    Envelope_Feed(&e,NULL,0);assert(e.sequence==2);
    assert(Shortcuts_Parse("Copy|1|6\nPaste|1|25\nUndo|1|29\nSave|1|22\nFind|1|9\nF7|0|64\n",s));
    memcpy(saved,s,sizeof(s));
    assert(!Shortcuts_Parse("Bad|256|6\n",s));assert(!memcmp(saved,s,sizeof(s)));
    assert(!Shortcuts_Parse("No separator",s));assert(!Shortcuts_Parse("x|1|0",s));
    assert(!Shortcuts_Parse("x|1|6\nx|1|6\nx|1|6\nx|1|6\nx|1|6\nx|1|6\nEXTRA",s));
    assert(KeyMapping("a",&modifier,&key)&&!modifier&&key==4);
    assert(KeyMapping("A",&modifier,&key)&&modifier==2&&key==4);
    assert(KeyMapping("@",&modifier,&key)&&modifier==2&&key==31);
    assert(KeyMapping("F12",&modifier,&key)&&!modifier&&key==69);
    assert(KeyMapping("Left",&modifier,&key)&&key==80);
    assert(!KeyMapping("F13",&modifier,&key));assert(!KeyMapping("",&modifier,&key));
    puts("PASS v5: power truth table/external/manual/busy/wrap, signed PCM extrema, atomic strict shortcut parsing");return 0;
}
