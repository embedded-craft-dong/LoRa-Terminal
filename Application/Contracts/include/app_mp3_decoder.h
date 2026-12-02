#ifndef APP_MP3_DECODER_H
#define APP_MP3_DECODER_H
#include <stdint.h>

/* 解码工作区只属于音频任务，不能并发调用。 / One audio-task owner, non-reentrant. */
enum { APP_MP3_MAX_FRAME_SAMPLES = 1152, APP_MP3_MAX_PCM_SAMPLES = 2304 };
enum { APP_MP3_RECORD_SAMPLES = 13568 }; /* 录音可借用53个256样本块；与decoder/PCM/scratch互斥，不扩展CCM占用。 */
typedef struct
{
    uint32_t consumed_bytes; /* 包括跳过的同步字节；零PCM时也必须前移。 / Includes skipped sync bytes. */
    uint32_t sample_rate; /* 每声道每秒的采样数。 / Samples per second per channel. */
    uint16_t channels; /* 单声道1，交织立体声2。 / Mono 1 or interleaved stereo 2. */
    uint16_t bitrate_kbps; /* 仅当前帧码率，不能据此伪造VBR总时长。 / Current frame only. */
    uint16_t layer; /* 只允许MPEG Layer III。 / Only MPEG Layer III is supported. */
} app_mp3_frame_t;

void app_mp3_decoder_reset(void); /* 换文件必须清空储蓄池。 / Clear the bit reservoir between files. */
/* 返回每声道样本数；0表示未产出，-1表示调用或格式错误。 / Samples per channel, 0 pending, -1 error. */
int app_mp3_decoder_decode(const uint8_t *data, unsigned bytes, app_mp3_frame_t *frame);
/* 借用到下一次decode/reset；CCM指针不可交给DMA。 / Borrow until decode/reset; not DMA accessible. */
const int16_t *app_mp3_decoder_pcm(void);
/* 仅audio owner在录音模式借用；写入后旧decoder/PCM全部失效，下一首音乐必须reset。
 * CPU-only CCM loan, never pass it to DMA; recording must drain before decoding resumes. */
int16_t *app_mp3_decoder_record_buffer(void);
#endif
