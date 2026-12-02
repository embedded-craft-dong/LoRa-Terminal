/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_audio_playback.h
 * ZH: WAV分块回放。文件读取与DMA消费分开，缓冲生命周期必须覆盖DMA使用期。
 * EN: Chunked WAV playback.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_AUDIO_PLAYBACK_H
#define APP_AUDIO_PLAYBACK_H
#include "app_audio.h"
/* audio任务内部协作接口，不供UI调用。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: WAV分块回放中的辅助函数 app_audio_playback_begin；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_playback_begin in Chunked WAV playback; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_audio_playback_begin(const char *path, uint32_t generation);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: WAV分块回放：推进一个状态机步骤（app_audio_playback_step）。
 * EN: Chunked WAV playback: advance one state-machine step (app_audio_playback_step).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_audio_playback_step(bool stop, uint8_t volume, app_audio_snapshot_t *snapshot);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: WAV分块回放中的辅助函数 app_audio_wave_feed；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_wave_feed in Chunked WAV playback; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_audio_wave_feed(const int16_t *pcm, unsigned samples);
int16_t *app_audio_shared_blocks(void); /* 录音/WAV互斥复用4KiB，均由audio任务拥有。 / Exclusive audio-owner pool. */
#endif
