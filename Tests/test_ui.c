/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_ui.c
 * ZH: ui 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for ui.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#undef assert
#define assert(condition) do { if (!(condition)) { fprintf(stderr, "ASSERT %s:%d: %s\n", __FILE__, __LINE__, #condition); exit(3); } } while (0)
#include "../Application/Presentation/src/app_ui.c"
#include "app_links.h"
#include "app_usb_storage.h"
#include "app_cloud.h"
#include "app_media.h"
#include "app_logic.h"
#include "app_update.h"
#include "key_mapping.h"
/* 记录实际UI请求，不在替身中偷偷执行满亮映射。 / Observe UI requests without hiding errors behind a mock override. */
static uint8_t mock_saved_brightness = 65U, mock_backlight;
static unsigned mock_brightness_writes, mock_backlight_calls;
static bool mock_focus_testing, mock_life_ready=true;
static LifeNote mock_focus_notes[LIFE_NOTES];
static unsigned mock_focus_starts, mock_clock_seconds;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：推进一个状态机步骤（app_weather_cache_step）。
 * EN: Host test fixtures and assertions for ui: advance one state-machine step (app_weather_cache_step).
 * 返回类型 / Return type: void
 */
void app_weather_cache_step(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：判断空闲状态（app_weather_cache_idle）。
 * EN: Host test fixtures and assertions for ui: check idle state (app_weather_cache_idle).
 * 返回类型 / Return type: bool
 */
bool app_weather_cache_idle(void)
{
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：读取（app_weather_cache_read）。
 * EN: Host test fixtures and assertions for ui: read (app_weather_cache_read).
 * 参数 / Parameters: char *p, unsigned n, uint32_t *s
 * 返回类型 / Return type: bool
 */
bool app_weather_cache_read(char *p, unsigned n, uint32_t *s)
{
    (void)p;
    (void)n;
    (void)s;
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：推进一个状态机步骤（app_life_step）。
 * EN: Host test fixtures and assertions for ui: advance one state-machine step (app_life_step).
 * 参数 / Parameters: uint32_t now
 * 返回类型 / Return type: void
 */
void app_life_step(uint32_t now)
{
    (void)now;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：判断空闲状态（app_life_idle）。
 * EN: Host test fixtures and assertions for ui: check idle state (app_life_idle).
 * 返回类型 / Return type: bool
 */
bool app_life_idle(void)
{
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_life_loaded；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_loaded in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_life_loaded(void)
{
    return mock_life_ready;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_life_dirty；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_dirty in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_life_dirty(void)
{
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_life_error；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_error in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_life_error(void)
{
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_life_revision；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_revision in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: unsigned
 */
unsigned app_life_revision(void)
{
    return 1;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_life_note；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_note in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned i, LifeNote *n
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_life_note(unsigned i, LifeNote *n)
{
    if(mock_focus_testing){if(i>=LIFE_NOTES)return false;*n=mock_focus_notes[i];return true;}
    (void)i;
    memset(n, 0, sizeof(*n));
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：保存（app_life_save）。
 * EN: Host test fixtures and assertions for ui: save (app_life_save).
 * 参数 / Parameters: unsigned i, const char *t, uint32_t due
 * 返回类型 / Return type: bool
 */
bool app_life_save(unsigned i, const char *t, uint32_t due)
{
    (void)i;
    (void)t;
    (void)due;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_life_delete；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_delete in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned i
 * 返回类型 / Return type: bool
 */
bool app_life_delete(unsigned i)
{
    if(mock_focus_testing&&i<LIFE_NOTES)memset(&mock_focus_notes[i],0,sizeof(LifeNote));
    (void)i;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_life_messages；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_messages in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: unsigned
 */
unsigned app_life_messages(void)
{
    return 0;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_life_message；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_message in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned i, LifeMessage *m
 * 返回类型 / Return type: bool
 */
bool app_life_message(unsigned i, LifeMessage *m)
{
    (void)i;
    (void)m;
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：读取（app_life_mark_read）。
 * EN: Host test fixtures and assertions for ui: read (app_life_mark_read).
 * 返回类型 / Return type: void
 */
void app_life_mark_read(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：更新（app_transfer_arm_update）。
 * EN: Host test fixtures and assertions for ui: update (app_transfer_arm_update).
 * 返回类型 / Return type: bool
 */
bool app_transfer_arm_update(void)
{
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_cloud_transcribe；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_transcribe in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *p, const char *k
 * 返回类型 / Return type: bool
 */
bool app_cloud_transcribe(const char *p, const char *k)
{
    (void)p;
    (void)k;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_cloud_download；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_download in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *url
 * 返回类型 / Return type: bool
 */
bool app_cloud_download(const char *url)
{
    (void)url;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：检查（app_update_check）。
 * EN: Host test fixtures and assertions for ui: check (app_update_check).
 * 返回类型 / Return type: bool
 */
bool app_update_check(void)
{
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：更新（app_update_install）。
 * EN: Host test fixtures and assertions for ui: update (app_update_install).
 * 返回类型 / Return type: bool
 */
bool app_update_install(void)
{
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：请求取消（app_update_cancel）。
 * EN: Host test fixtures and assertions for ui: request cancellation (app_update_cancel).
 * 返回类型 / Return type: void
 */
void app_update_cancel(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：读取（app_update_read）。
 * EN: Host test fixtures and assertions for ui: read (app_update_read).
 * 参数 / Parameters: app_update_snapshot_t *v
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_update_read(app_update_snapshot_t *v)
{
    memset(v, 0, sizeof(*v));
    v->current_version = 14;
    v->confirmed = true;
    return true;
}
static FILE *font_file;
static app_file_request_t font_request;
static const char *mock_lrc_text;
static unsigned mock_lrc_offset,mock_lrc_opens,mock_lrc_closes;
static bool mock_lrc_pending,mock_lrc_open,mock_lrc_delay;
static app_file_request_t mock_lrc_request;
static bool font_pending;
static unsigned font_submissions;
static unsigned font_fault;
static uint32_t font_generation;
static app_file_request_t mock_media_request;
static bool mock_media_pending;
static bool mock_media_execute(app_file_request_t *q, app_file_reply_t *a);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 复制文件请求到空闲邮箱；成功仅表示入队，不表示文件操作完成。
 * EN: Copy a request into an idle mailbox; acceptance does not mean file I/O completed.
 * 参数 / Parameters: app_storage_client_t id, const app_file_request_t *q
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert
 */
bool app_storage_submit(app_storage_client_t id, const app_file_request_t *q)
{
    if(id==APP_STORAGE_LYRICS){assert(!mock_lrc_pending);mock_lrc_request=*q;mock_lrc_pending=true;return true;}
    if (id == APP_STORAGE_MEDIA)
    {
        assert(!mock_media_pending);
        mock_media_request = *q;
        mock_media_pending = true;
        return true;
    }
    assert(id == APP_STORAGE_FONT && !font_pending);
    font_request = *q;
    font_pending = true;
    ++font_submissions;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 只取走已完成邮箱中的回复，随后通道才重新可用。
 * EN: Consume a completed reply before the mailbox can be reused.
 * 参数 / Parameters: app_storage_client_t id, app_file_reply_t *a
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert, memset, strcmp, fopen, fseek, fread, fclose
 */
bool app_storage_take(app_storage_client_t id, app_file_reply_t *a)
{
    if(id==APP_STORAGE_LYRICS) {
        if(!mock_lrc_pending || mock_lrc_delay)return false;
        mock_lrc_pending=false;memset(a,0,sizeof(*a));a->generation=mock_lrc_request.generation;
        if(a->generation!=font_generation){mock_lrc_open=false;a->status=APP_FILE_STALE_MEDIA;return true;}
        switch(mock_lrc_request.operation) {
        case APP_FILE_OPEN_READ:
            assert(!mock_lrc_open);++mock_lrc_opens;
            assert(strstr(mock_lrc_request.path,"music/")==mock_lrc_request.path && strstr(mock_lrc_request.path,".lrc"));
            if(!mock_lrc_text){a->status=APP_FILE_BACKEND_ERROR;break;}
            mock_lrc_open=true;mock_lrc_offset=0;a->file_size_bytes=(uint32_t)strlen(mock_lrc_text);break;
        case APP_FILE_READ:
            assert(mock_lrc_open);a->size_bytes=(uint16_t)(strlen(mock_lrc_text)-mock_lrc_offset);
            if(a->size_bytes>mock_lrc_request.size_bytes)a->size_bytes=mock_lrc_request.size_bytes;
            memcpy(a->data,mock_lrc_text+mock_lrc_offset,a->size_bytes);mock_lrc_offset+=a->size_bytes;break;
        case APP_FILE_CLOSE:assert(mock_lrc_open);mock_lrc_open=false;++mock_lrc_closes;break;
        default:assert(0);
        }
        return true;
    }
    if (id == APP_STORAGE_MEDIA)
    {
        if (!mock_media_pending)
            return false;
        mock_media_pending = false;
        mock_media_execute(&mock_media_request, a);
        a->generation = mock_media_request.generation;
        return true;
    }
    assert(id == APP_STORAGE_FONT);
    if (!font_pending)
        return false;
    font_pending = false;
    memset(a, 0, sizeof(*a));
    a->status = APP_FILE_OK;
    a->generation = font_request.generation;
    if (font_request.generation != font_generation)
    {
        a->status = APP_FILE_STALE_MEDIA;
        return true;
    }
    switch (font_request.operation)
    {
    case APP_FILE_OPEN_READ:
        assert(!font_file && !strcmp(font_request.path, "fonts/cjk16.bin"));
        if (font_fault == 1U)
        {
            a->status = APP_FILE_BACKEND_ERROR;
            break;
        }
        font_file = fopen("../../Assets/Fonts/cjk16.bin", "rb");
        assert(font_file);
        a->file_size_bytes = 681488U;
        break;
    case APP_FILE_READ_AT:
        assert(font_file);
        assert(!fseek(font_file, (long)font_request.offset_bytes, SEEK_SET));
        a->size_bytes = (uint16_t)fread(a->data, 1, font_request.size_bytes, font_file);
        if (font_fault == 3U)
            a->size_bytes = 31U;
        break;
    case APP_FILE_READ:
        assert(font_file);
        a->size_bytes = (uint16_t)fread(a->data, 1, font_request.size_bytes, font_file);
        if (font_fault == 2U)
            a->data[8] ^= 1U; /* Correct magic, incompatible glyph geometry. */
        break;
    case APP_FILE_CLOSE:
        assert(font_file);
        fclose(font_file);
        font_file = NULL;
        break;
    default:
        assert(0);
    }
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_media_acquire；具体数据流见下面的调用和返回分支。
 * EN: Helper app_media_acquire in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: app_media_owner_t o
 * 返回类型 / Return type: bool
 */
/* The actual media lease implementation is linked; no always-success lease stub. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_media_release；具体数据流见下面的调用和返回分支。
 * EN: Helper app_media_release in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: app_media_owner_t o
 * 返回类型 / Return type: void
 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_logic_capture；具体数据流见下面的调用和返回分支。
 * EN: Helper app_logic_capture in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
static unsigned mock_logic_sequence, mock_logic_rate = 100000U;
static uint8_t mock_logic_trace[APP_LOGIC_SAMPLES];
static bool mock_logic_trace_valid;
static void mock_i2c_transaction(void)
{
    unsigned at=10, byte, bit, k;
    const unsigned words[2]={0x88U,0xABU};
    memset(mock_logic_trace,3,sizeof(mock_logic_trace));
    for(k=0;k<5;++k) mock_logic_trace[at++]=1U; /* SDA下降时SCL保持高，形成START。 */
    for(byte=0;byte<2;++byte) for(bit=0;bit<9;++bit) {
        uint8_t data=(uint8_t)(bit<8 ? ((words[byte]>>(7U-bit))&1U) : byte);
        for(k=0;k<5;++k) mock_logic_trace[at++]=(uint8_t)(data<<1);
        for(k=0;k<5;++k) mock_logic_trace[at++]=(uint8_t)((data<<1)|1U);
    }
    for(k=0;k<5;++k) mock_logic_trace[at++]=0;
    for(k=0;k<5;++k) mock_logic_trace[at++]=1;
    mock_logic_trace_valid=true;
}
bool app_logic_capture_at(uint32_t rate)
{
    mock_logic_rate = rate; ++mock_logic_sequence; return true;
}
uint32_t app_logic_sequence(void) { return mock_logic_sequence; }
uint32_t app_logic_sample_hz(void) { return mock_logic_rate; }
uint8_t app_logic_levels(void) { return 8U; }
bool app_logic_capture(void)
{
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_logic_count；具体数据流见下面的调用和返回分支。
 * EN: Helper app_logic_count in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint16_t
 */
uint16_t app_logic_count(void)
{
    return APP_LOGIC_SAMPLES;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：复制（app_logic_copy）。
 * EN: Host test fixtures and assertions for ui: copy (app_logic_copy).
 * 参数 / Parameters: uint16_t offset, uint16_t count, uint8_t *out
 * 返回类型 / Return type: bool
 */
bool app_logic_copy(uint16_t offset, uint16_t count, uint8_t *out)
{
    unsigned i;
    for (i = 0; i < count; ++i)
        out[i] = mock_logic_trace_valid ? mock_logic_trace[offset+i] : (uint8_t)((offset + i) & 15U);
    return true;
}
static app_power_snapshot_t mock_power;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：读取（app_power_read）。
 * EN: Host test fixtures and assertions for ui: read (app_power_read).
 * 参数 / Parameters: app_power_snapshot_t *v
 * 返回类型 / Return type: bool
 */
bool app_power_read(app_power_snapshot_t *v)
{
    *v = mock_power;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_power_request；具体数据流见下面的调用和返回分支。
 * EN: Helper app_power_request in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: app_power_mode_t m
 * 返回类型 / Return type: bool
 */
bool app_power_request(app_power_mode_t m)
{
    mock_power.mode = m;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_power_activity；具体数据流见下面的调用和返回分支。
 * EN: Helper app_power_activity in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 */
void app_power_activity(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_power_wake；具体数据流见下面的调用和返回分支。
 * EN: Helper app_power_wake in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 */
void app_power_wake(void)
{
    mock_power.mode = APP_POWER_ACTIVE;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 仅接受本轮epoch的任务确认，并把任务编号对应位置1。
 * EN: Accept an acknowledgement only for the current epoch and set the task bit.
 * 参数 / Parameters: app_task_id_t t, uint32_t e
 * 返回类型 / Return type: void
 */
void app_power_ack(app_task_id_t t, uint32_t e)
{
    (void)t;
    (void)e;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_power_port_usb；具体数据流见下面的调用和返回分支。
 * EN: Helper app_power_port_usb in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: bool e
 * 返回类型 / Return type: void
 */
static unsigned mock_usb_stops;
void app_power_port_usb(bool e)
{
    if (!e) ++mock_usb_stops;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_power_port_display；具体数据流见下面的调用和返回分支。
 * EN: Helper app_power_port_display in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: bool e
 * 返回类型 / Return type: bool
 */
bool app_power_port_display(bool e)
{
    (void)e;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：判断空闲状态（app_settings_idle）。
 * EN: Host test fixtures and assertions for ui: check idle state (app_settings_idle).
 * 返回类型 / Return type: bool
 */
bool app_settings_idle(void)
{
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：推进一个状态机步骤（app_settings_step）。
 * EN: Host test fixtures and assertions for ui: advance one state-machine step (app_settings_step).
 * 返回类型 / Return type: void
 */
void app_settings_step(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：读取（app_settings_read）。
 * EN: Host test fixtures and assertions for ui: read (app_settings_read).
 * 参数 / Parameters: app_settings_snapshot_t *v
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset, app_preferences_defaults
 */
bool app_settings_read(app_settings_snapshot_t *v)
{
    memset(v, 0, sizeof(*v));
    app_preferences_defaults(&v->value);
    v->value.brightness = mock_saved_brightness;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：更新（app_settings_update）。
 * EN: Host test fixtures and assertions for ui: update (app_settings_update).
 * 参数 / Parameters: const app_preferences_t *v, unsigned mask
 * 返回类型 / Return type: bool
 */
bool app_settings_update(const app_preferences_t *v, unsigned mask)
{
    if (mask & APP_SETTING_BRIGHTNESS)
    {
        ++mock_brightness_writes;
        mock_saved_brightness = v->brightness;
    }
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_cloud_weather_at；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_weather_at in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: const app_city_t *v
 * 返回类型 / Return type: bool
 */
bool app_cloud_weather_at(const app_city_t *v)
{
    (void)v;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：校验有效性（app_storage_path_valid）。
 * EN: Host test fixtures and assertions for ui: validate (app_storage_path_valid).
 * 参数 / Parameters: const char *p
 * 返回类型 / Return type: bool
 */
bool app_storage_path_valid(const char *p)
{
    return p && p[0];
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：轮询推进（app_media_poll）。
 * EN: Host test fixtures and assertions for ui: poll/advance (app_media_poll).
 * 返回类型 / Return type: void
 */
static char csv_data[80000];
static unsigned csv_bytes;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 提交一次媒体事务并让出CPU等待回复；最多等待4秒，超时后隔离旧事务而不是立即复用。
 * EN: Submit one media request and yield while waiting; after four seconds quarantine the old transaction.
 * 参数 / Parameters: app_file_request_t *q, app_file_reply_t *a
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset, assert, memcpy, strcmp, strcpy
 */
static bool mock_media_execute(app_file_request_t *q, app_file_reply_t *a)
{
    static unsigned entry;
    static bool books;
    unsigned i;
    memset(a, 0, sizeof(*a));
    a->status = APP_FILE_OK;
    if (q->operation == APP_FILE_CREATE_NEW)
        csv_bytes = 0U;
    if (q->operation == APP_FILE_WRITE)
    {
        assert(csv_bytes + q->size_bytes < sizeof(csv_data));
        memcpy(csv_data + csv_bytes, q->data, q->size_bytes);
        csv_bytes += q->size_bytes;
        csv_data[csv_bytes] = 0;
        a->size_bytes = q->size_bytes;
    }
    if (q->operation == APP_FILE_DIR_OPEN)
    {
        entry = 0U;
        books = !strcmp(q->path, "books");
    }
    if (books)
    {
        if (q->operation == APP_FILE_DIR_NEXT && entry++ == 0U)
        {
            strcpy((char *)a->data, "test.txt");
            a->size_bytes = 8U;
        }
        if (q->operation == APP_FILE_OPEN_READ)
            a->file_size_bytes = 960U;
        if (q->operation == APP_FILE_READ_AT)
        {
            a->size_bytes = (uint16_t)(960U - q->offset_bytes);
            if (a->size_bytes > q->size_bytes)
                a->size_bytes = q->size_bytes;
            memset(a->data, q->offset_bytes ? 'B' : 'A', a->size_bytes);
        }
        return true;
    }
    if (q->operation == APP_FILE_DIR_NEXT && entry++ == 0U)
    {
        strcpy((char *)a->data, "test.r56");
        a->size_bytes = 8U;
    }
    if (q->operation == APP_FILE_OPEN_READ)
        a->file_size_bytes = 153612U;
    if (q->operation == APP_FILE_READ)
    {
        uint8_t h[12] = {'R', '5', '6', '5', 240, 0, 64, 1};
        memcpy(a->data, h, 12U);
        a->size_bytes = 12U;
    }
    if (q->operation == APP_FILE_READ_AT)
    {
        a->size_bytes = q->size_bytes;
        for (i = 0U; i < q->size_bytes; i += 2U)
        {
            unsigned pixel = (q->offset_bytes - 12U + i) / 2U;
            uint16_t color = (pixel % 240U < 120U) ? 0xF800U : 0x001FU;
            a->data[i] = (uint8_t)color;
            a->data[i + 1U] = (uint8_t)(color >> 8);
        }
    }
    if (q->operation == APP_FILE_READ_AT_BULK)
    {
        static const uint8_t header[12] = {'R','5','6','5',240,0,64,1};
        assert(q->read_buffer && q->size_bytes <= APP_STORAGE_BULK_BYTES);
        assert(q->offset_bytes + q->size_bytes <= 153612U);
        for (i = 0; i < q->size_bytes; ++i)
        {
            uint32_t offset = q->offset_bytes + i;
            uint16_t color = ((offset - 12U) / 2U % 240U < 120U) ? 0xF800U : 0x001FU;
            q->read_buffer[i] = offset < 12U ? header[offset] :
                (uint8_t)(color >> ((offset & 1U) * 8U));
        }
        a->size_bytes = q->size_bytes;
    }
    return true;
}
static uint32_t s_now;
static uint16_t frame[320 * 320];
static uint8_t remote_capture[180000];
static unsigned remote_capture_size;
static bool remote_port_blocked;
bool app_console_port_send(const char *data,uint16_t n) {
    if(remote_port_blocked)return false;
    assert(remote_capture_size+n<=sizeof(remote_capture));
    memcpy(remote_capture+remote_capture_size,data,n);remote_capture_size+=n;return true;
}
bool app_display_read_row(uint16_t y,uint16_t *pixels,uint16_t width) {
    assert(y<320 && width<=320);app_display_wait();
    memcpy(pixels,frame+y*320,width*2);return true;
}
static unsigned remote_read_calls;
bool app_display_read_span(uint16_t x,uint16_t y,uint16_t *pixels,uint16_t count) {
    assert(y<320 && x+count<=320);app_display_wait();++remote_read_calls;
    memcpy(pixels,frame+y*320+x,count*2);return true;
}
/* 实际LVGL输出计数和延迟DMA替身；这些缓冲仅存在于主机测试。 / Flush counts and delayed-DMA storage are host-test-only. */
static unsigned display_flushes, display_waits, display_completions, display_overlaps;
static bool display_deferred, display_pending;
static const uint16_t *display_source, *display_other;
static uint16_t display_saved[320 * 8], display_other_saved[320 * 8];
static uint16_t display_x, display_y, display_w, display_h;
static app_display_done_fn display_done;
static void *display_context;
static uint32_t diagnostic_free_heap = 6000U;
static uint16_t monitor_audio_level;
static app_sensor_snapshot_t monitor_sensor;

/* 归还缓冲前核对DMA源未被LVGL重用；另一半允许并行绘制。 / Verify source ownership before releasing it; the other half may render. */
static void complete_display(void)
{
    unsigned row;
    if (!display_pending)
        return;
    assert(!memcmp(display_source, display_saved, display_w * display_h * sizeof(uint16_t)));
    if (memcmp(display_other, display_other_saved, sizeof(display_other_saved)))
        ++display_overlaps;
    for (row = 0; row < display_h; ++row)
        memcpy(frame + (display_y + row) * 320 + display_x,
               display_source + row * display_w, display_w * sizeof(uint16_t));
    display_pending = false;
    ++display_completions;
    display_done(true, display_context);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_platform_time_ms；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_time_ms in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 */
uint32_t app_platform_time_ms(void)
{
    return s_now;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 osDelay；具体数据流见下面的调用和返回分支。
 * EN: Helper osDelay in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: uint32_t ms
 * 返回类型 / Return type: void
 */
void osDelay(uint32_t ms)
{
    s_now += ms;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：启动/初始化（app_platform_display_start）。
 * EN: Host test fixtures and assertions for ui: start/initialize (app_platform_display_start).
 * 返回类型 / Return type: bool
 */
bool app_platform_display_start(void)
{
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：读取（app_platform_touch_read）。
 * EN: Host test fixtures and assertions for ui: read (app_platform_touch_read).
 * 参数 / Parameters: app_touch_sample_t *s
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
static app_touch_sample_t mock_touch;
static bool mock_touch_valid = true;
static bool mock_touch_idle;
static unsigned mock_touch_reads, mock_record_quiet;
bool app_platform_touch_idle(void) { return mock_touch_idle; }
bool app_platform_touch_read(app_touch_sample_t *s)
{
    ++mock_touch_reads; *s = mock_touch;
    if (!mock_touch_valid) memset(s,0,sizeof(*s));
    return mock_touch_valid;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_platform_rotate；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_rotate in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: bool landscape
 * 返回类型 / Return type: bool
 */
bool app_platform_rotate(bool landscape)
{
    (void)landscape;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_platform_backlight；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_backlight in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t value
 * 返回类型 / Return type: void
 */
void app_platform_backlight(uint8_t value)
{
    mock_backlight = value;
    ++mock_backlight_calls;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_platform_fault；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_fault in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: uint32_t reason
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: abort
 */
void app_platform_fault(uint32_t reason)
{
    (void)reason;
    abort();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_display_flush；具体数据流见下面的调用和返回分支。
 * EN: Helper app_display_flush in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: uint16_t x, uint16_t y, uint16_t w, uint16_t h, const uint16_t *p, app_display_done_fn done, void *ctx
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memcpy, done
 */
bool app_display_flush(uint16_t x, uint16_t y, uint16_t w, uint16_t h, const uint16_t *p,
                       app_display_done_fn done, void *ctx)
{
    unsigned row;
    assert(!display_pending); /* 第二笔传输必须先等待第一笔完成。 / A new transfer must wait for the previous one. */
    ++display_flushes;
    if (display_deferred)
    {
        assert(p == (const uint16_t *)s_pixels || p == (const uint16_t *)&s_pixels[320U * 8U]);
        assert((unsigned)w * h <= 320U * 8U);
        display_source = p;
        display_other = p == (const uint16_t *)s_pixels ? (const uint16_t *)&s_pixels[320U * 8U] : (const uint16_t *)s_pixels;
        memcpy(display_saved, p, w * h * sizeof(uint16_t));
        memcpy(display_other_saved, display_other, sizeof(display_other_saved));
        display_x = x; display_y = y; display_w = w; display_h = h;
        display_done = done; display_context = ctx;
        display_pending = true;
        return true;
    }
    for (row = 0; row < h; row++)
        memcpy(frame + (y + row) * 320 + x, p + row * w, w * 2);
    done(true, ctx);
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_display_process；具体数据流见下面的调用和返回分支。
 * EN: Helper app_display_process in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 */
void app_display_process(void)
{
    complete_display();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_display_wait；具体数据流见下面的调用和返回分支。
 * EN: Helper app_display_wait in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 */
void app_display_wait(void)
{
    ++display_waits;
    complete_display();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：接收（app_runtime_receive）。
 * EN: Host test fixtures and assertions for ui: receive (app_runtime_receive).
 * 参数 / Parameters: app_event_t *e
 * 返回类型 / Return type: bool
 */
bool app_runtime_receive(app_event_t *e)
{
    (void)e;
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_runtime_progress；具体数据流见下面的调用和返回分支。
 * EN: Helper app_runtime_progress in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: app_task_id_t t
 * 返回类型 / Return type: void
 */
void app_runtime_progress(app_task_id_t t)
{
    (void)t;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：读取（app_runtime_storage_read）。
 * EN: Host test fixtures and assertions for ui: read (app_runtime_storage_read).
 * 参数 / Parameters: app_storage_snapshot_t *s
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memset
 */
void app_runtime_storage_read(app_storage_snapshot_t *s)
{
    memset(s, 0, sizeof(*s));
    s->state = APP_STORAGE_READY;
    s->generation = font_generation;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：读取（app_sensors_read）。
 * EN: Host test fixtures and assertions for ui: read (app_sensors_read).
 * 参数 / Parameters: app_sensor_snapshot_t *s
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_sensors_read(app_sensor_snapshot_t *s)
{
    *s = monitor_sensor;
    return true;
}
static unsigned mock_zero_requests;
static bool mock_zero_reset;
bool app_sensors_zero_request(bool reset) { ++mock_zero_requests; mock_zero_reset=reset; return true; }
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：读取（app_clock_read）。
 * EN: Host test fixtures and assertions for ui: read (app_clock_read).
 * 参数 / Parameters: app_datetime_t *t
 * 返回类型 / Return type: bool
 */
static bool mock_clock_valid;
bool app_clock_read(app_datetime_t *t)
{
    if (!mock_clock_valid) return false;
    memset(t,0,sizeof(*t));t->year=2026;t->month=10;t->day=30;t->hour=13;t->minute=48;t->second=12;t->weekday=5;
    {unsigned value=48U*60U+12U+mock_clock_seconds;t->hour+=value/3600U;t->minute=value/60U%60U;t->second=value%60U;}
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：轮询推进（app_console_poll）。
 * EN: Host test fixtures and assertions for ui: poll/advance (app_console_poll).
 * 返回类型 / Return type: void
 */
void app_console_poll(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_audio_record_voice；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_record_voice in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
static unsigned mock_voice_starts;
bool app_audio_record_voice(void)
{
    ++mock_voice_starts;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_audio_record；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_record in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_audio_record(void)
{
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：请求停止（app_audio_stop）。
 * EN: Host test fixtures and assertions for ui: request stop (app_audio_stop).
 * 返回类型 / Return type: void
 */
static unsigned mock_audio_stops, mock_record_ui_ready;
void app_audio_stop(void)
{
    ++mock_audio_stops;
}
void app_audio_record_ui_ready(void) { ++mock_record_ui_ready; }
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_audio_play；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_play in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *p
 * 返回类型 / Return type: bool
 */
static unsigned mock_pet_greetings;
bool app_audio_pet_greeting(void) { ++mock_pet_greetings; return true; }
bool app_audio_play(const char *p)
{
    (void)p;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_audio_volume；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_volume in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t v
 * 返回类型 / Return type: void
 */
void app_audio_volume(uint8_t v)
{
    app_music_volume(v);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：读取（app_audio_read）。
 * EN: Host test fixtures and assertions for ui: read (app_audio_read).
 * 参数 / Parameters: app_audio_snapshot_t *s
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
static bool mock_speaker = true, mock_speaker_reject, mock_audio_read_fail;
static bool mock_denoise=true;
void app_audio_denoise_enable(bool enabled){mock_denoise=enabled;}
bool app_audio_denoise_enabled(void){return mock_denoise;}
static unsigned mock_speaker_calls;
bool app_audio_set_speaker(bool enabled)
{
    ++mock_speaker_calls;
    if (mock_speaker_reject)
        return false;
    mock_speaker = enabled;
    return true;
}
unsigned app_audio_record_quiet(void) { return mock_record_quiet; }
bool app_audio_read(app_audio_snapshot_t *s)
{
    if (mock_audio_read_fail)
        return false;
    memset(s, 0, sizeof(*s));
    s->level = monitor_audio_level;
    s->speaker_enabled = mock_speaker;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：读取（app_links_read）。
 * EN: Host test fixtures and assertions for ui: read (app_links_read).
 * 参数 / Parameters: app_links_snapshot_t *s
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_links_read(app_links_snapshot_t *s)
{
    memset(s, 0, sizeof(*s));
    s->wifi_state = APP_WIFI_TIME_QUERY;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_links_wifi_power；具体数据流见下面的调用和返回分支。
 * EN: Helper app_links_wifi_power in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: bool on
 * 返回类型 / Return type: bool
 */
bool app_links_wifi_power(bool on)
{
    (void)on;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_links_wifi_join；具体数据流见下面的调用和返回分支。
 * EN: Helper app_links_wifi_join in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *a, const char *b
 * 返回类型 / Return type: bool
 */
bool app_links_wifi_join(const char *a, const char *b)
{
    (void)a;
    (void)b;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：发送/提交（app_links_send）。
 * EN: Host test fixtures and assertions for ui: send/submit (app_links_send).
 * 参数 / Parameters: const char *p
 * 返回类型 / Return type: bool
 */
bool app_links_send(const char *p)
{
    (void)p;
    return true;
}
bool app_links_radio_retry(void){return true;}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_cloud_question；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_question in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *q, const char *k
 * 返回类型 / Return type: bool
 */
bool app_cloud_question(const char *q, const char *k)
{
    (void)q;
    (void)k;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_cloud_weather；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_weather in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_cloud_weather(void)
{
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：请求取消（app_cloud_cancel）。
 * EN: Host test fixtures and assertions for ui: request cancellation (app_cloud_cancel).
 * 返回类型 / Return type: void
 */
void app_cloud_cancel(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：读取（app_cloud_read）。
 * EN: Host test fixtures and assertions for ui: read (app_cloud_read).
 * 参数 / Parameters: app_cloud_snapshot_t *s
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memcpy
 */
bool app_cloud_read(app_cloud_snapshot_t *s)
{
    unsigned i;
    s->state = APP_CLOUD_DONE;
    s->transcript = false;
    s->revision = 1;
    for (i = 0; i < 1365; i++)
        memcpy(s->text + i * 3, "中文测试" + (i % 4) * 3, 3);
    s->text[4095] = 0;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_hid_ready；具体数据流见下面的调用和返回分支。
 * EN: Helper app_hid_ready in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: int
 */
static int hid_ready_mock = 1, hid_leds_mock = 0, hid_accept_mock = 1;
static unsigned hid_release_count, hid_key_count;
static uint8_t hid_key_usage;
static uint16_t hid_consumer_usage;
static unsigned hid_mouse_press_count;
static uint8_t hid_mouse_buttons;
static int hid_wheel_sum, hid_move_sum;
int app_hid_leds(void) { return hid_ready_mock ? hid_leds_mock : -1; }
int app_hid_ready(void) { return hid_ready_mock; }
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：轮询推进（app_hid_poll）。
 * EN: Host test fixtures and assertions for ui: poll/advance (app_hid_poll).
 * 返回类型 / Return type: void
 */
void app_hid_poll(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_hid_release；具体数据流见下面的调用和返回分支。
 * EN: Helper app_hid_release in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 */
void app_hid_release(void)
{
    ++hid_release_count;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_hid_mouse；具体数据流见下面的调用和返回分支。
 * EN: Helper app_hid_mouse in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t b, int x, int y, int w
 * 返回类型 / Return type: int
 */
int app_hid_mouse(uint8_t b, int x, int y, int w)
{
    if (!hid_ready_mock || !hid_accept_mock) return 0;
    if(b) ++hid_mouse_press_count;
    hid_mouse_buttons = b;
    hid_wheel_sum += w; hid_move_sum += abs(x)+abs(y);
    return 1;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_hid_key；具体数据流见下面的调用和返回分支。
 * EN: Helper app_hid_key in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t key
 * 返回类型 / Return type: int
 */
int app_hid_key(uint8_t key)
{
    hid_key_usage = key; ++hid_key_count;
    return hid_ready_mock && hid_accept_mock;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_hid_chord；具体数据流见下面的调用和返回分支。
 * EN: Helper app_hid_chord in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t mod, uint8_t key
 * 返回类型 / Return type: int
 */
static unsigned hid_chord_count;
static uint8_t hid_last_modifier, hid_last_usage;
int app_hid_chord(uint8_t mod, uint8_t key)
{
    ++hid_chord_count;
    hid_last_modifier = mod;
    hid_last_usage = key;
    return hid_ready_mock && hid_accept_mock;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_hid_consumer；具体数据流见下面的调用和返回分支。
 * EN: Helper app_hid_consumer in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: uint16_t key
 * 返回类型 / Return type: int
 */
int app_hid_consumer(uint16_t key)
{
    hid_consumer_usage = key;
    return hid_ready_mock && hid_accept_mock;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 render；具体数据流见下面的调用和返回分支。
 * EN: Helper render in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_tick_inc, app_font_poll, lv_timer_handler
 */
static void render(void)
{
    unsigned i;
    for (i = 0; i < 20; i++)
    {
        s_now += 10;
        lv_tick_inc(10);
        app_font_poll(true);
        app_ui_media_poll();
        app_ui_navigation_poll();
        lv_timer_handler();
        app_display_process(); /* 模拟UI循环收取最后一笔DMA完成。 / Retire the final DMA as the UI loop does. */
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：保存（save）。
 * EN: Host test fixtures and assertions for ui: save (save).
 * 参数 / Parameters: const char *name
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: fopen, assert, fprintf, fwrite, fclose
 */
static void save(const char *name)
{
    FILE *f = fopen(name, "wb");
    unsigned x, y;
    assert(f);
    fprintf(f, "P6\n%u %u\n255\n", (unsigned)s_display_driver.hor_res,
            (unsigned)s_display_driver.ver_res);
    for (y = 0; y < (unsigned)s_display_driver.ver_res; y++)
        for (x = 0; x < (unsigned)s_display_driver.hor_res; x++)
        {
            uint16_t c = frame[y * 320 + x];
            uint8_t rgb[3] = {(uint8_t)(((c >> 11) & 31) * 255 / 31),
                              (uint8_t)(((c >> 5) & 63) * 255 / 63),
                              (uint8_t)((c & 31) * 255 / 31)};
            fwrite(rgb, 1, 3, f);
        }
    fclose(f);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 find_label；具体数据流见下面的调用和返回分支。
 * EN: Helper find_label in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_obj_t *parent, const char *text
 * 返回类型 / Return type: lv_obj_t *
 * 阅读下游调用 / Follow calls: lv_obj_check_type, strcmp, lv_label_get_text, lv_obj_get_child_cnt, lv_obj_get_child
 */
static lv_obj_t *find_label(lv_obj_t *parent, const char *text)
{
    unsigned i;
    if (lv_obj_check_type(parent, &lv_label_class) && !strcmp(lv_label_get_text(parent), text))
        return parent;
    for (i = 0U; i < lv_obj_get_child_cnt(parent); ++i)
    {
        lv_obj_t *found = find_label(lv_obj_get_child(parent, i), text);
        if (found)
            return found;
    }
    return NULL;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for ui: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: setbuf, lv_init, lv_disp_draw_buf_init, lv_disp_drv_init, assert, lv_disp_drv_register, app_ui_create, render, save, find_label ...
 */
static app_music_snapshot_t mock_music = {
    .state=APP_MUSIC_IDLE, .total_ms=180000, .sample_rate=44100, .track_epoch=1,
    .track_count=8, .volume=65, .channels=2, .duration_known=true, .scan_complete=true};
static unsigned mock_seek_calls;
static bool mock_cover_names;
static uint32_t mock_seek_target, mock_seek_epoch;
bool app_music_seek(uint32_t ms, uint32_t epoch)
{
    assert(epoch == mock_music.track_epoch);
    ++mock_seek_calls;
    mock_seek_target = ms;
    mock_seek_epoch = epoch;
    mock_music.seeking = true;
    mock_music.seek_target_ms = ms;
    return true;
}
bool app_music_library_refresh(void)
{
    mock_music.state = APP_MUSIC_IDLE;
    return true;
}
bool app_music_library_read(unsigned index, app_music_track_t *out)
{
    if (index >= mock_music.track_count)
        return false;
    if (mock_cover_names)
    {
        static const char *const names[] = {"01 Test Track A.mp3", "02 Test Track B.mp3",
            "03 Test Track C.mp3", "04 Test Track D.mp3", "05 Test Track E.mp3", "06 Test Track F.mp3"};
        snprintf(out->name, sizeof(out->name), "%s", names[index % 6U]);
    }
    else
        snprintf(out->name, sizeof(out->name), "%02u  Evening light.mp3", index + 1);
    return true;
}
bool app_music_read(app_music_snapshot_t *out)
{
    *out = mock_music;
    return true;
}
bool app_music_play(unsigned index)
{
    mock_music.selected = index;
    ++mock_music.track_epoch;
    mock_music.state = APP_MUSIC_PLAYING;
    return true;
}
bool app_music_set_mode(unsigned mode) { if(mode>=APP_MUSIC_MODE_COUNT)return false;mock_music.mode=(uint8_t)mode;return true; }
bool app_music_pause(bool paused)
{
    mock_music.state = paused ? APP_MUSIC_PAUSED : APP_MUSIC_PLAYING;
    return true;
}
bool app_music_next(int direction)
{
    mock_music.selected =
        (mock_music.selected + mock_music.track_count + direction) % mock_music.track_count;
    ++mock_music.track_epoch;
    return true;
}
void app_music_stop(void)
{
    mock_music.state = APP_MUSIC_IDLE;
}
void app_music_volume(uint8_t v)
{
    mock_music.volume = v;
}
static unsigned lowest_free = UINT32_MAX, allocation_min_free = UINT32_MAX, allocation_peak;
void *__real_lv_mem_alloc(size_t n);
void *__real_lv_mem_realloc(void *p, size_t n);
void __real_lv_mem_free(void *p);
static void allocation_observe(void)
{
    lv_mem_monitor_t m;
    lv_mem_monitor(&m);
    if (m.free_size < allocation_min_free)
        allocation_min_free = m.free_size;
    if (m.total_size - m.free_size > allocation_peak)
        allocation_peak = m.total_size - m.free_size;
}
void *__wrap_lv_mem_alloc(size_t n)
{
    void *p = __real_lv_mem_alloc(n);
    allocation_observe();
    return p;
}
void *__wrap_lv_mem_realloc(void *p, size_t n)
{
    p = __real_lv_mem_realloc(p, n);
    allocation_observe();
    return p;
}
void __wrap_lv_mem_free(void *p)
{
    allocation_observe();
    __real_lv_mem_free(p);
}
bool app_music_busy(void)
{
    return mock_music.state == APP_MUSIC_PLAYING || mock_music.state == APP_MUSIC_PAUSED ||
           mock_music.state == APP_MUSIC_LOADING;
}
static void memory_check(const char *phase)
{
    lv_mem_monitor_t m;
    lv_mem_monitor(&m);
    if (m.free_size < lowest_free)
        lowest_free = m.free_size;
    printf("MEM %s page=%u free=%lu largest=%lu peak=%lu frag=%u%%\n", phase, s_current,
           (unsigned long)m.free_size, (unsigned long)m.free_biggest_size,
           (unsigned long)m.max_used, m.frag_pct);
    assert(lv_mem_test() == LV_RES_OK);
    assert(m.free_size >= 1024U);
}
static void visit(app_ui_page_t page)
{
    s_pending = page;
    s_navigation_pending = true;
    app_ui_navigation_poll();
    assert(s_current == page);
    app_ui_links_refresh();
    app_ui_life_poll();
    app_ui_personal_poll();
    app_ui_desktop_poll();
    app_ui_monitor_poll();
    app_ui_measure_poll();
    app_ui_update_poll();
    app_ui_tools_poll();
    render();
    memory_check("mounted");
}
static lv_obj_t *find_type(lv_obj_t *parent, const lv_obj_class_t *kind)
{
    unsigned i;
    if (lv_obj_check_type(parent, kind))
        return parent;
    for (i = 0; i < lv_obj_get_child_cnt(parent); ++i)
    {
        lv_obj_t *found = find_type(lv_obj_get_child(parent, i), kind);
        if (found)
            return found;
    }
    return NULL;
}
static void click_text(const char *text)
{
    lv_obj_t *label = find_label(lv_scr_act(), text);
    assert(label);
    lv_event_send(lv_obj_get_parent(label), LV_EVENT_CLICKED, NULL);
}
static void music_pointer(int x, int y, bool down)
{
    mock_touch.x = down ? (uint16_t)x : 0;
    mock_touch.y = down ? (uint16_t)y : 0;
    mock_touch.pressed = down;
    mock_touch.count = down ? 1 : 0;
    app_ui_sample_touch(); /* Same acquisition/cache path as production, including zero on release. */
    render(); /* Real registered LVGL pointer driver, not a direct seek callback. */
}
static void pad_two(int x1,int y1,int x2,int y2)
{
    mock_touch.pressed = true; mock_touch.count = 2;
    mock_touch.x=x1; mock_touch.y=y1; mock_touch.x2=x2; mock_touch.y2=y2;
    app_ui_sample_touch(); render();
}
static void test_music_output(void)
{
    lv_area_t button, slider;
    unsigned calls = mock_speaker_calls;
    const lv_font_t *font = app_font_ui();
    const uint32_t glyphs[] = {0x626CU, 0x58F0U, 0x5668U, 0x8033U, 0x673AU};
    FILE *asset = fopen("../../Assets/Fonts/cjk16.bin", "rb");
    uint8_t expected[32];
    unsigned i, reads = font_submissions;
    assert(asset && s_music_output && !strcmp(lv_label_get_text(s_music_output), "扬声器"));
    for (i = 0; i < sizeof(glyphs) / sizeof(glyphs[0]); ++i)
    {
        assert(!fseek(asset, (long)(16U + (glyphs[i] - 0x4E00U) * 32U), SEEK_SET));
        assert(fread(expected, 1, sizeof(expected), asset) == sizeof(expected));
        assert(!memcmp(font->get_glyph_bitmap(font, glyphs[i]), expected, sizeof(expected)));
    }
    fclose(asset);
    assert(font_submissions == reads); /* Output selection text works without SD font reads. */
    lv_obj_get_coords(lv_obj_get_parent(s_music_output), &button);
    lv_obj_get_coords(s_music_volume, &slider);
    assert(button.x1 >= 0 && button.y1 >= 0 && button.x2 < slider.x1 && slider.x2 < 240);
    assert(button.y2 < 320 && button.y2 - button.y1 >= 27);
    music_pointer((button.x1 + button.x2) / 2, (button.y1 + button.y2) / 2, true);
    music_pointer((button.x1 + button.x2) / 2, (button.y1 + button.y2) / 2, false);
    assert(mock_speaker_calls == calls + 1 && !mock_speaker);
    render();
    assert(!strcmp(lv_label_get_text(s_music_output), "耳机"));
    save("ui_music_headphones.ppm");
    mock_speaker_reject = true;
    click_text("耳机");
    render();
    assert(mock_speaker_calls == calls + 2 && !mock_speaker);
    assert(!strcmp(lv_label_get_text(s_music_output), "耳机"));
    mock_speaker_reject = false;
    mock_audio_read_fail = true;
    click_text("耳机");
    render();
    assert(mock_speaker_calls == calls + 2 && !mock_speaker);
    assert(!strcmp(lv_label_get_text(s_music_output), "耳机"));
    mock_audio_read_fail = false;
    click_text(LV_SYMBOL_LIST);
    music_poll();
    assert(!s_music_output);
    click_text(LV_SYMBOL_LIST);
    music_poll();
    render();
    assert(s_music_output && !strcmp(lv_label_get_text(s_music_output), "耳机"));
    visit(UI_HOME);
    assert(!s_music_output);
    visit(UI_MUSIC);
    assert(s_music_output && !strcmp(lv_label_get_text(s_music_output), "耳机"));
    click_text("耳机");
    render();
    assert(mock_speaker && mock_speaker_calls == calls + 3);
    assert(!strcmp(lv_label_get_text(s_music_output), "扬声器"));
    save("ui_music_speaker.ppm");
    puts("PASS music output: real pointer toggle, rejected/read-busy requests preserve label, "
         "library/navigation clear and restore pointers, fixed glyphs match SD asset without I/O");
}
static void test_quiet_record_screen(void)
{
    unsigned stops=mock_audio_stops, flushes;
    visit(UI_RECORDER); s_touch_wait_release=false;
    ui_record_quiet_set(true);
    assert(s_record_quiet_overlay && find_label(s_record_quiet_overlay,"轻触停止并保存"));
    flushes=display_flushes;
    s_touch_valid=true; s_touch.pressed=true;
    ui_record_quiet_touch(); assert(mock_audio_stops==stops); /* 启动时原手指仍按着，不应自停。 */
    s_touch_valid=false; s_touch.pressed=false; ui_record_quiet_touch();
    s_touch_valid=true; s_touch.pressed=true; ui_record_quiet_touch(); assert(mock_audio_stops==stops);
    s_touch.pressed=false; ui_record_quiet_touch();
    s_touch.pressed=true; ui_record_quiet_touch(); assert(mock_audio_stops==stops+1);
    ui_record_quiet_touch(); assert(mock_audio_stops==stops+1);
    ui_record_quiet_set(true); assert(display_flushes==flushes); /* 持续录音不重复重画。 */
    {
        unsigned reads=mock_touch_reads;
        mock_record_quiet=18U; mock_touch_idle=true; s_touch_wait_release=false;
        mock_touch.pressed=true; mock_touch.count=1; /* 旧寄存器内容仍按下，INT高必须清除缓存且不读总线。 */
        app_ui_sample_touch(); assert(mock_touch_reads==reads && s_touch_valid && !s_touch.pressed && !s_touch.count);
        ui_record_quiet_touch(); assert(s_record_quiet_armed);
        mock_touch_idle=false; app_ui_sample_touch(); assert(mock_touch_reads==reads+1 && s_touch.pressed);
        ui_record_quiet_touch(); assert(mock_audio_stops==stops+2); /* INT低后只需一次实际采样便能停止。 */
        mock_touch_idle=true; mock_record_quiet=0; app_ui_sample_touch(); assert(mock_touch_reads==reads+2);
        memset(&mock_touch,0,sizeof(mock_touch)); mock_touch_idle=false;
        puts("PASS quiet touch: idle INT avoids I2C and clears stale contact, real contact stops, normal polling resumes");
    }
    save("ui_quiet_record_portrait.ppm");
    {
        lv_area_t below; unsigned starts=mock_voice_starts;
        lv_obj_get_coords(lv_obj_get_parent(find_label(s_body,"语音备忘录")),&below);
        s_touch.x=(uint16_t)((below.x1+below.x2)/2); s_touch.y=(uint16_t)((below.y1+below.y2)/2);
        s_touch.pressed=true; s_touch.count=1;
        ui_record_quiet_set(false); assert(!s_record_quiet_overlay && s_touch_wait_release);
        render(); /* 特意先让LVGL运行，模拟本轮尚未到16ms触摸采样点；旧代码会按下下面的备忘录。 */
        memset(&mock_touch,0,sizeof(mock_touch));app_ui_sample_touch();render();
        assert(mock_voice_starts==starts && !s_touch.pressed && !s_touch.count);
        assert(display_flushes>flushes);
        puts("PASS quiet stop gesture: stale pressed cache cannot click the underlying voice memo before the next touch sample");
    }
    app_ui_rotate(NULL); app_ui_navigation_poll(); render(); ui_record_quiet_set(true); save("ui_quiet_record_landscape.ppm");
    ui_record_quiet_set(false); app_ui_rotate(NULL); app_ui_navigation_poll(); render(); s_touch.pressed=false; s_touch_wait_release=false;
    puts("PASS quiet recorder UI: static portrait/landscape screen, no repeated flush, start-touch guard, invalid touch ignored, stop once, cleanup/redraw");
}
static void test_recorder_status(void)
{
    app_audio_snapshot_t audio;
    const char *text;
    const char *const errors[] = {"", "存储错误", "音频设备异常", "录音缓冲不足",
                                 "已达录音上限", "未检测到声音", "音频格式不支持"};
    unsigned i;
    lv_area_t status, play;
    memset(&audio, 0, sizeof(audio));
    visit(UI_RECORDER);
    audio.state = APP_AUDIO_ERROR;
    audio.error = APP_AUDIO_ERROR_OVERRUN;
    audio.recorded_bytes = APP_AUDIO_SAMPLE_RATE * 2U * 2U; /* 两秒PCM，与录音头的采样率一致。 */
    audio.level = 445U;
    strcpy(audio.path, "voice/REC0001.wav");
    app_ui_audio_status(&audio);
    render();
    text = lv_label_get_text(s_audio_label);
    assert(strstr(text, "录音失败: 录音缓冲不足") && strstr(text, "时长 0:02  电平 445"));
    assert(strstr(text, audio.path) && !strstr(text, "E3") && !strstr(text, "识别"));
    assert(find_label(s_body, "录音 / 停止") && find_label(s_body, "播放上次录音"));
    assert(s_audio_mode && find_label(s_audio_mode,"减噪"));
    lv_event_send(s_audio_mode,LV_EVENT_CLICKED,NULL);assert(!mock_denoise && find_label(s_audio_mode,"原声"));
    lv_event_send(s_audio_mode,LV_EVENT_CLICKED,NULL);assert(mock_denoise && find_label(s_audio_mode,"减噪"));
    lv_obj_get_coords(s_audio_label, &status);
    lv_obj_get_coords(lv_obj_get_parent(find_label(s_body, "播放上次录音")), &play);
    assert(status.x1 >= 0 && status.x2 < 240 && status.y2 < play.y1 && play.y2 < 300);
    save("ui_recorder_overrun.ppm");
    for (i = 1; i < sizeof(errors) / sizeof(errors[0]); ++i)
    {
        audio.error = (app_audio_error_t)i;
        app_ui_audio_status(&audio);
        assert(strstr(lv_label_get_text(s_audio_label), errors[i]));
    }
    audio.state = APP_AUDIO_RECORDING;
    audio.error = APP_AUDIO_ERROR_NONE;
    audio.clip_per_mille = 10U;
    app_ui_audio_status(&audio);
    render();
    assert(strstr(lv_label_get_text(s_audio_label), "正在录音") &&
           strstr(lv_label_get_text(s_audio_label), "声音过大"));
    assert(s_audio_timer && !lv_obj_has_flag(s_audio_timer, LV_OBJ_FLAG_HIDDEN));
    assert(!strcmp(lv_label_get_text(s_audio_timer), "00:02"));
    {
        unsigned stable = display_flushes;
        const char *unchanged = lv_label_get_text(s_audio_label);
        audio.level = 999U; /* 电平变化不应再让稳定的录音状态/路径反复重绘。 */
        app_ui_audio_status(&audio); render();
        assert(display_flushes == stable && lv_label_get_text(s_audio_label) == unchanged);
        audio.recorded_bytes += APP_AUDIO_SAMPLE_RATE * 2U;
        app_ui_audio_status(&audio); render();
        assert(!strcmp(lv_label_get_text(s_audio_timer), "00:03"));
        assert(display_flushes > stable && lv_label_get_text(s_audio_label) == unchanged);
        stable = display_flushes;
        assert(!ui_label_changed(s_audio_timer, "%s", "00:03"));
        render(); assert(display_flushes == stable);
        puts("PASS recorder redraw: level-only change produces zero flushes; elapsed second changes only narrow timer text");
    }
    save("ui_recorder_recording.ppm");
    audio.state = (app_audio_state_t)255;
    audio.error = (app_audio_error_t)255;
    app_ui_audio_status(&audio);
    assert(strstr(lv_label_get_text(s_audio_label), "音频状态未知") &&
           strstr(lv_label_get_text(s_audio_label), "未知音频错误"));
    audio.state = APP_AUDIO_IDLE;
    audio.error = APP_AUDIO_ERROR_NONE;
    audio.path[0] = 0;
    app_ui_audio_status(&audio);
    assert(strstr(lv_label_get_text(s_audio_label), "录音就绪") &&
           strstr(lv_label_get_text(s_audio_label), "尚无录音文件"));
    assert(lv_obj_has_flag(s_audio_timer, LV_OBJ_FLAG_HIDDEN));
    visit(UI_HOME);
    assert(!s_audio_label && !s_audio_timer && !s_audio_mode);
    app_ui_audio_status(&audio); /* Leaving the page must make delayed status updates harmless. */
    puts("PASS recorder status: overrun describes buffer shortage, all errors readable, elapsed/level/path, "
         "clipping, invalid enum guards, no speech recognition claim, buttons/layout preserved");
}
static void test_music_gestures(void)
{
    lv_area_t bar;
    unsigned calls;
    uint16_t angle;
    int x1, x3, y;
    mock_cover_names = true;
    mock_music.selected = 1;
    mock_music.state = APP_MUSIC_PLAYING;
    mock_music.played_ms = 30000;
    ++mock_music.track_epoch;
    render();
    assert(s_music_cover == &generic_disc);
    lv_obj_get_coords(s_music_progress, &bar);
    assert(bar.x2 > bar.x1 + 100 && bar.y2 < 300);
    x1 = bar.x1 + (bar.x2 - bar.x1) / 4;
    x3 = bar.x1 + 3 * (bar.x2 - bar.x1) / 4;
    y = (bar.y1 + bar.y2) / 2;
    calls = mock_seek_calls;
    music_pointer(x1, y, true);
    assert(s_music_dragging && mock_seek_calls == calls);
    music_pointer(x3, y, true);
    assert(s_music_preview_ms > 130000 && s_music_preview_ms < 140000);
    assert(mock_seek_calls == calls && mock_music.played_ms == 30000);
    save("ui_music_seek.ppm");
    music_pointer(x3, y, false);
    assert(mock_seek_calls == calls + 1 && mock_seek_target == s_music_preview_ms);
    assert(mock_seek_epoch == mock_music.track_epoch && s_music_seek_wait);
    assert(mock_music.state == APP_MUSIC_PLAYING);
    mock_music.seeking = false;
    mock_music.played_ms = mock_seek_target;
    render();
    assert(!s_music_seek_wait);
    save("ui_music_cover.ppm");
    calls = mock_seek_calls;
    music_pointer(x1,y-12,true); /* starts near top of enlarged touch target */
    music_pointer(x3,y-12-55,true);
    assert(s_music_dragging && !s_music_cancelled && mock_seek_calls==calls);
    music_pointer(x3,y-12-79,true);
    assert(!s_music_cancelled);
    music_pointer(0,0,false); /* hardware returns zero coordinates for no contacts */
    assert(mock_seek_calls==calls+1 && mock_seek_target > 130000 && mock_seek_target < 140000);
    mock_music.seeking=false;mock_music.played_ms=mock_seek_target;render();
    calls=mock_seek_calls;
    music_pointer(x1,y,true);
    mock_touch_valid=false;music_pointer(0,0,false);mock_touch_valid=true;
    assert(mock_seek_calls==calls); /* I2C failure is cancellation, never a seek */
    calls = mock_seek_calls;
    music_pointer(x1, y, true);
    music_pointer(x1, y - 80, true);
    assert(s_music_cancelled);
    save("ui_music_cancel.ppm");
    music_pointer(x3, y, true);
    assert(s_music_cancelled); /* Returning to the bar cannot undo cancellation. */
    music_pointer(x3, y, false);
    assert(mock_seek_calls == calls);
    music_pointer(x1, y, true);
    lv_event_send(s_music_seek_touch, LV_EVENT_PRESS_LOST, NULL);
    music_pointer(x1, y, false);
    assert(mock_seek_calls == calls);
    music_pointer(x1, y, true);
    ++mock_music.track_epoch; /* Same title restarted; stale gesture must not seek. */
    render();
    music_pointer(x3, y, false);
    assert(mock_seek_calls == calls);
    mock_music.state = APP_MUSIC_PAUSED;
    render();
    angle = s_music_angle;
    render();
    assert(s_music_angle == angle);
    music_pointer(x1, y, true);
    music_pointer(x1, y, false);
    assert(mock_seek_calls == calls + 1 && mock_music.state == APP_MUSIC_PAUSED);
    mock_music.seeking = false;
    mock_music.played_ms = mock_seek_target;
    render();
    calls = mock_seek_calls;
    mock_music.indexing = true;
    music_pointer(x3, y, true);
    music_pointer(x3, y, false);
    assert(mock_seek_calls == calls);
    {
        uint32_t epoch = mock_music.track_epoch;
        mock_music.state = APP_MUSIC_LOADING;
        render();
        assert(lv_obj_has_state(lv_obj_get_parent(s_music_toggle), LV_STATE_DISABLED));
        click_text(LV_SYMBOL_PLAY);
        assert(mock_music.state == APP_MUSIC_LOADING && mock_music.track_epoch == epoch);
        mock_music.indexing = false;
        mock_music.seeking = true;
        render();
        click_text(LV_SYMBOL_PLAY);
        assert(mock_music.state == APP_MUSIC_LOADING && mock_music.track_epoch == epoch);
        mock_music.seeking = false;
    }
    mock_music.indexing = false;
    mock_music.state = APP_MUSIC_PLAYING;
    render();
    angle = s_music_angle;
    render();
    assert(s_music_angle != angle);
    music_pointer(x1, y, true);
    assert(s_music_dragging);
    visit(UI_HOME);
    music_pointer(x1, y, false);
    assert(mock_seek_calls == calls && !s_music_seek_touch && !s_music_art);
    mock_music.state = APP_MUSIC_IDLE;
    mock_cover_names = false;
    puts("PASS real pointer music: zero-coordinate release commits, 55/79px drift allowed, 80px cancel, invalid sample rejected, drag preview/release once, latched upward cancel/re-entry, "
         "press lost, stale epoch, paused seek, indexing/seek repeated-play guards, navigation cancellation, cover rotation/freeze");
}
static void test_home_return_position(void)
{
    lv_coord_t portrait_y, landscape_y;
    unsigned page;
    visit(UI_HOME);
    assert(!s_landscape);
    lv_obj_scroll_to_y(s_body, 231, LV_ANIM_OFF);
    portrait_y = lv_obj_get_scroll_y(s_body);
    assert(portrait_y == 231);
    for (page = UI_MUSIC; page < UI_APP_COUNT; ++page)
    {
        visit((app_ui_page_t)page);
        /* Each app may own its own scrolling; it must not overwrite the launcher position. */
        if (lv_obj_has_flag(s_body, LV_OBJ_FLAG_SCROLLABLE))
            lv_obj_scroll_by_bounded(s_body, 0, -50, LV_ANIM_OFF);
        app_ui_request_home(); app_ui_navigation_poll(); render();
        assert(s_current == UI_HOME && lv_obj_get_scroll_y(s_body) == portrait_y);
    }
    app_ui_rotate(NULL); app_ui_navigation_poll(); render();
    assert(s_landscape);
    lv_obj_scroll_to_y(s_body, 157, LV_ANIM_OFF);
    landscape_y = lv_obj_get_scroll_y(s_body);
    visit(UI_SETTINGS); app_ui_request_back(); app_ui_navigation_poll(); render();
    assert(lv_obj_get_scroll_y(s_body) == landscape_y);
    app_ui_rotate(NULL); app_ui_navigation_poll(); render();
    assert(!s_landscape && lv_obj_get_scroll_y(s_body) == portrait_y);
    app_ui_rotate(NULL); app_ui_navigation_poll(); render();
    assert(s_landscape && lv_obj_get_scroll_y(s_body) == landscape_y);
    app_ui_rotate(NULL); app_ui_navigation_poll(); render();
    /* An elastic overscroll must not become a persistent blank gap on returning. */
    lv_obj_scroll_to_y(s_body, -15, LV_ANIM_OFF);
    visit(UI_SETTINGS); visit(UI_HOME);
    assert(lv_obj_get_scroll_y(s_body) == 0);
    puts("PASS launcher position: all 27 apps return to origin; orientations independent; overscroll bounded");
}
static void benchmark_launcher(void)
{
    unsigned i, previous = display_flushes;
    clock_t start = clock();
    for (i = 0; i < 160U; ++i)
    {
        unsigned step = i % 40U;
        lv_obj_scroll_to_y(s_body, (step < 20U ? step : 39U - step) * 22U, LV_ANIM_OFF);
        lv_refr_now(NULL); app_display_process();
    }
    printf("HOST_BENCH launcher vector=%u frames=160 cpu_ms=%lu flushes=%u (host comparison only)\n",
           (unsigned)APP_UI_VECTOR_ICONS, (unsigned long)((clock()-start)*1000/CLOCKS_PER_SEC),
           display_flushes-previous);
    lv_obj_scroll_to_y(s_body, 213, LV_ANIM_OFF); render();
    save(APP_UI_VECTOR_ICONS ? "ui_scroll_vector.ppm" : "ui_scroll_masks.ppm");
    lv_obj_scroll_to_y(s_body, 0, LV_ANIM_OFF); render();
}
#include "export_remote_home.inc"
#include "test_calculator_ui.inc"
#include "test_game_ui.inc"
#include "test_focus_ui.inc"
#include "test_music_modes_ui.inc"
#include "test_music_library_ui.inc"
#include "test_lyrics_ui.inc"
#include "test_remote_scene_ui.inc"
int main(int argc, char **argv)
{
    lv_indev_drv_t input;
    unsigned i, cycle;
    lv_mem_monitor_t before, after;
    setbuf(stdout, NULL);
    lv_init();
    lv_disp_draw_buf_init(&s_draw_buffer, s_pixels, &s_pixels[320U * 8U], 320U * 8U);
    lv_disp_drv_init(&s_display_driver);
    s_display_driver.hor_res = 240;
    s_display_driver.ver_res = 320;
    s_display_driver.draw_buf = &s_draw_buffer;
    s_display_driver.flush_cb = app_ui_flush;
    s_display_driver.wait_cb = app_ui_flush_wait;
    assert(lv_disp_drv_register(&s_display_driver));
    lv_indev_drv_init(&input);
    input.type = LV_INDEV_TYPE_POINTER;
    input.read_cb = app_ui_touch;
    assert(lv_indev_drv_register(&input));
    assert(app_ui_refresh_profile(lv_disp_get_default(), &input));
    assert(input.read_timer != _lv_disp_get_refr_timer(lv_disp_get_default()));
    assert(input.read_timer->period == 16U &&
           _lv_disp_get_refr_timer(lv_disp_get_default())->period == 16U &&
           APP_UI_TOUCH_SAMPLE_MS == 16U);
    app_ui_create();
    render();
    if(argc==2 && !strcmp(argv[1],"--export-home")){export_remote_home();return 0;}
    if(argc==2 && !strcmp(argv[1],"--test-scenes")){test_remote_scenes();return 0;}
    test_calculator_ui();
    test_game_ui();
    test_focus_ui();
    test_music_modes_ui();
    memory_check("launcher");
    save("ui_home.ppm");
    benchmark_launcher();
    test_home_return_position();
    {
        unsigned x, y;
        lv_obj_t *cover = lv_obj_create(lv_scr_act());
        lv_color_t color = lv_color_hex(0x234567);
        lv_obj_remove_style_all(cover);
        lv_obj_set_size(cover, 240, 320);
        lv_obj_set_pos(cover, 0, 0);
        lv_obj_set_style_bg_opa(cover, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(cover, color, 0);
        lv_obj_clear_flag(cover, LV_OBJ_FLAG_SCROLLABLE);
        memset(s_pixels, 0xA5, sizeof(s_pixels));
        display_deferred = true;
        render();
        assert(display_waits && display_completions && display_overlaps && !display_pending);
        for (y = 0; y < 320U; ++y)
            for (x = 0; x < 240U; ++x)
                assert(frame[y * 320U + x] == color.full);
        display_deferred = false;
        lv_obj_del(cover);
        render();
        puts("PASS UI DMA ownership: two halves, render/transfer overlap, wait before reuse, exact "
             "full-screen pixels");
    }
    {
        const lv_font_t *font = app_font_ui();
        uint8_t expected[32];
        FILE *f;
        unsigned before = font_submissions;
        (void)font->get_glyph_bitmap(font, 0x4E03U);
        assert(font_submissions == before);
        for (i = 0; i < 100U; ++i)
            app_font_poll(true);
        f = fopen("../../Assets/Fonts/cjk16.bin", "rb");
        assert(f);
        assert(!fseek(f, 16L + (0x4E03 - 0x4E00) * 32L, SEEK_SET));
        assert(fread(expected, 1, 32, f) == 32);
        fclose(f);
        assert(!memcmp(font->get_glyph_bitmap(font, 0x4E03U), expected, 32));
        for (font_fault = 1U; font_fault <= 3U; ++font_fault)
        {
            unsigned j, requests;
            for (j = 0; j < 8; ++j)
                app_font_poll(false);
            assert(!font_pending && !font_file);
            ++font_generation;
            app_font_poll(true);
            (void)font->get_glyph_bitmap(font, 0x4E03U);
            for (j = 0; j < 12; ++j)
                app_font_poll(true);
            assert(!font_pending && !font_file);
            {
                const uint8_t *fixed = font->get_glyph_bitmap(font, 0x97F3U); /* 音 */
                FILE *asset = fopen("../../Assets/Fonts/cjk16.bin", "rb");
                uint8_t original[32];
                assert(asset);
                assert(!fseek(asset, 16L + (0x97F3 - 0x4E00) * 32L, SEEK_SET));
                assert(fread(original, 1, 32, asset) == 32);
                fclose(asset);
                assert(!memcmp(fixed, original, 32));
            }
            requests = font_submissions;
            for (j = 0; j < 20; ++j)
            {
                (void)font->get_glyph_bitmap(font, 0x4E03U);
                app_font_poll(true);
            }
            assert(requests == font_submissions); /* No failed-card retry flood. */
        }
        font_fault = 0;
        ++font_generation;
        app_font_poll(true); /* Leave open request pending across removal. */
        ++font_generation;
        app_font_poll(true);
        (void)font->get_glyph_bitmap(font, 0x4E03U);
        for (i = 0; i < 12; ++i)
            app_font_poll(true);
        assert(!memcmp(font->get_glyph_bitmap(font, 0x4E03U), expected, 32));
    }

    visit(UI_SETTINGS);
    {
        unsigned writes = mock_brightness_writes;
        mock_saved_brightness = 37;
        app_ui_restore_brightness(37);
        assert(mock_backlight == 37 && mock_brightness_writes == writes);
        assert(!lv_obj_has_state(s_brightness_slider, LV_STATE_DISABLED));
        lv_slider_set_value(s_brightness_slider, 22, LV_ANIM_OFF);
        lv_event_send(s_brightness_slider, LV_EVENT_VALUE_CHANGED, NULL);
        assert(mock_backlight == 22 && mock_saved_brightness == 22);
        assert(mock_brightness_writes == writes + 1);
    }
    save("ui_settings.ppm");
    visit(UI_USB);
    assert(!find_type(s_body, &lv_btnmatrix_class));
    save("ui_sd_control.ppm");
    visit(UI_KEYBOARD);
    {
        lv_obj_t *matrix = find_type(s_body, &lv_btnmatrix_class);
        static const uint8_t ids[] = {0,10,19,26,32,33,34,35,36,37,38,39};
        static const uint8_t usages[] = {20,4,29,42,44,43,40,41,80,81,82,79};
        unsigned count;
        assert(matrix && lv_obj_has_flag(s_status_label, LV_OBJ_FLAG_HIDDEN));
#define REMOTE_TAP(n) do { lv_btnmatrix_set_selected_btn(matrix, (n)); lv_event_send(matrix, LV_EVENT_VALUE_CHANGED, NULL); } while (0)
        for (i=0; i<sizeof(ids); ++i) {
            REMOTE_TAP(ids[i]);
            assert(hid_last_usage == usages[i] && hid_last_modifier == 0);
        }
        REMOTE_TAP(27); REMOTE_TAP(28); /* Ctrl + Shift lock stays across keys. */
        assert(lv_btnmatrix_has_btn_ctrl(matrix,27,LV_BTNMATRIX_CTRL_CHECKED));
        assert(lv_btnmatrix_has_btn_ctrl(matrix,28,LV_BTNMATRIX_CTRL_CHECKED));
        assert(!strcmp(lv_btnmatrix_get_btn_text(matrix,0),"Q"));
        REMOTE_TAP(0); REMOTE_TAP(10);
        assert(hid_last_usage == 4 && hid_last_modifier == 3);
        hid_accept_mock = 0; REMOTE_TAP(19);
        assert(lv_btnmatrix_has_btn_ctrl(matrix,27,LV_BTNMATRIX_CTRL_CHECKED));
        hid_accept_mock = 1;
        REMOTE_TAP(27); /* Ctrl off; Shift remains. */
        assert(!lv_btnmatrix_has_btn_ctrl(matrix,27,LV_BTNMATRIX_CTRL_CHECKED));
        REMOTE_TAP(31); assert(hid_key_usage == 0x39);
        assert(!lv_btnmatrix_has_btn_ctrl(matrix,31,LV_BTNMATRIX_CTRL_CHECKED)); /* no guessed Caps */
        count = hid_key_count; REMOTE_TAP(31); assert(hid_key_count == count);
        hid_leds_mock = 2; app_ui_hid_poll();
        assert(lv_btnmatrix_has_btn_ctrl(matrix,31,LV_BTNMATRIX_CTRL_CHECKED));
        assert(!strcmp(lv_btnmatrix_get_btn_text(matrix,0),"q")); /* Caps XOR Shift */
        REMOTE_TAP(28);
        assert(!strcmp(lv_btnmatrix_get_btn_text(matrix,0),"Q"));
        REMOTE_TAP(27); REMOTE_TAP(29); REMOTE_TAP(30);
        render(); save("ui_keyboard_locks.ppm");
        hid_ready_mock = 0; app_ui_hid_poll();
        for (i=27;i<=31;++i) assert(!lv_btnmatrix_has_btn_ctrl(matrix,i,LV_BTNMATRIX_CTRL_CHECKED));
        hid_ready_mock = 1; hid_leds_mock = 0; app_ui_hid_poll();
        REMOTE_TAP(0); assert(hid_last_modifier == 0);
        count = hid_chord_count; REMOTE_TAP(LV_BTNMATRIX_BTN_NONE); assert(count == hid_chord_count);
        count = hid_release_count; REMOTE_TAP(27); app_ui_hid_cancel();
        assert(hid_release_count == count + 1 && !lv_btnmatrix_has_btn_ctrl(matrix,27,LV_BTNMATRIX_CTRL_CHECKED));
        render();
        {
            lv_area_t key = ((lv_btnmatrix_t *)matrix)->button_areas[28];
            lv_area_t area; lv_obj_get_coords(matrix,&area);
            int x=area.x1+(key.x1+key.x2)/2, y=area.y1+(key.y1+key.y2)/2;
            music_pointer(x,y,true); render(); render();
            assert(!lv_btnmatrix_has_btn_ctrl(matrix,28,LV_BTNMATRIX_CTRL_CHECKED));
            music_pointer(x,y,false);
            assert(lv_btnmatrix_has_btn_ctrl(matrix,28,LV_BTNMATRIX_CTRL_CHECKED));
            assert(!strcmp(lv_btnmatrix_get_btn_text(matrix,0),"Q"));
            music_pointer(x,y,true); music_pointer(x,y,false);
            assert(!lv_btnmatrix_has_btn_ctrl(matrix,28,LV_BTNMATRIX_CTRL_CHECKED));
        }
        render(); save("ui_keyboard.ppm");
        app_ui_rotate(NULL); app_ui_navigation_poll(); render(); save("ui_keyboard_landscape.ppm");
        app_ui_rotate(NULL); app_ui_navigation_poll();
#undef REMOTE_TAP
    }
    visit(UI_NUMPAD);
    {
        lv_obj_t *matrix = find_type(s_body,&lv_btnmatrix_class);
        lv_btnmatrix_set_selected_btn(matrix,0); lv_event_send(matrix,LV_EVENT_VALUE_CHANGED,NULL);
        assert(hid_key_usage == 0x5F);
        lv_btnmatrix_set_selected_btn(matrix,13); lv_event_send(matrix,LV_EVENT_VALUE_CHANGED,NULL);
        assert(hid_key_usage == 0x53);
        hid_leds_mock = 1; app_ui_hid_poll();
        assert(lv_btnmatrix_has_btn_ctrl(matrix,13,LV_BTNMATRIX_CTRL_CHECKED));
        render(); save("ui_numpad.ppm");
    }
    visit(UI_PC_MEDIA);
    click_text(LV_SYMBOL_PLAY "  播放 / 暂停"); assert(hid_consumer_usage == 0xCD);
    click_text(LV_SYMBOL_MUTE "  静音"); assert(hid_consumer_usage == 0xE2);
    click_text(LV_SYMBOL_VOLUME_MID "  音量减"); assert(hid_consumer_usage == 0xEA);
    click_text(LV_SYMBOL_VOLUME_MAX "  音量加"); assert(hid_consumer_usage == 0xE9);
    render(); save("ui_pc_volume.ppm");
    visit(UI_TOUCHPAD);
    {
        lv_obj_t *pad = lv_obj_get_child(s_body,0);
        lv_area_t a,h;
        lv_obj_get_coords(pad,&a); lv_obj_get_coords(s_header,&h);
        assert(a.y1 > h.y2 && lv_obj_get_height(pad) >= 250 && lv_obj_get_width(pad) >= 230);
        assert(!lv_obj_has_flag(s_body,LV_OBJ_FLAG_SCROLLABLE));
        render(); save("ui_touchpad.ppm");
        unsigned presses=hid_mouse_press_count;
        music_pointer(120,180,true); music_pointer(120,180,false); app_ui_hid_poll();
        assert(hid_mouse_press_count==presses+1 && hid_mouse_buttons==0);
        music_pointer(120,180,true); render(); render();
        assert(hid_mouse_buttons==1); /* long press drag */
        music_pointer(130,190,true); music_pointer(130,190,false); app_ui_hid_poll();
        assert(hid_mouse_buttons==0);
        presses=hid_mouse_press_count;
        int moves=hid_move_sum,wheels=hid_wheel_sum;
        music_pointer(80,180,true); pad_two(80,180,160,180); /* no centroid jump */
        assert(hid_move_sum==moves && hid_wheel_sum==wheels);
        pad_two(160,156,80,156); /* order reversed, same centroid */
        assert(find_label(s_body,"已识别双指\n上下滑动滚轮"));
        assert(hid_wheel_sum==wheels+2 && hid_move_sum==moves && hid_mouse_buttons==0);
        pad_two(80,192,160,192);
        assert(hid_wheel_sum==wheels-1);
        music_pointer(80,192,true); music_pointer(90,200,true); music_pointer(0,0,false);
        assert(hid_move_sum==moves && hid_mouse_press_count==presses); /* no stray click on 2->1->0 */
        pad_two(80,180,160,180);music_pointer(0,0,false);
        assert(hid_mouse_press_count==presses); /* two-finger tap does not open a context menu */
        pad_two(80,180,160,180);hid_accept_mock=0;pad_two(80,144,160,144);
        wheels=hid_wheel_sum;hid_accept_mock=1;render();
        assert(hid_wheel_sum==wheels+3);music_pointer(0,0,false);
        music_pointer(120,180,true);render();render();assert(hid_mouse_buttons==1);
        unsigned released=hid_release_count;mock_touch_valid=false;music_pointer(0,0,false);
        assert(hid_release_count>released);mock_touch_valid=true;music_pointer(0,0,false);
        music_pointer(30,24,true); music_pointer(30,24,false);
        assert(s_current == UI_HOME); /* physical pointer reaches fixed exit */
    }
    puts("PASS five remote apps: independent navigation, persistent modifier highlights, Caps host sync/XOR, Num LEDs, disconnect/cancel, media usages and large touchpad with separate exit");
    visit(UI_MUSIC);
    test_music_output();
    save("ui_music.ppm");
    click_text(LV_SYMBOL_PLAY);
    assert(mock_music.state == APP_MUSIC_PLAYING);
    render();
    music_poll();
    click_text(LV_SYMBOL_PAUSE);
    assert(mock_music.state == APP_MUSIC_PAUSED);
    render();
    music_poll();
    assert(s_music_stop_button && !lv_obj_has_flag(s_music_stop_button,LV_OBJ_FLAG_HIDDEN));
    {lv_area_t stop_area;lv_obj_get_coords(s_music_stop_button,&stop_area);
     assert(stop_area.x1>=0&&stop_area.x2<240&&stop_area.y1>=48&&stop_area.y2<302);
     save("ui_music_paused_stop.ppm");
     music_pointer((stop_area.x1+stop_area.x2)/2,(stop_area.y1+stop_area.y2)/2,true);
     music_pointer(0,0,false);music_poll();
     assert(mock_music.state==APP_MUSIC_IDLE && lv_obj_has_flag(s_music_stop_button,LV_OBJ_FLAG_HIDDEN));}
    click_text(LV_SYMBOL_PLAY);render();music_poll();
    assert(lv_obj_has_flag(s_music_stop_button,LV_OBJ_FLAG_HIDDEN));
    click_text(LV_SYMBOL_PAUSE);render();music_poll();
    click_text(LV_SYMBOL_PLAY);
    assert(mock_music.state == APP_MUSIC_PLAYING);
    click_text(LV_SYMBOL_NEXT);
    assert(mock_music.selected == 1);
    click_text(LV_SYMBOL_PREV);
    assert(mock_music.selected == 0);
    click_text(LV_SYMBOL_LIST);
    music_poll();
    render();
    save("ui_music_library.ppm");
    click_text("02  Evening light.mp3");
    music_poll();
    assert(mock_music.selected == 1 && !s_music_in_library);
    click_text(LV_SYMBOL_LIST);
    music_poll();
    click_text("停止播放");
    assert(mock_music.state == APP_MUSIC_IDLE);
    app_ui_request_back();
    music_poll();
    assert(!s_music_in_library);
    test_music_gestures();
    test_music_library_ui();
    test_lyrics_ui();
    test_recorder_status();
    test_quiet_record_screen();
    visit(UI_PHOTOS);
    for (i = 0; i < 8; ++i)
        app_ui_media_poll();
    render();
    save("ui_photo.ppm");
    assert(frame[150U * 320U + 60U] == 0xF800U && frame[150U * 320U + 180U] == 0x001FU);
    for (cycle = 0; cycle < 3; ++cycle)
        for (i = UI_MUSIC; i < UI_APP_COUNT; ++i)
        {
            if (s_landscape)
            {
                app_ui_rotate(NULL);
                app_ui_navigation_poll();
            }
            visit((app_ui_page_t)i);
            {char image[48];snprintf(image,sizeof(image),"ui_app_%02u.ppm",i);render();save(image);}
            if (i == UI_READER)
            {
                unsigned j;
                for (j = 0; j < 5; ++j)
                    app_ui_reader_poll();
                assert(find_label(lv_scr_act(), "books/test.txt"));
                assert(find_label(lv_scr_act(), "1 / 2"));
                click_text(">");
                app_ui_reader_poll();
                assert(find_label(lv_scr_act(), "2 / 2"));
                render();
                save("ui_reader.ppm");
            }
            if (i == UI_PHOTOS)
            {
                unsigned j;
                for (j = 0; j < 8; ++j)
                    app_ui_media_poll();
                render();
            }
            if (cycle == 0)
            {
                char filename[40];
                snprintf(filename, sizeof(filename), "ui_app_%02u.ppm", i);
                save(filename);
            }
            {
                lv_obj_t *drop = find_type(s_body, &lv_dropdown_class);
                if (drop)
                {
                    lv_dropdown_open(drop);
                    render();
                    memory_check("dropdown");
                    lv_dropdown_close(drop);
                }
            }
            if (i == UI_AI || i == UI_NOTES || i == UI_PERSONAL ||
                i == UI_WEATHER || i == UI_WEB || i == UI_WIFI)
            {
                unsigned j;
                lv_obj_t *keyboard = NULL;
                for (j = 0; j < lv_obj_get_child_cnt(lv_layer_top()); ++j)
                {
                    lv_obj_t *v = lv_obj_get_child(lv_layer_top(), j);
                    if (lv_obj_check_type(v, &lv_keyboard_class))
                    {
                        keyboard = v;
                        lv_obj_clear_flag(v, LV_OBJ_FLAG_HIDDEN);
                    }
                }
                assert(keyboard);
                render();
                memory_check("keyboard");
                if (cycle == 0 && i == UI_AI)
                    save("ui_ai_keyboard.ppm");
            }
            app_ui_rotate(NULL);
            app_ui_navigation_poll();
            render();
            memory_check("rotated");
            app_ui_request_home();
            app_ui_navigation_poll();
            assert(s_current == UI_HOME);
            render();
            assert(lv_obj_get_child_cnt(lv_layer_top()) == 0);
            assert(lv_mem_test() == LV_RES_OK);
        }
    visit(UI_NOTES);
    {
        lv_obj_t *text = find_type(s_body, &lv_textarea_class);
        assert(text);
        lv_textarea_set_text(text, "persistent draft");
        assert(app_ui_reader_open_path("books/test.txt"));
        for (i = 0; i < 5; ++i)
            app_ui_reader_poll();
        render();
        memory_check("nested-reader");
        app_ui_request_back();
        app_ui_navigation_poll();
        assert(s_current == UI_NOTES && lv_obj_get_child_cnt(s_body) == 1);
        app_ui_request_home();
        app_ui_navigation_poll();
        visit(UI_NOTES);
        text = find_type(s_body, &lv_textarea_class);
        assert(!strcmp(lv_textarea_get_text(text), "persistent draft"));
        click_text("放弃编辑");
    }
    visit(UI_PERSONAL);
    {
        lv_obj_t *text = find_type(s_body, &lv_textarea_class);
        assert(text);
        lv_textarea_set_text(text, "unsaved task");
        assert(!app_ui_personal_can_close());
        app_ui_request_home();
        app_ui_navigation_poll();
        assert(s_current == UI_PERSONAL);
        click_text("放弃编辑");
        app_ui_request_home();
        app_ui_navigation_poll();
        assert(s_current == UI_HOME);
    }
    visit(UI_MEASURE);
    {
        unsigned lines = 0U;
        lv_obj_t *label;
        unsigned before=mock_zero_requests, captures;
        click_text("空载调零");
        assert(mock_zero_requests==before);
        click_text("确认空载");
        assert(mock_zero_requests==before+1 && !mock_zero_reset);
        click_text("恢复原值");
        assert(mock_zero_requests==before+2 && mock_zero_reset);
        click_text("逻辑 / I2C");
        render(); save("ui_measure_logic_top.ppm");
        click_text("连续"); captures=mock_logic_sequence;
        s_now+=250; app_ui_measure_poll(); assert(mock_logic_sequence==captures+1);
        click_text("冻结"); captures=mock_logic_sequence;
        s_now+=250; app_ui_measure_poll(); assert(mock_logic_sequence==captures);
        mock_i2c_transaction(); click_text("I2C");
        assert(find_label(lv_scr_act(),"S A=44 W ACK: AB NACK P\n"));
        captures=mock_logic_sequence; s_now+=250; app_ui_measure_poll(); assert(mock_logic_sequence==captures);
        assert(find_label(lv_scr_act(),"连续"));
        render(); save("ui_measure_i2c.ppm");
        mock_logic_trace_valid=false;
        {
            lv_obj_t *rate=find_type(s_body,&lv_dropdown_class); assert(rate);
            lv_dropdown_set_selected(rate,3U); lv_event_send(rate,LV_EVENT_VALUE_CHANGED,NULL);
        }
        label = find_label(lv_scr_act(), "单次");
        assert(label);
        lv_event_send(lv_obj_get_parent(label), LV_EVENT_CLICKED, NULL);
        /* A different selection must not relabel the stored 4MSa/s frame's time axis. */
        {
            lv_obj_t *rate=find_type(s_body,&lv_dropdown_class);
            lv_dropdown_set_selected(rate,0U); lv_event_send(rate,LV_EVENT_VALUE_CHANGED,NULL);
        }
        mock_music.state=APP_MUSIC_IDLE;
        mock_audio_read_fail=false;
        label = find_label(lv_scr_act(), "保存");
        assert(label);
        lv_event_send(lv_obj_get_parent(label), LV_EVENT_CLICKED, NULL);
        for (i = 0U; i < 200U; ++i)
            app_ui_measure_poll();
        assert(find_label(lv_scr_act(), "Saved logic/LA0001.csv"));
        assert(strstr(csv_data, "time_ns,CH0,CH1,CH2,CH3\r\n") &&
               strstr(csv_data, "1023750,1,1,1,1\r\n"));
        for (i = 0U; i < csv_bytes; ++i)
            if (csv_data[i] == '\n')
                ++lines;
        assert(lines == 4097U);
        lv_obj_scroll_to_view(find_type(s_body,&lv_chart_class),LV_ANIM_OFF);
        render(); save("ui_measure_logic_wave.ppm");
        click_text("电压电流"); render(); save("ui_measure_zero.ppm");

    }

    visit(UI_DIAGNOSTICS);
    app_ui_monitor_poll();
    render();
    {
        unsigned stable = display_flushes;
        for (i = 0; i < 3; ++i)
        {
            app_ui_monitor_poll();
            render();
            assert(display_flushes == stable);
        }
        diagnostic_free_heap = UINT32_MAX;
        app_ui_monitor_poll();
        render();
        assert(display_flushes > stable);
        diagnostic_free_heap = 6000;
    }
    visit(UI_STOPWATCH);
    {
        lv_obj_t *clock = find_label(lv_scr_act(), "00:00.0");
        unsigned stable = display_flushes;
        assert(clock);
        for (i = 0; i < 3; ++i)
        {
            app_ui_tools_poll();
            render();
            assert(display_flushes == stable);
        }
        click_text("开始 / 暂停");
        s_now += 125;
        lv_tick_inc(125);
        app_ui_tools_poll();
        assert(strcmp(lv_label_get_text(clock), "00:00.0"));
        click_text("开始 / 暂停");
        click_text("归零");
        s_now += 100;
        app_ui_tools_poll();
        assert(!strcmp(lv_label_get_text(clock), "00:00.0"));
    }
    visit(UI_HOME);
    {
        unsigned stops=mock_usb_stops, wait;
        mock_clock_valid = true;
        mock_touch.pressed=true;mock_touch.count=1;
        app_power_request(APP_POWER_AOD);
        for(wait=0;wait<10 && !s_parked;++wait) assert(power_gate());
        assert(s_parked && !s_aod_armed && mock_usb_stops==stops && mock_backlight==5);
        assert(lv_obj_get_style_text_color(s_sleep_clock,0).full == lv_color_white().full);
        assert(lv_obj_get_style_bg_opa(s_sleep_overlay,0)==LV_OPA_COVER);
        mock_touch_valid=false;assert(power_gate());assert(!s_aod_armed);
        mock_touch_valid=true;memset(&mock_touch,0,sizeof(mock_touch));assert(power_gate());
        assert(s_aod_armed && mock_power.mode==APP_POWER_AOD);
        assert(!strcmp(lv_label_get_text(s_sleep_clock),"13:48"));
        assert(lv_obj_get_style_text_font(s_sleep_clock,0)==&lv_font_montserrat_48);
        assert(!strcmp(lv_label_get_text(s_sleep_date),"2026 / 10 / 30"));
        save("ui_aod.ppm");
        mock_touch.pressed=true;mock_touch.count=1;mock_touch.x=30;mock_touch.y=280;
        assert(power_gate() && mock_power.mode==APP_POWER_ACTIVE);
        assert(!power_gate() && !s_parked && !s_sleep_overlay && mock_backlight==mock_saved_brightness);
        app_ui_sample_touch();assert(!s_touch.pressed && s_touch_wait_release);
        render();assert(mock_power.mode==APP_POWER_ACTIVE);
        memset(&mock_touch,0,sizeof(mock_touch));app_ui_sample_touch();
        assert(!s_touch_wait_release && mock_usb_stops==stops);
        mock_clock_valid = false;
        puts("PASS AOD: USB never stopped, opaque black/white clock, wait for valid release, touch wakes, consume wake contact and restore brightness");
    }
    {
        char reply[256];unsigned spins=0;
        FILE *capture;
        visit(UI_DIGIT);render();
        assert(lv_obj_has_flag(s_status_label,LV_OBJ_FLAG_HIDDEN));
        for(unsigned orientation=0;orientation<2;++orientation) {
            lv_area_t body,canvas,button;
            lv_obj_t *paper=lv_obj_get_child(s_body,0);
            lv_obj_get_content_coords(s_body,&body);lv_obj_get_coords(paper,&canvas);
            lv_obj_get_coords(lv_obj_get_parent(find_label(s_body,"清除手写")),&button);
            assert(lv_area_get_width(&canvas)>180 && lv_area_get_height(&canvas)>150);
            assert(button.y2<=body.y2 && button.x2<=body.x2);
            music_pointer(canvas.x1+40,canvas.y1+25,true);
            music_pointer(canvas.x2-40,canvas.y2-25,true);
            {
                unsigned old_flushes=display_flushes;
                music_pointer(canvas.x2-40,canvas.y2-25,true);render();
                assert(display_flushes==old_flushes);
                uint16_t *partial=(uint16_t *)malloc(sizeof(frame));assert(partial);
                memcpy(partial,frame,sizeof(frame));
                lv_obj_invalidate(paper);render();
                assert(!memcmp(partial,frame,sizeof(frame)));free(partial);
            }
            music_pointer(0,0,false);render();
            save(orientation?"ui_handwriting_landscape.ppm":"ui_handwriting_portrait.ppm");
            app_ui_rotate(NULL);app_ui_navigation_poll();render();
        }
        assert(app_remote_command("R TOUCH 999 0 1",reply,sizeof(reply)) && !strncmp(reply,"ERR",3));
        assert(app_remote_command("R TOUCH 35 90 1",reply,sizeof(reply)) && !strncmp(reply,"OK",2));
        memset(&mock_touch,0,sizeof(mock_touch));app_ui_sample_touch();assert(s_touch.pressed && s_touch.x==35);
        s_now+=1300;app_ui_sample_touch();assert(!s_touch.pressed);
        assert(!remote_utf8((const unsigned char *)"\xC0\x80",2));
        assert(!remote_utf8((const unsigned char *)"\xED\xA0\x80",3));
        assert(remote_utf8((const unsigned char *)"中文",6));
        visit(UI_HOME);render();save("remote_expected.ppm");
        remote_capture_size=0;
        assert(app_remote_command("R VIEW",reply,sizeof(reply)) && !strncmp(reply,"OK",2));
        while((remote_stream || remote_sent<remote_size) && spins++<4000) {
            if(!app_remote_tx_busy())app_remote_idle();
        }
        assert(spins<4000 && !remote_stream);
        capture=fopen("remote_packets.bin","wb");assert(capture);
        fwrite(remote_capture,1,remote_capture_size,capture);fclose(capture);
        {
            unsigned reads=remote_read_calls;
            remote_capture_size=0;spins=0;
            app_remote_command("R DIFF",reply,sizeof(reply));
            assert(strstr(reply,"FULL=0"));
            while((remote_stream || remote_sent<remote_size) && spins++<4000)
                if(!app_remote_tx_busy())app_remote_idle();
            assert(spins<4000 && remote_read_calls==reads && remote_capture_size<32);
            /* Quantized dirty bounds include neighbours without changing their pixels. */
            lv_area_t dirty={33,27,40,29};
            for(unsigned y=27;y<=29;++y)for(unsigned x=33;x<=40;++x)frame[y*320+x]=0x07E0;
            remote_dirty_area(&dirty);dirty.x1=90;dirty.x2=95;dirty.y1=dirty.y2=63;
            for(unsigned x=90;x<=95;++x)frame[63*320+x]=0xF800;
            remote_dirty_area(&dirty);save("remote_delta_expected.ppm");
            remote_capture_size=0;spins=0;app_remote_command("R DIFF",reply,sizeof(reply));
            capture=fopen("remote_delta_packets.bin","wb");assert(capture);fputs(reply,capture);
            while((remote_stream || remote_sent<remote_size) && spins++<4000)
                if(!app_remote_tx_busy())app_remote_idle();
            assert(spins<4000 && remote_read_calls==reads+4);
            fwrite(remote_capture,1,remote_capture_size,capture);fclose(capture);
            /* The real LVGL flush callback must register future changes. */
            lv_obj_invalidate(s_body);render();
            unsigned dirty_rows=0;
            for(unsigned y=0;y<remote_h;++y)if(remote_left[y]<remote_right[y])++dirty_rows;
            assert(dirty_rows>0);
        }
        app_remote_command("R VIEW",reply,sizeof(reply));app_remote_idle();
        remote_port_blocked=true;s_now+=1600;assert(!app_remote_tx_busy());
        assert(!remote_stream && !remote_pressed);remote_port_blocked=false;
        puts("PASS remote UI: full and sparse rectangle packets, idle performs zero LCD reads, real flush tracks changes, timeout releases touch, bounds/UTF-8 validation; enlarged handwriting controls visible in both orientations");
    }
    lv_mem_monitor(&before);
    for (i = 0; i < 20; ++i)
    {
        unsigned wait;
        mock_power.mode = i % 2 ? APP_POWER_AOD : APP_POWER_STOP;
        for (wait = 0; wait < 10 && !s_parked; ++wait)
            assert(power_gate());
        assert(s_parked && !font_pending && !font_file);
        app_power_wake();
        assert(!power_gate());
        render();
        memory_check("power-resume");
    }
    if (!s_landscape)
        app_ui_rotate(NULL);
    app_ui_navigation_poll();
    render();
    save("ui_landscape.ppm");
    lv_mem_monitor(&after);
    assert(after.free_size + 1024 >= before.free_size);
    printf("PASS lazy UI: 27 apps x3 mount/rotate/back, keyboards, music commands, photo pixels, "
           "reader pages, SD glyph faults, CSV4096, DMA ownership, no idle diagnostic/stopwatch "
           "repaint, 20 UI sleep resumes; pool=%u min_free=%u LVGL_reported_peak=%lu "
           "allocation_min_free=%u allocation_peak=%u\n",
           (unsigned)LV_MEM_SIZE, lowest_free, (unsigned long)after.max_used, allocation_min_free,
           allocation_peak);
    return 0;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_feedback_pulse；具体数据流见下面的调用和返回分支。
 * EN: Helper app_feedback_pulse in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned ms
 * 返回类型 / Return type: void
 */
void app_feedback_pulse(unsigned ms)
{
    (void)ms;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_life_undo；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_undo in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_life_undo(void)
{
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_life_dnd；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_dnd in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_life_dnd(void)
{
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：设置（app_life_set_dnd）。
 * EN: Host test fixtures and assertions for ui: set (app_life_set_dnd).
 * 参数 / Parameters: bool on
 * 返回类型 / Return type: void
 */
void app_life_set_dnd(bool on)
{
    (void)on;
}

#include "app_file_radio.h"
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：读取（app_file_radio_read）。
 * EN: Host test fixtures and assertions for ui: read (app_file_radio_read).
 * 参数 / Parameters: app_file_radio_snapshot_t *v
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_file_radio_read(app_file_radio_snapshot_t *v)
{
    memset(v, 0, sizeof(*v));
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：判断忙状态（app_file_radio_busy）。
 * EN: Host test fixtures and assertions for ui: check busy state (app_file_radio_busy).
 * 返回类型 / Return type: bool
 */
bool app_file_radio_busy(void)
{
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：发送/提交（app_file_radio_send）。
 * EN: Host test fixtures and assertions for ui: send/submit (app_file_radio_send).
 * 参数 / Parameters: const char *p, bool f
 * 返回类型 / Return type: bool
 */
bool app_file_radio_send(const char *p, bool f)
{
    (void)p;
    (void)f;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_file_radio_arm；具体数据流见下面的调用和返回分支。
 * EN: Helper app_file_radio_arm in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_file_radio_arm(void)
{
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：请求取消（app_file_radio_cancel）。
 * EN: Host test fixtures and assertions for ui: request cancellation (app_file_radio_cancel).
 * 返回类型 / Return type: void
 */
void app_file_radio_cancel(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：请求取消（app_transfer_cancel）。
 * EN: Host test fixtures and assertions for ui: request cancellation (app_transfer_cancel).
 * 返回类型 / Return type: void
 */
void app_transfer_cancel(void)
{
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_life_focus；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_focus in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned i, unsigned m, uint32_t n
 * 返回类型 / Return type: bool
 */
bool app_life_focus(unsigned i, unsigned m, uint32_t n)
{
    if(mock_focus_testing){assert(i<LIFE_NOTES);mock_focus_starts++;memset(&mock_focus_notes[i],0,sizeof(LifeNote));
        mock_focus_notes[i].used=1;mock_focus_notes[i].kind=2;mock_focus_notes[i].due=n+m*60U;
        strcpy(mock_focus_notes[i].text,m==5?"休息结束":"专注完成");}
    (void)i;
    (void)m;
    (void)n;
    return true;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_links_wifi_flash；具体数据流见下面的调用和返回分支。
 * EN: Helper app_links_wifi_flash in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_links_wifi_flash(void)
{
    return true;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：读取（app_cloud_read_web）。
 * EN: Host test fixtures and assertions for ui: read (app_cloud_read_web).
 * 参数 / Parameters: const char *p
 * 返回类型 / Return type: bool
 */
bool app_cloud_read_web(const char *p)
{
    (void)p;
    return true;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：推进一个状态机步骤（app_personal_step）。
 * EN: Host test fixtures and assertions for ui: advance one state-machine step (app_personal_step).
 * 返回类型 / Return type: void
 */
void app_personal_step(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：判断空闲状态（app_personal_idle）。
 * EN: Host test fixtures and assertions for ui: check idle state (app_personal_idle).
 * 返回类型 / Return type: bool
 */
bool app_personal_idle(void)
{
    return true;
}
#include "app_personal.h"
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_personal_loaded；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_loaded in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_personal_loaded(void)
{
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_personal_dirty；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_dirty in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_personal_dirty(void)
{
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_personal_revision；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_revision in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: unsigned
 */
unsigned app_personal_revision(void)
{
    return 1;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_personal_contact；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_contact in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned i, app_contact_t *v
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_personal_contact(unsigned i, app_contact_t *v)
{
    memset(v, 0, sizeof(*v));
    return i < 8;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：设置（app_personal_set_contact）。
 * EN: Host test fixtures and assertions for ui: set (app_personal_set_contact).
 * 参数 / Parameters: unsigned i, uint32_t id, const char *n
 * 返回类型 / Return type: bool
 */
bool app_personal_set_contact(unsigned i, uint32_t id, const char *n)
{
    (void)id;
    (void)n;
    return i < 8;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_personal_peer；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_peer in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 */
uint32_t app_personal_peer(void)
{
    return 1;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_personal_select；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_select in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned i
 * 返回类型 / Return type: bool
 */
bool app_personal_select(unsigned i)
{
    return i < 8;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_personal_scene；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_scene in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned i, app_scene_t *v
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_personal_scene(unsigned i, app_scene_t *v)
{
    memset(v, 0, sizeof(*v));
    v->brightness = 80;
    v->volume = 50;
    v->idle_mode = 1;
    return i < 3;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：设置（app_personal_set_scene）。
 * EN: Host test fixtures and assertions for ui: set (app_personal_set_scene).
 * 参数 / Parameters: unsigned i, const app_scene_t *v
 * 返回类型 / Return type: bool
 */
bool app_personal_set_scene(unsigned i, const app_scene_t *v)
{
    (void)v;
    return i < 3;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_personal_apply；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_apply in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned i
 * 返回类型 / Return type: bool
 */
bool app_personal_apply(unsigned i)
{
    return i < 3;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_personal_shortcut；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_shortcut in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned i, Shortcut *v
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: strcpy
 */
bool app_personal_shortcut(unsigned i, Shortcut *v)
{
    strcpy(v->label, "Copy");
    v->modifiers = 1;
    v->usage = 6;
    return i < 6;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：设置（app_personal_set_shortcuts）。
 * EN: Host test fixtures and assertions for ui: set (app_personal_set_shortcuts).
 * 参数 / Parameters: const char *v
 * 返回类型 / Return type: bool
 */
bool app_personal_set_shortcuts(const char *v)
{
    (void)v;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_personal_todo；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_todo in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned i, app_todo_t *v
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_personal_todo(unsigned i, app_todo_t *v)
{
    memset(v, 0, sizeof(*v));
    return i < 8;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：设置（app_personal_set_todo）。
 * EN: Host test fixtures and assertions for ui: set (app_personal_set_todo).
 * 参数 / Parameters: unsigned i, const char *v
 * 返回类型 / Return type: bool
 */
bool app_personal_set_todo(unsigned i, const char *v)
{
    (void)v;
    return i < 8;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_personal_toggle_todo；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_toggle_todo in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned i
 * 返回类型 / Return type: bool
 */
bool app_personal_toggle_todo(unsigned i)
{
    return i < 8;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_personal_usage；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_usage in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: app_usage_t *v
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memset
 */
void app_personal_usage(app_usage_t *v)
{
    memset(v, 0, sizeof(*v));
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：设置（app_personal_key_set）。
 * EN: Host test fixtures and assertions for ui: set (app_personal_key_set).
 * 参数 / Parameters: unsigned k, const char *v
 * 返回类型 / Return type: bool
 */
bool app_personal_key_set(unsigned k, const char *v)
{
    (void)v;
    return k < 2;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：取得（app_personal_key_get）。
 * EN: Host test fixtures and assertions for ui: get (app_personal_key_get).
 * 参数 / Parameters: unsigned k, char v[129]
 * 返回类型 / Return type: bool
 */
bool app_personal_key_get(unsigned k, char v[129])
{
    (void)k;
    v[0] = 0;
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_personal_mail_count；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_mail_count in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: unsigned
 */
unsigned app_personal_mail_count(void)
{
    return 0;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_personal_mail；具体数据流见下面的调用和返回分支。
 * EN: Helper app_personal_mail in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned i, app_mail_t *v
 * 返回类型 / Return type: bool
 */
bool app_personal_mail(unsigned i, app_mail_t *v)
{
    (void)i;
    (void)v;
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：读取（app_personal_mail_read）。
 * EN: Host test fixtures and assertions for ui: read (app_personal_mail_read).
 * 返回类型 / Return type: void
 */
void app_personal_mail_read(void)
{
}

#include "app_mail.h"
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：推进一个状态机步骤（app_mail_ui_step）。
 * EN: Host test fixtures and assertions for ui: advance one state-machine step (app_mail_ui_step).
 * 返回类型 / Return type: void
 */
void app_mail_ui_step(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：发送/提交（app_mail_send）。
 * EN: Host test fixtures and assertions for ui: send/submit (app_mail_send).
 * 参数 / Parameters: const char *p
 * 返回类型 / Return type: bool
 */
bool app_mail_send(const char *p)
{
    (void)p;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：请求取消（app_mail_cancel）。
 * EN: Host test fixtures and assertions for ui: request cancellation (app_mail_cancel).
 * 返回类型 / Return type: void
 */
void app_mail_cancel(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：读取（app_mail_read）。
 * EN: Host test fixtures and assertions for ui: read (app_mail_read).
 * 参数 / Parameters: app_mail_snapshot_t *p
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_mail_read(app_mail_snapshot_t *p)
{
    memset(p, 0, sizeof(*p));
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_platform_device_id；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_device_id in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 */
uint32_t app_platform_device_id(void)
{
    return 0x12345678;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_transfer_armed；具体数据流见下面的调用和返回分支。
 * EN: Helper app_transfer_armed in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_transfer_armed(void)
{
    return false;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：读取（app_audio_wave_read）。
 * EN: Host test fixtures and assertions for ui: read (app_audio_wave_read).
 * 参数 / Parameters: app_audio_wave_t *w
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_audio_wave_read(app_audio_wave_t *w)
{
    memset(w, 0, sizeof(*w));
    return true;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_console_quiesce；具体数据流见下面的调用和返回分支。
 * EN: Helper app_console_quiesce in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_console_quiesce(void)
{
    return true;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_companion_pc；具体数据流见下面的调用和返回分支。
 * EN: Helper app_companion_pc in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: const char *
 */
const char *app_companion_pc(void)
{
    return "";
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：读取（app_runtime_diagnostics_read）。
 * EN: Host test fixtures and assertions for ui: read (app_runtime_diagnostics_read).
 * 参数 / Parameters: app_diagnostics_snapshot_t *d
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memset
 */
void app_runtime_diagnostics_read(app_diagnostics_snapshot_t *d)
{
    memset(d, 0, sizeof(*d));
    d->task_health_ok = true;
    d->free_heap_bytes = diagnostic_free_heap;
    d->minimum_heap_bytes = 4096;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_life_attach；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_attach in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned i, const char *p, bool v
 * 返回类型 / Return type: bool
 */
bool app_life_attach(unsigned i, const char *p, bool v)
{
    (void)i;
    (void)p;
    (void)v;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：复制（app_cloud_copy）。
 * EN: Host test fixtures and assertions for ui: copy (app_cloud_copy).
 * 参数 / Parameters: uint32_t *r, unsigned o, char *p, unsigned c, unsigned *t, bool *v
 * 返回类型 / Return type: bool
 */
bool app_cloud_copy(uint32_t *r, unsigned o, char *p, unsigned c, unsigned *t, bool *v)
{
    (void)r;
    (void)o;
    (void)p;
    (void)c;
    (void)t;
    (void)v;
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：启动/初始化（app_note_export_start）。
 * EN: Host test fixtures and assertions for ui: start/initialize (app_note_export_start).
 * 参数 / Parameters: unsigned i
 * 返回类型 / Return type: bool
 */
bool app_note_export_start(unsigned i)
{
    (void)i;
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：推进一个状态机步骤（app_note_export_step）。
 * EN: Host test fixtures and assertions for ui: advance one state-machine step (app_note_export_step).
 * 返回类型 / Return type: void
 */
void app_note_export_step(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：请求取消（app_note_export_cancel）。
 * EN: Host test fixtures and assertions for ui: request cancellation (app_note_export_cancel).
 * 返回类型 / Return type: void
 */
void app_note_export_cancel(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：判断忙状态（app_note_export_busy）。
 * EN: Host test fixtures and assertions for ui: check busy state (app_note_export_busy).
 * 返回类型 / Return type: bool
 */
bool app_note_export_busy(void)
{
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_note_export_status；具体数据流见下面的调用和返回分支。
 * EN: Helper app_note_export_status in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: const char *
 */
const char *app_note_export_status(void)
{
    return "No export";
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_platform_reset_info；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_reset_info in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: uint32_t *flags, uint32_t *fault
 * 返回类型 / Return type: void
 */
void app_platform_reset_info(uint32_t *flags, uint32_t *fault)
{
    *flags = 0;
    *fault = 0;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：推进一个状态机步骤（app_log_step）。
 * EN: Host test fixtures and assertions for ui: advance one state-machine step (app_log_step).
 * 返回类型 / Return type: void
 */
void app_log_step(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：启动/初始化（app_log_start）。
 * EN: Host test fixtures and assertions for ui: start/initialize (app_log_start).
 * 参数 / Parameters: bool m
 * 返回类型 / Return type: bool
 */
bool app_log_start(bool m)
{
    (void)m;
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：请求停止（app_log_stop）。
 * EN: Host test fixtures and assertions for ui: request stop (app_log_stop).
 * 返回类型 / Return type: void
 */
void app_log_stop(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：判断忙状态（app_log_busy）。
 * EN: Host test fixtures and assertions for ui: check busy state (app_log_busy).
 * 返回类型 / Return type: bool
 */
bool app_log_busy(void)
{
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_log_status；具体数据流见下面的调用和返回分支。
 * EN: Helper app_log_status in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: const char *
 */
const char *app_log_status(void)
{
    return "Idle";
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_log_path；具体数据流见下面的调用和返回分支。
 * EN: Helper app_log_path in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 返回类型 / Return type: const char *
 */
const char *app_log_path(void)
{
    return "";
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_cloud_search_city；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_search_city in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *p
 * 返回类型 / Return type: bool
 */
bool app_cloud_search_city(const char *p)
{
    (void)p;
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_cloud_city_result；具体数据流见下面的调用和返回分支。
 * EN: Helper app_cloud_city_result in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned i, app_city_t *p
 * 返回类型 / Return type: bool
 */
bool app_cloud_city_result(unsigned i, app_city_t *p)
{
    (void)i;
    (void)p;
    return false;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言中的辅助函数 app_life_card；具体数据流见下面的调用和返回分支。
 * EN: Helper app_life_card in Host test fixtures and assertions for ui; see calls and return branches for its data flow.
 * 参数 / Parameters: bool l, unsigned i
 * 返回类型 / Return type: unsigned
 */
unsigned app_life_card(bool l, unsigned i)
{
    (void)l;
    return i;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ui 主机测试替身/断言：设置（app_life_set_card）。
 * EN: Host test fixtures and assertions for ui: set (app_life_set_card).
 * 参数 / Parameters: bool l, unsigned i, unsigned k
 * 返回类型 / Return type: bool
 */
bool app_life_set_card(bool l, unsigned i, unsigned k)
{
    (void)l;
    (void)i;
    (void)k;
    return true;
}

/* Storage/BOT tests own the card-transfer protocol; UI starts with local media. */
bool app_usb_storage_request(bool enabled) { (void)enabled;return true; }
bool app_usb_storage_busy(void) { return false; }
void app_usb_storage_read(app_usb_storage_snapshot_t *s) { memset(s,0,sizeof(*s)); }
