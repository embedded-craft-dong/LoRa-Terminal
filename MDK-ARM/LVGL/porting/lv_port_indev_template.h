/* KPS_USER_ACTION / 用户接入 (LVGL):
 * Enable this upstream template; set resolution/rotation/controller offsets.
 * 启用模板开关，填写显示初始化、flush；无触摸不必注册 indev。
 * Signal flush_ready only AFTER DMA completes; keep pixel buffers alive.
 * DMA 完成后再通知刷新完成；真实毫秒 tick 和 timer_handler 都要接入。
 * See docs/POST-PORTING.en.md / docs/POST-PORTING.zh-CN.md (LVGL).
 */

/**
 * @file lv_port_indev_templ.h
 *
 */

/*Copy this file as "lv_port_indev.h" and set this value to "1" to enable content*/
#if 0

#ifndef LV_PORT_INDEV_TEMPL_H
#define LV_PORT_INDEV_TEMPL_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/
#include "lvgl/lvgl.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 * GLOBAL PROTOTYPES
 **********************/
void lv_port_indev_init(void);

/**********************
 *      MACROS
 **********************/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_PORT_INDEV_TEMPL_H*/

#endif /*Disable/Enable content*/
