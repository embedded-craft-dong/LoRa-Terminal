/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Presentation/src/app_ui.c
 * ZH: LVGL主界面与显示任务。所有控件由UI任务拥有；页面轮询不能越过服务直接控制底层。
 * EN: LVGL main view and display task.
 * 上下文 / Context: 由UI任务创建/修改LVGL对象；异步服务返回快照。 / The UI task owns LVGL objects; asynchronous services return snapshots.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
/*为什么这样设计？
因为多个任务同时修改同一个按钮、删除同一个页面，会让对象状态和内存管理变得复杂。
这里让 UI 任务统一管理界面。其他任务通过消息或服务快照提供信息。*/
#include "app_runtime.h"
#include "app_ui_shell.h"
#include "app_music.h"
#include "app_remote.h"
#include "app_console_port.h"
#include <string.h>
#include "app_platform.h"
#include "app_display.h"
#include "app_sensors.h"
#include "app_orientation.h"
#include "app_audio.h"
#include "app_audio_denoise.h" /* 回放模式选择，不在UI线程处理PCM。 */
#include "app_audio_port.h" /* 录音字节计时与WAV使用相同采样率常量。 */
#include "app_ui_links.h"
#include "app_clock.h"
#include "app_font.h"
#include "app_hid.h"
#include "app_ui_hid.h"
#include "app_ui_media.h"
#include "app_ui_reader.h"
#include "app_console.h"
#include "app_settings.h"
#include "app_ui_tools.h"
#include "app_ui_measure.h"
#include "app_ui_update.h"
#include "app_ui_life.h"
#include "app_ui_desktop.h"
#include "app_ui_personal.h"
#include "app_ui_monitor.h"
#include "app_life.h"
#include "app_note_export.h"
#include "app_log.h"
#include "app_weather_cache.h"
#include "app_personal.h"
#include "app_mail.h"
#include "app_power.h"
#include "app_power_port.h"
#include "lvgl.h"
#include "cmsis_os2.h"
#include <stdio.h>
#include <stdarg.h> /* 小型栈缓冲先比较文字，避免相同状态每500ms重新分配并重绘LCD。 */
/* 所有 LVGL 状态均私有且仅由 ui 任务访问，包括刷新完成回调。
显示传输完成后，与 LVGL 交互的回调也应在 UI 任务上下文执行。
不是在 DMA 中断里随意修改 LVGL 对象。 */
static lv_disp_drv_t s_display_driver;  //显示驱动描述保存告诉 LVGL 的显示配置(屏幕宽、高 绘图缓冲 像素刷新回调  等待刷新完成的回调)
static lv_disp_draw_buf_t s_draw_buffer;//绘图缓冲描述  这是管理绘图缓冲的结构体。 它不是实际像素数组。 像素数组在下一行。
static lv_color_t s_pixels[320U * 16U]; //实际像素缓冲
#define APP_UI_TOUCH_SAMPLE_MS 16U /* Normal display/input target; actual cadence includes rendering time. */
//保存常用控件的地址: 这些是静态变量，没有显式初始化的指针初始为空指针。
static lv_obj_t *s_status_label;        //SD、电池等状态文字
static lv_obj_t *s_brightness_slider;   //亮度滑块
static lv_obj_t *s_brightness_label;    //亮度数值文字
static lv_obj_t *s_clock_label;         //日期时间文字
static lv_obj_t *s_audio_label;         //音频状态文字
static lv_obj_t *s_audio_timer;         //录音时仅更新这一小块秒数，不把路径/状态/电平整块重画。
static lv_obj_t *s_audio_mode; /* 与播放按钮并排的减噪/原声按钮，离开页面清空。 */
static lv_obj_t *s_volume_slider;       //音量滑块
static lv_obj_t *s_idle_mode, *s_auto_rotate;   //闲置模式下拉框  & //自动旋转复选框
//保存横竖屏判断的状态: 和之前按键消抖的记录表类似：不能只看到一次传感器数据就立即旋转，需要记住候选方向和持续时间。
static app_orientation_t s_orientation;         
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 auto_rotate_changed；具体数据流见下面的调用和返回分支。
 * EN: Helper auto_rotate_changed in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_event_t *event
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_settings_read, lv_obj_has_state, app_settings_update
 */
static void auto_rotate_changed(lv_event_t *event)      //用户勾选自动旋转
{
    app_settings_snapshot_t settings;       //准备设置快照
    (void)event;    //当前实现不使用事件参数
    if (app_settings_read(&settings))   //读取设置，成功才继续
    {
        settings.value.auto_rotate = lv_obj_has_state(s_auto_rotate, LV_STATE_CHECKED);//检查复选框是否被勾选，把真假写进设置副本
        app_settings_update(&settings.value, APP_SETTING_AUTO_ROTATE);                 //提交更新，指定只修改“自动旋转”这一项。
    }
    //这里的设置修改，不等于这一行立刻把数据写进 SD。持久化由设置服务后续推进。
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：判断空闲状态（idle_mode_changed）。
 * EN: LVGL main view and display task: check idle state (idle_mode_changed).
 * 参数 / Parameters: lv_event_t *event
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_settings_read, lv_dropdown_get_selected, app_settings_update
 */
static void idle_mode_changed(lv_event_t *event)    //用户修改闲置模式
{
    app_settings_snapshot_t settings;       //读快照逻辑相同
    (void)event;
    if (app_settings_read(&settings))    // 读取设置 下拉框选项编号从 0 开始：0 → AOD  1 → STOP
    {
        settings.value.idle_mode = (uint8_t)(lv_dropdown_get_selected(s_idle_mode) + 1U);   //保存的设置值则是：1 → AOD  2 → STOP
        (void)app_settings_update(&settings.value, APP_SETTING_IDLE_MODE);
    }
}
static uint32_t s_settings_revision = UINT32_MAX;       //主循环以后会比较：设置服务的版本号，与我上次处理的是不是一样？不一样才同步到界面。初始设为最大值，是为了让通常从小值开始的设置版本在第一次读取时被识别为需要同步。
static bool s_landscape;        //当前是否横屏，初始为否
static uint32_t s_display_errors;       //显示传输错误计数
/* UI拥有的性能计数，SWD可只读；用硬件毫秒计时，不能用刷新过程中暂停推进的LVGL tick。 */
static volatile struct {
    uint32_t frames, pixels, total_ms, last_ms, max_ms, wait_ms;
} s_ui_perf;
static uint32_t s_render_started_ms;
static void app_ui_render_started(lv_disp_drv_t *driver)
{
    (void)driver;
    s_render_started_ms = app_platform_time_ms();
}
static void app_ui_render_finished(lv_disp_drv_t *driver, uint32_t lv_elapsed, uint32_t pixels)
{
    uint32_t elapsed = app_platform_time_ms() - s_render_started_ms;
    (void)driver; (void)lv_elapsed;
    s_ui_perf.pixels += pixels; s_ui_perf.total_ms += elapsed;
    s_ui_perf.last_ms = elapsed;
    if (elapsed > s_ui_perf.max_ms) s_ui_perf.max_ms = elapsed;
    ++s_ui_perf.frames; /* 统计绘制提交完成，最后一笔异步DMA可能仍在途，不冒称面板扫描帧率。 */
}
static bool s_touch_valid, s_touch_wait_release; /* 区分有效抬手和读取失败；吞掉AOD唤醒手势。 */
static app_touch_sample_t s_touch;      //最近一次触摸采样
/* Lazy launcher and navigation. Only the active app owns LVGL widgets. */
typedef enum
{
    UI_HOME,
    UI_MUSIC,
    UI_RECORDER,
    UI_PHOTOS,
    UI_READER,
    UI_WIFI,
    UI_RADIO,
    UI_WEATHER,
    UI_AI,
    UI_WEB,
    UI_USB,
    UI_TOUCHPAD,
    UI_NUMPAD,
    UI_KEYBOARD,
    UI_PC_MEDIA,
    UI_CALCULATOR,
    UI_STOPWATCH,
    UI_DIGIT,
    UI_NOTES,
    UI_PERSONAL,
    UI_DESKTOP,
    UI_GAME,
    UI_MEASURE,
    UI_UPDATE,
    UI_DIAGNOSTICS,
    UI_LEVEL,
    UI_WAVEFORM,
    UI_SETTINGS,
    UI_APP_COUNT
} app_ui_page_t;
static lv_obj_t *s_page, *s_body, *s_header, *s_page_title;
static app_ui_page_t s_current = UI_HOME, s_pending = UI_HOME;
static bool s_navigation_pending;
static unsigned s_selected_app;
static lv_coord_t s_home_scroll_y[2]; /* 每种屏幕方向保存首页位置，不占用SD或闪存写周期。 */
static bool s_home_layout_landscape; /* 标记现存首页布局的方向，避免旋转重建时写错槽。 */
static void app_ui_save_home_position(void);
static void app_ui_navigation_poll(void);
static void remote_sample(void);
static void remote_dirty_area(const lv_area_t *area);
static void app_ui_navigate(app_ui_page_t page);
static lv_obj_t *s_sleep_overlay, *s_sleep_clock, *s_sleep_date; // 休眠覆盖层，以及覆盖层里的时钟文字
static bool s_parked, s_aod_armed;          //	UI 是否已完成休眠准备；AOD 触摸唤醒是否已就绪
static app_power_mode_t s_sleep_mode;       //  UI 进入休眠准备时的电源模式
static uint32_t s_sleep_draw;               // 上次更新 AOD 画面的时间
static void tab_changed(lv_event_t *event);
#include "app_ui_lyrics.inc"
/* Application roots own rotary scrolling; nested views receive Back before their editor.
 * An active editor keeps its data until its own close guard permits navigation. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 active_overlay；具体数据流见下面的调用和返回分支。
 * EN: Helper active_overlay in LVGL main view and display task; see calls and return branches for its data flow.
 * 返回类型 / Return type: lv_obj_t *
 * 阅读下游调用 / Follow calls: lv_obj_get_child_cnt, lv_scr_act, lv_obj_get_child, lv_obj_has_flag
 */
static lv_obj_t *active_overlay(void)       //寻找当前浮动页面
{
    unsigned count = lv_obj_get_child_cnt(lv_scr_act());    //获取当前屏幕的直接子对象数量
    while (count)
    {
        lv_obj_t *child = lv_obj_get_child(lv_scr_act(), --count);  //先把 count 减 1，再取对应子对象（0、1、2)。
        if (lv_obj_has_flag(child, LV_OBJ_FLAG_FLOATING))           //检查这个对象有没有 FLOATING 标志。这段从后往前找，项目用浮动对象表示应用覆盖页面
            return child;                                           //找到就返回该对象指针。
    }
    if (s_body) {
        count = lv_obj_get_child_cnt(s_body);
        while (count) {
            lv_obj_t *child = lv_obj_get_child(s_body, --count);
            if (lv_obj_has_flag(child, LV_OBJ_FLAG_FLOATING)) return child;
        }
    }
    return NULL;
    //关于floating：加了这个 flag 的控件，不会跟着父容器滚动，并且不受父容器的 flex/grid 布局管理
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 overlay_back；具体数据流见下面的调用和返回分支。
 * EN: Helper overlay_back in LVGL main view and display task; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: active_overlay, app_ui_personal_back, app_ui_life_close, app_ui_monitor_close, app_ui_desktop_close, app_ui_media_close, app_ui_reader_close
 */
static bool overlay_back(void)
{
    if (s_current == UI_HOME && !active_overlay()) return false;
    app_ui_request_back();
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：分派用户操作（power_action）。
 * EN: LVGL main view and display task: dispatch a user action (power_action).
 * 参数 / Parameters: lv_event_t *event
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_event_get_user_data, app_power_request, lv_label_set_text
 */
static void power_action(lv_event_t *event)     //界面按钮请求电源模式
{
    app_power_mode_t mode = (app_power_mode_t)(uintptr_t)lv_event_get_user_data(event); //取出注册回调时附带的数据。
    if (!app_power_request(mode))       //145 行请求模式切换。
        lv_label_set_text(s_status_label, "Busy: finish recording / transfer first");   //如果请求被拒绝，更新状态文字。它不会强行中断录音或传输。
}
/* 正式界面采用保存的亮度，不再施加满亮测试锁。 / The normal UI uses the saved brightness. */
static uint8_t app_ui_brightness_value(uint8_t saved) { return saved; }

static void app_ui_restore_brightness(uint8_t saved)
{
    if (s_brightness_slider)
        lv_slider_set_value(s_brightness_slider, saved, LV_ANIM_OFF);
    if (s_brightness_label)
        lv_label_set_text_fmt(s_brightness_label, "屏幕亮度  %u%%", (unsigned)saved);
    app_platform_backlight(saved); /* Read preferences without rewriting them. */
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 power_gate；具体数据流见下面的调用和返回分支。
 * EN: Helper power_gate in LVGL main view and display task; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_power_read, app_font_poll, app_power_port_display, app_platform_fault, app_power_port_usb, app_settings_read, app_platform_backlight, lv_obj_del, lv_obj_invalidate, lv_scr_act ...
 */
static bool power_gate(void)    //读取电源状态，推进字体工作
{
    app_power_snapshot_t power; //准备电源快照。
    bool font_idle;             //记录字体服务是否空闲 为什么字体也要参与休眠？中文字形可能通过 SD 异步加载。不能还有字体读取没有收尾，就直接把存储资源停掉
    if (!app_power_read(&power))    //读取失败，本函数不拦住普通主循环
        return false;
    font_idle = app_font_poll(power.mode == APP_POWER_ACTIVE);  //推进字体服务；是否允许活动态工作，由当前模式决定，并取得空闲结果。
    if (power.mode == APP_POWER_ACTIVE)     //当前已经是活动态
    {
        if (s_parked)   //只有之前停稳过，才需要执行恢复
        {
            app_settings_snapshot_t settings;       //准备设置副本。
            if (s_sleep_mode >= APP_POWER_STOP && !app_power_port_display(false))   //如果之前是 STOP 或 OFF，恢复显示器的非休眠状态。
                app_platform_fault(0x7007U);    //恢复显示失败，报告故障。
            app_power_port_usb(true);       //恢复 USB
            if (app_settings_read(&settings))   //读出设置中的亮度，恢复背光
                app_platform_backlight(app_ui_brightness_value(settings.value.brightness));
            if (s_sleep_overlay)    //有休眠覆盖层，就删除它。
                lv_obj_del(s_sleep_overlay);    //把保存的指针设为空，避免继续把它当有效对象。
            s_sleep_overlay = NULL;
            s_sleep_clock = s_sleep_date = NULL;
            s_touch_wait_release = true; /* 唤醒手指抬起前，不把它当成底层页面的新点击。 */    
            s_parked = false;            //标记 UI 不再停驻
            s_touch.pressed = false;    //清除旧触摸按下状态
            lv_obj_invalidate(lv_scr_act());    //标记整个屏幕需要重绘 invalidate 不是“删除屏幕”，而是：这块画面需要重新绘制
        }
        return false;   //返回 false，允许普通 UI 继续运行。
    }
    if (!s_parked)      //如果 UI 还没完成休眠准备，就开始收尾
    {
        app_remote_cancel();
        if (!app_ui_personal_can_close())   //不能丢掉正在编辑的内容
        {                                   //如果个人页面不能关闭，取消这次非活动状态，继续保持活动。
            app_power_wake();
            return false;
        }
        //等待异步工作收尾
        app_log_stop();     //请求日志停止。
        if (app_log_busy()) //日志还忙，就先返回，下轮再来检查
            return true;
        app_note_export_cancel();   //请求取消笔记导出
        if (app_note_export_busy()) //导出仍未清理完，就再等
            return true;
        if (!lyrics_step(false)) /* Drain/close the independent lyric file before SD sleep. */
            return true;
        if (!app_console_quiesce()) //USB 命令/文件事务尚未静默，也先等。
            return true;
        //这些行依次请求关闭媒体、阅读、笔记、桌面、个人、监测页面，并取消测量工作：
        app_ui_media_close();
        if (!app_ui_media_idle())   //等在途照片读取归还缓存，之后才允许存储休眠。 / Await borrowed cache return.
            return true;
        app_ui_reader_close();
        app_ui_life_close();
        app_ui_desktop_close();
        app_ui_personal_close();
        app_ui_monitor_close();
        app_ui_measure_cancel();
        if (!app_weather_cache_idle() || !font_idle || !app_settings_idle() || !app_life_idle() ||
            !app_personal_idle())           //等待剩余服务空闲 只要有一个还没空闲，就返回 true，暂时冻结普通 UI 操作。
            return true; /* Freeze new UI commands while queued writes finish. */       
        //清理输入和显示资源：
        tab_changed(NULL);  //行页面切换时使用的清理逻辑，隐藏软键盘、取消 HID 操作
        app_hid_release();  //请求释放 HID 按键等状态，避免电脑端认为某个键一直按住
        app_hid_poll();     //推进 HID 发送处理
        app_display_wait();//等正在进行的显示传输完成。
        /* AOD保持USB枚举和供电许可；主动Stop会触发0x7505保护关机。 */
        if (power.mode >= APP_POWER_STOP) app_power_port_usb(false);
        s_sleep_mode = power.mode;  //记住这次 UI 停驻对应的模式。
        if (power.mode >= APP_POWER_STOP)   //STOP/OFF 下关闭显示
        {
            app_platform_backlight(0U);     //背光设为 0
            if (!app_power_port_display(true))  //尝试让显示器休眠。
            {
                app_power_wake();       //如果显示器休眠失败，取消此次休眠，恢复 USB 和设置中的亮度，返回 false。
                app_power_port_usb(true);
                {
                    app_settings_snapshot_t settings;
                    if (app_settings_read(&settings))
                        app_platform_backlight(app_ui_brightness_value(settings.value.brightness));
                }
                return false;
            }
        }
        else    //AOD 下创建低亮度覆盖层
        {
            s_sleep_overlay = lv_obj_create(lv_scr_act());      //在当前屏幕上创建一个覆盖容器。
            lv_obj_remove_style_all(s_sleep_overlay);
            lv_obj_add_flag(s_sleep_overlay, LV_OBJ_FLAG_FLOATING);
            lv_obj_clear_flag(s_sleep_overlay, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_set_pos(s_sleep_overlay, 0, 0);
            lv_obj_set_style_bg_opa(s_sleep_overlay, LV_OPA_COVER, 0);
            lv_obj_set_size(s_sleep_overlay, LV_PCT(100), LV_PCT(100));     //宽、高均占父容器的 100%
            lv_obj_set_style_bg_color(s_sleep_overlay, lv_color_black(), 0);    //黑色背景。
            lv_obj_set_style_border_width(s_sleep_overlay, 0, 0);       //没有边框。
            s_sleep_clock = lv_label_create(s_sleep_overlay);       //在覆盖容器里创建文字标签。
            lv_obj_set_style_text_color(s_sleep_clock, lv_color_white(), 0);
            lv_obj_set_style_text_align(s_sleep_clock, LV_TEXT_ALIGN_CENTER, 0);
            lv_obj_set_style_text_font(s_sleep_clock, &lv_font_montserrat_48, 0);
            lv_obj_set_style_text_letter_space(s_sleep_clock, 6, 0);
            lv_label_set_text(s_sleep_clock, "--:--");
            lv_obj_align(s_sleep_clock, LV_ALIGN_CENTER, 0, -22);
            s_sleep_date = lv_label_create(s_sleep_overlay);
            lv_obj_set_style_text_color(s_sleep_date, lv_color_hex(0xB0B7C0), 0);
            lv_label_set_text(s_sleep_date, "请校准时间");
            lv_obj_align(s_sleep_date, LV_ALIGN_CENTER, 0, 28);
            {
                lv_obj_t *hint = lv_label_create(s_sleep_overlay);
                lv_obj_set_style_text_color(hint, lv_color_hex(0x808890), 0);
                lv_label_set_text(hint, "轻触唤醒");
                lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -22);
            }           //把文字放在父容器中央。
            app_platform_backlight(5U);             //背光降到 5%
        }
        s_parked = true;            //准备工作完成
        s_aod_armed = false;        //触摸唤醒先不就绪，必须先观察到松手
        s_sleep_draw = app_platform_time_ms() - 1000U;      //把上次绘制时间设成“1000ms 前”，这样第一次检查就能立即刷新 AOD 时钟
    }
    app_power_ack(APP_TASK_UI, power.epoch);    //诉电源管理：UI 已经对本轮电源切换做好准备
    if (power.mode == APP_POWER_AOD)        //AOD 触摸唤醒
    {
        app_touch_sample_t touch;
        app_hid_poll(); /* USB保持连接，继续送完之前的释放报告。 */
        if (app_platform_touch_read(&touch))    //读取触摸。
        {
            if (!touch.pressed) //先观察到没有按住，才允许触摸唤醒。  用户可能刚触摸“进入 AOD”按钮，手指尚未离开。
                s_aod_armed = true;
            else if (s_aod_armed)       //之后再次按下，才请求唤醒
                app_power_wake();
        }
        if ((uint32_t)(app_platform_time_ms() - s_sleep_draw) >= 1000U) //判断距离上次 AOD 绘制是否至少 1000ms。
        {
            app_datetime_t time;        //准备时间结构体。
            s_sleep_draw = app_platform_time_ms();  //记录本次绘制时间
            if (app_clock_read(&time)) {    //RTC有效才显示当前时间，不把上电零值当成已校时。
                char clock[12], date[24];
                snprintf(clock, sizeof(clock), "%02u:%02u", (unsigned)time.hour, (unsigned)time.minute);
                snprintf(date, sizeof(date), "%04u / %02u / %02u", (unsigned)time.year, (unsigned)time.month, (unsigned)time.day);
                if (strcmp(lv_label_get_text(s_sleep_clock), clock)) lv_label_set_text(s_sleep_clock, clock);
                if (strcmp(lv_label_get_text(s_sleep_date), date)) lv_label_set_text(s_sleep_date, date);
            } /* 时间/日期未变时不重绘，触摸检测仍每轮执行。 */
            (void)lv_timer_handler();       //让 LVGL 处理到期任务，包括需要的绘制
            app_display_wait();     //等待显示传输完成
        }
    }
    return true;        //返回 true，不进入普通 UI 路径
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 tab_changed；具体数据流见下面的调用和返回分支。
 * EN: Helper tab_changed in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_event_t *event
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_layer_top, app_ui_hid_cancel, lv_obj_get_child_cnt, lv_obj_get_child, lv_obj_check_type, lv_keyboard_set_textarea, lv_obj_add_flag
 */
static void tab_changed(lv_event_t *event)      //切页时隐藏软键盘
{
    lv_obj_t *top = lv_layer_top(); //取得 LVGL 顶层。
    unsigned i;
    (void)event;
    app_ui_hid_cancel();        //取消 HID 界面当前操作。
    for (i = 0U; i < lv_obj_get_child_cnt(top); ++i)
    {
        lv_obj_t *child = lv_obj_get_child(top, i);         //取当前对象。
        if (lv_obj_check_type(child, &lv_keyboard_class))   //判断是不是软键盘
        {
            lv_keyboard_set_textarea(child, NULL);      //解除它与文本输入框的关联。
            lv_obj_add_flag(child, LV_OBJ_FLAG_HIDDEN); //隐藏键盘。
        }
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务：处理完成（app_ui_flush_done）。
 * EN: LVGL main view and display task: handle completion (app_ui_flush_done).
 * 参数 / Parameters: bool success, void *context
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_disp_flush_ready
 */
/*LVGL画好一块
→ 请求传输
→ 硬件传输
→ UI侧处理完成通知
→ 告诉LVGL缓冲可复用 */
static void app_ui_flush_done(bool success, void *context)      //一块像素传输完成
{
    if (!success)
        ++s_display_errors;     //失败就累计错误数
    lv_disp_flush_ready((lv_disp_drv_t *)context);      //告诉 LVGL，这次刷新已结束，绘图缓冲可以继续使用
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 app_ui_flush；具体数据流见下面的调用和返回分支。
 * EN: Helper app_ui_flush in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_disp_drv_t *driver, const lv_area_t *area, lv_color_t *pixels
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_display_flush, lv_disp_flush_ready
 */
/*参数	 含义
driver	哪个显示驱动
area	要更新的矩形区域
pixels	这个区域对应的像素数据
*/
static void app_ui_flush(lv_disp_drv_t *driver, const lv_area_t *area, lv_color_t *pixels)      //把像素送往屏幕
{
    remote_dirty_area(area); /* Remember changed coordinates; PC retains every other pixel. */
    if (!app_display_flush((uint16_t)area->x1, (uint16_t)area->y1,      //矩形左上角坐标。
                           (uint16_t)(area->x2 - area->x1 + 1), (uint16_t)(area->y2 - area->y1 + 1),    //矩形宽、高，关于+1：从x=10到x=12，包含10、11、12，一共3个像素
                           (const uint16_t *)pixels, app_ui_flush_done, driver))    //像素地址、完成回调、回调需要带回的驱动指针。
    {
        ++s_display_errors; //如果启动失败
        lv_disp_flush_ready(driver);
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 app_ui_flush_wait；具体数据流见下面的调用和返回分支。
 * EN: Helper app_ui_flush_wait in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_disp_drv_t *driver
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_display_wait
 */
static void app_ui_flush_wait(lv_disp_drv_t *driver)    //等待显示完成
{
    uint32_t started = app_platform_time_ms();
    (void)driver;
    app_display_wait(); //不使用传入的驱动参数，调用显示层等待接口
    s_ui_perf.wait_ms += app_platform_time_ms() - started; /* 包含等待期间其它任务占用，便于区分瓶颈。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 app_ui_touch；具体数据流见下面的调用和返回分支。
 * EN: Helper app_ui_touch in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_indev_drv_t *driver, lv_indev_data_t *data
 * 返回类型 / Return type: void
 */
static void app_ui_sample_touch(void)
{
    if ((app_audio_record_quiet() & 16U) && app_platform_touch_idle()) {
        memset(&s_touch,0,sizeof(s_touch)); s_touch_valid=true; /* INT确认松手时直接提交空样本，避免16ms一次I2C干扰录音。 */
    } else s_touch_valid = app_platform_touch_read(&s_touch); /* 有触点或驱动未就绪仍走真实读取和重试。 */
    remote_sample();
    if (s_touch_wait_release) {
        if (s_touch_valid && !s_touch.pressed) s_touch_wait_release = false;
        s_touch.pressed = false;
        s_touch.count = 0;
    }
    app_ui_hid_touch_sample(&s_touch, s_touch_valid);
}
static void app_ui_touch(lv_indev_drv_t *driver, lv_indev_data_t *data)
{
    (void)driver;
    if (s_touch.pressed && !s_parked) {
        data->point.x = (lv_coord_t)s_touch.x;  //填写横坐标。
        data->point.y = (lv_coord_t)s_touch.y;  //填写纵坐标。
    } /* 松手保留LVGL预填的最后有效坐标，不能写入无触点样本的(0,0)。 */
    data->state = s_touch.pressed && !s_parked ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 app_ui_brightness；具体数据流见下面的调用和返回分支。
 * EN: Helper app_ui_brightness in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_event_t *event
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_slider_get_value, lv_event_get_target, app_platform_backlight, lv_label_set_text_fmt, app_settings_read, app_settings_update
 */
static void app_ui_brightness(lv_event_t *event)        //改变亮度 用户操作回调
{
    unsigned percent = (unsigned)lv_slider_get_value(lv_event_get_target(event));   //从事件取得触发它的控件 读取该滑块的值
    app_platform_backlight((uint8_t)percent);       //立即调整实际背光
    lv_label_set_text_fmt(s_brightness_label, "屏幕亮度  %u%%", percent);
    {       //创建一个局部作用域，读取设置，把亮度写入副本，再提交亮度项更新
            //错开两个高栈开销代码的执行时间，优化栈峰值
        app_settings_snapshot_t settings;
        if (app_settings_read(&settings))
        {
            settings.value.brightness = (uint8_t)percent;
            (void)app_settings_update(&settings.value, APP_SETTING_BRIGHTNESS);
        }
    }

}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 app_ui_rotate；具体数据流见下面的调用和返回分支。
 * EN: Helper app_ui_rotate in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_event_t *event
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_settings_read, app_settings_update, app_ui_media_close, app_ui_reader_close, app_platform_rotate, lv_disp_drv_update, lv_disp_get_default, lv_obj_invalidate, lv_scr_act
 */
static void app_ui_rotate(lv_event_t *event)        //切换横竖屏
{       //这个函数也会被程序直接用 NULL 调用，因此需要区分两种来源
    if (event)
    {
        app_settings_snapshot_t settings;
        if (app_settings_read(&settings) && settings.value.auto_rotate)     //如果是用户点击，且自动旋转已启用，就把自动旋转设置关闭
        {
            settings.value.auto_rotate = 0;         //否则用户刚手动切成横屏，传感器下一轮可能又切回去
            app_settings_update(&settings.value, APP_SETTING_AUTO_ROTATE);
        }
    }
    //先收起相关页面，再旋转硬件
    app_ui_media_close();       //关闭媒体和阅读页面。
    app_ui_reader_close();      //请求切到当前方向的相反方向
    if (!app_platform_rotate(!s_landscape)) //件旋转失败，直接返回，不更新软件方向
        return;
    //同步软件显示状态：
    app_ui_save_home_position(); /* 分辨率改变前保存旧首页的有效滚动位置。 */
    s_landscape = !s_landscape; //翻转横屏标志
    s_touch.pressed = false;    //清除旧触摸按下状态
    s_display_driver.hor_res = s_landscape ? 320 : 240;     //设置新的宽
    s_display_driver.ver_res = s_landscape ? 240 : 320;     //设置新的高
    lv_disp_drv_update(lv_disp_get_default(), &s_display_driver);   //通知 LVGL 驱动参数变化
    if (s_current == UI_HOME || s_current == UI_PHOTOS || s_current == UI_READER) { s_pending=s_current;s_navigation_pending=true; }
    lv_obj_invalidate(lv_scr_act());                        //请求重绘
    {
        app_settings_snapshot_t settings;       //读取设置；如果保存的方向与当前不同，就提交方向更新
        if (app_settings_read(&settings) && settings.value.landscape != (uint8_t)s_landscape)
        {
            settings.value.landscape = (uint8_t)s_landscape;
            (void)app_settings_update(&settings.value, APP_SETTING_ORIENTATION);
        }
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 app_ui_audio；具体数据流见下面的调用和返回分支。
 * EN: Helper app_ui_audio in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_event_t *event
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_audio_read, app_audio_record, app_audio_stop
 */
static bool ui_label_changed(lv_obj_t *label, const char *format, ...)
{
    char text[192];
    va_list args;
    int length;
    if (!label || !format) return false;
    va_start(args, format);
    length = vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    if (length < 0 || length >= (int)sizeof(text)) return false; /* 不截断UTF-8，不显示不完整错误或文件名。 */
    if (!strcmp(lv_label_get_text(label), text)) return false;
    lv_label_set_text(label, text);
    return true;
}
static void app_ui_audio_status(const app_audio_snapshot_t *audio)
{
    static const char *const states[] = {"录音就绪", "准备录音", "正在录音",
                                        "正在保存", "录音失败", "正在播放"};
    static const char *const errors[] = {"", "存储错误", "音频设备异常", "录音缓冲不足",
                                        "已达录音上限", "未检测到声音", "音频格式不支持"};
    const char *state, *error;
    uint32_t seconds;
    if (!s_audio_label || !audio) return;
    if(s_audio_mode) { /* 选择状态随控制台/UI同步；相同文字不重复重绘。 */
        ui_label_changed(lv_obj_get_child(s_audio_mode,0),"%s",app_audio_denoise_enabled()?"减噪":"原声");
        if(audio->state==APP_AUDIO_IDLE || audio->state==APP_AUDIO_ERROR)
            lv_obj_clear_state(s_audio_mode,LV_STATE_DISABLED); /* 仅空闲时允许切换，下次播放生效。 */
        else lv_obj_add_state(s_audio_mode,LV_STATE_DISABLED); /* 播放/录制中不改变正在听的处理。 */
    }
    state = (unsigned)audio->state < sizeof(states) / sizeof(states[0]) ?
            states[audio->state] : "音频状态未知"; /* 非法枚举不允许越界取字符串。 */
    error = (unsigned)audio->error < sizeof(errors) / sizeof(errors[0]) ?
            errors[audio->error] : "未知音频错误";
    seconds = audio->recorded_bytes / (APP_AUDIO_SAMPLE_RATE * 2U); /* 单声道PCM16：每样本2字节，48k录音不能再按16k计时。 */
    if (audio->state == APP_AUDIO_RECORDING && s_audio_timer)
    {
        ui_label_changed(s_audio_label, "%s%s%s%s\n%s", state, *error ? ": " : "", error,
                         !*error && audio->clip_per_mille >= 10U ? " / 声音过大" : "",
                         audio->path[0] ? audio->path : "尚无录音文件");
        ui_label_changed(s_audio_timer, "%02lu:%02lu", (unsigned long)(seconds / 60U),
                         (unsigned long)(seconds % 60U));
        if (lv_obj_has_flag(s_audio_timer, LV_OBJ_FLAG_HIDDEN)) lv_obj_clear_flag(s_audio_timer, LV_OBJ_FLAG_HIDDEN);
        return; /* 保留正在录音/削顶警告；电平不再每半秒驱动整块状态文字重画。 */
    }
    if (s_audio_timer && !lv_obj_has_flag(s_audio_timer, LV_OBJ_FLAG_HIDDEN)) lv_obj_add_flag(s_audio_timer, LV_OBJ_FLAG_HIDDEN);
    ui_label_changed(s_audio_label, "%s%s%s%s\n时长 %lu:%02lu  电平 %u\n%s",
                         state, *error ? ": " : "", error,
                         !*error && audio->clip_per_mille >= 10U ? " / 声音过大" : "",
                         (unsigned long)(seconds / 60U), (unsigned long)(seconds % 60U),
                         (unsigned)audio->level,
                         audio->path[0] ? audio->path : "尚无录音文件");
}
static void app_ui_audio(lv_event_t *event)     //录音/停止按钮
{
    app_audio_snapshot_t audio;     //准备音频快照
    (void)event;
    if (app_music_busy()) { if (s_audio_label) lv_label_set_text(s_audio_label, "音乐正在播放，请先在音乐页停止"); return; }
    if (!app_audio_read(&audio))        //读不到状态就返回
        return;
    if (audio.state == APP_AUDIO_IDLE || audio.state == APP_AUDIO_ERROR)    //空闲或错误状态下，请求开始录音
        (void)app_audio_record();
    else            //其他状态下，请求停止
        app_audio_stop();       
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 app_ui_voice；具体数据流见下面的调用和返回分支。
 * EN: Helper app_ui_voice in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_event_t *event
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_audio_record_voice
 */
static void app_ui_voice(lv_event_t *event)     //语音备忘录按钮
{
    (void)event;        //不使用事件参数，请求语音录音模式。界面名称标为自动停止，具体音频行为由服务实现。
    if (app_music_busy()) { if (s_audio_label) lv_label_set_text(s_audio_label, "音乐正在播放，请先在音乐页停止"); return; }
    (void)app_audio_record_voice();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 app_ui_play；具体数据流见下面的调用和返回分支。
 * EN: Helper app_ui_play in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_event_t *event
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_audio_read, app_audio_play
 */
static void app_ui_play(lv_event_t *event)      //播放按钮
{
    app_audio_snapshot_t audio; //先读音频快照，再把其中保存的文件路径交给播放服务。
    (void)event;
    if (app_music_busy()) { if (s_audio_label) lv_label_set_text(s_audio_label, "音乐正在播放，请先在音乐页停止"); return; }
    if (app_audio_read(&audio))     //这里只是发起请求，不保证任意路径都能播放成功。
        (void)app_audio_play(audio.path);
}
static void app_ui_audio_mode(lv_event_t *event)
{
    app_audio_snapshot_t audio; /* 即便事件来自远程输入也重新核实服务状态。 */
    (void)event;
    if(!app_audio_read(&audio) || app_music_busy()) return; /* 不与音乐占用竞争。 */
    if(audio.state!=APP_AUDIO_IDLE && audio.state!=APP_AUDIO_ERROR) return; /* 等活动会话结束。 */
    app_audio_denoise_enable(!app_audio_denoise_enabled()); /* 仅下一段回放使用新选择；录音文件不变。 */
    app_ui_audio_status(&audio); /* 同步显示按钮和可操作状态。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 app_ui_volume；具体数据流见下面的调用和返回分支。
 * EN: Helper app_ui_volume in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_event_t *event
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_audio_volume, lv_slider_get_value, lv_event_get_target, app_settings_read, app_settings_update
 */
static void app_ui_volume(lv_event_t *event)        //音量滑块
{
    app_audio_volume((uint8_t)lv_slider_get_value(lv_event_get_target(event)));     //取得触发事件的滑块值，提交音量
    {
        app_settings_snapshot_t settings;   //准备设置快照
        if (app_settings_read(&settings))   //读取设置
        {
            settings.value.volume = (uint8_t)lv_slider_get_value(lv_event_get_target(event)); //把滑块值写入设置里的音量
            (void)app_settings_update(&settings.value, APP_SETTING_VOLUME);     //提交音量项更新
        }
        //与亮度回调类似：立即影响业务，并同步设置。
    }
}
//共享按钮样式：
static lv_theme_t s_product_theme;
static lv_style_t s_flat_button;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 product_theme_apply；具体数据流见下面的调用和返回分支。
 * EN: Helper product_theme_apply in LVGL main view and display task; see calls and return branches for its data flow.
 * 参数 / Parameters: lv_theme_t *theme, lv_obj_t *object
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: lv_obj_check_type, lv_obj_add_style
 */
static void product_theme_apply(lv_theme_t *theme, lv_obj_t *object) // 分别保存主题和按钮样式
{
    (void)theme;
    /* Large software-rendered shadows allocate a width*height scratch buffer.
     * A shared flat button style bounds peak RAM on this no-external-RAM board. */
    if (lv_obj_check_type(object, &lv_btn_class)) // 判断对象是不是按钮
    {
        lv_obj_add_style(object, &s_flat_button, LV_PART_MAIN);
        lv_obj_set_width(object, LV_PCT(100));
    }
    else if (lv_obj_check_type(object, &lv_label_class) &&
             lv_obj_check_type(lv_obj_get_parent(object), &lv_btn_class))
    {
        lv_obj_set_width(object, LV_PCT(100));
        lv_label_set_long_mode(object, LV_LABEL_LONG_WRAP);
        lv_obj_set_style_text_align(object, LV_TEXT_ALIGN_CENTER, 0);
    } // 给按钮主体附加公共样式
    else if (lv_obj_check_type(object, &lv_textarea_class))
        lv_obj_set_style_text_color(object, lv_color_hex(UI_MUTED), LV_PART_TEXTAREA_PLACEHOLDER);
    // 大阴影的软件绘制可能需要较大的临时内存，因此这里使用无阴影按钮，降低内存峰值。
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LVGL主界面与显示任务中的辅助函数 app_ui_create；具体数据流见下面的调用和返回分支。
 * EN: Helper app_ui_create in LVGL main view and display task; see calls and return branches for
 * its data flow. 返回类型 / Return type: void 阅读下游调用 / Follow calls: lv_scr_act,
 * lv_disp_get_theme, lv_style_init, lv_style_set_shadow_width, lv_theme_set_parent,
 * lv_theme_set_apply_cb, lv_disp_set_theme, lv_obj_set_style_text_font, app_font_ui,
 * lv_obj_set_style_bg_color ...
 */
#include "app_ui_launcher.inc"
/* 使用本地LVGL实际创建的timer，不调用此版本签名错误的输入timer查询接口。 / Use the actual local
 * LVGL timer handles. */
static bool app_ui_refresh_profile(lv_disp_t *display, lv_indev_drv_t *input)
{
    lv_timer_t *refresh = _lv_disp_get_refr_timer(display); /* 显示对象拥有刷新timer。 / The display owns its refresh timer. */
    if (!refresh || !input || !input->read_timer) /* 注册未完整成功，不能宣称周期配置已应用。 / Reject incomplete registration. */
        return false;
    lv_timer_set_period(refresh, 16U); /* 请求16ms，不承诺实测帧率。 / A requested period, not a measured frame rate. */
    lv_timer_set_period(input->read_timer, 16U); /* 输入注册函数保存的真实timer，无需错误类型转换。 / Use the registered input timer without a display cast. */
    return true;
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 初始化显示/输入后持续推进LVGL和UI拥有的业务；休眠前等待所有UI资源静默。
 * EN: Initialize display/input, then advance LVGL and UI-owned work; quiesce UI resources before sleep.
 * 参数 / Parameters: void *argument
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_platform_display_start, app_runtime_progress, osDelay, lv_init, lv_disp_draw_buf_init, lv_disp_drv_init, lv_disp_drv_register, app_platform_fault, lv_indev_drv_init, lv_indev_drv_register ...
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
#include "app_ui_recording.inc" /* 静态录音界面与触摸停止；先完成画面，再允许ADC开始。 */
void app_ui_task(void *argument)
{
    lv_indev_drv_t input;       //输入设备驱动描述
    uint32_t touch_ms, status_ms;  //上次触摸采样时间、上次状态刷新时间。
#if !LV_TICK_CUSTOM
    uint32_t previous_ms; /* 仅供主机测试等手动时基配置；实板从平台毫秒时钟独立取时。 */
#endif
    bool display_ready;         //显示初始化是否成功
    (void)argument;
    display_ready = app_platform_display_start();
    if (!display_ready)     //如果屏幕启动失败，不继续创建 LVGL 界面。
    {
        /* 外设缺失是降级状态，不应导致整机无限重启。 */
        for (;;)
        {
            app_console_poll(); /* 屏幕失败仍由同一个UI任务服务USB诊断，避免串口枚举却无法回复。 / Keep USB diagnostics responsive in the same UI owner task. */
            app_runtime_progress(APP_TASK_UI);
            osDelay(100U);
        }
    }
    lv_init();      //在创建 LVGL 控件和注册驱动之前执行。
    lv_disp_draw_buf_init(&s_draw_buffer, s_pixels, &s_pixels[320U * 8U], 320U * 8U); /* 原10KiB分成两个等长DMA缓冲，绘制另一半时保留在途像素；仍由完成回调归还。 / Split the existing 10 KiB; render the other half while DMA owns this one until completion. */
    lv_disp_drv_init(&s_display_driver);        //用默认值初始化驱动描述
    s_display_driver.hor_res = 240;
    s_display_driver.ver_res = 320;
    s_display_driver.draw_buf = &s_draw_buffer;
    s_display_driver.flush_cb = app_ui_flush;
    s_display_driver.wait_cb = app_ui_flush_wait;
    s_display_driver.render_start_cb = app_ui_render_started;
    s_display_driver.monitor_cb = app_ui_render_finished;
    if (!lv_disp_drv_register(&s_display_driver))       //注册显示驱动
        app_platform_fault(0x3001U);
    lv_indev_drv_init(&input);      //初始化输入驱动
    input.type = LV_INDEV_TYPE_POINTER;     //输入类型为坐标指针类，适合触摸屏
    input.read_cb = app_ui_touch;
    if (!lv_indev_drv_register(&input)) //绑定读取回调
        app_platform_fault(0x3002U);
    if (!app_ui_refresh_profile(lv_disp_get_default(), &input)) /* 注册完成后调整原timer，不额外创建输入轮询。 / Configure the existing registered timers only. */
        app_platform_fault(0x3003U);
    app_ui_create();        //创建整个主界面
    touch_ms = status_ms = app_platform_time_ms();    //触摸和状态刷新使用同一初始时间。
#if !LV_TICK_CUSTOM
    previous_ms = touch_ms;
#endif
    for (;;)
    {
        app_event_t event;               //准备接收实体输入消息
        unsigned processed = 0U, record_quiet;        //本轮事件计数与一次性读取的短时录音对照掩码。
        uint32_t now_ms = app_platform_time_ms();   
#if !LV_TICK_CUSTOM
        lv_tick_inc(now_ms - previous_ms);  //手动时基专用；自定义时基下不能重复推进或引用被裁掉的函数。
        previous_ms = now_ms;
#endif
        app_display_process();      //处理显示传输进展/完成。
        app_settings_step();        //推进设置读取和保存
        {
            app_datetime_t time;        //准备日历时间
            uint32_t seconds = 0;       //秒数先设为 0
            if (app_clock_read(&time))  //读取时间成功后，转成生活记录模块使用的秒数。
                seconds = LifeCore_Time(time.year, time.month, time.day, time.hour, time.minute,
                                        time.second);
            app_life_step(seconds);     //推进笔记/提醒服务
            app_note_export_step();     //推进笔记附件导出
            app_log_step();             //推进日志
            app_weather_cache_step();   //推进天气缓存
            app_personal_step();        //推进个人数据
            app_mail_ui_step();         //推进邮件 UI 侧工作
        }
        if (power_gate())               //经过电源关口 如果电源关口返回 true：报告任务正常。等待 40 tick，跳过后面的普通 UI 工作，开始下一轮
        {
            ui_record_quiet_set(false); /* 休眠路径撤销录音遮罩，唤醒不会残留静态页。 */
            app_runtime_progress(APP_TASK_UI);
            osDelay(40U);
            continue;           //这里的 continue 作用于主无限循环
            //为什么保存服务要放在这个判断之前？因为休眠准备可能正在等保存完成。如果连保存服务也一起停掉，就永远等不到“保存完成”。
        }
        record_quiet = app_audio_record_quiet();
        ui_record_quiet_set((record_quiet & 16U)!=0U);
        if (record_quiet & 16U) {
            app_console_poll(); /* 控制台停止/电源与远程触摸照常，不调用页面刷新和LVGL绘图。 */
            if ((uint32_t)(now_ms-touch_ms)>=APP_UI_TOUCH_SAMPLE_MS) {
                touch_ms=now_ms; app_ui_sample_touch(); ui_record_quiet_touch();
            }
            if (s_record_quiet_overlay) app_audio_record_ui_ready();
            app_runtime_progress(APP_TASK_UI);
            osDelay(4U);
            continue;
        }
        if (record_quiet & 1U)
        {
            app_console_poll(); /* 6秒诊断仍允许STOP_AUDIO；已有显示DMA在循环顶部正常收尾。 */
            app_runtime_progress(APP_TASK_UI);
            osDelay(20U); /* 暂缓LCD刷新/触摸轮询，采集自动停止后下一轮恢复。 */
            continue;
        }
        app_ui_navigation_poll();
        //普通活动态轮询：
        app_console_poll();//USB命令
        app_ui_media_poll();//媒体页面
        app_ui_reader_poll();//阅读页面
        app_ui_hid_poll();//HID页面
        app_ui_tools_poll();//工具页面
        app_ui_measure_poll();//测量页面
        app_ui_update_poll();//升级页面
        app_ui_life_poll();//笔记页面
        app_ui_desktop_poll();//桌面页面
        app_ui_personal_poll();//个人页面
        app_ui_monitor_poll();//监测页面
        app_hid_poll();//HID传输
        //接收实体输入消息
        while (processed++ < 8U && app_runtime_receive(&event)) //每轮最多处理8条：如果队列一直有输入，不能让 UI 永远只处理输入，没时间采触摸、更新时间或绘图。
        {
            if (event.kind == APP_EVENT_ENCODER)    //编码器事件先限制幅度
            {

                lv_obj_t *overlay = active_overlay();   //找覆盖页面。
                int32_t delta = event.value;        //取输入服务传来的增量
                if (delta > 20)                     //限制到 -20～20。
                    delta = 20;                                     //输入服务：超过±100的异常增量置0
                if (delta < -20)                                    //UI这里：有效增量再夹到±20
                    delta = -20;                                    //这里是限制单条消息对界面的影响。
                if (overlay)        //有覆盖页面，优先滚动它
                {
                    lv_obj_scroll_by(overlay, 0, (lv_coord_t)(-delta * 24), LV_ANIM_OFF);//忘记加LV_OBJ_FLAG_SCROLLABLE会函数调用完全无效，这是最常见 bug
                    continue;
                }
                if (s_current == UI_HOME) {
                    lv_obj_t *grid = lv_obj_get_child(s_body, 1);
                    lv_obj_t *old = lv_obj_get_child(grid, s_selected_app);
                    int32_t selected = (int32_t)s_selected_app + delta;
                    if (selected < 0) selected = 0;
                    if (selected >= UI_APP_COUNT-1) selected = UI_APP_COUNT-2;
                    lv_obj_clear_state(old, LV_STATE_FOCUSED);s_selected_app=(unsigned)selected;
                    old=lv_obj_get_child(grid,s_selected_app);lv_obj_add_state(old,LV_STATE_FOCUSED);lv_obj_scroll_to_view(old,LV_ANIM_OFF);
                } else lv_obj_scroll_by(s_body,0,(lv_coord_t)(-delta*24),LV_ANIM_OFF);
            }
            else if (event.kind == APP_EVENT_KEY_CLICK && event.source == 1U)       //编码器按钮短按
            {
                if (overlay_back())     //如果覆盖页面已经消费返回操作，不继续切页。
                    continue;
                s_pending=(app_ui_page_t)(s_selected_app+1U);s_navigation_pending=true;
            }
            else if (event.kind == APP_EVENT_KEY_LONG && event.source == 0U)        //电源键长按
            {
                if (!app_power_request(APP_POWER_OFF))      //请求关机，失败就提示。 不是在这里直接拉低电源保持引脚。
                    lv_label_set_text(s_status_label, "Finish recording/transfer before shutdown");
            }
            else if (event.kind == APP_EVENT_KEY_CLICK && event.source == 0U)       //电源键短按
                (void)app_power_request(APP_POWER_AOD);     //请求 AOD，当前这里忽略返回结果。
        }
        //触摸采样、设置同步和自动旋转：
        if (!(record_quiet & 4U) && (uint32_t)(now_ms - touch_ms) >= APP_UI_TOUCH_SAMPLE_MS)   // 诊断10只暂停物理触摸采样；其余模式保持16ms。
        {
            touch_ms = now_ms;                                          //更新采样时间。
            app_ui_sample_touch();                                    //同一次采样供LVGL单指和HID双指使用。
            if (s_touch.pressed)                                        //触摸按住时刷新用户活动时间
                app_power_activity();                                   //前面的 LVGL 触摸回调，会读取这份快照。
        }
        if ((uint32_t)(now_ms - status_ms) >= 500U)     //每 500ms 更新状态
        {
            app_storage_snapshot_t storage;             //存储快照。
            const char *state;                          //用于显示的状态字符串指针。
            app_sensor_snapshot_t sensors;              //传感器快照。
            app_audio_snapshot_t audio;                 //音频快照
            status_ms = now_ms;
            {
                app_settings_snapshot_t settings;
                if (app_settings_read(&settings) && settings.revision != s_settings_revision)   //设置版本变化后同步 UI
                {       //读取成功，而且版本与上次不一样，才继续。
                    s_settings_revision = settings.revision;    //记住当前版本
                    if (s_auto_rotate && settings.value.auto_rotate)
                        lv_obj_add_state(s_auto_rotate, LV_STATE_CHECKED);  //同步自动旋转复选框的勾选状态
                    else if (s_auto_rotate)
                        lv_obj_clear_state(s_auto_rotate, LV_STATE_CHECKED);
                    if (s_idle_mode) lv_dropdown_set_selected(s_idle_mode, settings.value.idle_mode - 1U);   //设置闲置模式下拉框；保存值减1，转回选项编号
                    app_ui_restore_brightness(settings.value.brightness); /* 设置亮度滑块、更新亮度文字并调整实际背光，测试覆盖不回写保存值。 / Restore UI/output without persisting the test override. */
                    if (s_volume_slider) lv_slider_set_value(s_volume_slider, settings.value.volume, LV_ANIM_OFF);   //设置音量滑块
                    app_audio_volume(settings.value.volume);                                //设置实际音量
                    if ((bool)settings.value.landscape != s_landscape)                      //保存方向与当前不一致时，切换方向
                        app_ui_rotate(NULL);
                }
            }
            {
                app_settings_snapshot_t settings;
                bool next;
                //自动横竖屏快照读取成功。加速度数据标记有效。数据没有超过 500ms。
                bool valid = app_sensors_read(&sensors) && sensors.acceleration_valid &&
                             (uint32_t)(now_ms - sensors.acceleration_sample_ms) < 500U;
                if (app_settings_read(&settings) && settings.value.auto_rotate &&   //设置读取成功、自动旋转开启，并且方向算法认为应该切换，才旋转。
                    app_orientation_step(&s_orientation, valid ? sensors.acceleration_x : 0,
                                         valid ? sensors.acceleration_y : 0,    //表示无效时传 0，而不是拿坏数据参与判断。
                                         valid ? sensors.acceleration_z : 0, valid, s_touch.pressed,    //当前 方向算法要求候选方向持续至少 800ms，触摸时不切换。
                                         s_landscape, now_ms, &next))   //这里虽然接收了 next，但后面直接调用“翻转方向”。这是因为当前只有横、竖两种状态，而算法返回真 时 目标方向与当前不同。
                    app_ui_rotate(NULL);
                    /*传给算法的内容包括 ：加速度 X、Y、Z。
                    数据是否有效。
                    当前是否触摸。
                    当前横竖屏。
                    当前时间。
                    输出目标方向的地址。 */
            }
            app_ui_links_refresh();     //刷新网络页面状态
            //音频状态：
            if (s_audio_label && app_audio_read(&audio))
            {       //读取音频快照成功后，把状态和具体错误分别显示。
                app_ui_audio_status(&audio);
                    /*内容	            来源                        //为什么除以 31994 
                    状态文字	    状态枚举对应的字符串            //本工程音频是：15997样本/秒 × 每样本2字节 × 单声道 = 31994字节/秒
                    秒数	        音频字节数换算                  //这里整数除法得到整秒。
                    错误编号	    音频错误码                      //clip_per_mille >= 10 表示达到千分之十，也就是 1% 的阈值。
                    电平	        音频电平
                    CLIP 提示	    削波千分比达到阈值
                    文件路径	    当前音频路径*/      
            }
            app_runtime_storage_read(&storage);
            state = storage.state == APP_STORAGE_READY      ? "SD ready"
                    : storage.state == APP_STORAGE_ABSENT   ? "No SD card"
                    : storage.state == APP_STORAGE_MOUNTING ? "Reading SD..."
                                                            : "SD unavailable";
            /*  已就绪 → SD ready
                没有卡 → No SD card
                挂载中 → Reading SD...
                其他   → SD unavailable  */
            if (app_sensors_read(&sensors) && sensors.battery_valid)    //电池状态   如果读取成功且电池数据有效：
                ui_label_changed(s_status_label, "%s | %u%% %s", state,
                                      (unsigned)(sensors.state_of_charge_q8 / 256U),    //把 Q8 定点格式的电量转换成整数百分比。
                                      sensors.charge_fault_hint       ? "Check charger STAT"
                                      : sensors.battery_full_estimate ? "Near full"
                                      : sensors.charging
                                          ? "Charging"
                                          : (sensors.external_power ? "USB" : "Battery"));
                    //提示按优先级选择：
                    /*充电异常提示
                    → 接近满电估计
                    → 正在充电
                    → 外部供电USB
                    → 电池供电 */
            else    //如果没有有效电池数据：显示 Battery --
                ui_label_changed(s_status_label, "%s | Battery --", state);
            {   //日历时间或运行时长
                app_datetime_t time;
                if (s_clock_label && app_clock_read(&time))
                    ui_label_changed(s_clock_label, "%04u-%02u-%02u  %02u:%02u:%02u",
                                          (unsigned)time.year, (unsigned)time.month,
                                          (unsigned)time.day, (unsigned)time.hour,
                                          (unsigned)time.minute, (unsigned)time.second);
                else if (s_clock_label)
                    ui_label_changed(s_clock_label, "Uptime %lu:%02lu",
                                          (unsigned long)(now_ms / 60000U),
                                          (unsigned long)((now_ms / 1000U) % 60U));
            }
        }
        //让 LVGL 工作，然后让出 CPU
        if (!(record_quiet & 8U)) (void)lv_timer_handler();       //诊断11只暂停LVGL定时/绘图，触摸I2C及业务更新照常；自动停止后恢复。 它让 LVGL 处理到期的工作，包括输入处理、事件、动画和需要的界面刷新。前面“改标签文字”“改滑块值”只是修改对象状态。LVGL 还需要在处理过程中把这些变化组织成绘制和刷新请求。
        app_runtime_progress(APP_TASK_UI);      //报告 UI 任务有进展。  仍然不是 UI 自己直接喂看门狗。
        /* 手指/惯性滚动期间缩短额外空等，仍每轮阻塞1tick让存储及后台任务运行。 */
        osDelay(s_touch.pressed || app_remote_active() || (s_body && lv_obj_is_scrolling(s_body)) ? 1U : 5U);
    }
}

#include "app_ui_remote.inc"
