/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Presentation/src/app_ui_hid.h
 * ZH: LVGL主界面与显示任务。所有控件由UI任务拥有；页面轮询不能越过服务直接控制底层。
 * EN: LVGL main view and display task.
 * 上下文 / Context: 由UI任务创建/修改LVGL对象；异步服务返回快照。 / The UI task owns LVGL objects; asynchronous services return snapshots.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_UI_HID_H
#define APP_UI_HID_H
#include "lvgl.h"
#include "app_platform.h"
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 app_ui_hid_create；具体数据流见下面的调用和返回分支。
 * EN: Helper app_ui_hid_create in LVGL main view and display task; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_ui_hid_create(lv_obj_t *parent);
typedef enum { APP_UI_REMOTE_SD, APP_UI_REMOTE_PAD, APP_UI_REMOTE_NUM,
               APP_UI_REMOTE_KEYS, APP_UI_REMOTE_MEDIA } app_ui_remote_mode_t;
void app_ui_hid_create_mode(lv_obj_t *parent, app_ui_remote_mode_t mode);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：轮询推进（app_ui_hid_poll）。
 * EN: LVGL main view and display task: poll/advance (app_ui_hid_poll).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_ui_hid_poll(void);
/* 接收UI任务同一份触摸快照，不额外读I2C；valid=false取消手势而非点击。 */
void app_ui_hid_touch_sample(const app_touch_sample_t *sample, bool valid);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：请求取消（app_ui_hid_cancel）。
 * EN: LVGL main view and display task: request cancellation (app_ui_hid_cancel).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_ui_hid_cancel(void);
void app_ui_hid_close(void);
#endif
