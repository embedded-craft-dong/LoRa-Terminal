/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_audio_service.c
 * ZH: 录音、回放与音频状态。一个音频任务拥有录放音流程；停止先排空再修补WAV长度。
 * EN: Recording, playback and audio state.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
/*1 个采样点 = 2 字节
256 个采样点 = 512 字节*/   //这些没有经过 MP3 等压缩的样本，在这里称为 PCM 数据。
/*录音每秒约15997点；48k对照未改善底噪，恢复原写卡带宽。
每次交给服务层一块，共 256 个采样点。
一块声音约持续256 / 15997 ≈ 16 ms；53块待写环约848ms，另有8块在途批次。*/
#include "app_audio.h"
#include "app_music.h"
#include "app_mp3_decoder.h" /* 录音时借用闲置decoder/PCM空间；两种模式由本任务互斥。 */
#include "app_update.h"
#include "app_usb_storage.h"
#include "audio_insight.h"
#include "app_audio_playback.h"
#include "app_audio_port.h"
#include "app_storage.h"
#include "app_runtime.h"
#include "app_power.h"
#include "app_platform.h"
#include "cmsis_os2.h"
#include <stdio.h>
#include <string.h>
#define AUDIO_SRAM_BLOCKS 8U       //保留原8块SRAM池，WAV和音乐仍只借这一段。
#define AUDIO_RING_BLOCKS (APP_MP3_RECORD_SAMPLES / APP_AUDIO_BLOCK_SAMPLES) /* 53块CCM采集环，独立于在途SRAM批次。 */
#define AUDIO_QUEUE_BLOCKS (AUDIO_SRAM_BLOCKS + APP_MP3_RECORD_SAMPLES / APP_AUDIO_BLOCK_SAMPLES) /* 61块总量；单笔等待余量由53块CCM环决定。 */
#define AUDIO_LIMIT_BYTES (APP_AUDIO_SAMPLE_RATE * 2U * 60U)    //这是大约一分钟的录音数据量限制。每秒采样点数 × 每个采样点的字节数 × 60 秒
#define AUDIO_RAM_PROBE_BLOCKS 48U /* 768ms原始录音先存CCM；保留5块余量，停DMA后才写PCM。 */
typedef char audio_ram_probe_fits[(AUDIO_RAM_PROBE_BLOCKS < AUDIO_RING_BLOCKS) ? 1 : -1];
/*阶段	            正在做什么
IDLE	        没有录音流程
DIRECTORY	    准备录音目录
OPEN	        创建录音文件
HEADER	        写入初始 WAV 文件头
START	        启动硬件采集
RECORD	        正在采集、写入
DRAIN	        停止采集，继续写完缓存
SEEK	        文件位置回到开头
FIX_HEADER	    更新文件头中的长度
SYNC	        同步文件数据
CLOSE	        关闭文件*/
typedef enum
{
    PH_IDLE,
    PH_DIRECTORY,
    PH_OPEN,
    PH_HEADER,
    PH_START,
    PH_RECORD,
    PH_DRAIN,
    PH_SEEK,
    PH_FIX_HEADER,
    PH_SYNC,
    PH_CLOSE
} phase_t;
static osMutexId_t s_lock;
static app_audio_snapshot_t s_public, s_audio;  //工作状态：音频任务自己修改。公开快照：其他任务读取  音频任务做完一部分工作后，再把最新情况复制给外部。
static bool s_start_requested, s_stop_requested, s_play_requested, s_playing;//有人要求开始录音。有人要求停止。有人要求播放 当前正在执行播放流程。
static bool s_music_owned; /* 音乐与录音/WAV共用唯一音频及文件拥有者。 / One audio/file owner across modes. */
static uint8_t s_volume = 65U;  //默认音量 65%
static bool s_speaker_enabled = true; /* 与录放快照分开保存，开始录音清零快照不会丢掉输出选择。 / Survives state resets. */
static volatile uint8_t s_record_quiet_public; /* owner单字节发布，UI/传感器只读；不能因暂时抢不到锁就误恢复刷新。 */
static bool s_quiet_session, s_quiet_ui_ready, s_quiet_ui_requested; /* 普通录音等待UI静态提示完成；诊断模式不改变原测试条件。 */
static uint8_t s_probe_requested; /* 与开始请求一起在锁内发布，下一次普通录音显式清零。 */
static bool s_voice_requested;  //本次请求是否使用语音自动停止模式。
static AudioInsight s_insight;
static app_audio_wave_t s_wave;
static char s_play_path[32];
static bool s_pet_cue; /* 从接受到WAV关闭均占用；临时外放不改用户选择。 */
static uint32_t s_pet_generation; /* 防止排队期间换卡后误播另一张卡的同名文件。 */
/* 下列状态均归audio任务拥有，外部通过命令和快照访问。 */
static phase_t s_phase;     //当前录音阶段
static bool s_pending, s_file_open, s_capturing;    //是否还有一笔存储请求等待回复。录音文件是否打开。是否正在采集。
static uint32_t s_generation, s_sequence, s_capture_ms;//录音文件版本号。录音文件中的数据块序号。录音文件中的数据块时间戳。
static unsigned s_head, s_count, s_staged_blocks; /* CCM待写环及SRAM在途批次分开计数，回包前不得复用批次。 */
static union {
    uint32_t alignment; /* 保证整个4096B暂存区四字节对齐，可直接交给SDIO DMA。 */
    int16_t samples[AUDIO_SRAM_BLOCKS][APP_AUDIO_BLOCK_SAMPLES];
} s_blocks;
int16_t *app_audio_shared_blocks(void) { return &s_blocks.samples[0][0]; } /* 单audio任务、模式互斥时借用。 / Audio-only mode-exclusive loan. */
static int16_t s_capture[APP_AUDIO_BLOCK_SAMPLES];//第二份是这一次采集的临时接收区。
static app_audio_diag_t s_record_diag, s_record_diag_public; /* owner写工作统计，锁内发布供console读取。 */
static uint32_t s_record_io_at; /* 从邮箱接受到取得回复的时间，包含排队和真实写卡。 */
static int16_t *record_block(unsigned index)
{
    return app_mp3_decoder_record_buffer() + index * APP_AUDIO_BLOCK_SAMPLES; /* 采集只写CCM，绝不覆盖在途SRAM。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 app_audio_wave_feed；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_wave_feed in Recording, playback and audio state; see calls and return branches for its data flow.
 * 参数 / Parameters: const int16_t *pcm, unsigned samples
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memset, app_platform_time_ms, osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
/*pcm：样本数组的地址。
samples：数组里有多少个样本。
const：这个函数不通过该指针修改输入样本。*/
void app_audio_wave_feed(const int16_t *pcm, unsigned samples)//为界面生成波形数据
{
    unsigned i, j;
    app_audio_wave_t wave;
    if (!s_lock || !pcm || samples < 64U)
        return;
    memset(&wave, 0, sizeof(wave));     //把本地波形结构清零。
    for (i = 0; i < 64; ++i)
    {   //把输入声音分成 64 个小区间。
        unsigned start = i * samples / 64, end = (i + 1) * samples / 64;
        wave.low[i] = wave.high[i] = pcm[start];
        for (j = start + 1; j < end; ++j)
        {   //最终得到每个区间的最低和最高幅度
            if (pcm[j] < wave.low[i])
                wave.low[i] = pcm[j];
            if (pcm[j] > wave.high[i])
                wave.high[i] = pcm[j];
        }   //界面可以据此画出这个区间的波形高度。
    }
    wave.sampled_ms = app_platform_time_ms();   //记录采样时间。
    osMutexAcquire(s_lock, osWaitForever);  //加锁之后：    
    wave.sequence = s_wave.sequence + 1;    //增加更新编号，发布新波形，再解锁。
    s_wave = wave;
    osMutexRelease(s_lock);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态：读取（app_audio_wave_read）。
 * EN: Recording, playback and audio state: read (app_audio_wave_read).
 * 参数 / Parameters: app_audio_wave_t *out
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_audio_wave_read(app_audio_wave_t *out) //取得锁，把整份波形复制出去。
{
    if (!out || !s_lock || osMutexAcquire(s_lock, 0) != osOK)   //这里获取锁的等待时间为零，表示：现在拿不到锁就返回失败，不让绘图调用者一直等。
        return false;
    *out = s_wave;
    osMutexRelease(s_lock);
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 publish；具体数据流见下面的调用和返回分支。
 * EN: Helper publish in Recording, playback and audio state; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
static void publish(void)       //发布状态与初始化  加锁，把内部工作状态复制到公开快照，再解锁。
{
    osMutexAcquire(s_lock, osWaitForever);
    s_public = s_audio;
    s_quiet_ui_requested=s_quiet_session && s_phase==PH_START && s_audio.state==APP_AUDIO_PREPARING; /* owner发布，UI不直接读工作阶段。 */
    s_public.speaker_enabled = s_speaker_enabled; /* 在同一锁内保留最新界面请求，不能让旧工作快照覆盖它。 / Publish the latest choice. */
    s_record_diag.queue_used = (uint16_t)(s_count + s_staged_blocks);
    s_record_diag.queue_capacity = AUDIO_QUEUE_BLOCKS;
    s_record_diag_public = s_record_diag; /* 所有字段同锁复制，读者不会拼接两轮采样。 */
    if (s_quiet_ui_requested || (s_quiet_session && s_public.state==APP_AUDIO_RECORDING))
        s_record_quiet_public=18U;
    else if (s_public.state==APP_AUDIO_RECORDING) {
        unsigned p=s_record_diag.probe;
        s_record_quiet_public=(uint8_t)((p==6U || p==9U || p==12U || p==13U || p==14U)?3U:p==7U?2U:p==8U?1U:p==10U?4U:p==11U?8U:0U);
    } else s_record_quiet_public=0U; /* 保存、停止、播放、失败都恢复普通UI与传感器。 */
    osMutexRelease(s_lock);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态：启动/初始化（app_audio_start）。
 * EN: Recording, playback and audio state: start/initialize (app_audio_start).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexNew
 */
/*设置锁名称和优先级继承属性。
拒绝重复初始化。
创建锁。
返回是否创建成功。*/
bool app_audio_start(void)      //
{
    const osMutexAttr_t attr = {.name = "audio_state", .attr_bits = osMutexPrioInherit};
    if (s_lock)
        return false;
    s_lock = osMutexNew(&attr);
    s_public.speaker_enabled = s_speaker_enabled; /* 首次读取即可显示默认选择；此处尚未操作硬件。 / Initial view only. */
    s_record_diag_public.queue_capacity = AUDIO_QUEUE_BLOCKS;
    return s_lock != NULL && app_music_start();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 record；具体数据流见下面的调用和返回分支。
 * EN: Helper record in Recording, playback and audio state; see calls and return branches for its data flow.
 * 参数 / Parameters: bool voice_mode
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_update_busy, osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
static bool record(bool voice_mode, unsigned profile) //请求录音：先接受命令，不立刻操作硬件
{
    bool accepted = false;      //默认不接受。
    if (profile > 14U || app_update_busy() || app_music_busy() || !s_lock || osMutexAcquire(s_lock, 0U) != osOK)//更新业务忙、尚未初始化、现在拿不到锁，都拒绝。
        return false;
    /*允许新请求的条件是：
    - 没有已经排着的录音请求。
    - 没有已经排着的播放请求。
    - 对外状态为空闲或错误。*/  //允许错误状态再次发起请求，意味着一次失败不会永久阻止后续重试。
    if (!s_start_requested && !s_play_requested &&
        (s_public.state == APP_AUDIO_IDLE || s_public.state == APP_AUDIO_ERROR))
    {   //音频任务可能还没来得及运行，但现在就向外宣布“正在准备”，防止其他模块仍把它当成空闲。
        s_public.state = APP_AUDIO_PREPARING; /* Busy from acceptance, before worker scheduling. */
        s_start_requested = true;       //发布开始录音命令。
        s_quiet_session = profile == 0U;
        s_quiet_ui_requested = false;
        s_quiet_ui_ready = false; /* 每次请求重新握手，不能继承上一段的UI确认。 */
        s_probe_requested = (uint8_t)profile;
        s_voice_requested = voice_mode; //保存录音模式。
        s_stop_requested = false;       //清掉上次遗留的停止要求。
        accepted = true;                //标记请求被接受。
    }
    osMutexRelease(s_lock); //最后解锁、返回。
    return accepted;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 app_audio_record；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_record in Recording, playback and audio state; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: record
 */
bool app_audio_record(void) //两个公开入口只是参数不同：普通录音给false   语音录音给true 这个是普通录音。
{
    return record(false, 0U);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 app_audio_record_voice；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_record_voice in Recording, playback and audio state; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: record
 */
bool app_audio_record_probe(unsigned profile) { return record(false, profile); }
bool app_audio_record_voice(void)//两个公开入口只是参数不同：普通录音给false   语音录音给true 这个是语音录音
{
    return record(true, 0U);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 app_audio_play；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_play in Recording, playback and audio state; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *path
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_update_busy, app_storage_path_valid, osMutexAcquire, memcpy, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_audio_play(const char *path)//请求播放
{
    bool accepted = false;      //先拒绝空地址和更新忙碌。
    unsigned n = 0U;
    if (!path || app_update_busy() || app_music_busy())
        return false;
    while (n < sizeof(s_play_path) && path[n])  //逐字节数路径长度，但最多数到缓冲区容量。C 字符串以一个值为零的字节结束：
        ++n;
    // 接着拒绝： 空字符串 长度装不下 不符合存储路径规则  未初始化 当前拿不到锁
    if (!n || n >= sizeof(s_play_path) || !app_storage_path_valid(path) || !s_lock ||
        osMutexAcquire(s_lock, 0U) != osOK)
        return false;
    //接受条件与录音相似，要求没有其他待执行音频请求，且状态允许开始。
    if (!s_start_requested && !s_play_requested &&
        (s_public.state == APP_AUDIO_IDLE || s_public.state == APP_AUDIO_ERROR))
    {
        memcpy(s_play_path, path, n + 1U);  //复制路径内容，以及最后的 \0。因为调用者的临时字符串可能随后被修改或失效。服务必须拥有自己的副本。
        s_public.state = APP_AUDIO_PREPARING;       //随后设置准备状态和播放请求标志。
        s_play_requested = true;
        s_stop_requested = false;
        accepted = true;
    }
    osMutexRelease(s_lock);
    return accepted;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 app_audio_volume；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_volume in Recording, playback and audio state; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t percent
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
void app_audio_volume(uint8_t percent)  //音量
{
    app_music_volume(percent);
    if (!s_lock)
        return;
    osMutexAcquire(s_lock, osWaitForever);
    s_volume = percent > 100U ? 100U : percent;     //就是把音量限制在不超过 100%。
    osMutexRelease(s_lock);
}
static bool pet_media_ready(app_storage_snapshot_t *storage)
{
    app_power_snapshot_t power;
    app_runtime_storage_read(storage);
    return storage->state == APP_STORAGE_READY && !app_usb_storage_busy() &&
        !app_update_busy() && !app_music_busy() &&
        (!app_power_read(&power) || power.mode == APP_POWER_ACTIVE);
}

bool app_audio_pet_greeting(void)
{
    app_storage_snapshot_t storage;
    bool accepted = false;
    if (!pet_media_ready(&storage) || !s_lock || osMutexAcquire(s_lock, 0U) != osOK)
        return false; /* UI不等待文件或外设，也不排入以后自动播放的队列。 */
    if ((s_public.state == APP_AUDIO_IDLE || s_public.state == APP_AUDIO_ERROR) &&
        s_phase == PH_IDLE && !s_pending && !s_playing &&
        !s_start_requested && !s_play_requested && !s_pet_cue)
    {
        strcpy(s_play_path, "pet/greeting.wav"); /* 固定短路径，复用原有WAV请求空间。 */
        s_pet_generation = storage.generation;
        s_pet_cue = s_play_requested = true;
        s_stop_requested = false;
        s_public.state = APP_AUDIO_PREPARING; /* 立即占用，连点不能堆叠语音。 */
        accepted = true;
    }
    osMutexRelease(s_lock);
    return accepted;
}

bool app_audio_set_speaker(bool enabled)
{
    if (!s_lock || osMutexAcquire(s_lock, 0U) != osOK) /* UI/console不等待音频锁，未接受的切换返回false。 / Nonblocking request. */
        return false;
    s_speaker_enabled = enabled; /* 只有音频任务稍后使用此选择，调用者不写GPIO。 / Queue the desired route. */
    s_public.speaker_enabled = enabled; /* 快照表示已接受的选择，不冒充实际功放读回。 / Requested, not measured. */
    osMutexRelease(s_lock); /* 仅保护两个布尔量，不在持锁期间执行外设操作。 / Release before hardware work. */
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态：请求停止（app_audio_stop）。
 * EN: Recording, playback and audio state: request stop (app_audio_stop).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
void app_audio_stop(void)   //请求停止   请求停止，不等于录音文件已经保存完毕。
{
    app_music_stop();
    if (!s_lock)
        return;
    osMutexAcquire(s_lock, osWaitForever);      //加锁
    s_stop_requested = true;                    //设置停止标志
    osMutexRelease(s_lock);                     //解锁
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态：读取（app_audio_read）。
 * EN: Recording, playback and audio state: read (app_audio_read).
 * 参数 / Parameters: app_audio_snapshot_t *snapshot
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_audio_read(app_audio_snapshot_t *snapshot) //读取
{   //复制公开快照，拿不到锁时立即失败。
    if (!snapshot || !s_lock || osMutexAcquire(s_lock, 0U) != osOK)
        return false;
    *snapshot = s_public;       //复制公开快照
    osMutexRelease(s_lock);
    /* 接受音乐命令即阻止电源把音频判为空闲；关闭回包前也保持忙。 / Include queued/closing music. */
    if (app_music_busy() && (snapshot->state == APP_AUDIO_IDLE || snapshot->state == APP_AUDIO_ERROR))
        snapshot->state = APP_AUDIO_PREPARING;
    return true;
}
bool app_audio_diag_read(app_audio_diag_t *out)
{
    if (!out || !s_lock || osMutexAcquire(s_lock, 0U) != osOK) return false;
    *out = s_record_diag_public; /* 只读缓存，播放中查询也不触碰codec或SD。 */
    osMutexRelease(s_lock);
    return true;
}
unsigned app_audio_record_quiet(void)
{
    return s_record_quiet_public; /* Cortex-M4单字节读写原子；即使状态锁忙，也保留owner最近发布的模式。 */
}
void app_audio_record_ui_ready(void)
{
    if (!s_lock || osMutexAcquire(s_lock,0U)!=osOK) return;
    if (s_quiet_ui_requested && s_public.state==APP_AUDIO_PREPARING)
        s_quiet_ui_ready=true; /* UI只在静态提示已完成最后一次LCD DMA后确认。 */
    osMutexRelease(s_lock);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态：请求停止（stop_capture）。
 * EN: Recording, playback and audio state: request stop (stop_capture).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_audio_port_stop
 */
static void stop_capture(void)//停止采集
{   /*只有确实在采集时才调用底层停止。
    它只负责停止继续产生声音数据，不负责把文件保存收尾。*/
    if (s_capturing)
    {
        app_audio_port_stop();
        s_capturing = false;
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 finish；具体数据流见下面的调用和返回分支。
 * EN: Helper finish in Recording, playback and audio state; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: stop_capture
 */
static void finish(void)
{
    stop_capture();
    s_phase = PH_IDLE;  //确保不再采集，把内部阶段设为空闲，然后根据有无错误决定对外状态。
    s_audio.state = s_audio.error == APP_AUDIO_ERROR_NONE ? APP_AUDIO_IDLE : APP_AUDIO_ERROR;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 fail_storage；具体数据流见下面的调用和返回分支。
 * EN: Helper fail_storage in Recording, playback and audio state; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: stop_capture, finish
 */
static void fail_storage(void)  //存储失败
{
    stop_capture(); //停止采集，记录存储错误，放弃还没写出的缓存。为什么这里不继续排空？因为存储已经失败，继续尝试正常写入不再是可靠路径。
    s_audio.error = APP_AUDIO_ERROR_STORAGE;
    s_count = 0U;
    s_staged_blocks = 0U; /* 此路径只在取得失败回包后或尚未借出缓冲时进入。 */
    s_phase = s_file_open ? PH_CLOSE : PH_IDLE; //文件开着，就进入关闭阶段；没开，就不必关闭。
    if (!s_file_open)   //没有文件需要收尾，可以直接结束。
        finish();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 le32；具体数据流见下面的调用和返回分支。
 * EN: Helper le32 in Recording, playback and audio state; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t *dst, uint32_t value
 * 返回类型 / Return type: void
 */
/*数值：0x12345678
写入顺序：
dst[0] = 0x78
dst[1] = 0x56
dst[2] = 0x34
dst[3] = 0x12*/
static void le32(uint8_t *dst, uint32_t value)//小端写入
{
    unsigned i;
    for (i = 0U; i < 4U; ++i)
        dst[i] = (uint8_t)(value >> (8U * i));
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 wav_header；具体数据流见下面的调用和返回分支。
 * EN: Helper wav_header in Recording, playback and audio state; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t *dst
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memset, memcpy, le32
 */
/*偏移	写入内容	                含义
0	    RIFF	                 文件容器标识
4	    36 + 声音字节数	R         IFF 长度字段
8	    WAVEfmt	                 WAV 标识和格式块标识
16	    16	PCM                  格式块长度
20	    1	PCM                  格式
22	    1	                     单声道
24	    15997	                 采样率
28	    15997 × 2	             每秒字节数
32	    2	                     一个单声道采样帧占 2 字节
34	    16	                     每个样本 16 位
36      JUNK                     对齐填充块标识
40      460                      填充字节数，44..503为零
504     data                     音频数据块标识
508     已录声音字节数           数据块长度，PCM从512开始 */
static void wav_header(uint8_t *dst)    //文件头生成函数
{   //为什么有的字段只写一个字节？对应字段实际上有两个字节，但之前整体清零了
    //这个函数会用两次：开始时，声音长度暂时为零。结束时，使用实际写入的声音长度重写。
    memset(dst, 0, 512U); /* 合法JUNK块把PCM起点对齐一个扇区，批写不再跨首尾碎片。 */
    memcpy(dst, "RIFF", 4U);
    le32(dst + 4U, 504U + s_audio.recorded_bytes);
    memcpy(dst + 8U, "WAVEfmt ", 8U);
    le32(dst + 16U, 16U);
    dst[20] = 1U;
    dst[22] = 1U;
    le32(dst + 24U, APP_AUDIO_SAMPLE_RATE);
    le32(dst + 28U, APP_AUDIO_SAMPLE_RATE * 2U);
    dst[32] = 2U;
    dst[34] = 16U;
    memcpy(dst + 36U, "JUNK", 4U);
    le32(dst + 40U, 460U); /* 44..503为填充，data头占504..511，文件仍是标准RIFF WAV。 */
    memcpy(dst + 504U, "data", 4U);
    le32(dst + 508U, s_audio.recorded_bytes);
}
/* 8块在途SRAM加53块借用CCM；16k下CCM等待余量约848ms；超出缓冲时停止并排空，不静默丢样本。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 capture；具体数据流见下面的调用和返回分支。
 * EN: Helper capture in Recording, playback and audio state; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_audio_port_capture, app_platform_time_ms, stop_capture, memcpy, app_audio_wave_feed, Insight_Feed, Insight_End
 */
static void capture(void)//采集一块声音
{
    app_capture_result_t result;
    if (!s_capturing)   //先判断是否正在采集：
        return;
    result = app_audio_port_capture(s_capture);     //然后向平台要一块数据：
    {
        uint32_t gap = app_platform_time_ms() - s_capture_ms;
        if (gap > s_record_diag.gap_max_ms) s_record_diag.gap_max_ms = gap;
    }
    /*结果可能是：- 暂时没有完整块。- 得到完整块。- 数据已经丢失。- 设备错误。暂时没有*/
    if (result == APP_CAPTURE_EMPTY)
    {   //暂时没有数据，不立刻报错
        /*音频任务推进得比“一块声音产生”的速度更快，暂时没数据很正常。
        但超过 250 ms 一直没取得新块，就按错误处理。*/
        if ((uint32_t)(app_platform_time_ms() - s_capture_ms) <= 250U)
            return;
        result = APP_CAPTURE_ERROR;
    }
    //CCM53块采集环满时不能覆盖旧PCM；在途最多8块SRAM仍受storage借用保护。
    if (result != APP_CAPTURE_BLOCK || s_count == AUDIO_RING_BLOCKS)
    {  //  先区分DMA丢块和软件队列满，再停止继续采集；两者处理方法不同。
        if (!s_record_diag.overrun_source) /* 首个原因保留到下一轮录音，排空不能覆盖它。 */
            s_record_diag.overrun_source = result == APP_CAPTURE_ERROR ? 3U :
                result == APP_CAPTURE_LOST ? 1U : 2U;
        s_audio.error =     //区分设备错误与数据丢失/缓存跟不上。
            result == APP_CAPTURE_ERROR ? APP_AUDIO_ERROR_DEVICE : APP_AUDIO_ERROR_OVERRUN;
        stop_capture();     //停止产生新数据，但继续保存已有缓存。 不能悄悄丢掉样本，却还对外声称录音完全正常。
        s_phase = PH_DRAIN;
        s_audio.state = APP_AUDIO_SAVING;
        return;
    }
    s_capture_ms = app_platform_time_ms();//刷新最后成功采集时间。
    memcpy(record_block((s_head + s_count) % AUDIO_RING_BLOCKS), s_capture, sizeof(s_capture));//采集环只在CCM绕回。
    /*最早数据在位置 6   已有 3 块：6、7、0   下一块位置：(6 + 3) % 8 = 1*/
    ++s_count;
    ++s_record_diag.captured_blocks;
    if (s_count + s_staged_blocks > s_record_diag.queue_peak)
        s_record_diag.queue_peak = (uint16_t)(s_count + s_staged_blocks);
    app_audio_wave_feed(s_capture, APP_AUDIO_BLOCK_SAMPLES);      
    Insight_Feed(&s_insight, s_capture, APP_AUDIO_BLOCK_SAMPLES, APP_AUDIO_SAMPLE_RATE);
    s_audio.level = s_insight.level;
    s_audio.clip_per_mille = s_insight.clip_per_mille;
    s_audio.speech_seen = s_insight.speech_seen != 0U;
    //语音模式自动停止
    if (s_audio.voice_mode &&   //两类情况触发自动停止：本地算法认为讲话结束。已经采了约五秒，仍没有检测到符合条件的声音活动。
        (Insight_End(&s_insight, APP_AUDIO_SAMPLE_RATE) ||
         (!s_insight.speech_seen && s_insight.samples >= APP_AUDIO_SAMPLE_RATE * 5U)))
    {
        s_audio.auto_stopped = true;//自动停止后标记
        if (!s_insight.speech_seen)
            s_audio.error = APP_AUDIO_ERROR_NO_SPEECH;
        stop_capture();
        s_phase = PH_DRAIN;
        s_audio.state = APP_AUDIO_SAVING;
    }
    //若一直没检测到声音，再记录“没有语音”的错误，然后进入保存收尾。达到门槛就停止采集，进入排空阶段。
    if (((s_record_diag.probe == 3U || s_record_diag.probe == 13U || s_record_diag.probe == 14U) && s_record_diag.captured_blocks >= AUDIO_RAM_PROBE_BLOCKS) ||
        (s_record_diag.probe >= 6U && s_record_diag.captured_blocks >= 375U) ||
        s_audio.recorded_bytes + (s_count + s_staged_blocks) * sizeof(s_capture) >= AUDIO_LIMIT_BYTES)
    {
        stop_capture();
        s_phase = PH_DRAIN;
        s_audio.state = APP_AUDIO_SAVING;
    }
}
/* 可由主机测试单步推进；实际仅audio任务调用。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态：推进一个状态机步骤（app_audio_service_step）。
 * EN: Recording, playback and audio state: advance one state-machine step (app_audio_service_step).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osMutexAcquire, memcpy, osMutexRelease, app_runtime_storage_read, app_audio_playback_begin, app_audio_playback_step, publish, memset, Insight_Reset, fail_storage ...
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 * 异步 / Async: 入队成功不是磁盘成功；后续取回复才知道结果。 / Enqueue success is not disk completion; consume the reply.
 */
static void legacy_step(void)//把命令取到本地；音乐不会嵌套进入此报文工作区。
{
    bool start, stop, play, voice, quiet_session, quiet_ready;
    uint8_t volume, probe;
    char path[32];
    app_file_reply_t reply;
    app_file_request_t request;
    osMutexAcquire(s_lock, osWaitForever);
    start = s_start_requested;
    voice = s_voice_requested;
    probe = s_probe_requested;
    stop = s_stop_requested;
    s_start_requested = false;
    play = s_play_requested;
    s_play_requested = false;
    volume = s_volume;
    quiet_session=s_quiet_session; quiet_ready=s_quiet_ui_ready; /* 与UI写确认使用同一互斥锁。 */
    memcpy(path, s_play_path, sizeof(path));
    osMutexRelease(s_lock);
    //如果是播放，就交给播放子流程
    if (play && s_phase == PH_IDLE && !s_playing)
    {   //满足条件，就读取存储代次，启动播放流程。
        app_storage_snapshot_t storage;
        app_runtime_storage_read(&storage);
        app_audio_playback_begin(path, storage.generation);
        s_playing = true;
    }
    if (s_playing)  //推进播放，更新公开状态，然后直接返回
    {
        if (s_pet_cue)
        {
            app_audio_snapshot_t cue;
            bool done = app_audio_playback_step(stop, volume, &cue);
            s_audio.state = cue.state;
            s_audio.error = cue.error; /* 错误仍可诊断，但不覆盖上次录音路径及字节数。 */
            if (done)
            {
                osMutexAcquire(s_lock, osWaitForever);
                s_pet_cue = false;
                s_playing = false;
                osMutexRelease(s_lock); /* 下一轮owner恢复最新的用户输出选择。 */
            }
        }
        else if (app_audio_playback_step(stop, volume, &s_audio))
            s_playing = false;
        publish();
        return;
    }
    if (start && s_phase == PH_IDLE)
    {   //开始一轮录音
        app_storage_snapshot_t storage;
        app_runtime_storage_read(&storage);
        memset(&s_audio, 0, sizeof(s_audio));       //清理上次录音数据
        s_audio.state = APP_AUDIO_PREPARING;
        s_capture_ms = app_platform_time_ms(); /* 也作为UI未就绪的有界启动等待起点，真正采集后重置。 */
        s_audio.voice_mode = voice;
        Insight_Reset(&s_insight);
        s_count = s_head = s_staged_blocks = 0U;
        memset(&s_record_diag, 0, sizeof(s_record_diag)); /* 新录音开始才清诊断；切到音乐不会抹掉上轮故障。 */
        s_record_diag.probe = probe; /* 固定本会话的模式，文件准备跨多轮时不会丢失。 */
        s_pending = s_file_open = false;
        s_generation = storage.generation;      //再设置准备状态、保存语音模式、重置分析器、清空缓存计数和文件状态。
        s_phase = PH_DIRECTORY;
        if (storage.state != APP_STORAGE_READY)
            fail_storage();
    }
    capture();      //先收声音，再处理文件回复
    if (stop && s_capturing)    //如果收到停止命令，就停止采集，进入排空
    {
        stop_capture();
        s_phase = PH_DRAIN;
        s_audio.state = APP_AUDIO_SAVING;
    }
    if (s_pending)  //等待上一笔存储请求的回复
    {
        if (!app_storage_take(APP_STORAGE_AUDIO, &reply))
        {   //回复还没来，就更新状态并返回，下一轮继续
            publish();
            return;
        }
        ///拿到回复后：表示这笔请求不再等待。
        s_pending = false;  
        {
            uint32_t waited = app_platform_time_ms() - s_record_io_at;
            if (waited > s_record_diag.io_max_ms) s_record_diag.io_max_ms = waited;
        }
        /*特殊情况
        - 关闭文件的回复：无论成功失败，都结束当前关闭流程；失败则记录错误。
        - 创建文件时发现同名文件存在：保留创建阶段，下一轮换编号。
        - 创建目录时目录已经存在：这是可接受的，继续创建文件。
        - 其他存储错误：进入失败收尾。*/
        if (s_phase == PH_CLOSE)
        {
            s_file_open = false;
            if (reply.status != APP_FILE_OK)
                s_audio.error = APP_AUDIO_ERROR_STORAGE;
            finish();
        }
        else if (s_phase == PH_OPEN && reply.status == APP_FILE_EXISTS)
        {
            /* 下一轮使用新编号。CREATE_NEW保证不覆盖已有录音。 */
        }
        else if (s_phase == PH_DIRECTORY && reply.status == APP_FILE_EXISTS)
        {
            s_phase = PH_OPEN;
        }
        else if (reply.status != APP_FILE_OK)
            fail_storage();
        /*正常回复如何推动阶段？
        刚完成的操作	         接下来
        创建目录	            创建文件
        创建文件	            写初始头
        写初始头	            启动采集
        写声音块	            更新字节数，移除队首块
        回到文件开头	        修补头
        修补头	                同步
        同步	                关闭*/
        else
        {
            switch (s_phase)
            {
            case PH_DIRECTORY:
                s_phase = PH_OPEN;
                break;
            case PH_OPEN:
                s_file_open = true;
                s_phase = PH_HEADER;
                break;
            case PH_HEADER:
                s_phase = PH_START;
                break;
            case PH_RECORD:
            case PH_DRAIN:  /* 取得完整批次回包后才归还SRAM；短写即失败，不静默丢掉后半批。 */
                if (!s_staged_blocks || reply.size_bytes != s_staged_blocks * sizeof(s_capture)) {
                    fail_storage();
                    break;
                }
                s_audio.recorded_bytes += reply.size_bytes;
                s_record_diag.written_blocks += reply.size_bytes / sizeof(s_capture);
                s_staged_blocks = 0U;
                break;
            case PH_SEEK:
                s_phase = PH_FIX_HEADER;
                break;
            case PH_FIX_HEADER:
                s_phase = PH_SYNC;
                break;
            case PH_SYNC:
                s_phase = PH_CLOSE;
                break;
            default:
                break;
            }
        }
    }
    if (stop && (s_phase == PH_DIRECTORY || s_phase == PH_OPEN) && !s_file_open)
        finish();
    if (s_phase == PH_START)//进入启动采集阶段
    {   /*分三种情况：
        - 已经收到停止请求：不再启动硬件，直接收尾。
        - 启动硬件失败：记录设备错误，进入收尾。
        - 启动成功：设置采集时间、采集标志和正在录音状态。*/
        if (stop)
        {
            s_phase = PH_DRAIN;
            s_audio.state = APP_AUDIO_SAVING;
        }
        else if (quiet_session && !quiet_ready)
        {
            if ((uint32_t)(app_platform_time_ms()-s_capture_ms)>2000U) {
                s_audio.error=APP_AUDIO_ERROR_DEVICE; /* UI失效时不带着持续显示干扰开录，也不无限等待。 */
                s_phase=PH_DRAIN; s_audio.state=APP_AUDIO_SAVING;
            }
            publish();
            return; /* 后续轮次仍能接收停止；准备好的空WAV按原收尾路径关闭。 */
        }
        else if (!app_audio_port_record_start_probe(s_record_diag.probe))
        {
            s_record_diag.overrun_source = 3U; /* 设备启动失败和后续采集故障使用同一诊断分类。 */
            s_audio.error = APP_AUDIO_ERROR_DEVICE;
            s_phase = PH_DRAIN;
            s_audio.state = APP_AUDIO_SAVING;
        }
        else
        {
            s_capture_ms = app_platform_time_ms();
            s_capturing = true;
            s_phase = PH_RECORD;
            s_audio.state = APP_AUDIO_RECORDING;
        }
    }
    //排空结束后回到文件开头
    if (s_phase == PH_DRAIN && !s_count && !s_staged_blocks)
        s_phase = PH_SEEK;
    //根据阶段生成下一笔文件请求
    memset(&request, 0, sizeof(request));
    request.generation = s_generation;
    /*随后按阶段决定操作：
    - 准备目录：创建 voice。
    - 创建文件：生成录音编号，使用只创建新文件的操作。
    - 写头或修补头：写入含JUNK的512字节WAV头。
    - 录音：凑满8块后一次借出4096字节SRAM；排空允许不足8块的尾批。
    - 回到开头：文件偏移设为 0。
    - 同步：提交同步操作。
    - 关闭：提交关闭操作。*/
    switch (s_phase)
    {
    case PH_DIRECTORY:
        request.operation = APP_FILE_MKDIR;
        strcpy(request.path, "voice");
        break;
    case PH_OPEN:
        if (++s_sequence > 9999U)   //编号超过 9999 就报告限制错误。
        {
            s_audio.error = APP_AUDIO_ERROR_LIMIT;
            finish();
            publish();
            return;
        }
        (void)snprintf(s_audio.path, sizeof(s_audio.path), "voice/REC%04lu.wav",
                       (unsigned long)s_sequence);
        strcpy(request.path, s_audio.path);
        request.operation = APP_FILE_CREATE_NEW;
        break;
    case PH_HEADER:
    case PH_FIX_HEADER:
        request.operation = APP_FILE_WRITE;
        request.size_bytes = 512U;
        wav_header(request.data);
        break;
    case PH_RECORD:
    case PH_DRAIN:
        if (s_phase == PH_RECORD && (s_record_diag.probe == 3U || s_record_diag.probe == 13U || s_record_diag.probe == 14U))
        {
            publish(); /* 诊断3/13/14禁止采集时提交PCM写卡；停止/错误后仍走正常排空和WAV修头。 */
            return;
        }
        if (!s_staged_blocks && (!s_count || (s_phase == PH_RECORD && s_count < AUDIO_SRAM_BLOCKS)))
        {
            publish();
            return;
        }
        if (!s_staged_blocks) {
            unsigned i, batch = s_count > AUDIO_SRAM_BLOCKS ? AUDIO_SRAM_BLOCKS : s_count;
            for (i = 0U; i < batch; ++i)
                memcpy(s_blocks.samples[i], record_block((s_head + i) % AUDIO_RING_BLOCKS), sizeof(s_capture));
            s_head = (s_head + batch) % AUDIO_RING_BLOCKS;
            s_count -= batch; /* CCM槽已复制到稳定SRAM，可继续接收新采样。 */
            s_staged_blocks = batch; /* 即使submit暂时拒绝也保留原批次，下轮只重试提交。 */
        }
        request.operation = APP_FILE_WRITE_BULK;
        request.size_bytes = (uint16_t)(s_staged_blocks * sizeof(s_capture));
        request.write_buffer = (const uint8_t *)&s_blocks.samples[0][0]; /* take之前该地址和内容保持不变。 */
        break;
    case PH_SEEK:
        request.operation = APP_FILE_SEEK;
        request.offset_bytes = 0U;
        break;
    case PH_SYNC:
        request.operation = APP_FILE_SYNC;
        break;
    case PH_CLOSE:
        request.operation = APP_FILE_CLOSE;
        break;
    default:
        publish();
        return;
    }
    //提交成功才标记为等待回复。提交失败时，没有把它当作已经完成，后续步骤还能继续尝试。
    s_pending = app_storage_submit(APP_STORAGE_AUDIO, &request);
    if (s_pending) s_record_io_at = app_platform_time_ms(); /* 仅成功提交才开始测等待；失败下轮重试。 */
    publish();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态：执行任务循环（app_audio_task）。
 * EN: Recording, playback and audio state: run the task loop (app_audio_task).
 * 参数 / Parameters: void *argument
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_power_read, app_audio_stop, app_audio_service_step, app_audio_port_stop, app_power_ack, app_runtime_progress, osDelay
 */
/*如果电源服务要求离开 ACTIVE：
1. 提交停止要求。
2. 继续推进音频收尾。
3. 等到录音空闲、播放结束、没有存储回复待处理。
4. 停止底层音频。
5. 提交本轮电源确认。
6. 进入停驻状态，仍报告任务进度。
所以音频任务不是收到休眠通知就立即退出，而是：
先把该保存的内容处理完，再说“我准备好了”*/
/* 轻量分发器避免同时堆叠两份文件报文；两条模式路径复用同一任务栈。
 * Dispatch without nesting music and legacy file-message workspaces. */
void app_audio_service_step(void)
{
    bool other_busy, speaker_enabled, cue_waiting;
    app_music_snapshot_t music;
    app_storage_snapshot_t storage;
    osMutexAcquire(s_lock, osWaitForever);
    cue_waiting = s_pet_cue && s_play_requested;
    osMutexRelease(s_lock);
    if (cue_waiting && (!pet_media_ready(&storage) || storage.generation != s_pet_generation))
    {
        osMutexAcquire(s_lock, osWaitForever);
        s_pet_cue = s_play_requested = false; /* 排队后出现音乐/USB/换卡，直接放弃问候语。 */
        s_public = s_audio;
        s_public.speaker_enabled = s_speaker_enabled;
        osMutexRelease(s_lock);
    }
    osMutexAcquire(s_lock, osWaitForever);
    other_busy = s_start_requested || s_play_requested || s_phase != PH_IDLE || s_playing || s_pending;
    speaker_enabled = s_pet_cue || s_speaker_enabled; /* 问候语只临时外放；一并复制输出选择，音乐和WAV共用此音频owner。 / Snapshot the route. */
    osMutexRelease(s_lock);
    app_audio_port_speaker(speaker_enabled); /* 已解锁；平台在停止/录音/故障时保持功放关闭。 / Apply only through the owner. */
    if (app_music_service_step(other_busy))
    {
        s_music_owned = true;
        s_audio.state = APP_AUDIO_PREPARING;
        s_audio.error = APP_AUDIO_ERROR_NONE;
        if (app_music_read(&music) && music.state == APP_MUSIC_PLAYING) s_audio.state = APP_AUDIO_PLAYING;
        publish();
        return;
    }
    if (s_music_owned)
    {
        s_music_owned = false;
        s_audio.state = APP_AUDIO_IDLE;
        s_audio.error = APP_AUDIO_ERROR_NONE;
        if (app_music_read(&music) && music.error != APP_MUSIC_ERROR_NONE)
        {
            s_audio.state = APP_AUDIO_ERROR;
            s_audio.error = music.error == APP_MUSIC_ERROR_STORAGE ? APP_AUDIO_ERROR_STORAGE :
                music.error == APP_MUSIC_ERROR_FORMAT ? APP_AUDIO_ERROR_FORMAT :
                music.error == APP_MUSIC_ERROR_UNDERRUN ? APP_AUDIO_ERROR_OVERRUN : APP_AUDIO_ERROR_DEVICE;
        }
    }
    legacy_step();
}

void app_audio_task(void *argument)
{
    bool parked = false;
    (void)argument;
    /* 上电后先静音并关闭DAC/ADC，不能等首次播放或休眠才处理未知codec状态。 */
    app_audio_port_stop();
    for (;;)
    {
        app_power_snapshot_t power;
        if (app_power_read(&power) && power.mode != APP_POWER_ACTIVE)
        {
            if (!parked)
            {
                app_audio_stop();
                app_audio_service_step();
                if (s_phase == PH_IDLE && !s_playing && !s_pending && !app_music_busy())
                {
                    app_audio_port_stop();
                    app_power_ack(APP_TASK_AUDIO, power.epoch);
                    parked = true;
                }
            }
            if (parked)
                app_power_ack(APP_TASK_AUDIO, power.epoch);
            app_runtime_progress(APP_TASK_AUDIO);
            osDelay(20U);
            continue;
        }
        parked = false;
        app_audio_service_step();
        app_runtime_progress(APP_TASK_AUDIO);
        if (s_phase == PH_RECORD && s_record_diag.probe == 12U)
            app_audio_port_record_wait(20U); /* 每16ms DMA半区到达立即醒；最多20ms检查一次停止/故障，普通模式保持原调度。 */
        else osDelay(2U);
    }
}
