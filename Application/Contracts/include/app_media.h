/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_media.h
 * ZH: UI媒体通道租约和超时清理。等待超时不代表底层操作消失；旧回复和句柄清理完成前不能复用通道。
 * EN: UI media lease and timeout cleanup.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_MEDIA_H
#define APP_MEDIA_H
#include "app_storage.h"
/* UI task is the sole MEDIA client. These bounded calls yield to the storage task;
 * they never call FatFs or pass caller buffers to DMA. A timed-out transaction is
 * quarantined until its reply and cleanup have been consumed. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 提交一次媒体事务并让出CPU等待回复；最多等待4秒，超时后隔离旧事务而不是立即复用。
 * EN: Submit one media request and yield while waiting; after four seconds quarantine the old transaction.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_media_call(app_file_request_t *request, app_file_reply_t *reply);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: UI媒体通道租约和超时清理：轮询推进（app_media_poll）。
 * EN: UI media lease and timeout cleanup: poll/advance (app_media_poll).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_media_poll(void);
typedef enum
{
    APP_MEDIA_PHOTO = 1,
    APP_MEDIA_TOOLS = 2,
    APP_MEDIA_READER = 3,
    APP_MEDIA_ATTACHMENTS = 4,
    APP_MEDIA_LOG = 5,
    APP_MEDIA_WEATHER = 6
} app_media_owner_t;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: UI媒体通道租约和超时清理中的辅助函数 app_media_acquire；具体数据流见下面的调用和返回分支。
 * EN: Helper app_media_acquire in UI media lease and timeout cleanup; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_media_acquire(app_media_owner_t owner);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: UI媒体通道租约和超时清理中的辅助函数 app_media_release；具体数据流见下面的调用和返回分支。
 * EN: Helper app_media_release in UI media lease and timeout cleanup; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_media_release(app_media_owner_t owner);
/* Transfer an abandoned asynchronous request to the cleanup owner. Its borrowed
 * buffer must remain alive until app_media_quiescent() becomes true.
 * pending=true means one accepted storage request still needs its reply drained. */
void app_media_abort(app_media_owner_t owner, uint32_t generation, bool pending);
bool app_media_quiescent(void);
#endif
