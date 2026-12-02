/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Presentation/src/app_ui_update.c
 * ZH: LVGL主界面与显示任务。所有控件由UI任务拥有；页面轮询不能越过服务直接控制底层。
 * EN: LVGL main view and display task.
 * 上下文 / Context: 由UI任务创建/修改LVGL对象；异步服务返回快照。 / The UI task owns LVGL objects; asynchronous services return snapshots.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_ui_update.h"
#include "app_update.h"
#include "app_transfer.h"
#include "app_file_radio.h"
#include <stdio.h>
#include <string.h>
static lv_obj_t *s_status, *s_install;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：发送/提交（send_firmware）。
 * EN: LVGL main view and display task: send/submit (send_firmware).
 * 参数 / Parameters: lv_event_t *e
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_file_radio_send
 */
static void send_firmware(lv_event_t *e)
{
    (void)e;
    (void)app_file_radio_send("send_update.ltu", true);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 arm；具体数据流见下面的调用和返回分支。
 * EN: Helper arm in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_event_t *e
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_file_radio_busy, app_transfer_arm_update
 */
static void arm(lv_event_t *e)
{
    (void)e;
    if (!app_file_radio_busy())
        (void)app_transfer_arm_update();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：检查（check）。
 * EN: LVGL main view and display task: check (check).
 * 参数 / Parameters: lv_event_t *e
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_update_check
 */
static void check(lv_event_t *e)
{
    (void)e;
    (void)app_update_check();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 install；具体数据流见下面的调用和返回分支。
 * EN: Helper install in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_event_t *e
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_update_install
 */
static void install(lv_event_t *e)
{
    (void)e;
    (void)app_update_install();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：请求取消（cancel）。
 * EN: LVGL main view and display task: request cancellation (cancel).
 * 参数 / Parameters: lv_event_t *e
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_transfer_cancel, app_update_cancel
 */
static void cancel(lv_event_t *e)
{
    (void)e;
    app_transfer_cancel();
    app_update_cancel();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：创建操作按钮（button）。
 * EN: LVGL main view and display task: create an action button (button).
 * 参数 / Parameters: lv_obj_t *p, const char *text, lv_event_cb_t callback
 * 返回类型 / Return type: lv_obj_t *
 * 阅读下游调用 / Follow calls: lv_btn_create, lv_label_create, lv_label_set_text, lv_obj_add_event_cb
 */
static lv_obj_t *button(lv_obj_t *p, const char *text, lv_event_cb_t callback)
{
    lv_obj_t *b = lv_btn_create(p), *l = lv_label_create(b);
    lv_label_set_text(l, text);
    lv_obj_add_event_cb(b, callback, LV_EVENT_CLICKED, NULL);
    return b;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：更新（app_ui_update_create）。
 * EN: LVGL main view and display task: update (app_ui_update_create).
 * 参数 / Parameters: lv_obj_t *parent
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_obj_create, lv_obj_set_width, LV_PCT, lv_obj_set_height, lv_obj_set_flex_flow, lv_label_create, lv_label_set_text, button, lv_obj_add_state
 */
void app_ui_update_create(lv_obj_t *parent)
{
    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_set_width(card, LV_PCT(100));
    lv_obj_set_height(card, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    s_status = lv_label_create(card);
    lv_obj_set_width(s_status, LV_PCT(100));
    lv_label_set_text(s_status, "SD 升级 / update.ltu");
    button(card, "检查更新包", check);
    s_install = button(card, "安装已验证更新", install);
    lv_obj_add_state(s_install, LV_STATE_DISABLED);
    button(card, "取消更新", cancel);
    button(card, "接收 LoRa 更新 (5 分钟)", arm);
    button(card, "发送 send_update.ltu", send_firmware);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：轮询推进（app_ui_update_poll）。
 * EN: LVGL main view and display task: poll/advance (app_ui_update_poll).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_update_read, snprintf, app_transfer_armed, lv_obj_clear_state, lv_obj_add_state, strcmp, lv_label_get_text, lv_label_set_text
 */
void app_ui_update_poll(void)
{
    static const char *const names[] = {"等待升级包", "正在检查", "校验通过", "正在安装",
                                       "安装完成，请重新开机", "升级失败", "正在接收", "接收完成，请检查"};
    static const char *const errors[] = {"", "请交回 SD 卡并确认文件存在", "升级包无效或版本未增加",
                                        "文件已变化，请重新检查", "请接 USB 电源并等待启动确认",
                                        "升级包目标不匹配", "写入校验失败，保留原程序", "操作已取消，请先停止音频"};
    app_update_snapshot_t v;
    char text[384];
    if (!s_status || !app_update_read(&v))
        return;
    snprintf(text, sizeof(text), "当前 v%lu / %s\n%s\n%lu / %lu KB  新版 v%lu\n%s\n%s",
             (unsigned long)v.current_version,
             v.current_slot == 0 ? "A" : (v.current_slot == 1 ? "B" : "直烧版"),
             v.state <= APP_UPDATE_DOWNLOADED ? names[v.state] : "未知状态",
             (unsigned long)(v.processed / 1024U), (unsigned long)((v.total + 1023U) / 1024U),
             (unsigned long)v.version,
             v.current_slot < 0 ? "请先烧录配套引导程序" :
             (v.error <= APP_UPDATE_CANCELLED ? errors[v.error] : "未知错误"),
             app_transfer_armed() ? "LoRa 接收已开启" : "文件放 SD 根目录: update.ltu");
    if (v.state == APP_UPDATE_READY && !v.busy && v.confirmed && v.current_slot >= 0)
        lv_obj_clear_state(s_install, LV_STATE_DISABLED);
    else
        lv_obj_add_state(s_install, LV_STATE_DISABLED);
    if (strcmp(lv_label_get_text(s_status), text))
        lv_label_set_text(s_status, text);
}

void app_ui_update_close(void)
{
    s_status = s_install = NULL;
}
