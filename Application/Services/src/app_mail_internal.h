/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_mail_internal.h
 * ZH: 可靠邮件收发协调。收到内容并不等于落盘；持久化完成后才向对端确认。
 * EN: Reliable mail coordination.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_MAIL_INTERNAL_H
#define APP_MAIL_INTERNAL_H
#include "app_radio.h"
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 可靠邮件收发协调：接收（app_mail_receive）。
 * EN: Reliable mail coordination: receive (app_mail_receive).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_mail_receive(uint8_t type, uint8_t seq, const uint8_t *data, unsigned bytes, uint32_t now);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 可靠邮件收发协调：轮询推进（app_mail_poll）。
 * EN: Reliable mail coordination: poll/advance (app_mail_poll).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_mail_poll(uint32_t now, app_radio_send_fn send, void *context);
#endif
