/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_serial_port.h
 * ZH: UART DMA缓冲与接收序号。环形接收位置和回绕计数共同表示新字节，不能仅比较当前DMA位置。
 * EN: UART DMA buffers and receive sequence.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_SERIAL_PORT_H
#define APP_SERIAL_PORT_H
#include <stdbool.h>
#include <stdint.h>
typedef enum
{
    APP_SERIAL_RADIO,
    APP_SERIAL_WIFI,
    APP_SERIAL_COUNT
} app_serial_id_t;
typedef enum
{
    APP_SERIAL_OK,
    APP_SERIAL_BUSY,
    APP_SERIAL_ERROR
} app_serial_result_t;
/* link任务独占：TX复制到平台DMA缓冲；RX交付前检测整圈覆盖，losses变化需重置协议解析器。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: UART DMA缓冲与接收序号：启动/初始化（app_serial_start）。
 * EN: UART DMA buffers and receive sequence: start/initialize (app_serial_start).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_serial_start(app_serial_id_t id);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: UART DMA缓冲与接收序号：请求停止（app_serial_stop）。
 * EN: UART DMA buffers and receive sequence: request stop (app_serial_stop).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_serial_stop(app_serial_id_t id);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: UART DMA缓冲与接收序号：轮询推进（app_serial_poll）。
 * EN: UART DMA buffers and receive sequence: poll/advance (app_serial_poll).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_serial_poll(app_serial_id_t id);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: UART DMA缓冲与接收序号：读取（app_serial_read）。
 * EN: UART DMA buffers and receive sequence: read (app_serial_read).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint16_t app_serial_read(app_serial_id_t id, uint8_t *data, uint16_t capacity);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: UART DMA缓冲与接收序号：发送/提交（app_serial_send）。
 * EN: UART DMA buffers and receive sequence: send/submit (app_serial_send).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
app_serial_result_t app_serial_send(app_serial_id_t id, const uint8_t *data, uint16_t bytes);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: UART DMA缓冲与接收序号中的辅助函数 app_serial_losses；具体数据流见下面的调用和返回分支。
 * EN: Helper app_serial_losses in UART DMA buffers and receive sequence; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint32_t app_serial_losses(app_serial_id_t id);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: UART DMA缓冲与接收序号中的辅助函数 app_serial_wifi_power；具体数据流见下面的调用和返回分支。
 * EN: Helper app_serial_wifi_power in UART DMA buffers and receive sequence; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_serial_wifi_power(bool enabled);
/* Links owner only: set ESP strap and EN independently during ROM entry/reset. */
void app_serial_wifi_pins(bool enabled, bool download);
bool app_serial_radio_aux(void); /* 只读AUX电平，不能驱动或拉低。 */
#endif
