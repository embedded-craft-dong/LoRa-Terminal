/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/audio_envelope.c
 * ZH: 音频最小最大包络。用少量包络点表示波形，避免UI借用正在变化的DMA缓冲。
 * EN: Audio minimum/maximum envelope.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "audio_envelope.h"
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 音频最小最大包络中的辅助函数 Envelope_Feed；具体数据流见下面的调用和返回分支。
 * EN: Helper Envelope_Feed in Audio minimum/maximum envelope; see calls and return branches for its data flow.
 * 参数 / Parameters: AudioEnvelope *o, const int16_t *p, unsigned n
 * 返回类型 / Return type: void
 */
void Envelope_Feed(AudioEnvelope *o, const int16_t *p, unsigned n)
{
    unsigned i, j, a, b;
    int v, peak = 0, lo, hi;
    if (!n || !p)
        return;
    for (i = 0; i < 64; i++)
    {
        a = (i * n) / 64;
        b = ((i + 1) * n) / 64;
        if (b <= a)
            b = a + 1;
        lo = 32767;
        hi = -32768;
        for (j = a; j < b; j++)
        {
            v = p[j];
            if (v < lo)
                lo = v;
            if (v > hi)
                hi = v;
            if (v < 0)
                v = -v;
            if (v > peak)
                peak = v;
        }
        o->low[i] = (int16_t)lo;
        o->high[i] = (int16_t)hi;
    }
    o->peak = (uint16_t)peak;
    o->sequence++;
}
