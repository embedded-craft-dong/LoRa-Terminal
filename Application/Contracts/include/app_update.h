/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_update.h
 * ZH: 升级检查、安装及平台边界。下载、验证、安装是不同步骤；只写非活动槽，签名不等于加密。
 * EN: Update validation, installation and platform boundary.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_UPDATE_H
#define APP_UPDATE_H
#include <stdbool.h>
#include <stdint.h>
typedef enum
{
    APP_UPDATE_IDLE,
    APP_UPDATE_CHECKING,
    APP_UPDATE_READY,
    APP_UPDATE_INSTALLING,
    APP_UPDATE_INSTALLED,
    APP_UPDATE_ERROR,
    APP_UPDATE_DOWNLOADING,
    APP_UPDATE_DOWNLOADED
} app_update_state_t;
typedef enum
{
    APP_UPDATE_OK,
    APP_UPDATE_MEDIA,
    APP_UPDATE_PACKAGE,
    APP_UPDATE_CHANGED,
    APP_UPDATE_POWER,
    APP_UPDATE_TARGET,
    APP_UPDATE_FLASH,
    APP_UPDATE_CANCELLED
} app_update_error_t;
typedef struct
{
    app_update_state_t state;
    app_update_error_t error;
    uint32_t processed, total, version;
    bool busy;
    uint32_t current_version; /* 实际运行版本，不能用待安装包的版本代替。 */
    int8_t current_slot; /* -1为直烧开发镜像，0/1为A/B。 */
    bool confirmed; /* 当前槽已通过启动健康确认，才允许覆盖备用槽。 */
} app_update_snapshot_t;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：启动/初始化（app_update_start）。
 * EN: Update validation, installation and platform boundary: start/initialize (app_update_start).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_update_start(void);
/* Fixed root path update.ltu. The package must target the inactive linked slot. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：检查（app_update_check）。
 * EN: Update validation, installation and platform boundary: check (app_update_check).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_update_check(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：更新（app_update_install）。
 * EN: Update validation, installation and platform boundary: update (app_update_install).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_update_install(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：请求取消（app_update_cancel）。
 * EN: Update validation, installation and platform boundary: request cancellation (app_update_cancel).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_update_cancel(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：判断忙状态（app_update_busy）。
 * EN: Update validation, installation and platform boundary: check busy state (app_update_busy).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_update_busy(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：读取（app_update_read）。
 * EN: Update validation, installation and platform boundary: read (app_update_read).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_update_read(app_update_snapshot_t *snapshot);
/* Common bounded receive sink for Wi-Fi and LoRa. Acknowledgment of a transport
 * block must wait until ready returns true again (write completed). */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：接收（app_update_receive_begin）。
 * EN: Update validation, installation and platform boundary: receive (app_update_receive_begin).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_update_receive_begin(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：接收（app_update_receive_ready）。
 * EN: Update validation, installation and platform boundary: receive (app_update_receive_ready).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_update_receive_ready(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：写入（app_update_receive_write）。
 * EN: Update validation, installation and platform boundary: write (app_update_receive_write).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_update_receive_write(const uint8_t *data, unsigned n);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：接收（app_update_receive_end）。
 * EN: Update validation, installation and platform boundary: receive (app_update_receive_end).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_update_receive_end(void);
#endif
