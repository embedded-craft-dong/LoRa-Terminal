/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_console.c
 * ZH: console 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for console.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_console.h"
#include "app_console_port.h"
#include "app_settings.h"
#include "app_runtime.h"
#include "app_audio.h"
#include "app_music.h"
#include "app_usb_storage.h"
#include "app_storage.h"
#include "app_links.h"
#include "app_power.h"
#include "app_sensors.h"
#include "app_i2c.h"
#include "app_update.h"
#include <assert.h>
#include "app_remote.h"
bool app_remote_command(const char *line,char *reply,unsigned capacity){(void)line;(void)reply;(void)capacity;return false;}
bool app_remote_tx_busy(void){return false;}
void app_remote_idle(void){}
void app_remote_cancel(void){}
#include <stdio.h>
#include <string.h>
#if defined(APP_TEST_CONSOLE_DIAG_FORMAT)
/* 直接编译真实平台格式化函数；只替换硬件头及只读数据提供者。
 * Compile the actual platform formatter; replace only hardware headers and read-only providers. */
#define __MAIN_H
#define ILI9341_DMA_H
#include "app_usb_power_stm32.h"
#define APP_BOARD_CONFIG_H /* 本模式仅替换寄存器模型，不链接真实HAL。 / Test-only register model. */
typedef struct { uint32_t CR1, CCER, CCMR1, ARR, CCR1; } TIM_TypeDef;
typedef struct { uint32_t MODER, OTYPER, ODR, AFR[2]; } GPIO_TypeDef;
static TIM_TypeDef test_timer;
static GPIO_TypeDef test_gpio;
static struct { uint32_t AHB1ENR, APB1ENR; } test_rcc;
static struct { TIM_TypeDef *Instance; } test_backlight = { &test_timer };
#define TIM4 (&test_timer)
#define GPIOD (&test_gpio)
#define RCC (&test_rcc)
#define GPIO_PIN_12 (1U << 12U)
#define LCD_BL_Pin GPIO_PIN_12
#define LCD_BL_GPIO_Port GPIOD
#define GPIO_AF2_TIM4 2U
#define APP_BOARD_BACKLIGHT_TIMER test_backlight
#define APP_BOARD_BACKLIGHT_CHANNEL 0U
#define TIM_CHANNEL_1 0U
#define RCC_AHB1ENR_GPIODEN (1U << 3U)
#define RCC_APB1ENR_TIM4EN (1U << 2U)
#define TIM_CR1_CEN 1U
#define TIM_CR1_DIR 16U
#define TIM_CR1_CMS 96U
#define TIM_CR1_OPM 8U
#define TIM_CCER_CC1E 1U
#define TIM_CCER_CC1P 2U
#define TIM_CCMR1_CC1S 3U
#define TIM_CCMR1_OC1M 112U
#define TIM_OCMODE_PWM1 96U
#if defined(APP_DISPLAY_MAX_TEST) && APP_DISPLAY_MAX_TEST
#define EXPECTED_PROFILE "DISPLAY_MAX"
#elif defined(APP_DISPLAY_REFRESH_TEST) && APP_DISPLAY_REFRESH_TEST
#define EXPECTED_PROFILE "DISPLAY_REFRESH"
#elif defined(APP_POWER_RECOVERY_TEST) && APP_POWER_RECOVERY_TEST
#define EXPECTED_PROFILE "POWER_RECOVERY"
#else
#define EXPECTED_PROFILE "DEFAULT"
#endif
static void set_test_pwm(uint32_t compare)
{
    memset(&test_timer, 0, sizeof(test_timer));
    memset(&test_gpio, 0, sizeof(test_gpio));
    test_rcc.AHB1ENR = RCC_AHB1ENR_GPIODEN;
    test_rcc.APB1ENR = RCC_APB1ENR_TIM4EN;
    test_gpio.MODER = 2U << 24U;
    test_gpio.AFR[1] = GPIO_AF2_TIM4 << 16U;
    test_timer.CR1 = TIM_CR1_CEN;
    test_timer.CCER = TIM_CCER_CC1E;
    test_timer.CCMR1 = TIM_OCMODE_PWM1;
    test_timer.ARR = 999U;
    test_timer.CCR1 = compare;
}
typedef struct {
    uint32_t transfers, pixels, errors, total_ms, last_ms, max_ms;
} LCD_Statistics;
static LCD_Statistics test_stats;
static uint32_t test_write_hz;
uint32_t SystemCoreClock = 168000000U;
void LCD_GetStatistics(LCD_Statistics *stats) { *stats = test_stats; }
uint32_t ScreenBus_WriteHz(void) { return test_write_hz; }
void app_usb_power_snapshot(app_usb_power_snapshot_t *s) { memset(s, 0, sizeof(*s)); }
void app_platform_display_diagnostics(uint32_t *s, uint32_t *e) { *s = 6U; *e = 0U; }
uint32_t app_platform_startup_stage(void) { return 6U; }
#include "../Platform/STM32/src/app_console_power_stm32.c"
static void check_test_backlight(const char *expected)
{
    char buffer[256];
    TIM_TypeDef timer_before = test_timer;
    GPIO_TypeDef gpio_before = test_gpio;
    assert(app_console_port_display_diag(buffer, sizeof(buffer)));
    assert(strstr(buffer, expected));
    assert(strstr(buffer, "PROFILE=" EXPECTED_PROFILE "\r\n"));
    assert(!memcmp(&timer_before, &test_timer, sizeof(test_timer)));
    assert(!memcmp(&gpio_before, &test_gpio, sizeof(test_gpio)));
}
int main(void)
{
    char buffer[258];
    char expected[256];
    LCD_Statistics before;
    unsigned length;
    memset(buffer, 0x5A, sizeof(buffer));
    memset(&test_stats, 0xFF, sizeof(test_stats));
    before = test_stats;
    test_write_hz = UINT32_MAX; /* 最大十进制宽度，测试256回复上限。 / Worst-case field width. */
    set_test_pwm(1000U);
    assert(!app_console_port_display_diag(NULL, 256U));
    assert(!app_console_port_display_diag(buffer + 1, 0U));
    assert(buffer[1] == 0x5A); /* 零容量不得写一个终止符。 / Zero capacity must not write even a terminator. */
    assert(app_console_port_display_diag(buffer + 1, 256U));
    assert(buffer[0] == 0x5A && buffer[257] == 0x5A);
    assert(strstr(buffer + 1, "SPI_HZ=4294967295 TRANSFERS=4294967295 PIXELS=4294967295 ERRORS=4294967295"));
    assert(strstr(buffer + 1, "TOTAL_MS=4294967295 LAST_MS=4294967295 MAX_MS=4294967295 BL_PERCENT=100 PROFILE=" EXPECTED_PROFILE "\r\n"));
    assert(!memcmp(&before, &test_stats, sizeof(before))); /* 查询不能清零统计。 / A query must preserve counters. */
    strcpy(expected, buffer + 1);
    length = (unsigned)strlen(expected);
    assert(length < 256U);
    memset(buffer, 0x5A, sizeof(buffer));
    assert(!app_console_port_display_diag(buffer + 1, (uint16_t)length));
    assert(buffer[1] == 0 && buffer[length + 1U] == 0x5A); /* 缺终止符空间时拒绝，并保住边界。 / Reject a missing terminator slot. */
    assert(app_console_port_display_diag(buffer + 1, (uint16_t)(length + 1U)));
    assert(!strcmp(buffer + 1, expected));
    assert(buffer[0] == 0x5A && buffer[length + 2U] == 0x5A);
    memset(buffer, 0x5A, sizeof(buffer));
    assert(!app_console_port_display_diag(buffer + 1, 1U));
    assert(buffer[1] == 0 && buffer[2] == 0x5A);
    check_test_backlight(" BL_PERCENT=100 ");
    test_timer.CCR1 = 500U;
    check_test_backlight(" BL_PERCENT=50 ");
    test_timer.CCR1 = 0U;
    check_test_backlight(" BL_PERCENT=0 ");
    test_timer.CCR1 = 65535U;
    check_test_backlight(" BL_PERCENT=100 "); /* 超过ARR的比较值按持续高处理。 / Compare beyond ARR saturates high. */
    test_timer.CR1 = 0U;
    check_test_backlight(" BL_PERCENT=NA "); /* 停计数后不把残留CCR当有效PWM。 / Stale CCR is not a running PWM. */
    set_test_pwm(500U); test_timer.CCER = 0U;
    check_test_backlight(" BL_PERCENT=NA ");
    set_test_pwm(500U); test_timer.CCER |= TIM_CCER_CC1P;
    check_test_backlight(" BL_PERCENT=NA ");
    set_test_pwm(500U); test_timer.CCMR1 = 0U;
    check_test_backlight(" BL_PERCENT=NA ");
    set_test_pwm(500U); test_timer.CR1 |= TIM_CR1_DIR;
    check_test_backlight(" BL_PERCENT=NA ");
    set_test_pwm(500U); test_timer.CR1 |= TIM_CR1_CMS;
    check_test_backlight(" BL_PERCENT=NA ");
    set_test_pwm(500U); test_timer.CR1 |= TIM_CR1_OPM;
    check_test_backlight(" BL_PERCENT=NA ");
    set_test_pwm(500U); test_rcc.APB1ENR = 0U;
    check_test_backlight(" BL_PERCENT=NA ");
    set_test_pwm(500U); test_rcc.AHB1ENR = 0U;
    check_test_backlight(" BL_PERCENT=NA ");
    set_test_pwm(500U); test_gpio.AFR[1] = 0U;
    check_test_backlight(" BL_PERCENT=NA ");
    set_test_pwm(500U); test_gpio.OTYPER = LCD_BL_Pin;
    check_test_backlight(" BL_PERCENT=NA ");
    set_test_pwm(500U); test_gpio.MODER = 0U;
    check_test_backlight(" BL_PERCENT=NA ");
    set_test_pwm(500U); test_gpio.MODER = 1U << 24U;
    check_test_backlight(" BL_PERCENT=0 "); /* GPIO强低时，即使CCR仍50%也必须报0。 / Driven low overrides stale 50% CCR. */
    test_gpio.ODR = LCD_BL_Pin;
    check_test_backlight(" BL_PERCENT=100 ");
    test_gpio.OTYPER = LCD_BL_Pin;
    check_test_backlight(" BL_PERCENT=NA ");
    set_test_pwm(0U);
    memset(&test_stats, 0, sizeof(test_stats));
    test_write_hz = 0U;
    assert(app_console_port_display_diag(buffer + 1, 256U));
    assert(!strcmp(buffer + 1, "OK DISPLAY_DIAG SPI_HZ=0 TRANSFERS=0 PIXELS=0 ERRORS=0 TOTAL_MS=0 LAST_MS=0 MAX_MS=0 BL_PERCENT=0 PROFILE=" EXPECTED_PROFILE "\r\n"));
    puts("PASS DISPLAY_DIAG formatter: actual implementation, uint32/capacity boundaries, unchanged counters/registers, PWM 0/50/100/unknown, GPIO override, profile " EXPECTED_PROFILE);
    return 0;
}
#else
static const char *input;
static bool lost, blocked;
static unsigned measure_reads, measure_address, measure_reg;
static app_io_result_t measure_result;
static uint32_t measure_hal;
static bool measure_power_ready = true;
static app_power_mode_t measure_power_mode = APP_POWER_ACTIVE;
bool app_power_read(app_power_snapshot_t *s)
{
    memset(s, 0, sizeof(*s)); s->mode = measure_power_mode; return measure_power_ready;
}
app_io_result_t app_i2c_read_diagnostic(app_i2c_bus_t bus, uint8_t address, uint8_t reg,
                                      void *data, uint16_t length, uint32_t *error)
{
    uint8_t *bytes = data;
    assert(bus == APP_I2C_SENSORS && length == 2 && error);
    ++measure_reads; measure_address = address; measure_reg = reg; *error = measure_hal;
    if (measure_result == APP_IO_OK) { bytes[0] = 0x54; bytes[1] = 0x49; }
    return measure_result;
}
static bool diagnostic_failed, display_diagnostic_failed;
static unsigned update_checks, update_installs, update_cancels;
static bool update_ready = true;
bool app_update_read(app_update_snapshot_t *v)
{
    memset(v, 0, sizeof(*v));
    v->current_version = UINT32_MAX; v->current_slot = -1;
    v->version = v->processed = v->total = UINT32_MAX;
    return update_ready;
}
bool app_update_check(void) { ++update_checks; return update_ready; }
bool app_update_install(void) { ++update_installs; return update_ready; }
void app_update_cancel(void) { ++update_cancels; }
static unsigned display_diagnostic_calls;
static bool music_snapshot_failed;
static bool storage_diag_failed;
bool app_storage_diag_read(app_storage_diag_t *d)
{
    memset(d, 0xFF, sizeof(*d));
    d->audio_read_open = true;
    d->audio_write_open = true;
    return !storage_diag_failed;
}
bool app_audio_diag_read(app_audio_diag_t *d)
{
    memset(d, 0xFF, sizeof(*d));
    return !storage_diag_failed;
}
static bool usb_busy;
static bool speaker_requested, speaker_busy;
bool app_audio_set_speaker(bool enabled)
{
    if (speaker_busy) return false;
    speaker_requested = enabled;
    return true;
}
static unsigned music_play_index = 99U;
bool app_usb_storage_busy(void) { return usb_busy; }
bool app_usb_storage_request(bool enabled) { usb_busy=enabled; return true; }
void app_usb_storage_read(app_usb_storage_snapshot_t *s) { memset(s,0,sizeof(*s));s->state=usb_busy?APP_USB_STORAGE_READY:APP_USB_STORAGE_OFF; }
bool app_music_library_refresh(void) { return true; }
bool app_music_play(unsigned index) { music_play_index=index;return index<APP_MUSIC_MAX_TRACKS; }
bool app_music_set_mode(unsigned mode) { return mode<APP_MUSIC_MODE_COUNT; }
bool app_music_pause(bool paused) { (void)paused;return true; }
uint32_t app_platform_time_ms(void) { return UINT32_MAX; }
void app_platform_reset_info(uint32_t *flags, uint32_t *fault)
{ *flags = 0x20000000U; *fault = 0x1001U; }
bool app_music_read(app_music_snapshot_t *s)
{
    memset(s, 0, sizeof(*s));
    s->state = APP_MUSIC_PLAYING;
    s->played_ms = s->total_ms = s->sample_rate = s->track_epoch = s->seek_target_ms = UINT32_MAX;
    s->selected = UINT16_MAX;
    s->index_percent = UINT8_MAX;
    s->duration_known = s->indexing = s->seeking = true;
    return !music_snapshot_failed;
}
bool app_music_diag_read(app_music_diag_t *d)
{
    memset(d, 0xFF, sizeof(*d));
    d->error_stage = APP_MUSIC_STAGE_OUTPUT;
    return !music_snapshot_failed;
}
static unsigned records, voices, stops;
static char output[256];
static app_preferences_t settings;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console 主机测试替身/断言：读取（app_console_port_read）。
 * EN: Host test fixtures and assertions for console: read (app_console_port_read).
 * 参数 / Parameters: uint8_t *b, uint16_t n, bool *l
 * 返回类型 / Return type: uint16_t
 */
uint16_t app_console_port_read(uint8_t *b, uint16_t n, bool *l)
{
    (void)n;
    *l = lost;
    lost = false;
    if (!*input)
        return 0;
    *b = (uint8_t)*input++;
    return 1;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console 主机测试替身/断言：发送/提交（app_console_port_send）。
 * EN: Host test fixtures and assertions for console: send/submit (app_console_port_send).
 * 参数 / Parameters: const char *b, uint16_t n
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: assert, memcpy
 */
bool app_console_port_send(const char *b, uint16_t n)
{
    if (blocked)
        return false;
    assert(n < sizeof(output));
    memcpy(output, b, n);
    output[n] = 0;
    return true;
}
/* 服务层测试替身不操作引脚；验证命令分派与失败回复。 / No hardware in this dispatch fixture. */
bool app_console_port_power_diag(char *b, uint16_t n)
{
    const char *reply = "OK POWER_DIAG CPU=168000000 BOOT=6 DISPLAY=6 GRANT=1\r\n";
    if (diagnostic_failed || n <= strlen(reply))
        return false;
    strcpy(b, reply);
    return true;
}
/* 这里只测命令分派；实际平台格式化边界另用APP_TEST_CONSOLE_DIAG_FORMAT入口。
 * Dispatch fixture only; the alternate test entry below exercises the real platform formatter. */
bool app_console_port_display_diag(char *b, uint16_t n)
{
    const char *reply = "OK DISPLAY_DIAG SPI_HZ=21000000 TRANSFERS=42 PIXELS=76800 ERRORS=0 TOTAL_MS=59 LAST_MS=3 MAX_MS=59 BL_PERCENT=100 PROFILE=DISPLAY_MAX\r\n";
    ++display_diagnostic_calls;
    if (display_diagnostic_failed || n <= strlen(reply))
        return false;
    strcpy(b, reply);
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console 主机测试替身/断言：读取（app_settings_read）。
 * EN: Host test fixtures and assertions for console: read (app_settings_read).
 * 参数 / Parameters: app_settings_snapshot_t *s
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_settings_read(app_settings_snapshot_t *s)
{
    memset(s, 0, sizeof(*s));
    s->value = settings;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console 主机测试替身/断言：更新（app_settings_update）。
 * EN: Host test fixtures and assertions for console: update (app_settings_update).
 * 参数 / Parameters: const app_preferences_t *p, uint32_t mask
 * 返回类型 / Return type: bool
 */
bool app_settings_update(const app_preferences_t *p, uint32_t mask)
{
    (void)mask;
    settings = *p;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console 主机测试替身/断言：读取（app_runtime_diagnostics_read）。
 * EN: Host test fixtures and assertions for console: read (app_runtime_diagnostics_read).
 * 参数 / Parameters: app_diagnostics_snapshot_t *s
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memset
 */
void app_runtime_diagnostics_read(app_diagnostics_snapshot_t *s)
{
    memset(s, 0, sizeof(*s));
    s->task_health_ok = true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console 主机测试替身/断言：读取（app_runtime_storage_read）。
 * EN: Host test fixtures and assertions for console: read (app_runtime_storage_read).
 * 参数 / Parameters: app_storage_snapshot_t *s
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memset
 */
void app_runtime_storage_read(app_storage_snapshot_t *s)
{
    memset(s, 0, sizeof(*s));
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console 主机测试替身/断言：读取（app_audio_read）。
 * EN: Host test fixtures and assertions for console: read (app_audio_read).
 * 参数 / Parameters: app_audio_snapshot_t *s
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_audio_read(app_audio_snapshot_t *s)
{
    memset(s, 0, sizeof(*s));
    return true;
}
bool app_sensors_diag_read(app_sensor_diag_t *s)
{
    memset(s, 0, sizeof(*s)); s->who=0x44; s->ctrl1=0x30; s->ctrl2=0x0c;
    s->valid=true; s->x=-32768; s->y=32767; s->samples=0xffffffffU;
    return !storage_diag_failed;
}
bool app_sensors_read(app_sensor_snapshot_t *s)
{
    memset(s,0,sizeof(*s)); s->measurement_valid=true; s->measurement_sample_ms=1234;
    s->bus_microvolts=5000000; s->current_microamps=-125; s->raw_current_microamps=500;
    s->zero_microamps=625; s->zero_status=2; s->zero_samples=8;
    return !storage_diag_failed;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console 主机测试替身/断言：读取（app_links_read）。
 * EN: Host test fixtures and assertions for console: read (app_links_read).
 * 参数 / Parameters: app_links_snapshot_t *s
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memset
 */
bool app_links_read(app_links_snapshot_t *s)
{
    memset(s, 0, sizeof(*s));
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console 主机测试替身/断言中的辅助函数 app_links_wifi_power；具体数据流见下面的调用和返回分支。
 * EN: Helper app_links_wifi_power in Host test fixtures and assertions for console; see calls and return branches for its data flow.
 * 参数 / Parameters: bool on
 * 返回类型 / Return type: bool
 */
bool app_links_wifi_power(bool on)
{
    (void)on;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console 主机测试替身/断言：发送/提交（app_links_send）。
 * EN: Host test fixtures and assertions for console: send/submit (app_links_send).
 * 参数 / Parameters: const char *s
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: strlen
 */
bool app_links_send(const char *s)
{
    return strlen(s) <= 48U;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console 主机测试替身/断言中的辅助函数 app_audio_record；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_record in Host test fixtures and assertions for console; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
static char requested_play[32];
static bool play_allowed=true;
static unsigned play_calls;
bool app_audio_play(const char *path) {
    ++play_calls;
    if (!play_allowed || !*path || strlen(path)>=sizeof(requested_play)) return false;
    strcpy(requested_play,path); return true;
}
static unsigned requested_probe;
bool app_audio_record_probe(unsigned profile) { if(profile>14U) return false; requested_probe=profile; return true; }
bool app_audio_record(void)
{
    ++records;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console 主机测试替身/断言中的辅助函数 app_audio_record_voice；具体数据流见下面的调用和返回分支。
 * EN: Helper app_audio_record_voice in Host test fixtures and assertions for console; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_audio_record_voice(void)
{
    ++voices;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console 主机测试替身/断言：请求停止（app_audio_stop）。
 * EN: Host test fixtures and assertions for console: request stop (app_audio_stop).
 * 返回类型 / Return type: void
 */
void app_audio_stop(void)
{
    ++stops;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console 主机测试替身/断言中的辅助函数 app_power_request；具体数据流见下面的调用和返回分支。
 * EN: Helper app_power_request in Host test fixtures and assertions for console; see calls and return branches for its data flow.
 * 参数 / Parameters: app_power_mode_t m
 * 返回类型 / Return type: bool
 */
bool app_power_request(app_power_mode_t m)
{
    (void)m;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console 主机测试替身/断言中的辅助函数 run；具体数据流见下面的调用和返回分支。
 * EN: Helper run in Host test fixtures and assertions for console; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *s
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_console_poll
 */
static void run(const char *s)
{
    unsigned i;
    input = s;
    for (i = 0; i < 12; ++i)
        app_console_poll();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for console: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: run, assert, strcmp, strstr, memset, app_console_poll, puts
 */
int main(void)
{
    char longline[260];
    {
        unsigned i, before;
        const char *bad[] = {"MEASURE_READ\n", "MEASURE_READX 40 FE\n",
            "MEASURE_READ 3F FE\n", "MEASURE_READ 50 FE\n", "MEASURE_READ 40 03\n",
            "MEASURE_READ -1 FE\n", "MEASURE_READ 40 GG\n", "MEASURE_READ 40 FE extra\n",
            "MEASURE_READ 040 FE\n", "MEASURE_READ 40 FE \n"};
        run("MEASURE_STATUS\n");
        assert(!strcmp(output,"OK MEASURE VALID=1 MS=1234 UV=5000000 UA=-125 RAW=500 ZERO=625 ZSTATE=2 N=8\r\n"));
        run("MEASURE_READ 40 FE\n");
        assert(!strcmp(output,"OK MEASURE ADDR=40 REG=FE VALUE=5449 IO=0 HAL=00000000\r\n"));
        assert(measure_reads == 1 && measure_address == 0x40 && measure_reg == 0xFE);
        run("MEASURE_READ 4f ff\n");
        assert(measure_reads == 2 && measure_address == 0x4F && measure_reg == 0xFF);
        run("MEASURE_READ 40 00\n"); run("MEASURE_READ 40 01\n"); run("MEASURE_READ 40 02\n");
        assert(measure_reads == 5 && measure_reg == 2);
        before = measure_reads;
        for (i=0; i<sizeof(bad)/sizeof(bad[0]); ++i) {
            run(bad[i]); assert(!strncmp(output,"ERR MEASURE_READ",16) && measure_reads==before);
        }
        measure_power_ready = false; run("MEASURE_READ 40 FE\n");
        assert(strstr(output,"NOT_ACTIVE") && measure_reads == before);
        measure_power_ready = true;
        for (i=APP_POWER_AOD; i<=APP_POWER_OFF; ++i) {
            measure_power_mode = (app_power_mode_t)i; run("MEASURE_READ 40 FE\n");
            assert(strstr(output,"NOT_ACTIVE") && measure_reads == before);
        }
        measure_power_mode = APP_POWER_ACTIVE;
        for (i=APP_IO_INVALID; i<=APP_IO_ERROR; ++i) {
            measure_result = (app_io_result_t)i; measure_hal = UINT32_MAX;
            run("MEASURE_READ 40 FE\n");
            assert(!strncmp(output,"ERR MEASURE ADDR=40 REG=FE IO=",29));
            assert(strstr(output,"HAL=FFFFFFFF") && !strstr(output,"VALUE="));
        }
        measure_result = APP_IO_OK; measure_hal = 0;
        puts("PASS measurement diagnostic: strict hex/address/register whitelist, one read per command, inactive rejection, no stale value on failure");
    }
    input = "";
    run("PING\r\n");
    assert(!strcmp(output, "OK PONG\r\n"));
    run("RADIO_DIAG\n");assert(strstr(output,"OK radio_config=") && strstr(output,"loss=0\r\n"));
    run("RADIO_CONFIG\n");assert(strstr(output,"OK ACCEPTED\r\n"));
    run("UPDATE STATUS\n");
    assert(strstr(output,"CURRENT=4294967295 SLOT=-1 CONFIRMED=0") &&
           strstr(output,"TOTAL=4294967295\r\n") && strlen(output)<256);
    assert(!update_checks && !update_installs && !update_cancels);
    run("UPDATE INSTALL extra\n");assert(strstr(output,"ERR") && !update_installs);
    run("UPDATE CHECK\n");assert(strstr(output,"OK ACCEPTED") && update_checks==1);
    run("UPDATE INSTALL\n");assert(strstr(output,"OK ACCEPTED") && update_installs==1);
    run("UPDATE CANCEL\n");assert(strstr(output,"OK ACCEPTED") && update_cancels==1);
    update_ready=false;
    run("UPDATE CHECK\n");assert(strstr(output,"ERR UPDATE BUSY_OR_STATE"));
    run("UPDATE STATUS\n");assert(strstr(output,"ERR UPDATE NOT_READY"));
    update_ready=true;
    run("STORAGE_DIAG\n");
    assert(strstr(output,"MAX_MS=4294967295") && strstr(output,"AUDIO_RO=1 AUDIO_WR=1\r\n"));
    run("SENSOR_DIAG\n");
    assert(strstr(output,"WHO=44 C1=30 C2=0C C6=00 VALID=1 X=-32768 Y=32767") && strstr(output,"N=4294967295"));
    run("SENSOR_DIAG x\n"); assert(!strcmp(output,"ERR INVALID_OR_BUSY\r\n"));
    run("AUDIO_DIAG\n");
    assert(strstr(output,"CAP=4294967295") && strstr(output,"GAP_MS=4294967295 SOURCE=255 TEST=255 PATH="));
    storage_diag_failed = true;
    run("SENSOR_DIAG\n"); assert(!strcmp(output,"ERR DIAG_UNAVAILABLE\r\n"));
    run("STORAGE_DIAG\n");
    assert(!strcmp(output,"ERR DIAG_UNAVAILABLE\r\n"));
    run("AUDIO_DIAG\n");
    assert(!strcmp(output,"ERR DIAG_UNAVAILABLE\r\n"));
    storage_diag_failed = false;
    run("STORAGE_DIAG x\n");
    assert(!strcmp(output,"ERR INVALID_OR_BUSY\r\n"));
    run("SETTINGS_DIAG\n");
    assert(strstr(output,"OK SETTINGS_DIAG VOLUME=") && strstr(output,"DIRTY=0 ERROR=0\r\n"));
    run("SPEAKER ON\n");
    assert(speaker_requested && strstr(output, "OK ACCEPTED"));
    run("SPEAKER OFF\n");
    assert(!speaker_requested && strstr(output, "OK ACCEPTED"));
    speaker_busy = true;
    run("SPEAKER ON\n");
    assert(!speaker_requested && strstr(output, "ERR INVALID_OR_BUSY"));
    speaker_busy = false;
    run("BRIGHTNESS 70\nVOLUME 31\n");
    assert(settings.brightness == 70 && settings.volume == 31);
    run("BRIGHTNESS 99999999999\n");
    assert(settings.brightness == 70 && strstr(output, "ERR"));
    run("DENOISE_DIAG\n");assert(strstr(output,"DENOISE ACTIVE=0"));
    run("DENOISE 0\n");assert(strstr(output,"OK ACCEPTED"));
    run("DENOISE 1\n");assert(strstr(output,"OK ACCEPTED"));
    run("DENOISE 2\n");assert(strstr(output,"ERR INVALID_OR_BUSY"));
    run("DENOISE -1\n");assert(strstr(output,"ERR INVALID_OR_BUSY"));
    run("PLAY voice/REC0114.wav\n"); assert(!strcmp(requested_play,"voice/REC0114.wav") && strstr(output,"OK ACCEPTED"));
    { unsigned calls=play_calls; usb_busy=true;run("PLAY voice/REC0001.wav\n");assert(play_calls==calls && strstr(output,"ERR INVALID_OR_BUSY"));usb_busy=false; }
    play_allowed=false;run("PLAY voice/REC0001.wav\n");assert(strstr(output,"ERR INVALID_OR_BUSY"));play_allowed=true;
    run("RECORD_TEST 1\n"); assert(requested_probe==1U && strstr(output,"OK ACCEPTED"));
    run("RECORD_TEST 4\n"); assert(requested_probe==4U && strstr(output,"OK ACCEPTED"));
    run("RECORD_TEST 6\n"); assert(requested_probe==6U && strstr(output,"OK ACCEPTED"));
    run("RECORD_TEST 9\n"); assert(requested_probe==9U && strstr(output,"OK ACCEPTED"));
    run("RECORD_TEST 11\n"); assert(requested_probe==11U && strstr(output,"OK ACCEPTED"));
    run("RECORD_TEST 12\n"); assert(requested_probe==12U && strstr(output,"OK ACCEPTED"));
    run("RECORD_TEST 13\n"); assert(requested_probe==13U && strstr(output,"OK ACCEPTED"));
    run("RECORD_TEST 14\n"); assert(requested_probe==14U && strstr(output,"OK ACCEPTED"));
    run("RECORD_TEST 15\n"); assert(requested_probe==14U && strstr(output,"ERR INVALID_OR_BUSY"));
    run("RECORD\nVOICE\nSTOP_AUDIO\n");
    assert(records == 1 && voices == 1 && stops == 1);
    memset(longline, 'x', sizeof(longline));
    longline[255] = '\n';
    longline[256] = 0;
    run(longline);
    assert(strstr(output, "TOO_LONG"));
    run("REC");
    lost = true;
    run("ORD\n");
    assert(records == 1 && strstr(output, "RX_LOST"));
    run("STATUS\n");
    assert(strstr(output, "HEALTH=1"));
    run("POWER_DIAG\n");
    assert(strstr(output, "OK POWER_DIAG") && strstr(output, "GRANT=1"));
    diagnostic_failed = true;
    run("POWER_DIAG\n");
    assert(!strcmp(output, "ERR POWER_DIAG\r\n"));
    diagnostic_failed = false;
    run("POWER_DIAG ON\n");
    assert(strstr(output, "ERR INVALID_OR_BUSY")); /* 不允许该只读入口变成隐式电源开关。 / Reject control-like suffixes. */
    run("DISPLAY_DIAG\r\n");
    assert(strstr(output, "OK DISPLAY_DIAG SPI_HZ=21000000") && strstr(output, "ERRORS=0"));
    assert(display_diagnostic_calls == 1U);
    display_diagnostic_failed = true;
    run("DISPLAY_DIAG\n");
    assert(!strcmp(output, "ERR DISPLAY_DIAG\r\n"));
    display_diagnostic_failed = false;
    run("DISPLAY_DIAG RESET\n");
    assert(!strcmp(output, "ERR INVALID_OR_BUSY\r\n") && display_diagnostic_calls == 2U);
    run("DISPLAY_DIAGX\nDISPLAY_DIAG \n");
    assert(!strcmp(output, "ERR INVALID_OR_BUSY\r\n") && display_diagnostic_calls == 2U);
    run("DISPLAY_DIAG\t\n");
    assert(strstr(output, "RX_LOST_OR_TOO_LONG") && display_diagnostic_calls == 2U);
    run("DISPLAY_DIAG\n");
    assert(strstr(output, "OK DISPLAY_DIAG") && display_diagnostic_calls == 3U);
    run("HELP\n");
    assert(strstr(output, "POWER_DIAG") && strstr(output, "DISPLAY_DIAG"));
    assert(strstr(output, "MUSIC_STATUS") && strstr(output, "MUSIC_DIAG"));
    run("MUSIC_STATUS\n");
    assert(strstr(output, "TOTAL=4294967295") && strstr(output, "TARGET=4294967295 MODE=0\r\n"));
    assert(strlen(output) < 256);
    run("SD_DIAG\n");assert(strstr(output,"SD_DIAG FAIL=1"));
    run("CODEC_DIAG\n");assert(strstr(output,"CODEC_DIAG QUIET=1"));
    run("I2C_DIAG\n");assert(strstr(output,"I2C_DIAG B0_FAIL=0"));
    run("TOUCH_DIAG\n");assert(strstr(output,"TOUCH_DIAG STAGE=7"));
    run("MUSIC_IO\n");assert(strstr(output,"OK MUSIC_IO"));
    run("SD_DIAG RESET\n");assert(strstr(output,"ERR"));
    run("RESET_DIAG\n");
    assert(!strcmp(output, "OK RESET FLAGS=20000000 FAULT=00001001 UPTIME_MS=4294967295\r\n"));
    run("MUSIC_DIAG\n");
    assert(strstr(output, "DEC_US=4294967295") && strstr(output, "BACKEND=4294967295\r\n"));
    assert(strlen(output) < 256);
    music_snapshot_failed = true;
    run("MUSIC_STATUS\n");
    assert(!strcmp(output, "ERR BUSY\r\n"));
    run("MUSIC_DIAG\n");
    assert(!strcmp(output, "ERR BUSY\r\n"));
    music_snapshot_failed = false;
    run("MUSIC_DIAG RESET\n");
    assert(!strncmp(output, "ERR", 3));
    run("MUSIC_STATUSX\n");
    assert(!strncmp(output, "ERR", 3));
    puts("PASS music diagnostics: read-only exact dispatch, busy and uint32 complete reply bounds");
    run("MUSIC SCAN\n"); assert(!strncmp(output, "OK", 2));
    run("MUSIC PLAY 2\n"); assert(!strncmp(output, "OK", 2) && music_play_index == 2U);
    run("USB SD ON\n"); assert(usb_busy && !strncmp(output, "OK", 2));
    run("MUSIC PLAY 3\n"); assert(!strncmp(output, "ERR", 3) && music_play_index == 2U);
    run("MUSIC RESUME\n"); assert(!strncmp(output, "ERR", 3));
    run("USB SD STATUS\n"); assert(strstr(output, "STATE=2"));
    run("USB SD OFF\n"); assert(!usb_busy && !strncmp(output, "OK", 2));
    run("MUSIC PLAY 3\n"); assert(!strncmp(output, "OK", 2) && music_play_index == 3U);
    run("MUSIC PLAY 999\n"); assert(!strncmp(output, "ERR", 3));
    run("USB SD ON extra\n"); assert(!usb_busy && !strncmp(output, "ERR", 3));
    puts("PASS USB SD ownership guard and bounded music controls");
    blocked = true;
    run("PING\nRECORD\n");
    assert(records == 1);
    blocked = false;
    {
        unsigned i;
        for (i = 0; i < 4; ++i)
            app_console_poll();
    }
    assert(records == 2);
    puts("PASS CDC commands: strict bounded parsing, settings, audio dispatch, overflow resync, "
         "response backpressure, diagnostics");
    return 0;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console 主机测试替身/断言中的辅助函数 app_links_wifi_flash；具体数据流见下面的调用和返回分支。
 * EN: Helper app_links_wifi_flash in Host test fixtures and assertions for console; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_links_wifi_flash(void)
{
    return true;
}
bool app_links_esp_submit(const char *command) { (void)command; return false; }
bool app_links_radio_retry(void){return true;}
bool app_file_radio_send(const char *path,bool firmware){return path && *path && !firmware;}
bool app_links_esp_reply(char *reply, unsigned capacity) { (void)reply; (void)capacity; return false; }

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console 主机测试替身/断言中的辅助函数 app_console_files_command；具体数据流见下面的调用和返回分支。
 * EN: Helper app_console_files_command in Host test fixtures and assertions for console; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *l
 * 返回类型 / Return type: bool
 */
bool app_console_files_command(const char *l)
{
    (void)l;
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console 主机测试替身/断言：推进一个状态机步骤（app_console_files_step）。
 * EN: Host test fixtures and assertions for console: advance one state-machine step (app_console_files_step).
 * 返回类型 / Return type: void
 */
void app_console_files_step(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console 主机测试替身/断言中的辅助函数 app_console_files_reply；具体数据流见下面的调用和返回分支。
 * EN: Helper app_console_files_reply in Host test fixtures and assertions for console; see calls and return branches for its data flow.
 * 参数 / Parameters: char *o, unsigned n
 * 返回类型 / Return type: bool
 */
bool app_console_files_reply(char *o, unsigned n)
{
    (void)o;
    (void)n;
    return false;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console 主机测试替身/断言中的辅助函数 app_console_files_quiesce；具体数据流见下面的调用和返回分支。
 * EN: Helper app_console_files_quiesce in Host test fixtures and assertions for console; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 */
bool app_console_files_quiesce(void)
{
    return true;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: console 主机测试替身/断言中的辅助函数 app_companion_command；具体数据流见下面的调用和返回分支。
 * EN: Helper app_companion_command in Host test fixtures and assertions for console; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *c, char *o, unsigned n
 * 返回类型 / Return type: bool
 */
bool app_companion_command(const char *c, char *o, unsigned n)
{
    (void)c;
    (void)o;
    (void)n;
    return false;
}

#endif /* APP_TEST_CONSOLE_DIAG_FORMAT */

bool app_console_port_sd_diag(char *b,uint16_t n) { if(n<24) return false;strcpy(b,"OK SD_DIAG FAIL=1\r\n");return true; }
bool app_console_port_codec_diag(char *b,uint16_t n) { if(n<28) return false;strcpy(b,"OK CODEC_DIAG QUIET=1\r\n");return true; }
bool app_console_port_i2c_diag(char *b,uint16_t n) { if(n<28) return false;strcpy(b,"OK I2C_DIAG B0_FAIL=0\r\n");return true; }
bool app_console_port_touch_diag(char *b,uint16_t n) { if(n<28) return false;strcpy(b,"OK TOUCH_DIAG STAGE=7\r\n");return true; }

bool app_audio_denoise_diag(char *p,uint16_t n){if(n<24)return false;strcpy(p,"OK DENOISE ACTIVE=0\r\n");return true;}
void app_audio_denoise_enable(bool enabled){(void)enabled;}
