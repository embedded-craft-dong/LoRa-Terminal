/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_mail.h
 * ZH: 可靠邮件收发协调。收到内容并不等于落盘；持久化完成后才向对端确认。
 * EN: Reliable mail coordination.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_MAIL_H
#define APP_MAIL_H
#include <stdint.h>
#include <stdbool.h>
typedef enum
{
    APP_MAIL_IDLE,
    APP_MAIL_SAVING_ID,
    APP_MAIL_SENDING,
    APP_MAIL_DELIVERED,
    APP_MAIL_FAILED
} app_mail_state_t;
typedef struct
{
    app_mail_state_t state;
    uint32_t peer, id;
    uint8_t attempts;
    bool receiving;
} app_mail_snapshot_t;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 可靠邮件收发协调：启动/初始化（app_mail_start）。
 * EN: Reliable mail coordination: start/initialize (app_mail_start).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_mail_start(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 可靠邮件收发协调：发送/提交（app_mail_send）。
 * EN: Reliable mail coordination: send/submit (app_mail_send).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_mail_send(const char *text); /* UI owner: selected contact, 36 UTF-8 bytes. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 可靠邮件收发协调：推进一个状态机步骤（app_mail_ui_step）。
 * EN: Reliable mail coordination: advance one state-machine step (app_mail_ui_step).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_mail_ui_step(void);          /* UI owner persists incoming mail before allowing an ACK. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 可靠邮件收发协调：读取（app_mail_read）。
 * EN: Reliable mail coordination: read (app_mail_read).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_mail_read(app_mail_snapshot_t *out);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 可靠邮件收发协调：判断忙状态（app_mail_busy）。
 * EN: Reliable mail coordination: check busy state (app_mail_busy).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_mail_busy(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 可靠邮件收发协调：请求取消（app_mail_cancel）。
 * EN: Reliable mail coordination: request cancellation (app_mail_cancel).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_mail_cancel(void);
#endif
