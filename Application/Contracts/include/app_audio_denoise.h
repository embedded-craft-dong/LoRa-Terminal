#ifndef APP_AUDIO_DENOISE_H
#define APP_AUDIO_DENOISE_H
#include <stdbool.h>
#include <stdint.h>
/* UI/console选择只在下一次begin生效；活动PCM块不能被其他线程改配置。 */
void app_audio_denoise_enable(bool enabled);
bool app_audio_denoise_enabled(void);
/* 以下仅audio owner调用；固定72字节历史，不分配堆或借用录音池。 */
bool app_audio_denoise_begin(uint32_t rate);
void app_audio_denoise_block(int16_t *pcm); /* Exactly 256 samples; no lookahead or speech gate. */
void app_audio_denoise_rewind(void); /* 清空固定滤波历史，无文件访问。 */
void app_audio_denoise_end(void);
bool app_audio_denoise_diag(char *out,uint16_t capacity);
#endif
