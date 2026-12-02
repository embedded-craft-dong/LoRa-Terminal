/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Presentation/src/app_font.h
 * ZH: SD中文字形缓存。字形回调只查缓存/排队，UI循环异步加载，不能在绘制回调中等待SD。
 * EN: SD CJK glyph cache.
 * 上下文 / Context: 由UI任务创建/修改LVGL对象；异步服务返回快照。 / The UI task owns LVGL objects; asynchronous services return snapshots.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_FONT_H
#define APP_FONT_H
#include "lvgl.h"
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: SD中文字形缓存中的辅助函数 app_font_ui；具体数据流见下面的调用和返回分支。
 * EN: Helper app_font_ui in SD CJK glyph cache; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
const lv_font_t *app_font_ui(void);
/* UI owner only. false drains/closes before storage may sleep; returns idle. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: SD中文字形缓存：轮询推进（app_font_poll）。
 * EN: SD CJK glyph cache: poll/advance (app_font_poll).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_font_poll(bool allow_reads);
/* UI owner: pending glyphs must settle before a PC atlas batch is committed. */
bool app_font_cache_settled(void);
#endif
