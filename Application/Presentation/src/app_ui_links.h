/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Presentation/src/app_ui_links.h
 * ZH: LVGL主界面与显示任务。所有控件由UI任务拥有；页面轮询不能越过服务直接控制底层。
 * EN: LVGL main view and display task.
 * 上下文 / Context: 由UI任务创建/修改LVGL对象；异步服务返回快照。 / The UI task owns LVGL objects; asynchronous services return snapshots.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_UI_LINKS_H
#define APP_UI_LINKS_H
#include "lvgl.h"
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 app_ui_links_create；具体数据流见下面的调用和返回分支。
 * EN: Helper app_ui_links_create in LVGL main view and display task; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_ui_links_create(lv_obj_t *parent);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：刷新状态（app_ui_links_refresh）。
 * EN: LVGL main view and display task: refresh state (app_ui_links_refresh).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_ui_links_refresh(void);
void app_ui_links_create_mode(lv_obj_t *parent, unsigned mode);
void app_ui_links_close(void);
#endif
