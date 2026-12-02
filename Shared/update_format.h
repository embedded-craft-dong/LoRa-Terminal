/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Shared/update_format.h
 * ZH: 升级包字段与签名验证。板号、版本、地址、长度、向量、哈希和签名都要检查。
 * EN: Update package fields and signature validation.
 * 上下文 / Context: Bootloader和应用共用的数据/算法，不能依赖UI对象。 / Bootloader/application shared data and algorithms must not depend on UI objects.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef UPDATE_FORMAT_H /* 防升级格式头重复包含。 */
#define UPDATE_FORMAT_H /* 设置保护宏。 */
#include <stddef.h> /* 引入size_t/NULL等标准声明；当前公开接口主要用stdint类型。 */
#include <stdint.h> /* 协议字段全部固定宽度，避免unsigned long随平台变化。 */

/* F427 2MiB，双 bank。包头按字节解析，不依赖编译器结构体填充。 */
#define UPDATE_APP_BASE 0x08020000UL /* A应用从08020000执行，链接脚本和向量表必须配套。 */
#define UPDATE_APP_B_BASE 0x08120000UL /* B应用从08120000执行，不能直接拿A镜像不重链接就跑B。 */
#define UPDATE_RECORD_BASE 0x08010000UL /* A元数据在08010000，位于应用前的独立区域。 */
#define UPDATE_RECORD_B_BASE 0x08110000UL /* B元数据在08110000。 */
#define UPDATE_STAGE_BASE 0x08100000UL /* 保留的STAGE地址常量；仅看到定义不能断言当前安装路径真的用它暂存，需看引用。 */
#define UPDATE_READY_BASE 0x081E0000UL /* 保留的READY地址常量；它在布局尾部，是否使用需追调用，不能当额外可随便分配空间。 */
#define UPDATE_HEADER_SIZE 256U /* 升级头固定256字节，兼容Bootloader读取约定。 */
#define UPDATE_MAX_IMAGE (0xE0000UL - UPDATE_HEADER_SIZE) /* 单镜像上限0xE0000减256；所有链接、打包和擦写逻辑必须共同遵守，不能只放大此宏。 */
#define UPDATE_BOARD_ID 0x427D0001UL /* 目标板识别号用于拒绝其他产品固件，不是芯片唯一序列号。 */
#define UPDATE_COMMIT 0x594F544CUL /* 提交魔数是固定32位值，安装最后写它表明目标槽完成。 */
#define UPDATE_FORMAT 1U /* 文件格式版本1，与产品固件版本不同。 */
#ifndef PRODUCT_VERSION /* 独立发布构建可指定版本；包头必须与该编译值一致。 */
#define PRODUCT_VERSION 14U /* 当前默认产品版本14，用于镜像确认匹配，发布新版本须与打包头一致。 */
#endif

/* 0 magic[8]; 8 format; 12 board; 16 version; 20 length; 24 load; 28 reserved;
 * 32 SHA512[64]; 96 Ed25519[64] (签名前96字节); 160..255 保留为0。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级包字段与签名验证：读取（Update_Read32）。
 * EN: Update package fields and signature validation: read (Update_Read32).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint32_t Update_Read32(const uint8_t *p); /* 4字节小端读辅助，要求指针有效且足够长。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级包字段与签名验证：校验有效性（Update_HeaderValid）。
 * EN: Update package fields and signature validation: validate (Update_HeaderValid).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int Update_HeaderValid(const uint8_t header[UPDATE_HEADER_SIZE]); /* 验证256字节头；数组形参不会检查真实输入长度，返回int真/假。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级包字段与签名验证：校验有效性（Update_ImageValid）。
 * EN: Update package fields and signature validation: validate (Update_ImageValid).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int Update_ImageValid(const uint8_t header[UPDATE_HEADER_SIZE], const uint8_t *image); /* 头验签后对实际image计算摘要，并校验初始向量；调用方保证缓冲/映射区域足够。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级包字段与签名验证：校验有效性（Update_VectorsValid）。
 * EN: Update package fields and signature validation: validate (Update_VectorsValid).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int Update_VectorsValid(const uint8_t *image, uint32_t size); /* 旧接口只按A地址验证向量。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级包字段与签名验证：更新（Update_VectorsAt）。
 * EN: Update package fields and signature validation: update (Update_VectorsAt).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int Update_VectorsAt(const uint8_t *image, uint32_t size, uint32_t base); /* 通用接口按base检查A或B槽向量表合理性，不执行镜像。 */
#endif /* 结束格式头保护。 */
