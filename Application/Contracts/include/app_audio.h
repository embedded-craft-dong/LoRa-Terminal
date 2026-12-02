/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_audio.h
 * ZH: 录音、回放与音频状态。一个音频任务拥有录放音流程；停止先排空再修补WAV长度。
 * EN: Recording, playback and audio state.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_AUDIO_H
#define APP_AUDIO_H
#include <stdbool.h>
#include <stdint.h>
typedef enum
{
    APP_AUDIO_IDLE,
    APP_AUDIO_PREPARING,
    APP_AUDIO_RECORDING,
    APP_AUDIO_SAVING,
    APP_AUDIO_ERROR,
    APP_AUDIO_PLAYING
} app_audio_state_t;
typedef enum
{
    APP_AUDIO_ERROR_NONE,
    APP_AUDIO_ERROR_STORAGE,
    APP_AUDIO_ERROR_DEVICE,
    APP_AUDIO_ERROR_OVERRUN,
    APP_AUDIO_ERROR_LIMIT,
    APP_AUDIO_ERROR_NO_SPEECH,
    APP_AUDIO_ERROR_FORMAT
} app_audio_error_t;
typedef struct
{
    app_audio_state_t state;
    app_audio_error_t error;
    uint32_t recorded_bytes;
    uint16_t level, clip_per_mille;
    bool voice_mode, speech_seen, auto_stopped;
    bool speaker_enabled; /* 用户选择是否外放；空闲/录音仍静音，不表示功放此刻已开启。 / Requested route, not live amplifier state. */
    char path[32];
} app_audio_snapshot_t;
typedef struct
{
    uint32_t sequence, sampled_ms;
    int16_t low[64], high[64];
} app_audio_wave_t;
typedef struct
{
    uint32_t captured_blocks, written_blocks, io_max_ms, gap_max_ms;
    uint16_t queue_used, queue_peak, queue_capacity;
    uint8_t probe; /* 本次录音诊断：0正常，1 ADC数字静音，2 PGA零增益；不持久化。 */
    uint8_t overrun_source; /* 0正常，1 DMA错过半区，2软件队列满，3采集设备错误/停滞。 */
} app_audio_diag_t;
/* 读取最近一轮录音的缓存统计；停止后保留，开始新录音才清零，不访问I2C。 */
bool app_audio_diag_read(app_audio_diag_t *out);
/* Copied envelope for display; never exposes DMA/sample-buffer ownership. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态：读取（app_audio_wave_read）。
 * EN: Recording, playback and audio state: read (app_audio_wave_read).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_audio_wave_read(app_audio_wave_t *out);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态：启动/初始化（app_audio_start）。
 * EN: Recording, playback and audio state: start/initialize (app_audio_start).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_audio_start(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 app_audio_record；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_record in Recording, playback and audio state; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_audio_record(void);
bool app_audio_record_probe(unsigned profile); /* 单次诊断：0正常、1ADC静音、2PGA0、3先存RAM的768ms短录音、4宽I2S槽；拒绝活动会话。 */
/* 诊断5只开启录音通路；6保持正常codec，短录6秒，暂缓UI刷新及传感器I2C轮询。 */
void app_audio_record_ui_ready(void); /* UI完成静态录音提示及LCD DMA后确认，普通采集才可启动。 */
unsigned app_audio_record_quiet(void); /* 已发布的单字节掩码：bit4普通静态录音交互，bit0诊断暂缓UI/触摸，bit1暂缓传感器；诊断7只传感器、8只UI、9叠加仅录音电路。 */
/* 诊断12与9的ADC/静态环境相同，只有音频任务改为DMA通知唤醒，用于分离2ms轮询影响。 */
/* bit2只跳过物理触摸读取（诊断10），bit3只跳过LVGL定时/重绘（诊断11）；其余UI业务继续。 */
/* Local energy endpoint: stops after speech + 1.5s silence, or 5s without speech.
 * This does not recognize words and never uploads automatically. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 app_audio_record_voice；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_record_voice in Recording, playback and audio state; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_audio_record_voice(void);
/* 播放产品PCM16单声道WAV；路径复制，最长31字节。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 app_audio_play；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_play in Recording, playback and audio state; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_audio_play(const char *path);
/* 猫切成人时请求一次SD问候语；只接受空闲音频及本地可用SD。
 * 无排队、无抢占；临时外放，保留用户输出选择及上次录音。 */
bool app_audio_pet_greeting(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 app_audio_volume；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_volume in Recording, playback and audio state; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_audio_volume(uint8_t percent);
/* 默认允许外放；本板没有接通耳机检测，插耳机后由界面手动关闭扬声器。
 * Only queue the route choice under the service lock; the audio task owns the GPIO. */
bool app_audio_set_speaker(bool enabled);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态：请求停止（app_audio_stop）。
 * EN: Recording, playback and audio state: request stop (app_audio_stop).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_audio_stop(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态：读取（app_audio_read）。
 * EN: Recording, playback and audio state: read (app_audio_read).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_audio_read(app_audio_snapshot_t *snapshot);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态：执行任务循环（app_audio_task）。
 * EN: Recording, playback and audio state: run the task loop (app_audio_task).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_audio_task(void *argument);
#endif
