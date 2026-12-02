/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_note_export.h
 * ZH: 云回复导出为笔记附件。绑定云回复revision及笔记revision，避免导出期间编辑造成错误关联。
 * EN: Cloud result export to note attachments.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_NOTE_EXPORT_H
#define APP_NOTE_EXPORT_H
#include <stdbool.h>
/* UI owner. Streams a revision-consistent cloud result through the MEDIA lease.
 * A failed write never replaces a note. Cancellation during an already submitted
 * rename may leave a complete, unattached .txt file; it never attaches stale text. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云回复导出为笔记附件：启动/初始化（app_note_export_start）。
 * EN: Cloud result export to note attachments: start/initialize (app_note_export_start).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_note_export_start(unsigned note_index);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云回复导出为笔记附件：推进一个状态机步骤（app_note_export_step）。
 * EN: Cloud result export to note attachments: advance one state-machine step (app_note_export_step).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_note_export_step(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云回复导出为笔记附件：请求取消（app_note_export_cancel）。
 * EN: Cloud result export to note attachments: request cancellation (app_note_export_cancel).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_note_export_cancel(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云回复导出为笔记附件：判断忙状态（app_note_export_busy）。
 * EN: Cloud result export to note attachments: check busy state (app_note_export_busy).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_note_export_busy(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 云回复导出为笔记附件中的辅助函数 app_note_export_status；具体数据流见下面的调用和返回分支。
 * EN: Helper app_note_export_status in Cloud result export to note attachments; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
const char *app_note_export_status(void);
#endif
