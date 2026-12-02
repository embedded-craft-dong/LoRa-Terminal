/* 只处理回放RAM副本：固定线性滤波，不按语音概率开关音量，不修改SD原录音。 */
#include "app_audio_denoise.h" /* 提供回放处理和UI模式选择的契约。 */
#include "app_audio_port.h" /* 256样本块以及硬件周期计数；本层不直接操作DMA。 */
#include <string.h> /* 新文件清空滤波历史，不继承上一段尾音。 */
#include <stdio.h> /* 输出有容量限制的只读诊断。 */
#include "app_audio_denoise_coeff.inc" /* 两种采样率各一套Flash常量。 */
static volatile bool s_enabled = false; /* 新录音实板用户偏好原声，重启默认旁路；UI只修改下次播放的选择。 */
static bool s_active; /* 仅audio owner修改；文件开始时锁定是否处理。 */
static unsigned s_bank, s_denoise_blocks; /* 频率表索引和最近会话块数，不参与DMA。 */
static float s_state[9][2]; /* 每节两个历史量，72字节CCM；不借用录音/MP3池。 */
static uint32_t s_max_cycles; /* 单块耗时上界，包含抢占时间。 */
void app_audio_denoise_enable(bool enabled) { s_enabled = enabled; } /* 不清历史，活动回放不突变。 */
bool app_audio_denoise_enabled(void) { return s_enabled; } /* 用户选择不等同于当前音频状态。 */
bool app_audio_denoise_begin(uint32_t rate)
{
    s_active=false; s_denoise_blocks=0; s_max_cycles=0; /* 结束旧会话并清统计。 */
    memset(s_state,0,sizeof(s_state)); /* 首块前清零，防止串入旧尾音。 */
    if (!s_enabled || (rate!=15997U && rate!=16000U)) return false; /* 原声和48k文件精确旁路。 */
    s_bank=rate==16000U?1U:0U; /* 检查通过后索引只能是0或1。 */
    s_active=true; return true; /* 锁定本次选择，UI不能中途改变滤波。 */
}
void app_audio_denoise_block(int16_t *pcm)
{
    if (!s_active) return; /* 旁路不碰PCM，原声可逐样本比较。 */
    uint32_t before=app_audio_port_cycles(); /* 无符号差值支持计数器一次回绕。 */
    for (unsigned n=0;n<APP_AUDIO_BLOCK_SAMPLES;++n) /* 固定256样本，处理量有界。 */
    {
        float x=(float)pcm[n]; /* 各节间保持浮点，不反复量化。 */
        for (unsigned j=0;j<9U;++j) /* 60Hz高通及八节窄带陷波，没有语音门控。 */
        {
            const float *c=s_coeff[s_bank][j]; /* b0,b1,b2,a1,a2，a0归一为1。 */
            float y=c[0]*x+s_state[j][0]; /* 转置二型当前输出。 */
            s_state[j][0]=c[1]*x-c[3]*y+s_state[j][1]; /* 使用旧第二历史量更新第一量。 */
            s_state[j][1]=c[2]*x-c[4]*y; /* 当前输入/输出决定下一步第二量。 */
            x=y; /* 串联至下一节。 */
        }
        if(x>32767.0F)x=32767.0F; /* 过冲饱和，禁止整数回绕爆音。 */
        if(x<-32768.0F)x=-32768.0F; /* 负满量程也保持PCM16范围。 */
        pcm[n]=(int16_t)(x>=0.0F?x+0.5F:x-0.5F); /* 只在最后量化，正负对称四舍五入。 */
    }
    uint32_t elapsed=app_audio_port_cycles()-before; /* 用周期差，不用墙钟。 */
    if(elapsed>s_max_cycles)s_max_cycles=elapsed; /* 保留最慢一块用于实板核验。 */
    ++s_denoise_blocks; /* 包含末尾零填充，不等同源文件长度。 */
}
void app_audio_denoise_rewind(void) { memset(s_state,0,sizeof(s_state)); } /* 清历史，无文件访问。 */
void app_audio_denoise_end(void) { s_active=false; } /* owner处理返回后结束，不碰其他音频内存。 */
bool app_audio_denoise_diag(char *out,uint16_t capacity)
{
    uint32_t hz=app_audio_port_cycle_hz(); /* 未知频率不做除零换算。 */
    int n=snprintf(out,capacity,"OK DENOISE ACTIVE=%u MODE=%u FILTER=LINEAR STATE_BYTES=%u BLOCKS=%u MAX_US=%lu\r\n",
        s_active?1U:0U,s_enabled?1U:0U,(unsigned)sizeof(s_state),s_denoise_blocks,
        (unsigned long)(hz>=1000000U?s_max_cycles/(hz/1000000U):0U)); /* 只读缓存，不访问codec/SD。 */
    return n>=0 && n<capacity; /* 拒绝编码失败或截断回复。 */
}
