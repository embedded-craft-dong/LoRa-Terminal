/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Shared/update_format.c
 * ZH: 升级包字段与签名验证。板号、版本、地址、长度、向量、哈希和签名都要检查。
 * EN: Update package fields and signature validation.
 * 上下文 / Context: Bootloader和应用共用的数据/算法，不能依赖UI对象。 / Bootloader/application shared data and algorithms must not depend on UI objects.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "update_format.h" /* 共享升级文件格式与大小/地址限制，Bootloader和应用一致使用。 */
#ifndef UPDATE_PUBLIC_KEY_HEADER /* 允许构建系统指定另一个公钥头，例如测试公钥；若未指定才走默认。 */
#define UPDATE_PUBLIC_KEY_HEADER "update_public_key.h" /* 默认引用工程公开验证密钥头；公钥可公开，不能与私钥种子混淆。 */
#endif /* 结束公钥头默认选择条件。 */
#include UPDATE_PUBLIC_KEY_HEADER /* 预处理器展开宏为头文件路径后包含，取得update_public_key数组。 */
#include "monocypher-ed25519.h" /* 引入第三方Ed25519及SHA512接口，第三方内部实现不属于用户代码精读范围。 */
#include <string.h> /* 使用memcmp比较升级魔数。 */

#if defined(UPDATE_BOOT_PROGRESS) && UPDATE_BOOT_PROGRESS
/* 仅引导构建提供回调；应用仍由监督任务负责看门狗。 */
extern void Update_BootProgress(uint32_t base, uint32_t done, uint32_t total);
#endif

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级包字段与签名验证：读取（Update_Read32）。
 * EN: Update package fields and signature validation: read (Update_Read32).
 * 参数 / Parameters: const uint8_t *p
 * 返回类型 / Return type: uint32_t
 */
uint32_t Update_Read32(const uint8_t *p) /* 从任意字节地址读取小端32位数，调用者必须保证至少4字节。 */
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); /* 每字节先转无符号32位，再按0/8/16/24位拼接，避免对齐访问和有符号移位问题。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级包字段与签名验证：校验有效性（Update_HeaderValid）。
 * EN: Update package fields and signature validation: validate (Update_HeaderValid).
 * 参数 / Parameters: const uint8_t *h
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: memcmp, Update_Read32, crypto_ed25519_check
 */
int Update_HeaderValid(const uint8_t *h) /* 验证升级头的格式、目标板、大小、地址和签名；输入必须实际有256字节。 */
{
    unsigned i; /* i用于遍历头后部保留区。 */
    if (!h || memcmp(h, "LTOYUPD1", 8) || Update_Read32(h + 8) != UPDATE_FORMAT || /* 拒绝NULL、8字节魔数不符或格式版本不符；短路防NULL先被memcmp使用。 */
        Update_Read32(h + 12) != UPDATE_BOARD_ID || !Update_Read32(h + 16) || /* 板型号ID必须匹配且固件版本不能为0；这里没有与已安装版本比较，所以不是完整防降级策略。 */
        Update_Read32(h + 20) < 8 || Update_Read32(h + 20) > UPDATE_MAX_IMAGE || /* 镜像至少8字节以容纳初始SP/PC，且不超过分区上限，避免后面校验越过允许范围。 */
        (Update_Read32(h + 24) != UPDATE_APP_BASE && Update_Read32(h + 24) != UPDATE_APP_B_BASE) || /* 链接基址只能为A或B预设地址，不接受任意Flash位置。 */
        Update_Read32(h + 28) != 0) /* 偏移28标志字段必须0，未知扩展不能默默接受。 */
        return 0; /* 基本头条件任一不符合即无效，后面不会验签。 */
    for (i = 160; i < UPDATE_HEADER_SIZE; i++) /* 遍历160～255保留字节；前0～95为签名消息，96～159为签名。 */
        if (h[i]) /* 保留区任一非零表示不符合当前格式。 */
            return 0; /* 拒绝未定义扩展/损坏保留区。 */
    return crypto_ed25519_check(h + 96, update_public_key, h, 96) == 0; /* 使用公钥验证偏移96处64字节签名，签名覆盖头前96字节；库返回0才成功。镜像摘要在签名覆盖区，但此处尚未对实际镜像计算摘要。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级包字段与签名验证：校验有效性（Update_VectorsValid）。
 * EN: Update package fields and signature validation: validate (Update_VectorsValid).
 * 参数 / Parameters: const uint8_t *image, uint32_t size
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: Update_VectorsAt
 */
int Update_VectorsValid(const uint8_t *image, uint32_t size) /* 旧兼容入口只验证A槽向量，不适用于任意B槽镜像。 */
{
    return Update_VectorsAt(image, size, UPDATE_APP_BASE); /* 明确传A基址转交通用向量检查，复用规则。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级包字段与签名验证：更新（Update_VectorsAt）。
 * EN: Update package fields and signature validation: update (Update_VectorsAt).
 * 参数 / Parameters: const uint8_t *image, uint32_t size, uint32_t base
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: Update_Read32
 */
int Update_VectorsAt(const uint8_t *image, uint32_t size, uint32_t base) /* 按传入槽基址验证向量表前两项以及镜像范围。 */
{
    uint32_t sp, pc; /* sp是初始主栈指针，pc是复位处理函数地址。 */
    if (!image || size < 8U || size > UPDATE_MAX_IMAGE) /* 空镜像、少于两个向量字或超过最大镜像长度都拒绝。 */
        return 0; /* 输入范围不合格不继续读取。 */
    sp = Update_Read32(image); /* 读取首字初始SP，不是读取当前CPU正在用的SP。 */
    pc = Update_Read32(image + 4); /* 第二字是Reset_Handler地址，最低位含Thumb状态位。 */
    /* 栈顶允许等于 SRAM 末尾；应用栈不放 CCM。 */
    return size >= 8 && !(sp & 7U) && sp > 0x20000000UL && sp <= 0x20030000UL && (pc & 1U) && /* 要求SP 8字节对齐且落在指定普通SRAM上界范围内、PC最低位为1；SP允许等于RAM末端，因为栈向低地址增长。此规则不允许CCM初始栈。 */
           (base == UPDATE_APP_BASE || base == UPDATE_APP_B_BASE) && (pc & ~1U) >= base && /* base只能A/B之一；去掉PC状态位后地址不得低于镜像起点。 */
           (pc & ~1U) < base + size; /* 复位入口必须严格小于镜像末端base+size，防跳到镜像外；不保证入口内容语义正确或所有向量均有效。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级包字段与签名验证：校验有效性（Update_ImageValid）。
 * EN: Update package fields and signature validation: validate (Update_ImageValid).
 * 参数 / Parameters: const uint8_t *h, const uint8_t *image
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: Update_HeaderValid, Update_VectorsAt, Update_Read32, crypto_sha512, crypto_verify64
 */
int Update_ImageValid(const uint8_t *h, const uint8_t *image) /* 把头真实性、向量合理性和实际镜像摘要绑定起来验证。 */
{
    uint8_t digest[64]; /* 在栈上分配64字节摘要缓冲，对应SHA512输出长度。 */
    if (!Update_HeaderValid(h) || /* 先验头，失败就短路，不使用头里不可信长度去遍历镜像。 */
        !Update_VectorsAt(image, Update_Read32(h + 20), Update_Read32(h + 24))) /* 按已验头给出的长度和基址检查实际镜像向量。 */
        return 0; /* 头或向量失败即返回0。 */
#if defined(UPDATE_BOOT_PROGRESS) && UPDATE_BOOT_PROGRESS
    {
        crypto_sha512_ctx hash;
        uint32_t offset = 0U, size = Update_Read32(h + 20);
        crypto_sha512_init(&hash);
        while (offset < size)
        {
            uint32_t n = size - offset;
            if (n > 4096U) n = 4096U;
            crypto_sha512_update(&hash, image + offset, n);
            offset += n;
            Update_BootProgress(Update_Read32(h + 24), offset, size); /* 每完成真实的4KiB校验工作才喂狗；卡住时不再喂。 */
        }
        crypto_sha512_final(&hash, digest);
    }
#else
    crypto_sha512(digest, image, Update_Read32(h + 20)); /* 应用运行期由任务健康监督喂狗，不另加后台喂狗。 */
#endif
    return crypto_verify64(digest, h + 32) == 0; /* 将算出的64字节摘要与签名保护的头偏移32处摘要比较，库返回0代表相同；验签与摘要均通过才接受。 */
}
