/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Shared/boot_ab.h
 * ZH: A/B启动选择与断电安全安装。新镜像验证后最后写提交字；有限试运行次数防止坏镜像永久循环。
 * EN: A/B selection and power-loss-aware installation.
 * 上下文 / Context: Bootloader和应用共用的数据/算法，不能依赖UI对象。 / Bootloader/application shared data and algorithms must not depend on UI objects.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef BOOT_AB_H /* 防止同一编译单元反复定义BootAB结构和宏。 */
#define BOOT_AB_H /* 首次进入后定义保护标记。 */
#include "update_format.h" /* 共享升级头格式、Flash地址常量和验证接口，避免Bootloader与应用各自定义不一致布局。 */
/* 每个槽的独立元数据扇区。只通过1->0写位改变状态；提交总是最后写。
 * 新包写入非运行槽。运行槽及其元数据在确认前保持不变，不需要交换bank映射。 */
#define AB_COMMIT_OFFSET 256U /* 提交字位于记录头后偏移256，不包含在原256字节头里。 */
#define AB_ATTEMPTS_OFFSET 260U /* 尝试次数位图在260，即下一个32位字。 */
#define AB_CONFIRMED_OFFSET 264U /* 确认标记在264，由健康运行后的应用设置。 */
#define AB_REJECTED_OFFSET 268U /* 拒绝标记在268，使坏镜像可以被持久排除。 */
#define AB_CONFIRM_MAGIC 0x434F4E46UL /* CONF的固定数值作为已确认标记，防把任意非零误判为确认。 */
#define AB_REJECT_MAGIC 0x52454A43UL /* REJC的固定数值用于拒绝记录；有效性检查要求此处仍全1。 */
#define AB_MAX_ATTEMPTS 3U /* 设计期望最多三次试运行；当前boot_ab.c实际用FE/FC/F8三种转换硬编码，改此宏本身不会改变该算法。 */
typedef struct /* 定义A/B操作所需的最小接口对象，不包含HAL句柄。 */
{
    const uint8_t *record[2]; /* 两个只读记录视图，索引0对应A、1对应B；const只限制此指针写入，不证明Flash永不变化。 */
    const uint8_t *image[2]; /* 两个镜像内容的只读映射视图。 */
    int (*word)(uint32_t address, uint32_t value); /* 平台提供单个32位Flash写回调，返回非0成功；算法不直接操作寄存器。 */
    void (*refresh)(void); /* 平台提供写后刷新读取视图回调，用于后续读回校验。 */
} BootAB; /* 结束接口类型声明，BootAB变量本身不自动初始化这些指针。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: A/B启动选择与断电安全安装中的辅助函数 BootAB_Base；具体数据流见下面的调用和返回分支。
 * EN: Helper BootAB_Base in A/B selection and power-loss-aware installation; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint32_t BootAB_Base(unsigned slot); /* 返回槽镜像基地址；调用前需验证槽号仅0/1。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: A/B启动选择与断电安全安装中的辅助函数 BootAB_Record；具体数据流见下面的调用和返回分支。
 * EN: Helper BootAB_Record in A/B selection and power-loss-aware installation; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
uint32_t BootAB_Record(unsigned slot); /* 返回槽元数据基地址，与镜像地址分开。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: A/B启动选择与断电安全安装：校验有效性（BootAB_Valid）。
 * EN: A/B selection and power-loss-aware installation: validate (BootAB_Valid).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int BootAB_Valid(const BootAB *storage, unsigned slot); /* 验证指定槽的记录/镜像是否可启动，返回int真/假。 */
/* 返回0/1槽，-1表示无可启动镜像。试启动次数在分支前持久化，掉电也算一次。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 选择校验有效的较新镜像；未确认镜像消耗有限尝试次数，失败回退已确认槽。
 * EN: Select the newer valid image; consume bounded trial attempts and fall back to a confirmed slot.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int BootAB_Select(const BootAB *storage); /* 选择槽0或1，失败−1；可能写入试运行计数，所以调用有持久化副作用。 */
typedef struct /* 安装器的接口对象，在读启动接口之外增加批量擦写与输入源读取。 */
{
    BootAB flash; /* 嵌入完整BootAB，而非保存指向临时BootAB的指针。 */
    int (*erase)(uint32_t first, uint32_t count); /* erase以扇区起号和数量为单位，不是字节地址和字节长度。 */
    int (*write)(uint32_t address, const uint8_t *data, uint32_t length); /* write以目标地址、源字节指针和字节数写数据，返回非0成功。 */
    int (*read)(uint8_t *data, uint32_t length); /* read只接缓冲和长度，流的当前位置/来源由回调实现维护。 */
    void (*progress)(void); /* 进度回调不带参数，供更新健康进度等；回调需有界返回。 */
} BootABWriter; /* 定义完成安装接口类型。 */
/* read从已验证包头之后开始；scratch至少1024字节。只写target非运行槽。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 擦写非活动槽、验证镜像和记录，最后写提交字，让未完成写入保持不可启动。
 * EN: Erase/program the inactive slot, verify image/metadata and write the commit marker last.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int BootAB_Install(const BootABWriter *writer, unsigned active, unsigned target, /* active标当前运行槽，target必须是另一槽，保护正在执行的程序。 */
                   const uint8_t *header, uint8_t *scratch); /* header提供升级头，scratch提供分块缓冲，调用者负责生命周期和容量。 */
#endif /* 结束头文件保护范围。 */
