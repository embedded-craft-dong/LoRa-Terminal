/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Platform/STM32/src/app_boot_stm32.c
 * ZH: 应用启动槽与健康确认适配。确认当前镜像前先核对所在地址与元数据，不能盲目写启动记录。
 * EN: Application boot-slot and confirmation adapter.
 * 上下文 / Context: 此层连接HAL/寄存器；任务函数与中断回调上下文不同。 / This layer connects HAL/registers; task functions and ISR callbacks differ.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_platform.h" /* 实现平台镜像确认接口，健康监督不需要直接懂Flash记录格式。 */
#include "stm32f4xx_hal.h" /* 需要VTOR、HAL Flash编程和缓存控制。 */
#include "boot_ab.h" /* 复用A/B记录地址、确认偏移和魔数，避免应用与Bootloader定义不同。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 应用启动槽与健康确认适配中的辅助函数 app_platform_boot_confirm；具体数据流见下面的调用和返回分支。
 * EN: Helper app_platform_boot_confirm in Application boot-slot and confirmation adapter; see calls and return branches for its data flow.
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: HAL_FLASH_Unlock, HAL_FLASH_Program, HAL_FLASH_Lock, __HAL_FLASH_DATA_CACHE_DISABLE, __HAL_FLASH_DATA_CACHE_RESET, __HAL_FLASH_DATA_CACHE_ENABLE
 */
bool app_platform_boot_confirm(void) /* 健康运行后尝试确认本次槽，成功后Bootloader不再消耗其试运行次数。 */
{
    uint32_t base = SCB->VTOR; /* 当前向量表地址用来识别正在执行A槽还是B槽。 */
    const volatile uint32_t *record; /* record按32位字读取；const禁止通过此指针赋值，volatile要求每次真实读取，实际Flash写走HAL。 */
    HAL_StatusTypeDef status; /* 保存编程返回码，稍后与读回结果共同判断成功。 */
    if (base != UPDATE_APP_BASE && base != UPDATE_APP_B_BASE) /* 向量表不在两种应用地址说明不是已知A/B部署。 */
        return true; /* Direct ST-LINK development image has no trial record. */ /* 直接返回true兼容普通直烧场景；这里没有写确认字，不能把这个true解释成已完成A/B确认。 */
    record = (const volatile uint32_t *)(base == UPDATE_APP_BASE ? UPDATE_RECORD_BASE /* 若基址是A，选择A元数据；指针类型为uint32，所以后面字节偏移要除4。 */
                                                                 : UPDATE_RECORD_B_BASE); /* 否则选择已验证的B元数据。 */
    /* Only mark the exact running, committed trial selected by the bootloader.
     * Never erase here; confirmation changes one word from all ones to magic. */
    if (record[24U / 4U] != base || record[16U / 4U] != PRODUCT_VERSION || /* 记录的镜像基址和版本必须与当前编译运行版本一致，避免确认旧记录。 */
        record[AB_COMMIT_OFFSET / 4U] != UPDATE_COMMIT || /* 要求已提交安装，不能确认半写记录。 */
        record[AB_REJECTED_OFFSET / 4U] != 0xFFFFFFFFU) /* 要求没有被拒绝，已标坏镜像不得通过确认重新启用。 */
        return false; /* 任一元数据条件失败就拒绝。 */
    if (record[AB_CONFIRMED_OFFSET / 4U] == AB_CONFIRM_MAGIC) /* 若确认字已正确，不重复烧Flash。 */
        return true; /* 返回成功，幂等确认。 */
    if (record[AB_CONFIRMED_OFFSET / 4U] != 0xFFFFFFFFU) /* 尚未确认的字必须是擦除态FFFFFFFF，不能在已写杂值上盲目覆盖。 */
        return false; /* 非擦除且非确认魔数视为异常，返回false。 */
    if (HAL_FLASH_Unlock() != HAL_OK) /* 解锁Flash并检查是否成功，不解锁不能可靠编程。 */
        return false; /* 解锁失败不继续写。 */
    status = HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, (uint32_t)record + AB_CONFIRMED_OFFSET, /* 在记录首地址加确认字节偏移处写一个32位字，注意先将指针转地址再相加，不按uint32指针步长重复乘4。 */
                               AB_CONFIRM_MAGIC); /* 写入固定CONF魔数，标记已通过应用健康观察。 */
    (void)HAL_FLASH_Lock(); /* 尝试重新锁Flash，返回值当前被显式忽略；不能声称已验证锁定成功。这里是运行时Flash写锁，不是RDP芯片读保护。 */
    __HAL_FLASH_DATA_CACHE_DISABLE(); /* 停用Flash数据缓存，为清旧读视图做准备。 */
    __HAL_FLASH_DATA_CACHE_RESET(); /* 清空数据缓存，避免随后读到烧写前的FFFFFFFF。 */
    __HAL_FLASH_DATA_CACHE_ENABLE(); /* 重新使能数据缓存。 */
    return status == HAL_OK && record[AB_CONFIRMED_OFFSET / 4U] == AB_CONFIRM_MAGIC; /* 只有HAL编程成功且实际读回CONF才返回true；仅写函数报成功不够。 */
}
