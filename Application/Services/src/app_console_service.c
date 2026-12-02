/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_console_service.c
 * ZH: USB串口命令和回复。接收分片先组行；输入过长后重新同步，不把截断内容当有效命令。
 * EN: USB serial commands and replies.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_console.h"
#include "app_console_files.h"
#include "app_remote.h"
#include "app_companion.h"
#include "app_console_port.h"
#include "app_settings.h"
#include "app_runtime.h"
#include "app_audio.h"
#include "app_audio_denoise.h"
#include "app_music.h"
#include "app_usb_storage.h"
#include "app_storage.h"
#include "app_platform.h"
#include "app_links.h"
#include "app_file_radio.h"
#include "app_power.h"
#include "app_sensors.h"
#include "app_i2c.h"
#include "app_update.h"
#include <stdio.h>
#include <string.h>
static char s_line[224], s_reply[256];
static unsigned s_used;
static bool s_drop, s_file_wait, s_esp_wait;
static int measure_hex_byte(const char *text)
{
    unsigned i, value = 0U;
    for (i = 0U; i < 2U; ++i) { /* 只处理已经检查长度的两位十六进制，拒绝符号和超长整数。 */
        unsigned char c = (unsigned char)text[i];
        unsigned digit;
        if (c >= '0' && c <= '9') digit = c - '0';
        else if (c >= 'A' && c <= 'F') digit = c - 'A' + 10U;
        else if (c >= 'a' && c <= 'f') digit = c - 'a' + 10U;
        else return -1;
        value = value * 16U + digit;
    }
    return (int)value;
}
static void measure_read_command(void)
{
    int address, reg;
    uint8_t bytes[2];
    uint32_t error;
    app_io_result_t result;
    app_power_snapshot_t power;
    if (strlen(s_line) != 18U || s_line[12] != ' ' || s_line[15] != ' ') goto syntax;
    address = measure_hex_byte(s_line + 13); reg = measure_hex_byte(s_line + 16);
    /* 限于INA226的16种地址以及配置、原始读数、只读身份寄存器；不提供配置写入。 */
    if (address < 0x40 || address > 0x4F ||
        (reg != 0 && reg != 1 && reg != 2 && reg != 0xFE && reg != 0xFF)) goto syntax;
    if (!app_power_read(&power) || power.mode != APP_POWER_ACTIVE) {
        strcpy(s_reply, "ERR MEASURE NOT_ACTIVE\r\n"); return;
    }
    /* 一条命令只做一次两字节读取；锁/超时/恢复与正常传感器事务相同。 */
    result = app_i2c_read_diagnostic(APP_I2C_SENSORS, (uint8_t)address, (uint8_t)reg,
                                     bytes, sizeof(bytes), &error);
    if (result == APP_IO_OK)
        snprintf(s_reply, sizeof(s_reply), "OK MEASURE ADDR=%02X REG=%02X VALUE=%02X%02X IO=0 HAL=%08lX\r\n",
                 (unsigned)address, (unsigned)reg, (unsigned)bytes[0], (unsigned)bytes[1], (unsigned long)error);
    else /* 失败不输出未完成或旧的字节；HAL属于这一次读取，而非总线首次失败记录。 */
        snprintf(s_reply, sizeof(s_reply), "ERR MEASURE ADDR=%02X REG=%02X IO=%u HAL=%08lX\r\n",
                 (unsigned)address, (unsigned)reg, (unsigned)result, (unsigned long)error);
    return;
syntax:
    strcpy(s_reply, "ERR MEASURE_READ AA RR; HEX AA=40..4F RR=00/01/02/FE/FF\r\n");
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB串口命令和回复中的辅助函数 number；具体数据流见下面的调用和返回分支。
 * EN: Helper number in USB serial commands and replies; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *s, unsigned *v
 * 返回类型 / Return type: bool
 */
static bool number(const char *s, unsigned *v)
{
    unsigned n = 0;
    if (!*s)
        return false;
    while (*s)
    {
        if (*s < '0' || *s > '9' || n > 100U)
            return false;
        n = n * 10U + (unsigned)(*s++ - '0');
    }
    if (n > 100U)
        return false;
    *v = n;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB串口命令和回复中的辅助函数 command；具体数据流见下面的调用和返回分支。
 * EN: Helper command in USB serial commands and replies; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_console_files_command, app_companion_command, strcmp, strcpy, app_runtime_diagnostics_read, app_runtime_storage_read, app_audio_read, app_links_read, snprintf, strncmp ...
 */
static void command(void)
{
    if(app_remote_command(s_line,s_reply,sizeof(s_reply)))return;
    bool ok = false;
    unsigned n;
    app_settings_snapshot_t settings;
    if (!strncmp(s_line, "MEASURE_READ", 12U)) { measure_read_command(); return; }
    if (!strcmp(s_line, "MEASURE_STATUS")) {
        app_sensor_snapshot_t sensor;
        if (!app_sensors_read(&sensor)) strcpy(s_reply, "ERR MEASURE BUSY\r\n");
        else snprintf(s_reply, sizeof(s_reply),
            "OK MEASURE VALID=%u MS=%lu UV=%lu UA=%ld RAW=%ld ZERO=%ld ZSTATE=%u N=%u\r\n",
            sensor.measurement_valid ? 1U : 0U, (unsigned long)sensor.measurement_sample_ms,
            (unsigned long)sensor.bus_microvolts, (long)sensor.current_microamps,
            (long)sensor.raw_current_microamps, (long)sensor.zero_microamps,
            (unsigned)sensor.zero_status, (unsigned)sensor.zero_samples);
        return; /* 只读已发布的快照，不与传感器任务争抢采集或改变零点。 */
    }
    if (app_console_files_command(s_line))
    {
        s_file_wait = true;
        return;
    }
    if (app_companion_command(s_line, s_reply, sizeof(s_reply)))
        return;
    if (!strcmp(s_line, "PING"))
    {
        strcpy(s_reply, "OK PONG\r\n");
        return;
    }
    if (!strcmp(s_line, "UPDATE STATUS"))
    {
        app_update_snapshot_t v;
        if (!app_update_read(&v))
            strcpy(s_reply, "ERR UPDATE NOT_READY\r\n");
        else
            snprintf(s_reply, sizeof(s_reply),
                     "OK UPDATE CURRENT=%lu SLOT=%d CONFIRMED=%u STATE=%u ERROR=%u BUSY=%u VERSION=%lu DONE=%lu TOTAL=%lu\r\n",
                     (unsigned long)v.current_version, (int)v.current_slot, (unsigned)v.confirmed,
                     (unsigned)v.state, (unsigned)v.error, (unsigned)v.busy,
                     (unsigned long)v.version, (unsigned long)v.processed, (unsigned long)v.total);
        return;
    }
    if (!strcmp(s_line, "UPDATE CHECK") || !strcmp(s_line, "UPDATE INSTALL") ||
        !strcmp(s_line, "UPDATE CANCEL"))
    {
        if (!strcmp(s_line, "UPDATE CANCEL"))
        {
            app_update_cancel();
            ok = true;
        }
        else
            ok = !strcmp(s_line, "UPDATE CHECK") ? app_update_check() : app_update_install();
        strcpy(s_reply, ok ? "OK ACCEPTED\r\n" : "ERR UPDATE BUSY_OR_STATE\r\n");
        return;
    }
    if (!strcmp(s_line, "HELP"))
    {
        strcpy(s_reply,
               "OK PING STATUS POWER_DIAG DISPLAY_DIAG MUSIC_STATUS MUSIC_DIAG BRIGHTNESS 5..100 VOLUME 0..100 WIFI ON|OFF ESP FLASH RADIO text "
               "SPEAKER ON|OFF RECORD VOICE STOP_AUDIO POWER ACTIVE|AOD|STOP\r\n");
        return;
    }
    if (!strcmp(s_line, "POWER_DIAG")) /* 精确匹配，不能把附带参数当成电源控制。 / Exact, read-only command. */
    {
        if (!app_console_port_power_diag(s_reply, sizeof(s_reply))) /* 由平台解释硬件状态。 / Platform owns hardware interpretation. */
            strcpy(s_reply, "ERR POWER_DIAG\r\n");
        return;
    }
    if (!strcmp(s_line, "DISPLAY_DIAG")) /* 仅接受无参数查询，不能借此变更SPI或显示状态。 / Exact query, no display controls. */
    {
        if (!app_console_port_display_diag(s_reply, sizeof(s_reply))) /* 平台保证回复完整或显式失败。 / Require a complete platform reply. */
            strcpy(s_reply, "ERR DISPLAY_DIAG\r\n");
        return;
    }
    if (!strcmp(s_line, "STATUS"))
    {
        app_diagnostics_snapshot_t d;
        app_storage_snapshot_t sd;
        app_audio_snapshot_t a;
        app_links_snapshot_t l;
        app_runtime_diagnostics_read(&d);
        app_runtime_storage_read(&sd);
        if (!app_audio_read(&a) || !app_links_read(&l))
        {
            strcpy(s_reply, "ERR BUSY\r\n");
            return;
        }
        snprintf(s_reply, sizeof(s_reply),
                 "OK SD=%u AUDIO=%u WIFI=%u HEALTH=%u HEAP=%lu MIN_HEAP=%lu DROPPED=%lu\r\n",
                 (unsigned)sd.state, (unsigned)a.state, (unsigned)l.wifi_state,
                 (unsigned)d.task_health_ok, (unsigned long)d.free_heap_bytes,
                 (unsigned long)d.minimum_heap_bytes, (unsigned long)d.dropped_events);
        return;
    }
    if (!strcmp(s_line, "STORAGE_DIAG"))
    {
        app_storage_diag_t d;
        if (app_storage_diag_read(&d)) /* 只复制owner发布的文件事务统计，不发新的磁盘请求。 */
            snprintf(s_reply, sizeof(s_reply),
                "OK STORAGE_DIAG N=%lu LAST_MS=%lu MAX_MS=%lu AUDIO_MAX_MS=%lu CLIENT=%u OP=%u SLOW_CLIENT=%u SLOW_OP=%u DEFER=%lu AUDIO_RO=%u AUDIO_WR=%u\r\n",
                (unsigned long)d.transactions, (unsigned long)d.last_ms, (unsigned long)d.max_ms,
                (unsigned long)d.audio_max_ms, (unsigned)d.last_client, (unsigned)d.last_operation,
                (unsigned)d.slow_client, (unsigned)d.slow_operation, (unsigned long)d.deferred,
                (unsigned)d.audio_read_open, (unsigned)d.audio_write_open);
        else strcpy(s_reply, "ERR DIAG_UNAVAILABLE\r\n");
        return;
    }
    if (!strcmp(s_line, "SETTINGS_DIAG"))
    {
        if (app_settings_read(&settings))
            snprintf(s_reply, sizeof(s_reply), "OK SETTINGS_DIAG VOLUME=%u REV=%lu DIRTY=%u ERROR=%u\r\n",
                (unsigned)settings.value.volume, (unsigned long)settings.revision,
                (unsigned)settings.dirty, (unsigned)settings.storage_error);
        else strcpy(s_reply, "ERR DIAG_UNAVAILABLE\r\n");
        return;
    }
    if (!strcmp(s_line, "AUDIO_DIAG"))
    {
        app_audio_snapshot_t a;
        app_audio_diag_t d;
        if (app_audio_read(&a) && app_audio_diag_read(&d)) /* 读两份缓存；不打断采集，不访问音频芯片。 */
            snprintf(s_reply, sizeof(s_reply),
                "OK AUDIO_DIAG STATE=%u ERROR=%u BYTES=%lu LEVEL=%u CLIP=%u SPEECH=%u CAP=%lu WR=%lu QUEUE=%u PEAK=%u LIMIT=%u IO_MS=%lu GAP_MS=%lu SOURCE=%u TEST=%u PATH=%s\r\n",
                (unsigned)a.state, (unsigned)a.error, (unsigned long)a.recorded_bytes,
                (unsigned)a.level, (unsigned)a.clip_per_mille, (unsigned)a.speech_seen,
                (unsigned long)d.captured_blocks, (unsigned long)d.written_blocks,
                (unsigned)d.queue_used, (unsigned)d.queue_peak, (unsigned)d.queue_capacity,
                (unsigned long)d.io_max_ms, (unsigned long)d.gap_max_ms, (unsigned)d.overrun_source, (unsigned)d.probe, a.path);
        else strcpy(s_reply, "ERR DIAG_UNAVAILABLE\r\n");
        return;
    }
    if (!strcmp(s_line, "SENSOR_DIAG"))
    {
        app_sensor_diag_t d;
        if (app_sensors_diag_read(&d))
            snprintf(s_reply, sizeof(s_reply),
                "OK SENSOR_DIAG ADDR=18 WHO=%02X C1=%02X C2=%02X C6=%02X VALID=%u X=%d Y=%d Z=%d N=%lu FAIL=%lu AGE_MS=%lu\r\n",
                (unsigned)d.who, (unsigned)d.ctrl1, (unsigned)d.ctrl2, (unsigned)d.ctrl6,
                (unsigned)d.valid, (int)d.x, (int)d.y, (int)d.z, (unsigned long)d.samples,
                (unsigned long)d.failures, (unsigned long)(app_platform_time_ms()-d.sample_ms));
        else strcpy(s_reply, "ERR DIAG_UNAVAILABLE\r\n");
        return; /* 只读同一份缓存，不与传感器任务抢设备或改变配置。 */
    }
    if (!strcmp(s_line, "SD_DIAG") || !strcmp(s_line, "CODEC_DIAG") || !strcmp(s_line, "I2C_DIAG"))
    {
        bool ready = !strcmp(s_line,"SD_DIAG") ? app_console_port_sd_diag(s_reply,sizeof(s_reply)) :
                     !strcmp(s_line,"CODEC_DIAG") ? app_console_port_codec_diag(s_reply,sizeof(s_reply)) :
                                                  app_console_port_i2c_diag(s_reply,sizeof(s_reply));
        if(!ready) strcpy(s_reply,"ERR DIAG_UNAVAILABLE\r\n");
        return;
    }
    if (!strcmp(s_line,"TOUCH_DIAG")) {
        if(!app_console_port_touch_diag(s_reply,sizeof(s_reply))) strcpy(s_reply,"ERR DIAG_UNAVAILABLE\r\n");
        return;
    }
    if (!strcmp(s_line, "RESET_DIAG"))
    {
        uint32_t flags, fault;
        app_platform_reset_info(&flags, &fault);
        snprintf(s_reply, sizeof(s_reply), "OK RESET FLAGS=%08lX FAULT=%08lX UPTIME_MS=%lu\r\n",
                 (unsigned long)flags, (unsigned long)fault, (unsigned long)app_platform_time_ms());
        return; /* Cached boot evidence only; never clear reset flags or request reset. */
    }
    /* Read-only snapshots: a playback error can be diagnosed without opening the music view.
     * 只读查询保存最后一次失败阶段和时序峰值，不复位解码器或清除错误现场。 */
    if (!strcmp(s_line, "MUSIC_STATUS"))
    {
        app_music_snapshot_t m;
        if (!app_music_read(&m))
            strcpy(s_reply, "ERR BUSY\r\n");
        else
            snprintf(s_reply, sizeof(s_reply),
                     "OK MUSIC STATE=%u ERROR=%u TRACK=%u EPOCH=%lu MS=%lu TOTAL=%lu HZ=%lu "
                     "KNOWN=%u INDEX=%u PCT=%u SEEK=%u TARGET=%lu MODE=%u\r\n",
                     (unsigned)m.state, (unsigned)m.error, (unsigned)m.selected,
                     (unsigned long)m.track_epoch, (unsigned long)m.played_ms,
                     (unsigned long)m.total_ms, (unsigned long)m.sample_rate,
                     (unsigned)m.duration_known, (unsigned)m.indexing, (unsigned)m.index_percent,
                     (unsigned)m.seeking, (unsigned long)m.seek_target_ms, (unsigned)m.mode);
        return;
    }
    if (!strcmp(s_line, "USB SD STATUS"))
    {
        app_usb_storage_snapshot_t usb;
        app_usb_storage_read(&usb);
        snprintf(s_reply, sizeof(s_reply), "OK USB_SD STATE=%u ERROR=%lu READ=%lu WRITE=%lu\r\n",
                 (unsigned)usb.state, (unsigned long)usb.error,
                 (unsigned long)usb.read_blocks, (unsigned long)usb.written_blocks);
        return;
    }
    if (!strcmp(s_line, "MUSIC_IO"))
    {
        app_music_diag_t d;
        if(!app_music_diag_read(&d)) strcpy(s_reply,"ERR BUSY\r\n");
        else snprintf(s_reply,sizeof(s_reply),"OK MUSIC_IO FIRST_OP1=%lu FRESULT=%lu WAIT_MS=%lu\r\n",
            (unsigned long)d.first_file_op,(unsigned long)d.first_file_error,(unsigned long)d.first_file_wait_ms);
        return;
    }
    if (!strcmp(s_line, "MUSIC_DIAG"))
    {
        app_music_diag_t d;
        if (!app_music_diag_read(&d))
            strcpy(s_reply, "ERR BUSY\r\n");
        else
            snprintf(s_reply, sizeof(s_reply),
                     "OK MUSIC STAGE=%u UNDER=%lu DEC_US=%lu IO_MS=%lu GAP_MS=%lu FRAMES=%lu "
                     "BYTES=%lu PCM=%lu FRAME_AT=%lu READ_AT=%lu BACKEND=%lu\r\n",
                     (unsigned)d.error_stage, (unsigned long)d.underruns,
                     (unsigned long)d.decode_peak_us, (unsigned long)d.io_peak_ms,
                     (unsigned long)d.step_gap_peak_ms, (unsigned long)d.decoded_frames,
                     (unsigned long)d.read_bytes, (unsigned long)d.buffered_frames,
                     (unsigned long)d.frame_offset, (unsigned long)d.read_offset,
                     (unsigned long)d.backend_status);
        return;
    }
    if (!strncmp(s_line, "BRIGHTNESS ", 11U) && number(s_line + 11U, &n) && n >= 5U)
    {
        if (app_settings_read(&settings))
        {
            settings.value.brightness = (uint8_t)n;
            ok = app_settings_update(&settings.value, APP_SETTING_BRIGHTNESS);
        }
    }
    else if (!strncmp(s_line, "VOLUME ", 7U) && number(s_line + 7U, &n))
    {
        if (app_settings_read(&settings))
        {
            settings.value.volume = (uint8_t)n;
            ok = app_settings_update(&settings.value, APP_SETTING_VOLUME);
        }
    }
    else if (!strcmp(s_line, "SPEAKER ON"))
        ok = app_audio_set_speaker(true); /* 请求音频拥有者启用外放；空闲/录音/故障仍保持功放关闭。 */
    else if (!strcmp(s_line, "SPEAKER OFF"))
        ok = app_audio_set_speaker(false); /* 耳机继续沿编解码器输出，关闭独立扬声器功放。 */
    else if (!strcmp(s_line, "USB SD ON"))
        ok = app_usb_storage_request(true);
    else if (!strcmp(s_line, "USB SD OFF"))
        ok = app_usb_storage_request(false);
    else if (!strcmp(s_line, "MUSIC SCAN"))
        ok = !app_usb_storage_busy() && app_music_library_refresh();
    else if (!strncmp(s_line, "MUSIC PLAY ", 11U) && number(s_line + 11U, &n))
        ok = !app_usb_storage_busy() && app_music_play(n);
    else if (!strncmp(s_line, "MUSIC MODE ", 11U) && number(s_line + 11U, &n))
        ok = app_music_set_mode(n);
    else if (!strcmp(s_line, "MUSIC PAUSE"))
        ok = app_music_pause(true);
    else if (!strcmp(s_line, "MUSIC RESUME"))
        ok = !app_usb_storage_busy() && app_music_pause(false);
    else if (!strcmp(s_line, "WIFI ON"))
        ok = app_links_wifi_power(true);
    else if (!strncmp(s_line, "ESP ", 4U) && strcmp(s_line, "ESP FLASH")) {
        s_esp_wait = app_links_esp_submit(s_line + 4);
        if (s_esp_wait) return; /* 回复必须等owner实际执行，不能把排队成功当作已发送。 */
    }
    else if (!strcmp(s_line, "ESP FLASH"))
        ok = app_links_wifi_flash();
    else if (!strcmp(s_line, "WIFI OFF"))
        ok = app_links_wifi_power(false);
    else if (!strcmp(s_line, "RADIO_CONFIG"))
        ok = app_links_radio_retry();
    else if (!strcmp(s_line, "RADIO_DIAG")) {
        app_links_snapshot_t link;
        if(app_links_read(&link)) {
            snprintf(s_reply,sizeof(s_reply),"OK radio_config=%u error=%u waiting=%u failed=%u rx=%lu ack=%lu crc=%lu loss=%lu\r\n",link.radio_config,link.radio_config_error,link.radio_waiting,link.radio_failed,(unsigned long)link.radio_received,(unsigned long)link.radio_acked,(unsigned long)link.radio_crc_errors,(unsigned long)link.radio_losses);
            return;
        }
    }
    else if (!strncmp(s_line, "RADIO_FILE ", 11U))
        ok = !app_usb_storage_busy() && app_file_radio_send(s_line+11U,false);
    else if (!strncmp(s_line, "RADIO ", 6U))
        ok = app_links_send(s_line + 6U);
    else if (!strncmp(s_line, "RECORD_TEST ", 12U) && number(s_line + 12U, &n))
        ok = !app_usb_storage_busy() && app_audio_record_probe(n); /* 只入队，由音频任务设置一次性测试模式。 */
    else if (!strcmp(s_line, "RECORD"))
        ok = app_audio_record();
    else if (!strcmp(s_line, "VOICE"))
        ok = app_audio_record_voice();
    else if (!strcmp(s_line,"DENOISE_DIAG")) {
        if(app_audio_denoise_diag(s_reply,sizeof(s_reply)))return;
    }
    else if (!strncmp(s_line,"DENOISE ",8U) && number(s_line+8U,&n) && n<=1U) {
        app_audio_snapshot_t audio; /* 与UI同样只允许空闲/错误态切换，不中断播放。 */
        if(app_audio_read(&audio) && (audio.state==APP_AUDIO_IDLE || audio.state==APP_AUDIO_ERROR)) {
            app_audio_denoise_enable(n!=0U); ok=true; /* 单字节选择，在下一次回放begin锁定。 */
        }
    }
    else if (!strncmp(s_line, "PLAY ", 5U))
        ok = !app_usb_storage_busy() && app_audio_play(s_line + 5U); /* 路径校验与活动态拒绝由音频owner接口完成；调试后可选回原人声，不改写录音文件。 */
    else if (!strcmp(s_line, "STOP_AUDIO"))
    {
        app_audio_stop();
        ok = true;
    }
    else if (!strcmp(s_line, "POWER ACTIVE"))
        ok = app_power_request(APP_POWER_ACTIVE);
    else if (!strcmp(s_line, "POWER AOD"))
        ok = app_power_request(APP_POWER_AOD);
    else if (!strcmp(s_line, "POWER OFF"))
        ok = app_power_request(APP_POWER_OFF);
    else if (!strcmp(s_line, "POWER STOP"))
        ok = app_power_request(APP_POWER_STOP);
    strcpy(s_reply, ok ? "OK ACCEPTED\r\n" : "ERR INVALID_OR_BUSY\r\n");
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB串口命令和回复：轮询推进（app_console_poll）。
 * EN: USB serial commands and replies: poll/advance (app_console_poll).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_console_files_step, app_console_files_reply, app_console_port_send, strlen, app_console_port_read, strcpy, command, memset
 */
void app_console_poll(void)
{
    uint8_t byte;
    bool lost;
    unsigned budget;
    app_console_files_step();
    if(app_remote_tx_busy())return; /* Finish a binary packet before any ASCII reply. */
    if (s_esp_wait) {
        if (!app_links_esp_reply(s_reply, sizeof(s_reply))) return;
        s_esp_wait = false;
    }
    if (s_file_wait)
    {
        if (!app_console_files_reply(s_reply, sizeof(s_reply)))
            return;
        s_file_wait = false;
    }
    /* One outstanding reply: USB backpressure cannot overwrite in-flight bytes. */
    if (s_reply[0])
    {
        if (app_console_port_send(s_reply, (uint16_t)strlen(s_reply)))
            s_reply[0] = 0;
        else
            return;
    }
    for (budget = 0; budget < sizeof(s_line); ++budget) /* 一轮至多一条完整命令，减少96字节烧录分片的往返等待。 */
    {
        uint16_t got = app_console_port_read(&byte, 1U, &lost);
        if (lost)
        {
            s_used = 0;
            s_drop = true;
        }
        if (!got) {
            app_remote_idle(); /* Pending mouse/key commands take priority over another row packet. */
            return;
        }
        if (byte == '\r')
            continue;
        if (byte == '\n')
        {
            s_line[s_used] = 0;
            if (s_drop)
                strcpy(s_reply, "ERR RX_LOST_OR_TOO_LONG; RETRY\r\n");
            else if (s_used)
                command();
            memset(s_line, 0, sizeof(s_line));
            s_used = 0;
            s_drop = false;
            return;
        }
        if (byte < 32U || byte == 127U || s_used + 1U >= sizeof(s_line))
            s_drop = true;
        if (!s_drop)
            s_line[s_used++] = (char)byte;
    }
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB串口命令和回复中的辅助函数 app_console_quiesce；具体数据流见下面的调用和返回分支。
 * EN: Helper app_console_quiesce in USB serial commands and replies; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_console_files_quiesce
 */
bool app_console_quiesce(void)
{
    return app_console_files_quiesce();
}
