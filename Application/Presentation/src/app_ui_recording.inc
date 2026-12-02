/* 本文件只在UI任务上下文使用。采集前绘制一次静态提示，采集中不执行LVGL绘图。
 * 每16ms检查触摸INT，无触点时不读I2C；松开启动手势后，再次触摸即停止并保存。 */
static lv_obj_t *s_record_quiet_overlay;
static bool s_record_quiet_armed;
static void ui_record_quiet_set(bool enabled)
{
    if (!enabled) {
        if (s_record_quiet_overlay) {
            lv_obj_del(s_record_quiet_overlay); s_record_quiet_overlay=NULL;
            s_record_quiet_armed=false; s_touch_wait_release=true;
            s_touch.pressed=false; s_touch.count=0; /* 本轮可能还没到16ms采样点，立即清掉缓存按下态，不能让LVGL读到停止手势。 */
            lv_indev_reset(NULL,NULL); /* 吞掉停止手势，避免恢复页面时误按开始录音。 */
            lv_obj_invalidate(lv_scr_act()); /* 下一次正常UI轮询恢复完整页面和保存后的时长。 */
        }
        return;
    }
    if (s_record_quiet_overlay) return;
    s_record_quiet_overlay=lv_obj_create(lv_layer_top());
    if (!s_record_quiet_overlay) { app_audio_stop(); return; }
    lv_obj_remove_style_all(s_record_quiet_overlay);
    lv_obj_set_size(s_record_quiet_overlay,LV_PCT(100),LV_PCT(100));
    lv_obj_set_style_bg_color(s_record_quiet_overlay,lv_color_hex(0x101B22),0);
    lv_obj_set_style_bg_opa(s_record_quiet_overlay,LV_OPA_COVER,0);
    lv_obj_set_style_text_font(s_record_quiet_overlay,app_font_ui(),0);
    lv_obj_set_style_text_color(s_record_quiet_overlay,lv_color_hex(0xE9F1EE),0);
    lv_obj_clear_flag(s_record_quiet_overlay,LV_OBJ_FLAG_SCROLLABLE);
    {
        lv_obj_t *title=lv_label_create(s_record_quiet_overlay);
        lv_obj_t *hint=lv_label_create(s_record_quiet_overlay);
        lv_obj_t *stop=lv_obj_create(s_record_quiet_overlay);
        lv_obj_t *label;
        lv_label_set_text(title,LV_SYMBOL_AUDIO "  正在录音");
        lv_obj_align(title,LV_ALIGN_CENTER,0,-65);
        lv_label_set_text(hint,"请先松手，再开始说话");
        lv_obj_align(hint,LV_ALIGN_CENTER,0,-22);
        lv_obj_set_size(stop,196,54); lv_obj_align(stop,LV_ALIGN_CENTER,0,42);
        lv_obj_set_style_bg_color(stop,lv_color_hex(0x265D53),0);
        lv_obj_set_style_border_width(stop,0,0); lv_obj_set_style_radius(stop,18,0);
        lv_obj_clear_flag(stop,LV_OBJ_FLAG_SCROLLABLE);
        label=lv_label_create(stop); lv_label_set_text(label,"轻触停止并保存"); lv_obj_center(label);
        label=lv_label_create(s_record_quiet_overlay);
        lv_label_set_text(label,"录音结束后显示时长"); lv_obj_align(label,LV_ALIGN_BOTTOM_MID,0,-24);
    }
    s_record_quiet_armed=false;
    lv_indev_reset(NULL,NULL);
    lv_refr_now(NULL); app_display_wait(); /* 必须等最后一片LCD DMA结束，才给音频任务确认。 */
}
static void ui_record_quiet_touch(void)
{
    if (!s_record_quiet_overlay || !s_touch_valid || s_touch_wait_release) return;
    if (!s_touch.pressed) s_record_quiet_armed=true;
    else if (s_record_quiet_armed) {
        s_record_quiet_armed=false; app_power_activity(); app_audio_stop();
    }
}
