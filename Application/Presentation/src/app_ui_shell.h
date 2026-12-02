/* UI-owner navigation boundary. Pages request navigation; the shell owns switching and cleanup. */
#ifndef APP_UI_SHELL_H
#define APP_UI_SHELL_H
#include "lvgl.h"
#include "app_ui_palette.h"
lv_obj_t *app_ui_content_parent(void); /* 当前应用内容容器；不拥有外设或后台服务。 / Current content
                                          parent, with no service ownership. */
void app_ui_request_back(void); /* 返回请求保留编辑拦截，并在UI任务中完成页面切换。 / Preserve
                                   editor guards and switch in the UI owner. */
void app_ui_request_home(void); /* 回到应用首页；释放当前页面前先完成所属资源收尾。 / Close the
                                   current page before rebuilding the launcher. */
#endif
