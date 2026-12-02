/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_upload_source.h
 * ZH: 语音上传的分块文件源。使用独立CLOUD文件通道，取消后仍消费在途回复再关闭。
 * EN: Chunked file source for voice upload.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_UPLOAD_SOURCE_H
#define APP_UPLOAD_SOURCE_H
#include <stdbool.h>
#include <stdint.h>
/* Links task owns this asynchronous, read-only SD stream. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 语音上传的分块文件源中的辅助函数 app_upload_begin；具体数据流见下面的调用和返回分支。
 * EN: Helper app_upload_begin in Chunked file source for voice upload; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_upload_begin(const char *path);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 语音上传的分块文件源：推进一个状态机步骤（app_upload_step）。
 * EN: Chunked file source for voice upload: advance one state-machine step (app_upload_step).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_upload_step(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 语音上传的分块文件源：请求取消（app_upload_cancel）。
 * EN: Chunked file source for voice upload: request cancellation (app_upload_cancel).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_upload_cancel(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 语音上传的分块文件源：判断忙状态（app_upload_busy）。
 * EN: Chunked file source for voice upload: check busy state (app_upload_busy).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_upload_busy(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 语音上传的分块文件源中的辅助函数 app_upload_failed；具体数据流见下面的调用和返回分支。
 * EN: Helper app_upload_failed in Chunked file source for voice upload; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_upload_failed(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 语音上传的分块文件源中的辅助函数 app_upload_size；具体数据流见下面的调用和返回分支。
 * EN: Helper app_upload_size in Chunked file source for voice upload; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint32_t app_upload_size(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 语音上传的分块文件源：读取（app_upload_read）。
 * EN: Chunked file source for voice upload: read (app_upload_read).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int app_upload_read(void *context, uint32_t offset, uint8_t *dst, unsigned bytes);
#endif
