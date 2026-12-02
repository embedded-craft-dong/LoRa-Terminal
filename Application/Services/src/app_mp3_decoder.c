#include "app_mp3_decoder.h"
#include <string.h>
#define MINIMP3_ONLY_MP3 /* 不编入Layer I/II，减少固件。 / Exclude unused MPEG layers. */
#define MINIMP3_NO_SIMD /* Cortex-M4使用标量FPU，不包含桌面SIMD。 / Scalar Cortex-M4 FPU. */
static void *decoder_scratch(void); /* 实现放在类型定义之后；只返回同一音频任务拥有的CCM工作区。 */
#define MINIMP3_SCRATCH_PTR decoder_scratch() /* 用原有临时区参与模式互斥复用，禁止分配到任务栈。 */
#define MINIMP3_IMPLEMENTATION
#include "../../../ThirdParty/minimp3/minimp3.h"

/* 链接脚本将本对象全部RW/ZI放CCM；这里没有DMA缓冲区。 / CPU-only CCM object. */
static union {
    struct { mp3dec_t decoder; int16_t pcm[APP_MP3_MAX_PCM_SAMPLES]; mp3dec_scratch_t scratch; } music;
    int16_t record[APP_MP3_RECORD_SAMPLES]; /* 录音覆盖解码状态、PCM和临时区；切回音乐时reset重建。 */
} s_workspace;
typedef char record_loan_fits_existing_workspace[
    sizeof(s_workspace.record) <= sizeof(s_workspace.music) ? 1 : -1]; /* 禁止借用区静默增加RAM。 */
static void *decoder_scratch(void) { return &s_workspace.music.scratch; } /* union保证类型对齐；每次解码仍由minimp3清零scratch。 */
#define s_decoder s_workspace.music.decoder
#define s_pcm s_workspace.music.pcm

void app_mp3_decoder_reset(void)
{
    memset(&s_decoder, 0, sizeof(s_decoder)); /* 不继承上首歌曲的滤波和reservoir。 / Reset stream history. */
    memset(s_pcm, 0, sizeof(s_pcm)); /* 清除旧歌的借用数据。 / Invalidate old borrowed audio. */
    mp3dec_init(&s_decoder); /* 建立上游初始同步状态。 / Initialize upstream sync state. */
}

int app_mp3_decoder_decode(const uint8_t *data, unsigned bytes, app_mp3_frame_t *frame)
{
    mp3dec_frame_info_t info; /* 少量帧元数据留在音频任务栈。 / Small per-call metadata. */
    int samples;
    if (!frame) return -1; /* 没有结果对象时禁止解码。 / A result object is required. */
    memset(frame, 0, sizeof(*frame)); /* 每条退出路径都给出确定的消费长度。 / Deterministic result. */
    if ((!data && bytes) || bytes > 65536U) return -1; /* 防止空指针和整数转换溢出。 / Bound the input. */
    if (bytes < 4U) return 0; /* 不够一个MPEG头，交给调用者追加。 / Retain incomplete header. */
    memset(&info, 0, sizeof(info)); /* 上游无同步路径只填写部分字段。 / No-frame paths fill only some fields. */
    samples = mp3dec_decode_frame(&s_decoder, data, (int)bytes, s_pcm, &info);
    if (info.frame_bytes < 0 || (unsigned)info.frame_bytes > bytes ||
        samples < 0 || samples > APP_MP3_MAX_FRAME_SAMPLES)
    {
        app_mp3_decoder_reset(); /* 拒绝不可信的上游边界结果。 / Reject invalid output bounds. */
        return -1;
    }
    frame->consumed_bytes = (uint32_t)info.frame_bytes; /* 包括同步丢弃，避免损坏文件死循环。 / Make forward progress. */
    if (info.layer && info.layer != 3) return -1; /* WAV或Layer I/II不能当MP3播放。 / Reject other MPEG layers. */
    frame->sample_rate = (uint32_t)info.hz;
    frame->channels = (uint16_t)info.channels;
    frame->bitrate_kbps = (uint16_t)info.bitrate_kbps;
    frame->layer = (uint16_t)info.layer;
    if (samples && ((info.channels != 1 && info.channels != 2) ||
                    info.hz < 8000 || info.hz > 48000 || !info.frame_bytes))
    {
        app_mp3_decoder_reset(); /* 不能把无效声道数或采样率传给SAI。 / Protect the hardware contract. */
        return -1;
    }
    return samples; /* 单位是每声道帧数，不能再乘声道后作为时间。 / Per-channel sample count. */
}

const int16_t *app_mp3_decoder_pcm(void)
{
    return s_pcm; /* 调用者必须在下次decode之前消费或复制。 / Consume before the next decode. */
}
int16_t *app_mp3_decoder_record_buffer(void)
{
    return s_workspace.record; /* 只借给唯一音频任务的录音队列，存储请求仍复制进自有邮箱。 */
}
