/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_platform.h
 * ZH: 板级外设入口与故障记录。GPIO和HAL细节集中在平台层，业务代码通过接口请求动作。
 * EN: Board-level entry points and fault recording.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_PLATFORM_H
#define APP_PLATFORM_H
#include <stdbool.h>
#include <stdint.h>
/** 平台边界：禁止把 HAL 句柄、寄存器或 LVGL 对象传到业务层。 */
typedef struct
{
    uint16_t x, y;
    bool pressed;
    uint8_t count;          /* 0/1/2个有效触点；x/y始终供普通LVGL单指控件使用。 */
    uint16_t x2, y2;        /* count==2时有效，已经按当前屏幕方向变换。 */
} app_touch_sample_t;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_early_hold；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_early_hold in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_platform_early_hold(void);
/* 启动阶段编号见STM32启动实现；只读诊断，不允许业务写硬件状态。
 * Read-only startup progress; business code cannot mutate hardware state through it. */
uint32_t app_platform_startup_stage(void);
/* 显示阶段与错误码是软件观察，不等同于屏幕图像已通过人工验收。
 * Software display stage/error do not certify the visible picture. */
void app_platform_display_diagnostics(uint32_t *stage, uint32_t *error);
/* Rebind interrupts to this image before HAL starts its timebase. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录：初始化（app_platform_vector_init）。
 * EN: Board-level entry points and fault recording: initialize (app_platform_vector_init).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_platform_vector_init(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_boot_confirm；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_boot_confirm in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_platform_boot_confirm(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_time_ms；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_time_ms in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint32_t app_platform_time_ms(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_device_id；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_device_id in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint32_t app_platform_device_id(void);
/* Startup reset flags and retained fault code; read-only after initialization. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_reset_info；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_reset_info in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_platform_reset_info(uint32_t *flags, uint32_t *fault);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录：启动/初始化（app_platform_input_start）。
 * EN: Board-level entry points and fault recording: start/initialize (app_platform_input_start).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_platform_input_start(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_key_pressed；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_key_pressed in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_platform_key_pressed(unsigned key);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_encoder_count；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_encoder_count in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint32_t app_platform_encoder_count(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_external_power；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_external_power in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_platform_external_power(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_charging；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_charging in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_platform_charging(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_sd_present；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_sd_present in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_platform_sd_present(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_backlight；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_backlight in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_platform_backlight(uint8_t percent);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_safe_outputs；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_safe_outputs in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_platform_safe_outputs(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_motor；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_motor in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_platform_motor(bool enabled);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_fault；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_fault in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_platform_fault(uint32_t reason);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录：启动/初始化（app_platform_display_start）。
 * EN: Board-level entry points and fault recording: start/initialize (app_platform_display_start).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_platform_display_start(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录：读取（app_platform_touch_read）。
 * EN: Board-level entry points and fault recording: read (app_platform_touch_read).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_platform_touch_read(app_touch_sample_t *sample);
/* 已初始化且查询模式INT为高时，明确没有触点；只读GPIO，不产生I2C通信。 */
bool app_platform_touch_idle(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_rotate；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_rotate in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_platform_rotate(bool landscape);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录中的辅助函数 app_platform_watchdog_boot；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_watchdog_boot in Board-level entry points and fault recording; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_platform_watchdog_boot(void); /* Longer startup budget, before oscillator setup. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录：启动/初始化（app_platform_watchdog_start）。
 * EN: Board-level entry points and fault recording: start/initialize (app_platform_watchdog_start).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_platform_watchdog_start(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 板级外设入口与故障记录：刷新状态（app_platform_watchdog_refresh）。
 * EN: Board-level entry points and fault recording: refresh state (app_platform_watchdog_refresh).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_platform_watchdog_refresh(void);
#endif
