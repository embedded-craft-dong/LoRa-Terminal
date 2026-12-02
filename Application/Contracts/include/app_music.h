#ifndef APP_MUSIC_H
#define APP_MUSIC_H
#include <stdbool.h>
#include <stdint.h>
#define APP_MUSIC_MAX_TRACKS 16U
#define APP_MUSIC_NAME_BYTES 90U /* music/ + name + NUL fits the storage path. */
typedef enum {
    APP_MUSIC_IDLE, APP_MUSIC_SCANNING, APP_MUSIC_LOADING,
    APP_MUSIC_PLAYING, APP_MUSIC_PAUSED, APP_MUSIC_ERROR
} app_music_state_t;
typedef enum {
    APP_MUSIC_ERROR_NONE, APP_MUSIC_ERROR_STORAGE, APP_MUSIC_ERROR_FORMAT,
    APP_MUSIC_ERROR_DEVICE, APP_MUSIC_ERROR_UNDERRUN, APP_MUSIC_ERROR_BUSY
} app_music_error_t;
typedef struct { char name[APP_MUSIC_NAME_BYTES]; } app_music_track_t;
typedef enum {
    APP_MUSIC_ONCE, APP_MUSIC_REPEAT_ONE, APP_MUSIC_REPEAT_ALL, APP_MUSIC_SHUFFLE,
    APP_MUSIC_MODE_COUNT
} app_music_mode_t;
typedef struct {
    app_music_state_t state;
    app_music_error_t error;
    uint8_t mode; /* 使用短枚举后的对齐空隙，ARM快照仍为36字节。 */
    uint32_t played_ms, total_ms, sample_rate;
    uint32_t track_epoch, seek_target_ms; /* 拖动绑定本次播放，换曲/重播使旧手势失效。 / Gesture identity. */
    uint16_t track_count, selected;
    uint8_t volume, channels;
    bool duration_known, scan_complete, library_full;
    bool indexing, seeking;
    uint8_t index_percent;
} app_music_snapshot_t;
typedef enum {
    APP_MUSIC_STAGE_NONE, APP_MUSIC_STAGE_OPEN, APP_MUSIC_STAGE_INDEX,
    APP_MUSIC_STAGE_READ, APP_MUSIC_STAGE_DECODE, APP_MUSIC_STAGE_OUTPUT,
    APP_MUSIC_STAGE_SEEK, APP_MUSIC_STAGE_CLOSE, APP_MUSIC_STAGE_MEDIA
} app_music_stage_t;
typedef struct {
    app_music_stage_t error_stage;
    uint32_t underruns, decode_peak_us, io_peak_ms, step_gap_peak_ms;
    uint32_t decoded_frames, read_bytes, frame_offset, read_offset;
    uint32_t buffered_frames, backend_status;
    uint32_t first_file_error, first_file_op, first_file_wait_ms;
} app_music_diag_t;
bool app_music_diag_read(app_music_diag_t *out);
/* 松手提交一次；target_ms按编码PCM时间，epoch不匹配则拒绝；暂停定位不启DMA。
 * Submit once on release. Reject stale gestures; a paused seek remains silent. */
bool app_music_seek(uint32_t target_ms, uint32_t track_epoch);
/* Commands copy their arguments; only the audio task accesses the decoder/SD/DMA.
 * 命令不直接操作硬件；曲库来自SD的music目录，最多16曲，完整UTF-8名字按字节限长。 */
bool app_music_library_refresh(void);
bool app_music_library_read(unsigned index, app_music_track_t *out);
bool app_music_read(app_music_snapshot_t *out);
bool app_music_play(unsigned index);
/* 只改变自然播放结束后的选择；暂停/停止/故障均不会自动重启。 */
bool app_music_set_mode(unsigned mode);
bool app_music_pause(bool paused);
bool app_music_next(int direction);
void app_music_stop(void);
void app_music_volume(uint8_t percent);
/* Audio-owner integration; no separate music task. / 音频任务内部入口。 */
bool app_music_start(void);
bool app_music_busy(void);
bool app_music_service_step(bool other_audio_busy);
#endif
