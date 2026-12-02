/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_storage_port.h
 * ZH: SD文件请求邮箱与卷状态。请求按值复制；generation区分不同挂载周期；磁盘操作不占用邮箱锁。
 * EN: SD request mailboxes and volume state.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_STORAGE_PORT_H
#define APP_STORAGE_PORT_H
#include <stdint.h>
#include "app_storage.h"
/* 只能由 storage 任务调用。挂载/卸载使所有通道的文件句柄失效。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: SD文件请求邮箱与卷状态中的辅助函数 app_storage_port_mount；具体数据流见下面的调用和返回分支。
 * EN: Helper app_storage_port_mount in SD request mailboxes and volume state; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint32_t app_storage_port_mount(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: SD文件请求邮箱与卷状态中的辅助函数 app_storage_port_unmount；具体数据流见下面的调用和返回分支。
 * EN: Helper app_storage_port_unmount in SD request mailboxes and volume state; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_storage_port_unmount(void);
/* Storage task only: sync and close every owned handle, then unmount for USB. */
uint32_t app_storage_port_share(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: SD文件请求邮箱与卷状态中的辅助函数 app_storage_port_execute；具体数据流见下面的调用和返回分支。
 * EN: Helper app_storage_port_execute in SD request mailboxes and volume state; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_storage_port_execute(app_storage_client_t client, const app_file_request_t *request,
                              app_file_reply_t *reply);
#endif
