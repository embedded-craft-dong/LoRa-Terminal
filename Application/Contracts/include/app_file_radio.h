/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_file_radio.h
 * ZH: LoRa文件分块传输。接收需显式开启窗口；确认与持久化顺序决定断电后能否声称收到。
 * EN: Chunked LoRa file transfer.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_FILE_RADIO_H
#define APP_FILE_RADIO_H
#include <stdbool.h>
#include <stdint.h>
typedef struct
{
    bool busy, armed, failed;
    uint32_t done, total, revision;
    char path[64];
} app_file_radio_snapshot_t;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa文件分块传输：启动/初始化（app_file_radio_start）。
 * EN: Chunked LoRa file transfer: start/initialize (app_file_radio_start).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_file_radio_start(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa文件分块传输：发送/提交（app_file_radio_send）。
 * EN: Chunked LoRa file transfer: send/submit (app_file_radio_send).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_file_radio_send(const char *path, bool firmware);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa文件分块传输中的辅助函数 app_file_radio_arm；具体数据流见下面的调用和返回分支。
 * EN: Helper app_file_radio_arm in Chunked LoRa file transfer; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_file_radio_arm(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa文件分块传输：请求取消（app_file_radio_cancel）。
 * EN: Chunked LoRa file transfer: request cancellation (app_file_radio_cancel).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_file_radio_cancel(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa文件分块传输：判断忙状态（app_file_radio_busy）。
 * EN: Chunked LoRa file transfer: check busy state (app_file_radio_busy).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_file_radio_busy(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa文件分块传输：读取（app_file_radio_read）。
 * EN: Chunked LoRa file transfer: read (app_file_radio_read).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_file_radio_read(app_file_radio_snapshot_t *view);
#endif
