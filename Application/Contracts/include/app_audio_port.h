/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_audio_port.h
 * ZH: 录音、回放与音频状态。一个音频任务拥有录放音流程；停止先排空再修补WAV长度。
 * EN: Recording, playback and audio state.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_AUDIO_PORT_H
#define APP_AUDIO_PORT_H
#include <stdbool.h>
#include <stdint.h>
#define APP_AUDIO_BLOCK_SAMPLES 256U
#define APP_AUDIO_SAMPLE_RATE 15997U /* PLLSAI 344MHz/7/12/256；16k录音，待写CCM环约848ms，另有8块在途SRAM。 */
/* 一个块256个单声道PCM16样本。调用者拥有输出；平台内部DMA缓冲不外借。 */
typedef enum
{
    APP_CAPTURE_EMPTY,
    APP_CAPTURE_BLOCK,
    APP_CAPTURE_LOST,
    APP_CAPTURE_ERROR
} app_capture_result_t;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态：启动/初始化（app_audio_port_record_start）。
 * EN: Recording, playback and audio state: start/initialize (app_audio_port_record_start).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_audio_port_record_start(void);
void app_audio_port_record_wait(uint32_t timeout_ticks); /* 诊断12：DMA到达或超时唤醒owner，ISR只置线程标志。 */
bool app_audio_port_record_start_probe(unsigned profile); /* owner启动：0正常/1ADC静音/2零增益/3正常硬件+服务层延后写卡/4为64fs宽槽。 */
/* 5关闭未使用DAC/右ADC/MICBIAS；6硬件等于0，由服务/UI/传感器完成短时安静对照。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态：请求停止（app_audio_port_stop）。
 * EN: Recording, playback and audio state: request stop (app_audio_port_stop).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_audio_port_stop(void);
/* 仅音频任务设置外放偏好；平台同时检查播放/故障状态，待机和录音不得开启功放。
 * Owner-task route update; the platform gates the amplifier with live playback state. */
void app_audio_port_speaker(bool enabled);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 app_audio_port_capture；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_port_capture in Recording, playback and audio state; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
app_capture_result_t app_audio_port_capture(int16_t *samples);
/* first包含两个单声道块；平台复制后即可复用。所有接口仅audio任务调用。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态：启动/初始化（app_audio_port_play_start）。
 * EN: Recording, playback and audio state: start/initialize (app_audio_port_play_start).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_audio_port_play_start(const int16_t *first, uint8_t volume);
/* 16k录音与48k对照文件按各自时基回放，不能只改变WAV头导致变速。 */
bool app_audio_port_play_start_rate(const int16_t *first, uint8_t volume, uint32_t rate);
/* voice=true只用于voice目录录音：启动前减少12dB数字衰减，模拟输出电平不变；PCM和0..100音量语义不变。 */
bool app_audio_port_play_start_profile(const int16_t *first, uint8_t volume, uint32_t rate, bool voice);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 app_audio_port_play_ready；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_port_play_ready in Recording, playback and audio state; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
app_capture_result_t app_audio_port_play_ready(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 app_audio_port_play_feed；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_port_play_feed in Recording, playback and audio state; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
app_capture_result_t app_audio_port_play_feed(const int16_t *samples, uint8_t volume);
/* Music uses stereo frames; PCM is copied before this call returns. No DMA borrows CCM.
 * 音乐保持独立512帧半区，write可部分接收；drain排空已提交帧，不能替代stop清理错误。 */
#define APP_AUDIO_MUSIC_HALF_FRAMES 512U
bool app_audio_port_music_begin(uint32_t sample_rate);
int app_audio_port_music_write(const int16_t *pcm, unsigned frames, unsigned channels, uint8_t volume);
bool app_audio_port_music_drain(bool *finished);
uint32_t app_audio_port_music_played(void);
/* 音频任务读取硬件周期计数，仅用于耗时差值；不能当墙钟。 / Cycle deltas, not wall time. */
uint32_t app_audio_port_cycles(void);
uint32_t app_audio_port_cycle_hz(void);
uint32_t app_audio_port_music_underruns(void);
#endif
