/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Platform/STM32/src/app_audio_stm32.c
 * ZH: 录音、回放与音频状态。一个音频任务拥有录放音流程；停止先排空再修补WAV长度。
 * EN: Recording, playback and audio state.
 * 上下文 / Context: 此层连接HAL/寄存器；任务函数与中断回调上下文不同。 / This layer connects HAL/registers; task functions and ISR callbacks differ.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_audio_port.h"
#include "app_i2c.h"
#include "sai.h"
#include "main.h"
#include <string.h>
#include "cmsis_os2.h" /* DMA2_Stream4优先级5、SAI错误IRQ优先级6，均允许RTOS线程标志。 */
#define AUDIO_RECORD_DMA_FLAG 1U
static osThreadId_t volatile s_record_owner; /* 仅诊断12绑定音频线程，不分配队列或PCM缓冲。 */
/* 两个半区，每区256个立体声帧。由链接脚本保证处于DMA可达SRAM。 */
static int16_t s_audio_rx[APP_AUDIO_BLOCK_SAMPLES * 4U];
static int16_t s_audio_tx[APP_AUDIO_MUSIC_HALF_FRAMES * 4U]; /* 音乐双半区；录音/WAV只用前1024样本。 / Music stereo DMA, legacy uses the prefix. */
static volatile bool s_music_mode, s_music_started;
static unsigned s_music_primed, s_music_fill;
static uint32_t s_music_fill_sequence, s_music_submitted;
static volatile uint32_t s_music_played;
static volatile uint32_t s_music_underruns;
static volatile uint16_t s_music_valid[2];
static volatile uint32_t s_completed;
static volatile bool s_failed;
static volatile uint32_t s_tx_completed;
static volatile uint32_t s_tx_consumed;
static uint32_t s_consumed;
static bool s_running;
static volatile bool s_record_usb_irq_restore; /* 仅诊断14临时拥有USB中断屏蔽；普通录音不改变USB。 */
static void record_usb_irq_restore(void)
{
    if (s_record_usb_irq_restore) { /* 原本未使能的IRQ不由此测试擅自开启。 */
        s_record_usb_irq_restore = false; /* 先撤销拥有权，再开放可能已挂起的USB中断。 */
        NVIC_EnableIRQ(OTG_FS_IRQn); /* 不改USB配置、PHY、VBUS或严格供电保护。 */
    }
}
/* 本板PC1仅接R91下拉，没有耳机座触点；外放选择由音频任务传入。 */
static bool s_speaker_enabled = true, s_playback_active;
static void speaker_apply(void)
{
    uint32_t mask = __get_PRIMASK(); /* 与DMA故障中断串行，避免中断关功放后任务重新打开。 */
    __disable_irq();
    HAL_GPIO_WritePin(AMP_EN_GPIO_Port, AMP_EN_Pin,
        s_speaker_enabled && s_playback_active && s_running && !s_failed ? GPIO_PIN_SET : GPIO_PIN_RESET);
    __set_PRIMASK(mask); /* 只保护一次GPIO写入，不在临界区操作I2C。 */
}
void app_audio_port_speaker(bool enabled)
{
    s_speaker_enabled = enabled; /* 保存用户选择；停止或录音时仍强制关闭功放。 */
    speaker_apply();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态：写入（codec_write）。
 * EN: Recording, playback and audio state: write (codec_write).
 * 参数 / Parameters: uint8_t reg, uint8_t value
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_i2c_write
 */
/* Audio任务更新；console只取缓存，绝不在播放中插入I2C读操作。 */
#include "app_console_port.h"
#include <stdio.h>
static uint32_t s_codec_failures, s_codec_quiet_attempts;
static uint8_t s_codec_failed_reg, s_codec_last_status;
static uint8_t s_codec_readback[5]; /* 25, 3, 4, 2, 1: mute, ADC, DAC, chip, analog. */
static bool s_codec_quiet_verified;
static bool s_voice_playback_gain; /* 仅在两个DAC增益寄存器读回通过且DMA启动后置位，诊断只读缓存。 */
static bool codec_transfer(uint8_t reg, uint8_t *value, bool read)
{
    app_io_result_t status=read ? app_i2c_read(APP_I2C_CODEC,0x10U,reg,value,1U) :
                                app_i2c_write(APP_I2C_CODEC,0x10U,reg,value,1U);
    if(status != APP_IO_OK) {
        ++s_codec_failures; s_codec_failed_reg=reg; s_codec_last_status=(uint8_t)status;
    }
    return status==APP_IO_OK;
}
static bool codec_write(uint8_t reg, uint8_t value)
{
    return codec_transfer(reg, &value, false);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态：请求停止（app_audio_port_stop）。
 * EN: Recording, playback and audio state: request stop (app_audio_port_stop).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: HAL_GPIO_WritePin, HAL_SAI_DMAStop, codec_write
 */
void app_audio_port_stop(void)
{
    record_usb_irq_restore(); /* 正常停止和任意失败先恢复USB，再进行可能耗时的I2C收尾。 */
    s_running = false;
    s_record_owner = NULL; /* 先撤销接收通知目标；迟到的DMA回调不再通知旧会话。 */
    s_voice_playback_gain = false; /* 停止即撤销当前人声档；下次setup仍完整恢复默认衰减。 */
    s_playback_active = false; /* 撤销播放许可后再静默编解码器，保留用户的外放选择。 */
    s_music_mode = s_music_started = false; /* 先撤销ISR的音乐统计拥有权。 / Revoke music ISR ownership before stopping DMA. */
    HAL_GPIO_WritePin(AMP_EN_GPIO_Port, AMP_EN_Pin, GPIO_PIN_RESET);
    /* ES8388 rev10 sections 6.1.2..6.1.5: shut down outputs before analog/chip clocks.
     * 先屏蔽耳机输出，再关数字模块/偏置；不能仅依赖扬声器AMP_EN。 */
    {
        static const uint8_t quiet[][2]={{25U,4U},{3U,0xFFU},{4U,0xC0U},{2U,0xFFU},{1U,0x5DU}};
        unsigned attempt,i;
        s_codec_quiet_verified=false;
        for(attempt=0U;attempt<3U && !s_codec_quiet_verified;++attempt) {
            bool ok=true;
            ++s_codec_quiet_attempts;
            for(i=0U;i<sizeof(quiet)/sizeof(quiet[0]);++i)
                if(!codec_write(quiet[i][0],quiet[i][1])) ok=false; /* 即使一路失败也继续关其他输出。 */
            for(i=0U;i<sizeof(quiet)/sizeof(quiet[0]);++i) {
                uint8_t value=0U;
                if(!codec_transfer(quiet[i][0],&value,true)) ok=false;
                s_codec_readback[i]=value;
                if(value != quiet[i][1]) ok=false;
            }
            s_codec_quiet_verified=ok;
        }
    }
    (void)HAL_SAI_DMAStop(&hsai_BlockB1);
    (void)HAL_SAI_DMAStop(&hsai_BlockA1);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 codec_setup；具体数据流见下面的调用和返回分支。
 * EN: Helper codec_setup in Recording, playback and audio state; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: HAL_GPIO_WritePin, codec_write, app_audio_port_stop
 */
static bool codec_setup(void)
{
    static const uint8_t setup[][2] = {
        {0, 0x80}, {0, 0x06},  {1, 0x50},  {2, 0xF3},  {3, 0xFF},  {4, 0xC0},  {8, 0},
        {9, 0x60}, {10, 0},    {11, 0x02}, {12, 0x4C}, {13, 0x02}, {14, 0x30}, {15, 0x20},
        {16, 0},   {17, 0},    {23, 0x18}, {24, 0x02}, {25, 0x04}, {26, 24},   {27, 24},
        {38, 0},   {39, 0x90}, {42, 0x90}, {43, 0x80}, {45, 0},    {46, 24},   {47, 24},
        {48, 24},  {49, 24},   {0, 0x12},  {2, 0}};
    unsigned i;
    if (s_running)
        return false;
    s_playback_active = false; /* 新会话必须等播放DMA成功启动才允许外放。 */
    s_codec_quiet_verified=false;
    HAL_GPIO_WritePin(AMP_EN_GPIO_Port, AMP_EN_Pin, GPIO_PIN_RESET);
    for (i = 0U; i < sizeof(setup) / sizeof(setup[0]); ++i)
    {
        if (!codec_write(setup[i][0], setup[i][1]))
        {
            app_audio_port_stop();
            return false;
        }
    }
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态：启动/初始化（app_audio_port_record_start）。
 * EN: Recording, playback and audio state: start/initialize (app_audio_port_record_start).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: codec_setup, codec_write, app_audio_port_stop, memset, HAL_SAI_Receive_DMA, HAL_SAI_Transmit_DMA
 */
/* Only the audio PLL is changed after A/B DMA are stopped; USB/main PLL stay untouched.
 * 44.1k家族使用271/6，48k家族使用344/7；SAI按256fs生成MCLK。 */
static bool audio_rate_frame(uint32_t rate, bool wide)
{
    RCC_PeriphCLKInitTypeDef clock;
    if (s_running) return false; /* 活动DMA时不得重配其时钟。 / Never retune live DMA. */
    if (rate != 8000U && rate != 11025U && rate != 12000U && rate != 16000U &&
        rate != 22050U && rate != 24000U && rate != 32000U && rate != 44100U && rate != 48000U)
        return false;
    memset(&clock, 0, sizeof(clock));
    clock.PeriphClockSelection = RCC_PERIPHCLK_SAI_PLLSAI;
    clock.PLLSAI.PLLSAIN = (rate == 11025U || rate == 22050U || rate == 44100U) ? 271U : 344U;
    clock.PLLSAI.PLLSAIQ = (rate == 11025U || rate == 22050U || rate == 44100U) ? 6U : 7U;
    clock.PLLSAIDivQ = 1U;
    if (HAL_RCCEx_PeriphCLKConfig(&clock) != HAL_OK)
        return false;
    hsai_BlockA1.Init.AudioFrequency = rate;
    /* 两个块必须使用相同帧/槽宽；数据仍是16位，宽槽只增加空闲位，不增加DMA内存。 */
    hsai_BlockA1.FrameInit.FrameLength = hsai_BlockB1.FrameInit.FrameLength = wide ? 64U : 32U;
    hsai_BlockA1.FrameInit.ActiveFrameLength = hsai_BlockB1.FrameInit.ActiveFrameLength = wide ? 32U : 16U;
    hsai_BlockA1.SlotInit.SlotSize = hsai_BlockB1.SlotInit.SlotSize = wide ? SAI_SLOTSIZE_32B : SAI_SLOTSIZE_16B;
    return HAL_SAI_Init(&hsai_BlockA1) == HAL_OK && HAL_SAI_Init(&hsai_BlockB1) == HAL_OK;
}
static bool audio_rate(uint32_t rate) { return audio_rate_frame(rate, false); } /* 普通录放音显式恢复32fs，诊断不遗留时序。 */

void app_audio_port_record_wait(uint32_t timeout_ticks)
{
    if (s_record_owner && s_running && !s_failed)
        (void)osThreadFlagsWait(AUDIO_RECORD_DMA_FLAG, osFlagsWaitAny, timeout_ticks);
    /* 通知早于Wait也会保留；超时后服务层仍检查状态/停止/看门狗，不会无限阻塞。 */
}
bool app_audio_port_record_start(void) { return app_audio_port_record_start_probe(0U); }
bool app_audio_port_record_start_probe(unsigned profile)
{
    uint8_t pga, mute, value = 0U;
    if (profile > 14U || s_running) return false; /* 活动DMA和非法模式均禁止写寄存器。 */
    s_record_owner = profile == 12U ? osThreadGetId() : NULL;
    if (profile == 12U) {
        if (!s_record_owner) return false; /* 未在任务上下文则拒绝启动，不能等待不存在的owner。 */
        (void)osThreadFlagsClear(AUDIO_RECORD_DMA_FLAG); /* 丢弃上次会话的通知，之后IRQ产生的通知会保留到Wait。 */
    }
    pga = profile == 2U ? 0U : 0x60U; /* 只改变诊断会话；普通录音仍为+18dB。 */
    mute = profile == 1U ? 0x24U : 0x20U; /* ES8388 R15 bit2控制ADC数字输出静音，不在CPU清零样本。 */
    uint8_t reference = 0U, analog = 0U; /* 读回参考与模拟电源；局部变量不占长期DMA SRAM。 */
    if (!audio_rate_frame(16000U, profile == 4U) || !codec_setup()) /* 诊断4仅把BCLK从32fs改为64fs，采样率和ADC增益不变。 */
        return false;
    /* ES8388手册录音参考：EnRef开启、VMID用50k分压，R1参考缓冲采用正常功耗。
     * 保留SameFs及原PGA增益；仅录音覆盖播放配置，效果必须用原始文件验证。 */
    if (!codec_write(0U, 0x15U) || !codec_write(1U, 0x40U) ||
        !codec_transfer(0U, &reference, true) || reference != 0x15U ||
        !codec_transfer(1U, &analog, true) || analog != 0x40U ||
        !codec_write(9U, pga) || !codec_write(15U, mute) ||
        !codec_transfer(9U, &value, true) || value != pga ||
        !codec_transfer(15U, &value, true) || value != mute || !codec_write(3U, 0U))
    {
        app_audio_port_stop();
        return false;
    }
    if (profile == 0U || profile == 5U || profile == 9U || profile == 12U || profile == 13U || profile == 14U) /* 正常录音采用已通过人声试听的仅ADC电源配置。 */
    {
        /* ES8388仅录音序列：R2=55关闭DAC数字/时钟/参考；R3=58关闭未接的右输入/ADC及内部MICBIAS。
         * 本板MIC由外部3.3V/R42供偏置。保留左LIN1/+18dB/16bit，不用滤波或增益掩盖比较结果。 */
        static const uint8_t record_only[][2] = {{2U,0xF3U},{0U,0x05U},{3U,0x58U},{2U,0x55U}};
        unsigned i;
        for (i = 0U; i < sizeof(record_only) / sizeof(record_only[0]); ++i)
        {
            if (!codec_write(record_only[i][0], record_only[i][1]) ||
                !codec_transfer(record_only[i][0], &value, true) || value != record_only[i][1])
            {
                app_audio_port_stop();
                return false;
            }
        }
    }
    memset(s_audio_tx, 0, sizeof(s_audio_tx));
    s_completed = s_consumed = 0U;
    s_failed = false;
    s_running = true;
    if (HAL_SAI_Receive_DMA(&hsai_BlockB1, (uint8_t *)s_audio_rx, APP_AUDIO_BLOCK_SAMPLES * 4U) !=
            HAL_OK ||
        HAL_SAI_Transmit_DMA(&hsai_BlockA1, (uint8_t *)s_audio_tx, APP_AUDIO_BLOCK_SAMPLES * 4U) !=
            HAL_OK)
    {
        app_audio_port_stop();
        return false;
    }
    if (profile == 14U && NVIC_GetEnableIRQ(OTG_FS_IRQn)) { /* DMA启动成功后才屏蔽，启动失败不影响USB。 */
        s_record_usb_irq_restore = true; /* 接收DMA完成48块或任意停止/错误都会归还。 */
        NVIC_DisableIRQ(OTG_FS_IRQn); /* 只隔离CPU处理USB中断的活动，不能隔离USB供电/总线电气噪声。 */
    }
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 app_audio_port_capture；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_port_capture in Recording, playback and audio state; see calls and return branches for its data flow.
 * 参数 / Parameters: int16_t *samples
 * 返回类型 / Return type: app_capture_result_t
 * 阅读下游调用 / Follow calls: __DMB
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
app_capture_result_t app_audio_port_capture(int16_t *samples)
{
    uint32_t completed = s_completed;
    unsigned i, offset;
    if (!samples || !s_running || s_failed)
        return APP_CAPTURE_ERROR;
    if (completed == s_consumed)
        return APP_CAPTURE_EMPTY;
    if ((uint32_t)(completed - s_consumed) != 1U)
        return APP_CAPTURE_LOST;
    offset = ((completed - 1U) & 1U) * APP_AUDIO_BLOCK_SAMPLES * 2U;
    __DMB();
    for (i = 0U; i < APP_AUDIO_BLOCK_SAMPLES; ++i)
        samples[i] = s_audio_rx[offset + 2U * i];
    __DMB();
    /* 后半区完成后DMA立即覆盖前半区，因此复制期间跨界必须丢弃并报告，不能保存混合音频。 */
    if (s_completed != completed)
        return APP_CAPTURE_LOST;
    s_consumed = completed;
    return APP_CAPTURE_BLOCK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 HAL_SAI_RxHalfCpltCallback；具体数据流见下面的调用和返回分支。
 * EN: Helper HAL_SAI_RxHalfCpltCallback in Recording, playback and audio state; see calls and return branches for its data flow.
 * 参数 / Parameters: SAI_HandleTypeDef *handle
 * 返回类型 / Return type: void
 */
void HAL_SAI_RxHalfCpltCallback(SAI_HandleTypeDef *handle)
{
    if (handle == &hsai_BlockB1) {
        ++s_completed; /* 先发布完成序号，任务被唤醒后才能消费完整半区。 */
        if (s_completed >= 48U) record_usb_irq_restore(); /* 256样本×48/16k≈768ms；不依赖任务执行就恢复USB。 */
        if (s_record_owner) (void)osThreadFlagsSet(s_record_owner, AUDIO_RECORD_DMA_FLAG);
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 HAL_SAI_RxCpltCallback；具体数据流见下面的调用和返回分支。
 * EN: Helper HAL_SAI_RxCpltCallback in Recording, playback and audio state; see calls and return branches for its data flow.
 * 参数 / Parameters: SAI_HandleTypeDef *handle
 * 返回类型 / Return type: void
 */
void HAL_SAI_RxCpltCallback(SAI_HandleTypeDef *handle)
{
    if (handle == &hsai_BlockB1) {
        ++s_completed; /* 先发布完成序号，任务被唤醒后才能消费完整半区。 */
        if (s_completed >= 48U) record_usb_irq_restore(); /* 256样本×48/16k≈768ms；不依赖任务执行就恢复USB。 */
        if (s_record_owner) (void)osThreadFlagsSet(s_record_owner, AUDIO_RECORD_DMA_FLAG);
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 HAL_SAI_ErrorCallback；具体数据流见下面的调用和返回分支。
 * EN: Helper HAL_SAI_ErrorCallback in Recording, playback and audio state; see calls and return branches for its data flow.
 * 参数 / Parameters: SAI_HandleTypeDef *handle
 * 返回类型 / Return type: void
 */
void HAL_SAI_ErrorCallback(SAI_HandleTypeDef *handle)
{
    if (handle == &hsai_BlockA1 || handle == &hsai_BlockB1)
    {
        record_usb_irq_restore(); /* DMA错误即归还USB，不等音频任务收尾。 */
        s_failed = true;
        if (s_record_owner) (void)osThreadFlagsSet(s_record_owner, AUDIO_RECORD_DMA_FLAG); /* 错误同样唤醒，交给任务有界收尾。 */
        HAL_GPIO_WritePin(AMP_EN_GPIO_Port, AMP_EN_Pin, GPIO_PIN_RESET); /* 出错立即静音，I2C留给任务收尾。 */
    }
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态：复制（play_copy）。
 * EN: Recording, playback and audio state: copy (play_copy).
 * 参数 / Parameters: unsigned offset, const int16_t *samples, uint8_t volume
 * 返回类型 / Return type: void
 */
static void play_copy(unsigned offset, const int16_t *samples, uint8_t volume)
{
    unsigned i;
    if (volume > 100U)
        volume = 100U;
    for (i = 0U; i < APP_AUDIO_BLOCK_SAMPLES; ++i)
    {
        int16_t v = samples ? (int16_t)(((int32_t)samples[i] * volume) / 100) : 0;
        s_audio_tx[offset + 2U * i] = v;
        s_audio_tx[offset + 2U * i + 1U] = v;
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态：启动/初始化（app_audio_port_play_start）。
 * EN: Recording, playback and audio state: start/initialize (app_audio_port_play_start).
 * 参数 / Parameters: const int16_t *first, uint8_t volume
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: codec_setup, play_copy, codec_write, app_audio_port_stop, HAL_SAI_Transmit_DMA, HAL_GPIO_WritePin, HAL_GPIO_ReadPin
 */
bool app_audio_port_play_start(const int16_t *first, uint8_t volume)
{
    return app_audio_port_play_start_rate(first, volume, 16000U); /* 保留原16k调用接口。 */
}
bool app_audio_port_play_start_rate(const int16_t *first, uint8_t volume, uint32_t rate)
{
    return app_audio_port_play_start_profile(first, volume, rate, false); /* 兼容普通WAV，绝不默认提升音乐/提示音。 */
}
bool app_audio_port_play_start_profile(const int16_t *first, uint8_t volume, uint32_t rate, bool voice)
{
    uint32_t nominal; /* WAV允许实频或标准标称频率，硬件仍使用两组已核验分频。 */
    if (rate == 15997U || rate == 16000U) nominal = 16000U;
    else if (rate == 47991U || rate == 48000U) nominal = 48000U;
    else return false; /* 不接受未实现的采样率，避免错误变速。 */
    if (!first || !audio_rate(nominal) || !codec_setup())
        return false;
    if (voice) {
        /* ES8388 Rev5: R26/27每级-0.5dB；R46..49每级1.5dB、30为0dB。
         * 默认总衰减-12-9=-21dB，录音只取消DAC的-12dB衰减，模拟输出仍为-9dB。
         * 保留原模拟输出余量，不提高模拟底噪增益、不乘大PCM；此时DAC静音、功放关闭。 */
        static const uint8_t gain[][2]={{26U,0U},{27U,0U}}; /* 仅降低数字衰减，避免v50同时增加模拟增益。 */
        unsigned i;
        for (i=0U;i<sizeof(gain)/sizeof(gain[0]);++i) {
            uint8_t actual=0U; /* 每项写后核验，任何失败均完整静音退出，不能带着半套增益开播。 */
            if (!codec_write(gain[i][0],gain[i][1]) ||
                !codec_transfer(gain[i][0],&actual,true) || actual!=gain[i][1]) {
                app_audio_port_stop();
                return false;
            }
        }
    }
    play_copy(0U, first, volume);
    play_copy(APP_AUDIO_BLOCK_SAMPLES * 2U, first + APP_AUDIO_BLOCK_SAMPLES, volume);
    s_tx_completed = s_tx_consumed = 0U;
    s_failed = false;
    if (!codec_write(4U, 0x3CU) || !codec_write(25U, 0U))
    {
        app_audio_port_stop();
        return false;
    }
    s_running = true;
    if (HAL_SAI_Transmit_DMA(&hsai_BlockA1, (uint8_t *)s_audio_tx, APP_AUDIO_BLOCK_SAMPLES * 4U) !=
        HAL_OK)
    {
        app_audio_port_stop();
        return false;
    }
    s_voice_playback_gain = voice; /* 启动成功后公布档位；运行中调音量只改PCM缩放，不再访问I2C。 */
    s_playback_active = true; /* WAV与音乐使用同一外放选择；未连接的PC1不能参与判断。 */
    speaker_apply();
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 app_audio_port_play_ready；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_port_play_ready in Recording, playback and audio state; see calls and return branches for its data flow.
 * 返回类型 / Return type: app_capture_result_t
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
app_capture_result_t app_audio_port_play_ready(void)
{
    if (!s_running || s_failed)
        return APP_CAPTURE_ERROR;
    if (s_tx_completed == s_tx_consumed)
        return APP_CAPTURE_EMPTY;
    return (uint32_t)(s_tx_completed - s_tx_consumed) == 1U ? APP_CAPTURE_BLOCK : APP_CAPTURE_LOST;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 app_audio_port_play_feed；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_port_play_feed in Recording, playback and audio state; see calls and return branches for its data flow.
 * 参数 / Parameters: const int16_t *samples, uint8_t volume
 * 返回类型 / Return type: app_capture_result_t
 * 阅读下游调用 / Follow calls: app_audio_port_play_ready, play_copy, __DMB
 */
app_capture_result_t app_audio_port_play_feed(const int16_t *samples, uint8_t volume)
{
    uint32_t completed = s_tx_completed;
    app_capture_result_t result = app_audio_port_play_ready();
    if (result != APP_CAPTURE_BLOCK)
        return result;
    play_copy(((completed - 1U) & 1U) * APP_AUDIO_BLOCK_SAMPLES * 2U, samples, volume);
    __DMB();
    if (s_tx_completed != completed)
        return APP_CAPTURE_LOST;
    s_tx_consumed = completed;
    return APP_CAPTURE_BLOCK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 HAL_SAI_TxHalfCpltCallback；具体数据流见下面的调用和返回分支。
 * EN: Helper HAL_SAI_TxHalfCpltCallback in Recording, playback and audio state; see calls and return branches for its data flow.
 * 参数 / Parameters: SAI_HandleTypeDef *handle
 * 返回类型 / Return type: void
 */
void HAL_SAI_TxHalfCpltCallback(SAI_HandleTypeDef *handle)
{
    if (handle == &hsai_BlockA1)
    {
        if (s_music_mode && s_music_started) { s_music_played += s_music_valid[0]; s_music_valid[0] = 0U; }
        ++s_tx_completed;
        if (!s_failed && s_music_mode && s_music_started && (uint32_t)(s_tx_completed - s_tx_consumed) > 1U)
        {
            /* 任务错过整个半区期限，立即停请求，禁止循环播放陈旧PCM；I2C留给任务收尾。 */
            s_failed = true;
            ++s_music_underruns;
            CLEAR_BIT(hsai_BlockA1.Instance->CR1, SAI_xCR1_DMAEN | SAI_xCR1_SAIEN);
            HAL_GPIO_WritePin(AMP_EN_GPIO_Port, AMP_EN_Pin, GPIO_PIN_RESET);
        }
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 录音、回放与音频状态中的辅助函数 HAL_SAI_TxCpltCallback；具体数据流见下面的调用和返回分支。
 * EN: Helper HAL_SAI_TxCpltCallback in Recording, playback and audio state; see calls and return branches for its data flow.
 * 参数 / Parameters: SAI_HandleTypeDef *handle
 * 返回类型 / Return type: void
 */
void HAL_SAI_TxCpltCallback(SAI_HandleTypeDef *handle)
{
    if (handle == &hsai_BlockA1)
    {
        if (s_music_mode && s_music_started) { s_music_played += s_music_valid[1]; s_music_valid[1] = 0U; }
        ++s_tx_completed;
        if (!s_failed && s_music_mode && s_music_started && (uint32_t)(s_tx_completed - s_tx_consumed) > 1U)
        {
            s_failed = true;
            ++s_music_underruns;
            CLEAR_BIT(hsai_BlockA1.Instance->CR1, SAI_xCR1_DMAEN | SAI_xCR1_SAIEN);
            HAL_GPIO_WritePin(AMP_EN_GPIO_Port, AMP_EN_Pin, GPIO_PIN_RESET);
        }
    }
}

/* Begin only while the audio owner has stopped the previous mode. / 不抢占在途录音或WAV。 */
bool app_audio_port_music_begin(uint32_t sample_rate)
{
    if (s_running || !audio_rate(sample_rate) || !codec_setup())
        return false;
    memset(s_audio_tx, 0, sizeof(s_audio_tx));
    s_music_primed = s_music_fill = 0U;
    s_music_submitted = s_music_played = 0U;
    s_music_valid[0] = s_music_valid[1] = 0U;
    s_tx_completed = s_tx_consumed = s_music_fill_sequence = 0U;
    s_failed = s_music_started = false;
    s_music_mode = true;
    return true;
}

int app_audio_port_music_write(const int16_t *pcm, unsigned frames, unsigned channels, uint8_t volume)
{
    uint32_t completed = s_tx_completed;
    unsigned half, n, i;
    if (!s_music_mode || s_failed || (channels != 1U && channels != 2U))
        return -1;
    if (s_music_started)
    {
        uint32_t available = completed - s_tx_consumed;
        if (!available) return 0;
        if (available != 1U || (s_music_fill && s_music_fill_sequence != completed)) return -1;
        half = (completed - 1U) & 1U;
    }
    else half = s_music_primed;
    if (half > 1U) return -1;
    s_music_fill_sequence = completed;
    n = APP_AUDIO_MUSIC_HALF_FRAMES - s_music_fill;
    if (n > frames) n = frames;
    if (volume > 100U) volume = 100U;
    for (i = 0U; i < n; ++i)
    {
        unsigned offset = (half * APP_AUDIO_MUSIC_HALF_FRAMES + s_music_fill + i) * 2U;
        int32_t left = pcm ? pcm[i * channels] : 0;
        int32_t right = pcm ? pcm[i * channels + (channels == 2U ? 1U : 0U)] : 0;
        s_audio_tx[offset] = (int16_t)(left * volume / 100);
        s_audio_tx[offset + 1U] = (int16_t)(right * volume / 100);
    }
    __DMB();
    if (s_music_started && s_tx_completed != completed) return -1; /* DMA crossed the writable window. */
    if (pcm) { s_music_valid[half] += (uint16_t)n; s_music_submitted += n; }
    s_music_fill += n;
    if (s_music_fill == APP_AUDIO_MUSIC_HALF_FRAMES)
    {
        s_music_fill = 0U;
        if (s_music_started) s_tx_consumed = completed;
        else if (++s_music_primed == 2U)
        {
            if (!codec_write(4U, 0x3CU) || !codec_write(25U, 0U)) return -1;
            s_running = s_music_started = true;
            if (HAL_SAI_Transmit_DMA(&hsai_BlockA1, (uint8_t *)s_audio_tx, APP_AUDIO_MUSIC_HALF_FRAMES * 4U) != HAL_OK)
                return -1;
            s_playback_active = true; /* 两个半区准备完成且DMA已启动，才开放功放。 */
        }
    }
    if (s_music_started)
        speaker_apply();
    return (int)n; /* The decoder may reuse exactly these copied source frames. / 只归还已复制的帧。 */
}

bool app_audio_port_music_drain(bool *finished)
{
    int copied;
    if (!finished || !s_music_mode || s_failed) return false;
    *finished = false;
    if (s_music_played == s_music_submitted && s_music_fill == 0U)
    { *finished = true; return true; }
    copied = app_audio_port_music_write(NULL, APP_AUDIO_MUSIC_HALF_FRAMES, 2U, 0U);
    return copied >= 0; /* Zero padding carries no valid-frame credit. / 补零不增加播放进度。 */
}

uint32_t app_audio_port_music_played(void) { return s_music_played; }
uint32_t app_audio_port_music_underruns(void) { return s_music_underruns; }
uint32_t app_audio_port_cycle_hz(void) { return SystemCoreClock; }
uint32_t app_audio_port_cycles(void)
{
    /* 不清零其他观察者正在使用的计数器；32位回绕由调用方无符号差值处理。
     * Enable without resetting a shared observer; callers subtract unsigned cycles. */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    return DWT->CYCCNT;
}

bool app_console_port_codec_diag(char *output, uint16_t capacity)
{
    uint32_t mask,failed,attempts; uint8_t reg,status,rb[5]; bool quiet,voice; int n;
    if(!output || !capacity) return false;
    mask=__get_PRIMASK(); __disable_irq();
    failed=s_codec_failures;attempts=s_codec_quiet_attempts;reg=s_codec_failed_reg;status=s_codec_last_status;
    quiet=s_codec_quiet_verified;voice=s_voice_playback_gain;memcpy(rb,s_codec_readback,sizeof(rb)); __set_PRIMASK(mask);
    n=snprintf(output,capacity,"OK CODEC_DIAG QUIET=%u ATTEMPTS=%lu FAIL=%lu REG=%u IO=%u R25=%02X R3=%02X R4=%02X R2=%02X R1=%02X SPEAKER=%u AMP=%u HP_DETECT=0 VOICE_GAIN_DB=%u\r\n",
      (unsigned)quiet,(unsigned long)attempts,(unsigned long)failed,(unsigned)reg,(unsigned)status,
      (unsigned)rb[0],(unsigned)rb[1],(unsigned)rb[2],(unsigned)rb[3],(unsigned)rb[4],
      (unsigned)s_speaker_enabled,(unsigned)HAL_GPIO_ReadPin(AMP_EN_GPIO_Port, AMP_EN_Pin),voice ? 12U : 0U);
    return n>=0 && n<capacity;
}
