/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/tinyml_test.c
 * ZH: tinyml_test 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for tinyml_test.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "audio_insight.h"
#include "digit_model.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: tinyml_test 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for tinyml_test: program/test entry (main).
 * 参数 / Parameters: int argc,char **argv
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: assert, Insight_Reset, Insight_End, Insight_Feed, memset, strstr, Insight_Label, Digit_Prepare, fopen, fread ...
 */
int main(int argc,char **argv)
{
    AudioInsight a;int16_t pcm[1024];unsigned i,j,correct=0;uint8_t images[100][784],labels[100],expected[100],out[784];FILE*f;float margin;
    assert(argc==2);Insight_Reset(&a);assert(!Insight_End(&a,16000));
    for(i=0;i<1024;i++)pcm[i]=10000; /* Large DC is not voice. */
    for(i=0;i<125;i++)Insight_Feed(&a,pcm,1024,16000);
    assert(!a.speech_seen && !a.level && !Insight_End(&a,16000));
    Insight_Reset(&a);
    for(i=0;i<1024;i++)pcm[i]=(i&1)?1800:-1800;
    Insight_Feed(&a,pcm,1024,16000);assert(!a.speech_seen);
    for(i=0;i<7;i++)Insight_Feed(&a,pcm,1024,16000);
    assert(a.speech_seen && !Insight_End(&a,16000));
    memset(pcm,0,sizeof(pcm));
    for(i=0;i<23;i++)Insight_Feed(&a,pcm,1024,16000);
    assert(!Insight_End(&a,16000));Insight_Feed(&a,pcm,1024,16000);assert(Insight_End(&a,16000));
    for(i=0;i<1024;i++)pcm[i]=(i&1)?32767:-32768;
    Insight_Feed(&a,pcm,1024,16000);assert(a.clip_per_mille==1000 && !Insight_End(&a,16000));
    assert(strstr(Insight_Label(&a),"Clipping"));
    memset(out,0,sizeof(out));assert(!Digit_Prepare(out,images[0]));
    f=fopen(argv[1],"rb");assert(f);assert(fread(images,784,100,f)==100);assert(fread(labels,1,100,f)==100);assert(fread(expected,1,100,f)==100);fclose(f);
    for(i=0;i<100;i++) {int prediction=Digit_Predict(images[i],&margin);assert(prediction==expected[i]);assert(margin>=0);correct+=prediction==labels[i];}
    assert(correct>=90);printf("C inference equals quantized Python for 100 vectors; %u/100 labelled correct.\n",correct);
    for(i=0;i<100;i++){assert(Digit_Prepare(images[i],out));j=(unsigned)Digit_Predict(out,&margin);assert(j<10);}
    puts("VAD: DC, silence, onset, pause, clipping and resume passed; digit preprocessing bounds passed.");return 0;
}
