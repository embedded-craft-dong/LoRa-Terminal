/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_console_port.h
 * ZH: USB串口命令和回复。接收分片先组行；输入过长后重新同步，不把截断内容当有效命令。
 * EN: USB serial commands and replies.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_CONSOLE_PORT_H
#define APP_CONSOLE_PORT_H
#include <stdbool.h>
#include <stdint.h>
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB串口命令和回复：读取（app_console_port_read）。
 * EN: USB serial commands and replies: read (app_console_port_read).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint16_t app_console_port_read(uint8_t *data, uint16_t capacity, bool *lost);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: USB串口命令和回复：发送/提交（app_console_port_send）。
 * EN: USB serial commands and replies: send/submit (app_console_port_send).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_console_port_send(const char *data, uint16_t size);
/* 只读供电启动诊断；输出含换行和终止符，容量不足返回false，不产生硬件动作。
 * Read-only startup/power diagnostics; false means unavailable or insufficient capacity. */
bool app_console_port_power_diag(char *output, uint16_t capacity);
/* 仅UI拥有者调用；报告矩形DMA传输累计而非帧率，不清零计数。容量含终止符。
 * UI-owner only: cumulative rectangle-transfer statistics, not FPS; never reset counters. */
bool app_console_port_display_diag(char *output, uint16_t capacity);
/* Cached failure evidence only: never initiate SD/I2C traffic from a console query. */
bool app_console_port_sd_diag(char *output, uint16_t capacity);
bool app_console_port_codec_diag(char *output, uint16_t capacity);
bool app_console_port_i2c_diag(char *output, uint16_t capacity);
bool app_console_port_touch_diag(char *output, uint16_t capacity);
#endif
