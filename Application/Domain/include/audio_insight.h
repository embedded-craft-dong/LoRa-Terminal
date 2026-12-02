/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/audio_insight.h
 * ZH: 能量、削波和语音端点检测。能量VAD只判断声音活动，不能在STM32上进行通用语音转文字。
 * EN: Energy, clipping and voice endpoint detection.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef AUDIO_INSIGHT_H
#define AUDIO_INSIGHT_H
#include <stdint.h>
/* Energy VAD / quality hints, NOT speech recognition. No allocation, no microphone control. */
typedef struct {
    uint32_t samples, quiet_samples, voiced_samples;
    uint16_t level, noise, clip_per_mille;
    uint8_t voiced, speech_seen;
} AudioInsight;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 能量、削波和语音端点检测中的辅助函数 Insight_Reset；具体数据流见下面的调用和返回分支。
 * EN: Helper Insight_Reset in Energy, clipping and voice endpoint detection; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void Insight_Reset(AudioInsight *s);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 能量、削波和语音端点检测中的辅助函数 Insight_Feed；具体数据流见下面的调用和返回分支。
 * EN: Helper Insight_Feed in Energy, clipping and voice endpoint detection; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void Insight_Feed(AudioInsight *s, const int16_t *pcm, unsigned count, uint32_t rate);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 能量、削波和语音端点检测中的辅助函数 Insight_End；具体数据流见下面的调用和返回分支。
 * EN: Helper Insight_End in Energy, clipping and voice endpoint detection; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int Insight_End(const AudioInsight *s, uint32_t rate);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 能量、削波和语音端点检测中的辅助函数 Insight_Label；具体数据流见下面的调用和返回分支。
 * EN: Helper Insight_Label in Energy, clipping and voice endpoint detection; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
const char *Insight_Label(const AudioInsight *s);
#endif
