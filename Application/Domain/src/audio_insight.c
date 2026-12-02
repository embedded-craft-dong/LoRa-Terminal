/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/audio_insight.c
 * ZH: 能量、削波和语音端点检测。能量VAD只判断声音活动，不能在STM32上进行通用语音转文字。
 * EN: Energy, clipping and voice endpoint detection.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "audio_insight.h"
#include <string.h>
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 能量、削波和语音端点检测中的辅助函数 Insight_Reset；具体数据流见下面的调用和返回分支。
 * EN: Helper Insight_Reset in Energy, clipping and voice endpoint detection; see calls and return branches for its data flow.
 * 参数 / Parameters: AudioInsight *s
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memset
 */
void Insight_Reset(AudioInsight *s) { memset(s,0,sizeof(*s)); s->noise=80; }
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 能量、削波和语音端点检测中的辅助函数 Insight_Feed；具体数据流见下面的调用和返回分支。
 * EN: Helper Insight_Feed in Energy, clipping and voice endpoint detection; see calls and return branches for its data flow.
 * 参数 / Parameters: AudioInsight *s,const int16_t *pcm,unsigned n,uint32_t rate
 * 返回类型 / Return type: void
 */
void Insight_Feed(AudioInsight *s,const int16_t *pcm,unsigned n,uint32_t rate)
{
    int32_t mean=0, a; uint32_t energy=0, clips=0, threshold; unsigned i;
    if(!pcm || !n || n>4096 || !rate) return;
    /* Remove block DC offset before estimating level; clipping uses original ADC samples. */
    for(i=0;i<n;i++) mean+=pcm[i];
    mean/=(int32_t)n;
    for(i=0;i<n;i++) {
        a=(int32_t)pcm[i]-mean; energy+=(uint32_t)(a<0?-a:a);
        if(pcm[i]>=32000 || pcm[i]<=-32000) clips++;
    }
    s->level=(uint16_t)(energy/n);
    s->clip_per_mille=(uint16_t)(clips*1000/n);
    threshold=(uint32_t)s->noise*3+100;
    if(threshold<250) threshold=250;
    s->voiced=s->level>threshold;
    s->samples+=n;
    if(s->voiced) {
        s->voiced_samples+=n; s->quiet_samples=0;
        if(s->voiced_samples>=rate/4) s->speech_seen=1;
    } else {
        if(!s->speech_seen) s->voiced_samples=0;
        s->quiet_samples+=n;
        /* Slow floor adaptation, bounded so a loud room cannot mask every utterance. */
        s->noise=(uint16_t)(((uint32_t)s->noise*31+s->level)/32);
        if(s->noise>2000) s->noise=2000;
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 能量、削波和语音端点检测中的辅助函数 Insight_End；具体数据流见下面的调用和返回分支。
 * EN: Helper Insight_End in Energy, clipping and voice endpoint detection; see calls and return branches for its data flow.
 * 参数 / Parameters: const AudioInsight *s,uint32_t rate
 * 返回类型 / Return type: int
 */
int Insight_End(const AudioInsight *s,uint32_t rate)
{
    return rate && s->speech_seen && s->samples>=rate && s->quiet_samples>=rate*3/2;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 能量、削波和语音端点检测中的辅助函数 Insight_Label；具体数据流见下面的调用和返回分支。
 * EN: Helper Insight_Label in Energy, clipping and voice endpoint detection; see calls and return branches for its data flow.
 * 参数 / Parameters: const AudioInsight *s
 * 返回类型 / Return type: const char *
 */
const char *Insight_Label(const AudioInsight *s)
{
    if(!s->samples) return "Waiting for audio";
    if(s->clip_per_mille>=10) return "Clipping: move farther away";
    if(s->level<120) return "Quiet: speak closer";
    return s->voiced ? "Voice / sound detected" : "Listening / background";
}
