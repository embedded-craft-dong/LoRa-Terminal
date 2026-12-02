/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_update_internal.h
 * ZH: 升级检查、安装及平台边界。下载、验证、安装是不同步骤；只写非活动槽，签名不等于加密。
 * EN: Update validation, installation and platform boundary.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_UPDATE_INTERNAL_H
#define APP_UPDATE_INTERNAL_H
#include "app_runtime.h"
/* Called only from storage task, after mount/removal handling. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：推进一个状态机步骤（app_update_step）。
 * EN: Update validation, installation and platform boundary: advance one state-machine step (app_update_step).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_update_step(const app_storage_snapshot_t *storage, bool active);
#endif
