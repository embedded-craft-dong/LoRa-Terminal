/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_update_port.h
 * ZH: 升级检查、安装及平台边界。下载、验证、安装是不同步骤；只写非活动槽，签名不等于加密。
 * EN: Update validation, installation and platform boundary.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_UPDATE_PORT_H
#define APP_UPDATE_PORT_H
#include <stdbool.h>
#include <stdint.h>
/* Flash calls belong exclusively to the storage worker. They must reject the
 * running bank and never alter option bytes, even if a caller supplies bad data. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：更新（app_update_port_slot）。
 * EN: Update validation, installation and platform boundary: update (app_update_port_slot).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int app_update_port_slot(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：更新（app_update_port_confirmed）。
 * EN: Update validation, installation and platform boundary: update (app_update_port_confirmed).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_update_port_confirmed(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：更新（app_update_port_erase）。
 * EN: Update validation, installation and platform boundary: update (app_update_port_erase).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_update_port_erase(unsigned target, unsigned step);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：写入（app_update_port_write）。
 * EN: Update validation, installation and platform boundary: write (app_update_port_write).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_update_port_write(unsigned target, uint32_t offset, const uint8_t *data, uint32_t n);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：更新（app_update_port_verify）。
 * EN: Update validation, installation and platform boundary: update (app_update_port_verify).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_update_port_verify(unsigned target, const uint8_t *header);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：更新（app_update_port_commit）。
 * EN: Update validation, installation and platform boundary: update (app_update_port_commit).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_update_port_commit(unsigned target, const uint8_t *header);
#endif
