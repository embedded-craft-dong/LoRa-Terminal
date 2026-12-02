/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/app_radio.h
 * ZH: LoRa帧、CRC、ACK与重试。重传必须识别重复帧；CRC是检错，不是身份认证。
 * EN: LoRa frames, CRC, ACK and retries.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_RADIO_H
#define APP_RADIO_H
#include <stdbool.h>
#include <stdint.h>
#define APP_RADIO_PAYLOAD 48U
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa帧、CRC、ACK与重试中的辅助函数 bool；具体数据流见下面的调用和返回分支。
 * EN: Helper bool in LoRa frames, CRC, ACK and retries; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
typedef bool (*app_radio_send_fn)(void *, const uint8_t *, unsigned);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa帧、CRC、ACK与重试中的辅助函数 void；具体数据流见下面的调用和返回分支。
 * EN: Helper void in LoRa frames, CRC, ACK and retries; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
typedef void (*app_radio_payload_fn)(uint8_t type, uint8_t sequence, const uint8_t *data,
                                     unsigned bytes, uint32_t now_ms);
typedef struct
{
    uint8_t parser[55], packet[55], message[49];
    uint8_t used, sequence, pending_sequence, retries, ack_sequence, packet_bytes, last_sequence;
    uint16_t last_crc;
    bool waiting, ack_pending, have_last, failed;
    uint32_t sent_ms, last_byte_ms, received, acknowledged, crc_errors;
    app_radio_payload_fn payload;
} app_radio_t;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa帧、CRC、ACK与重试：初始化（app_radio_init）。
 * EN: LoRa frames, CRC, ACK and retries: initialize (app_radio_init).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_radio_init(app_radio_t *radio);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa帧、CRC、ACK与重试中的辅助函数 app_radio_message；具体数据流见下面的调用和返回分支。
 * EN: Helper app_radio_message in LoRa frames, CRC, ACK and retries; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_radio_message(app_radio_t *radio, const uint8_t *text, unsigned bytes, uint32_t now_ms);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa帧、CRC、ACK与重试：接收（app_radio_receive）。
 * EN: LoRa frames, CRC, ACK and retries: receive (app_radio_receive).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_radio_receive(app_radio_t *radio, uint8_t byte, uint32_t now_ms);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa帧、CRC、ACK与重试中的辅助函数 app_radio_tick；具体数据流见下面的调用和返回分支。
 * EN: Helper app_radio_tick in LoRa frames, CRC, ACK and retries; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_radio_tick(app_radio_t *radio, uint32_t now_ms, app_radio_send_fn send, void *context);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa帧、CRC、ACK与重试中的辅助函数 app_radio_discontinuity；具体数据流见下面的调用和返回分支。
 * EN: Helper app_radio_discontinuity in LoRa frames, CRC, ACK and retries; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_radio_discontinuity(app_radio_t *radio);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa帧、CRC、ACK与重试中的辅助函数 app_radio_pack；具体数据流见下面的调用和返回分支。
 * EN: Helper app_radio_pack in LoRa frames, CRC, ACK and retries; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
unsigned app_radio_pack(uint8_t *packet, uint8_t type, uint8_t sequence, const uint8_t *data,
                        unsigned bytes);
#endif
