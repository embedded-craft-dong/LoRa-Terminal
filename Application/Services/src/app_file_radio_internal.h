/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_file_radio_internal.h
 * ZH: LoRa文件分块传输。接收需显式开启窗口；确认与持久化顺序决定断电后能否声称收到。
 * EN: Chunked LoRa file transfer.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_FILE_RADIO_INTERNAL_H
#define APP_FILE_RADIO_INTERNAL_H
#include "app_radio.h"
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa文件分块传输：接收（app_file_radio_receive）。
 * EN: Chunked LoRa file transfer: receive (app_file_radio_receive).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_file_radio_receive(uint8_t type, uint8_t seq, const uint8_t *data, unsigned bytes,
                            uint32_t now);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa文件分块传输：轮询推进（app_file_radio_poll）。
 * EN: Chunked LoRa file transfer: poll/advance (app_file_radio_poll).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_file_radio_poll(uint32_t now, app_radio_send_fn send, void *context);
#endif
