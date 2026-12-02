/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/app_preferences.h
 * ZH: 设置记录编码和校验。按字节规定格式，兼容旧记录；不直接持久化编译器相关的任意结构。
 * EN: Preference record encoding and validation.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_PREFERENCES_H /* 检查设置头是否首次包含，避免重复定义城市/设置结构。 */
#define APP_PREFERENCES_H /* 标记本头已包含。 */
#include <stdbool.h> /* 接口返回bool，需要stdbool定义。 */
#include <stdint.h> /* 存储格式使用明确8/32位宽，依赖stdint。 */
#define APP_PREFERENCES_BYTES 512U /* 每份新版设置记录固定512字节，包括头、城市槽、保留区和末尾CRC；不是sizeof设置结构。 */
#define APP_CITY_COUNT 8U /* 最多保存8个城市，改它会影响结构和序列化容量，不能只改界面数字。 */
typedef struct /* 开始定义城市数据类型。 */
{
    char name[32]; /* UTF-8城市名称占32字节，必须留结束零；32字节不等于32个汉字。 */
    int32_t latitude_e4, longitude_e4; /* 纬度和经度分别乘10000存int32，支持负数，不依赖浮点存储格式。 */
} app_city_t; /* 城市结构类型命名app_city_t，可在设置中组成数组。 */
typedef struct /* 开始定义运行时偏好设置，不直接把结构原样写盘。 */
{
    uint8_t brightness, volume, landscape, city_count, selected_city, idle_mode, auto_rotate; /* 七个单字节：亮度百分比、音量百分比、横屏0/1、城市数量、当前索引、空闲模式1/2、自动旋转0/1；同一行声明七个变量，不是一个打包比特域。 */
    app_city_t cities[APP_CITY_COUNT]; /* 在结构内拥有8个城市对象，整结构赋值会连同名称一起复制，不只是复制指针。 */
} app_preferences_t; /* 命名app_preferences_t供服务和UI交换设置快照。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 设置记录编码和校验中的辅助函数 app_preferences_defaults；具体数据流见下面的调用和返回分支。
 * EN: Helper app_preferences_defaults in Preference record encoding and validation; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_preferences_defaults(app_preferences_t *value); /* 把默认值写到value指向的对象；调用方必须提供非空可写地址。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 设置记录编码和校验：校验有效性（app_preferences_valid）。
 * EN: Preference record encoding and validation: validate (app_preferences_valid).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_preferences_valid(const app_preferences_t *value); /* 只验证value字段范围和名称约束，不修改；true不代表文件已经保存。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 设置记录编码和校验：编码（app_preferences_encode）。
 * EN: Preference record encoding and validation: encode (app_preferences_encode).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_preferences_encode(const app_preferences_t *value, uint32_t sequence, /* 将设置和递增序号编码到固定磁盘格式，成功/失败用bool表示。 */
                            uint8_t bytes[APP_PREFERENCES_BYTES]); /* 输出缓冲至少512字节，数组形参不会自动验证调用者容量。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 设置记录编码和校验：解码（app_preferences_decode）。
 * EN: Preference record encoding and validation: decode (app_preferences_decode).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_preferences_decode(const uint8_t bytes[APP_PREFERENCES_BYTES], app_preferences_t *value, /* 从字节记录解析设置，失败时保持输出不提交。 */
                            uint32_t *sequence); /* 通过指针输出记录序号，供选择新旧副本；不是输入待比较序号。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 设置记录编码和校验中的辅助函数 app_preferences_newer；具体数据流见下面的调用和返回分支。
 * EN: Helper app_preferences_newer in Preference record encoding and validation; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_preferences_newer(uint32_t first, uint32_t second); /* 以模2^32半范围规则判断first是否比second更新，允许回绕但不支持跨半圈比较。 */
#endif /* 结束设置头保护。 */
