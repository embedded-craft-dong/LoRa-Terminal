/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Platform/STM32/src/app_update_stm32.c
 * ZH: 升级检查、安装及平台边界。下载、验证、安装是不同步骤；只写非活动槽，签名不等于加密。
 * EN: Update validation, installation and platform boundary.
 * 上下文 / Context: 此层连接HAL/寄存器；任务函数与中断回调上下文不同。 / This layer connects HAL/registers; task functions and ISR callbacks differ.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_update_port.h"
#include "stm32f4xx_hal.h"
#include "boot_ab.h"
#include <string.h>
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：更新（app_update_port_slot）。
 * EN: Update validation, installation and platform boundary: update (app_update_port_slot).
 * 返回类型 / Return type: int
 */
int app_update_port_slot(void)
{
    if (SCB->VTOR == UPDATE_APP_BASE)
        return 0;
    if (SCB->VTOR == UPDATE_APP_B_BASE)
        return 1;
    return -1;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：更新（app_update_port_confirmed）。
 * EN: Update validation, installation and platform boundary: update (app_update_port_confirmed).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_update_port_slot, BootAB_Record
 */
bool app_update_port_confirmed(void)
{
    int slot = app_update_port_slot();
    const volatile uint32_t *r;
    if (slot < 0)
        return false;
    r = (const volatile uint32_t *)BootAB_Record((unsigned)slot);
    return r[AB_COMMIT_OFFSET / 4] == UPDATE_COMMIT &&
           r[AB_CONFIRMED_OFFSET / 4] == AB_CONFIRM_MAGIC &&
           r[AB_REJECTED_OFFSET / 4] == 0xFFFFFFFFU;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界中的辅助函数 inactive；具体数据流见下面的调用和返回分支。
 * EN: Helper inactive in Update validation, installation and platform boundary; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned target
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_update_port_slot
 */
static bool inactive(unsigned target)
{
    int slot = app_update_port_slot();
    return target < 2U && slot >= 0 && target != (unsigned)slot;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：刷新状态（refresh）。
 * EN: Update validation, installation and platform boundary: refresh state (refresh).
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: __HAL_FLASH_DATA_CACHE_DISABLE, __HAL_FLASH_INSTRUCTION_CACHE_DISABLE, __HAL_FLASH_DATA_CACHE_RESET, __HAL_FLASH_INSTRUCTION_CACHE_RESET, __HAL_FLASH_DATA_CACHE_ENABLE, __HAL_FLASH_INSTRUCTION_CACHE_ENABLE
 */
static void refresh(void)
{
    __HAL_FLASH_DATA_CACHE_DISABLE();
    __HAL_FLASH_INSTRUCTION_CACHE_DISABLE();
    __HAL_FLASH_DATA_CACHE_RESET();
    __HAL_FLASH_INSTRUCTION_CACHE_RESET();
    __HAL_FLASH_DATA_CACHE_ENABLE();
    __HAL_FLASH_INSTRUCTION_CACHE_ENABLE();
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：更新（app_update_port_erase）。
 * EN: Update validation, installation and platform boundary: update (app_update_port_erase).
 * 参数 / Parameters: unsigned target, unsigned step
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: inactive, HAL_FLASH_Unlock, HAL_FLASHEx_Erase, HAL_FLASH_Lock, refresh
 */
bool app_update_port_erase(unsigned target, unsigned step)
{
    FLASH_EraseInitTypeDef erase = {0};
    uint32_t failed;
    HAL_StatusTypeDef status;
    if (!inactive(target) || step >= 8U)
        return false;
    erase.TypeErase = FLASH_TYPEERASE_SECTORS;
    erase.Sector = (target ? 16U : 4U) + step;
    erase.NbSectors = 1;
    erase.VoltageRange = FLASH_VOLTAGE_RANGE_3;
    if (HAL_FLASH_Unlock() != HAL_OK)
        return false;
    status = HAL_FLASHEx_Erase(&erase, &failed);
    (void)HAL_FLASH_Lock();
    refresh();
    return status == HAL_OK;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界中的辅助函数 program；具体数据流见下面的调用和返回分支。
 * EN: Helper program in Update validation, installation and platform boundary; see calls and return branches for its data flow.
 * 参数 / Parameters: uint32_t address, const uint8_t *data, uint32_t n
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: HAL_FLASH_Unlock, HAL_FLASH_Program, HAL_FLASH_Lock, refresh, memcmp
 */
static bool program(uint32_t address, const uint8_t *data, uint32_t n)
{
    uint32_t i;
    bool ok = true;
    if (HAL_FLASH_Unlock() != HAL_OK)
        return false;
    for (i = 0; i < n; i++)
        if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_BYTE, address + i, data[i]) != HAL_OK)
        {
            ok = false;
            break;
        }
    (void)HAL_FLASH_Lock();
    refresh();
    return ok && !memcmp((const void *)address, data, n);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：写入（app_update_port_write）。
 * EN: Update validation, installation and platform boundary: write (app_update_port_write).
 * 参数 / Parameters: unsigned target, uint32_t offset, const uint8_t *data, uint32_t n
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: inactive, program, BootAB_Base
 */
bool app_update_port_write(unsigned target, uint32_t offset, const uint8_t *data, uint32_t n)
{
    if (!inactive(target) || !data || !n || n > 512U || offset > UPDATE_MAX_IMAGE ||
        n > UPDATE_MAX_IMAGE - offset)
        return false;
    return program(BootAB_Base(target) + offset, data, n);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：更新（app_update_port_verify）。
 * EN: Update validation, installation and platform boundary: update (app_update_port_verify).
 * 参数 / Parameters: unsigned target, const uint8_t *header
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: inactive, Update_Read32, BootAB_Base, Update_ImageValid
 */
bool app_update_port_verify(unsigned target, const uint8_t *header)
{
    return inactive(target) && header && Update_Read32(header + 24) == BootAB_Base(target) &&
           Update_ImageValid(header, (const uint8_t *)BootAB_Base(target));
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 升级检查、安装及平台边界：更新（app_update_port_commit）。
 * EN: Update validation, installation and platform boundary: update (app_update_port_commit).
 * 参数 / Parameters: unsigned target, const uint8_t *header
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_update_port_verify, BootAB_Record, program, HAL_FLASH_Unlock, HAL_FLASH_Program, HAL_FLASH_Lock, refresh
 */
bool app_update_port_commit(unsigned target, const uint8_t *header)
{
    HAL_StatusTypeDef status;
    uint32_t record;
    if (!app_update_port_verify(target, header))
        return false;
    record = BootAB_Record(target);
    if (*(const volatile uint32_t *)(record + AB_COMMIT_OFFSET) != 0xFFFFFFFFU ||
        !program(record, header, UPDATE_HEADER_SIZE))
        return false;
    if (HAL_FLASH_Unlock() != HAL_OK)
        return false;
    status = HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, record + AB_COMMIT_OFFSET, UPDATE_COMMIT);
    (void)HAL_FLASH_Lock();
    refresh();
    return status == HAL_OK &&
           *(const volatile uint32_t *)(record + AB_COMMIT_OFFSET) == UPDATE_COMMIT;
}
