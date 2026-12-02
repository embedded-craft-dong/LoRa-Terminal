/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_transfer_internal.h
 * ZH: 升级下载接收缓冲与背压。生产者不能覆盖尚未消费的块；接收结束后仍需等待持久化结果。
 * EN: Update download buffering and backpressure.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_TRANSFER_INTERNAL_H
#define APP_TRANSFER_INTERNAL_H
#include "app_radio.h"
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级下载接收缓冲与背压：接收（app_transfer_receive）。
 * EN: Update download buffering and backpressure: receive (app_transfer_receive).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_transfer_receive(uint8_t type, uint8_t sequence, const uint8_t *data, unsigned bytes,
                          uint32_t now);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级下载接收缓冲与背压：轮询推进（app_transfer_poll）。
 * EN: Update download buffering and backpressure: poll/advance (app_transfer_poll).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_transfer_poll(uint32_t now, app_radio_send_fn send, void *context);
#endif
