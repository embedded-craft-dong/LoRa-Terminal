/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/audio_envelope.h
 * ZH: 音频最小最大包络。用少量包络点表示波形，避免UI借用正在变化的DMA缓冲。
 * EN: Audio minimum/maximum envelope.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef AUDIO_ENVELOPE_H
#define AUDIO_ENVELOPE_H
#include <stdint.h>
#define ENVELOPE_POINTS 64
typedef struct
{
    int16_t low[64], high[64];
    uint16_t peak;
    uint32_t sequence;
} AudioEnvelope;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 音频最小最大包络中的辅助函数 Envelope_Feed；具体数据流见下面的调用和返回分支。
 * EN: Helper Envelope_Feed in Audio minimum/maximum envelope; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void Envelope_Feed(AudioEnvelope *out, const int16_t *pcm, unsigned count);
#endif
