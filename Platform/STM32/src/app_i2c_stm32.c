/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Platform/STM32/src/app_i2c_stm32.c
 * ZH: 共享I2C的DMA事务。互斥锁串行化总线，普通SRAM中转缓冲避免DMA访问CCM；信号量等待完成。
 * EN: Shared I2C DMA transactions.
 * 上下文 / Context: 此层连接HAL/寄存器；任务函数与中断回调上下文不同。 / This layer connects HAL/registers; task functions and ISR callbacks differ.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_i2c.h" /* 引入总线编号、业务返回码和读写接口，业务层使用这些类型而不是HAL错误码。 */
#include "app_i2c_stm32.h" /* 引入屏幕驱动适配入口声明，把已有屏幕库的HAL形式调用接到统一I2C仲裁。 */
#include "main.h"
#include "i2c.h" /* 使用CubeMX生成的hi2c1/hi2c2句柄，不能在这里另建一份脱离DMA绑定的HAL句柄。 */
#include "cmsis_os2.h" /* 引入互斥锁、信号量和内核状态接口，本驱动只能从正常任务上下文阻塞等待。 */
#include <string.h> /* 提供中转缓冲的memcpy声明；DMA使用固定SRAM缓冲，不直接假定调用者缓冲可DMA访问。 */
#define APP_I2C_BUS_COUNT 2U /* 固定管理两条总线，对应后面数组下标0/1与hi2c1/hi2c2；扩展总线需要同时改映射。 */
#define APP_I2C_BUFFER_BYTES 256U /* 每条总线独立256字节中转区，同时作为每次事务最大长度限制，防止数组写越界。 */
#define APP_I2C_TIMEOUT_MS 100U /* 等待锁和等待完成各使用100tick；项目1000Hz条件下各约100ms，因此两次等待不能合称整个函数最多100ms。 */
typedef struct /* 为一条I2C总线定义资源集合；同一总线的锁、通知和DMA缓冲必须属于同一个实例。 */
{
    I2C_HandleTypeDef *handle; /* 保存已初始化的HAL句柄地址，读取其硬件实例、DMA句柄、状态与错误信息。 */
    osMutexId_t lock; /* 保护整个总线事务和中转缓冲；持有期间其他任务不能启动同总线的新事务。 */
    osSemaphoreId_t completion; /* 完成通知信号量只传递“传输已结束或出错”的令牌，不携带接收数据，也不直接代表成功。 */
    uint8_t buffer[APP_I2C_BUFFER_BYTES]; /* 普通SRAM，支持调用者缓冲来自CCM。 */ /* 每条总线的256字节固定寿命数组；链接位置必须在DMA可访问SRAM，不能任意移入CCM。 */
} app_i2c_context_t; /* 结束上下文类型定义，这一行给上面资源组合命名为app_i2c_context_t。 */
/* 每总线保留首次失败，不被下一次正常触摸轮询冲掉；恢复前抓HAL原始码。 */
#include "app_console_port.h"
#include <stdio.h>
typedef struct {
    uint32_t failures, hal_error, first_status, address, reg;
} app_i2c_evidence_t;
static app_i2c_evidence_t s_i2c_evidence[APP_I2C_BUS_COUNT];
static app_i2c_context_t s_buses[APP_I2C_BUS_COUNT]; /* 两条总线各保留一份状态，静态寿命跨越全部调用；初始句柄为空直到start填入。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 共享I2C的DMA事务：启动/初始化（app_i2c_start）。
 * EN: Shared I2C DMA transactions: start/initialize (app_i2c_start).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexNew, osSemaphoreNew
 */
bool app_i2c_start(void) /* 启动时创建两套同步资源；当前函数没有重复启动防护，依赖runtime只调用一次。 */
{
    unsigned index; /* 用index遍历两条总线资源，不与硬件I2C编号直接混用。 */
    const osMutexAttr_t attributes = {.name = "i2c_bus", .attr_bits = osMutexPrioInherit}; /* 锁启用优先级继承，降低高优先级任务等待低优先级持锁者时的倒置影响；不是加快I2C时钟。 */
    s_buses[0].handle = &hi2c1; /* 总线数组0绑定hi2c1，对外映射为传感器总线。 */
    s_buses[1].handle = &hi2c2; /* 总线数组1绑定hi2c2，对外映射为音频Codec总线。 */
    for (index = 0U; index < APP_I2C_BUS_COUNT; ++index) /* 为每条总线分别创建锁与完成通知，避免不同硬件总线互相串用通知。 */
    {
        s_buses[index].lock = osMutexNew(&attributes); /* 在内核中创建互斥锁并保存句柄，之后每次事务都必须先获得它。 */
        s_buses[index].completion = osSemaphoreNew(1U, 0U, NULL); /* 创建最大计数1、初值0的信号量；尚无传输完成，因此不能初始为1，否则第一次等待可能假成功。 */
        if (!s_buses[index].lock || !s_buses[index].completion) /* 任意一个资源分配失败都无法保证并发安全，停止初始化；已创建的前序资源这里没有回收。 */
            return false; /* 返回失败由runtime启动故障路径处理，不继续使用半初始化的总线。 */
    }
    return true; /* 两条总线的锁和信号量均已建立才返回成功；这不是在I2C线上探测到设备的证明。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 共享I2C的DMA事务：处理完成（app_i2c_complete）。
 * EN: Shared I2C DMA transactions: handle completion (app_i2c_complete).
 * 参数 / Parameters: I2C_HandleTypeDef *handle
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: osSemaphoreRelease
 */
static void app_i2c_complete(I2C_HandleTypeDef *handle) /* 由HAL完成或错误回调共用的通知入口，根据HAL句柄找到对应等待者。 */
{
    unsigned index; /* 遍历索引，用于匹配发生回调的总线，而非假定永远是hi2c1。 */
    for (index = 0U; index < APP_I2C_BUS_COUNT; ++index) /* 逐个检查两条总线；循环最多两次，回调工作保持很短。 */
        if (s_buses[index].handle == handle && s_buses[index].completion) /* 必须句柄相同且信号量已建立才通知，防止无关外设或初始化前回调误触发。 */
            (void)osSemaphoreRelease(s_buses[index].completion); /* 释放一个完成令牌，任务随后恢复执行并检查HAL错误。忽略满计数返回；它不能用来区分成功/失败。IRQ优先级须允许调用RTOS API。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 共享I2C的DMA事务中的辅助函数 HAL_I2C_MemRxCpltCallback；具体数据流见下面的调用和返回分支。
 * EN: Helper HAL_I2C_MemRxCpltCallback in Shared I2C DMA transactions; see calls and return branches for its data flow.
 * 参数 / Parameters: I2C_HandleTypeDef *handle
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_i2c_complete
 */
void HAL_I2C_MemRxCpltCallback(I2C_HandleTypeDef *handle) /* 覆盖HAL弱接收完成回调，参数是完成寄存器读取的I2C句柄。 */
{
    app_i2c_complete(handle); /* 只唤醒对应总线等待者，不在中断回调里复制业务数据或启动下一笔请求。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 共享I2C的DMA事务中的辅助函数 HAL_I2C_MemTxCpltCallback；具体数据流见下面的调用和返回分支。
 * EN: Helper HAL_I2C_MemTxCpltCallback in Shared I2C DMA transactions; see calls and return branches for its data flow.
 * 参数 / Parameters: I2C_HandleTypeDef *handle
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_i2c_complete
 */
void HAL_I2C_MemTxCpltCallback(I2C_HandleTypeDef *handle) /* 寄存器写DMA完成的HAL回调，与读取完成复用相同通知机制。 */
{
    app_i2c_complete(handle); /* 写事务完成也释放同一总线的令牌，调用者持锁保证该总线只有一个等待事务。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 共享I2C的DMA事务中的辅助函数 HAL_I2C_ErrorCallback；具体数据流见下面的调用和返回分支。
 * EN: Helper HAL_I2C_ErrorCallback in Shared I2C DMA transactions; see calls and return branches for its data flow.
 * 参数 / Parameters: I2C_HandleTypeDef *handle
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_i2c_complete
 */
void HAL_I2C_ErrorCallback(I2C_HandleTypeDef *handle) /* HAL总线错误回调；出错也必须唤醒等待者，否则只能等满超时才能发现失败。 */
{
    app_i2c_complete(handle); /* 发通知不代表成功，transfer后面还会读取HAL_I2C_GetError决定返回码。 */
}

/* GPIO is used only for recovery while this bus mutex is held and I2C/DMA are off.
 * 正常寄存器读写仍由硬件I2C+DMA完成；以下脉冲只让卡在半个字节的从机释放SDA。 */
static uint32_t s_i2c_bus_clears[APP_I2C_BUS_COUNT];
static uint32_t s_touch_bus_error[5]; /* count, IO result, HAL error, register, SCL/SDA levels */
static uint16_t app_i2c_scl(I2C_HandleTypeDef *handle)
{ return handle == &hi2c1 ? TOUCH_IIC1_SCL_Pin : ES8388_IIC2_SCL_Pin; }
static uint16_t app_i2c_sda(I2C_HandleTypeDef *handle)
{ return handle == &hi2c1 ? TOUCH_IIC1_SDA_Pin : ES8388_IIC2_SDA_Pin; }
static uint32_t app_i2c_lines(I2C_HandleTypeDef *handle)
{
    return (HAL_GPIO_ReadPin(GPIOB,app_i2c_scl(handle))==GPIO_PIN_SET ? 1U : 0U) |
           (HAL_GPIO_ReadPin(GPIOB,app_i2c_sda(handle))==GPIO_PIN_SET ? 2U : 0U);
}
static bool app_i2c_wait_scl(uint16_t scl)
{
    unsigned i;
    for(i=0U;i<3U;++i) {
        if(HAL_GPIO_ReadPin(GPIOB,scl)==GPIO_PIN_SET) return true;
        osDelay(1U); /* 有界地允许从机伸展时钟；不关中断、不忙等。 */
    }
    return HAL_GPIO_ReadPin(GPIOB,scl)==GPIO_PIN_SET;
}
static bool app_i2c_clear_lines(I2C_HandleTypeDef *handle)
{
    GPIO_InitTypeDef pins={0};
    uint16_t scl=app_i2c_scl(handle),sda=app_i2c_sda(handle);
    unsigned pulse;bool released=false;
    /* 预置ODR为释放状态，切开漏后只拉低或释放，绝不推挽驱高从机正在拉低的线。 */
    HAL_GPIO_WritePin(GPIOB,scl|sda,GPIO_PIN_SET);
    pins.Pin=scl|sda;pins.Mode=GPIO_MODE_OUTPUT_OD;pins.Pull=GPIO_NOPULL;
    pins.Speed=GPIO_SPEED_FREQ_VERY_HIGH;HAL_GPIO_Init(GPIOB,&pins);
    if(app_i2c_wait_scl(scl)) {
        for(pulse=0U;pulse<9U && HAL_GPIO_ReadPin(GPIOB,sda)==GPIO_PIN_RESET;++pulse) {
            HAL_GPIO_WritePin(GPIOB,scl,GPIO_PIN_RESET);osDelay(1U);
            HAL_GPIO_WritePin(GPIOB,scl,GPIO_PIN_SET);
            if(!app_i2c_wait_scl(scl)) break;
            osDelay(1U);
        }
        /* 完成一个合法STOP：SCL低时拉SDA低，再依次释放SCL和SDA。 */
        HAL_GPIO_WritePin(GPIOB,scl,GPIO_PIN_RESET);
        HAL_GPIO_WritePin(GPIOB,sda,GPIO_PIN_RESET);osDelay(1U);
        HAL_GPIO_WritePin(GPIOB,scl,GPIO_PIN_SET);
        if(app_i2c_wait_scl(scl)) {
            osDelay(1U);HAL_GPIO_WritePin(GPIOB,sda,GPIO_PIN_SET);osDelay(1U);
            released=app_i2c_lines(handle)==3U;
        }
    }
    /* 即使从机仍不释放，也归还引脚给原硬件I2C；失败不冒充恢复成功。 */
    HAL_GPIO_WritePin(GPIOB,scl|sda,GPIO_PIN_SET);
    pins.Mode=GPIO_MODE_AF_OD;
    pins.Alternate=handle==&hi2c1 ? GPIO_AF4_I2C1 : GPIO_AF4_I2C2;
    HAL_GPIO_Init(GPIOB,&pins);
    return released;
}
static void app_i2c_drain(app_i2c_context_t *bus)
{
    while(osSemaphoreAcquire(bus->completion,0U)==osOK) {}
}

/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 共享I2C的DMA事务中的辅助函数 app_i2c_recover；具体数据流见下面的调用和返回分支。
 * EN: Helper app_i2c_recover in Shared I2C DMA transactions; see calls and return branches for its data flow.
 * 参数 / Parameters: app_i2c_context_t *bus
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: __HAL_I2C_DISABLE_IT, CLEAR_BIT, HAL_DMA_Abort, __HAL_I2C_DISABLE, SET_BIT, HAL_I2C_Init, osSemaphoreAcquire
 */
static void app_i2c_recover(app_i2c_context_t *bus) /* 在总线锁仍被事务持有时恢复外设，目标是终止旧DMA并清除旧通知再允许下一次事务。 */
{
    I2C_HandleTypeDef *handle = bus->handle; /* 取出本总线HAL句柄作为局部别名，避免后面不断bus->handle；不是复制HAL状态对象。 */
    uint32_t error=HAL_I2C_GetError(handle);
    unsigned attempt;
    bool idle=false;
    /* 持锁状态下取消DMA，再复位控制器；借用的外部缓冲从未直接交给DMA。 */
    __HAL_I2C_DISABLE_IT(handle, I2C_IT_EVT | I2C_IT_BUF | I2C_IT_ERR); /* 先关闭I2C事件/缓冲/错误中断源，减少恢复期间旧事件继续进入回调的机会。 */
    CLEAR_BIT(handle->Instance->CR2, I2C_CR2_DMAEN); /* 取消I2C向DMA发请求，使旧事务不能继续通过外设请求推动DMA。 */
    (void)HAL_DMA_Abort(handle->hdmatx); /* 终止发送DMA流，防止其继续读取中转区。代码忽略Abort结果，这并非对任何硬件卡死都保证恢复。 */
    (void)HAL_DMA_Abort(handle->hdmarx); /* 接收DMA也终止，避免旧DMA晚到写入下一事务的数据。 */
    /* HAL地址NACK路径已发STOP；先等它完成，普通缺席传感器不应每秒复位整条总线。 */
    for(attempt=0U;attempt<3U;++attempt) {
        if(app_i2c_lines(handle)==3U && __HAL_I2C_GET_FLAG(handle,I2C_FLAG_BUSY)==RESET) { idle=true;break; }
        osDelay(1U);
    }
    if(error==HAL_I2C_ERROR_AF && idle) {
        __HAL_I2C_ENABLE(handle);
        handle->State=HAL_I2C_STATE_READY;handle->Lock=HAL_UNLOCKED;
        app_i2c_drain(bus);
        return;
    }
    __HAL_I2C_DISABLE(handle); /* 关闭I2C外设，再执行软件复位；这里不只是把HAL软件变量设为ready。 */
    if(!idle) {
        ++s_i2c_bus_clears[handle==&hi2c1 ? 0U : 1U];
        (void)app_i2c_clear_lines(handle); /* 下次HAL事务仍会检查BUSY，不能把未释放的线当成功。 */
    }
    SET_BIT(handle->Instance->CR1, I2C_CR1_SWRST); /* 置SWRST，进入外设软件复位状态，清除内部协议状态。 */
    CLEAR_BIT(handle->Instance->CR1, I2C_CR1_SWRST); /* 清SWRST退出复位，为重新初始化做准备。 */
    handle->State = HAL_I2C_STATE_READY; /* 把HAL状态归为READY，使后面初始化不继续被旧忙状态拦住。 */
    handle->Lock = HAL_UNLOCKED; /* 解除HAL内部锁；这和外层RTOS互斥锁不同，外层此时仍应由当前事务持有。 */
    (void)HAL_I2C_Init(handle); /* 使用CubeMX原参数，不重新设置时钟和引脚绑定。 */ /* 按句柄保存的配置重新初始化外设；返回值未检查，因此不能说recover保证恢复成功。上面的恢复分支会先尝试有界时钟/STOP解救从机拉低SDA。 */
    while (osSemaphoreAcquire(bus->completion, 0U) == osOK) /* 不阻塞地把已有通知令牌取空，防止旧完成事件让下一事务跳过真正等待。 */
    {
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 校验7位地址和长度；持总线锁用SRAM中转启动DMA，等待完成，错误时恢复控制器。
 * EN: Validate a seven-bit address and size; lock the bus, use SRAM DMA staging, await completion and recover on error.
 * 参数 / Parameters: app_i2c_bus_t id, uint8_t address, uint8_t reg, void *data, uint16_t length, bool read
 * 返回类型 / Return type: app_io_result_t
 * 阅读下游调用 / Follow calls: __get_IPSR, osKernelGetState, osMutexAcquire, osSemaphoreAcquire, memcpy, HAL_I2C_Mem_Read_DMA, HAL_I2C_Mem_Write_DMA, HAL_I2C_GetError, app_i2c_recover, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
static app_io_result_t app_i2c_transfer(app_i2c_bus_t id, uint8_t address, uint8_t reg, void *data, /* 统一读写执行器，参数包含总线、7位从地址、8位寄存器地址和调用方缓冲；先不直接启动DMA。 */
                                        uint16_t length, bool read, uint32_t *hal_error) /* length是字节长度，read=true读、false写；这些语义决定后面复制方向。可选错误输出只描述本次事务。 */
{
    app_i2c_context_t *bus; /* 稍后指向被选中的总线上下文，指针自身局部，但它指向静态资源。 */
    HAL_StatusTypeDef result; /* 保存HAL启动函数返回值，表示是否成功启动事务，不等同于线上传输最终结果。 */
    app_io_result_t status = APP_IO_OK; /* 默认业务结果OK，后续任何启动/等待/错误检查会覆盖它；只有全通过才复制读数据。 */
    if (hal_error) *hal_error = 0U; /* 未取得锁或参数无效不能沿用上次外设错误。 */
    if ((unsigned)id >= APP_I2C_BUS_COUNT || !data || !length || length > APP_I2C_BUFFER_BYTES || /* 先拒绝无效总线、空缓冲、零长度和超过256字节的长度；短路检查保证数组下标和复制不越界。 */
        address > 0x7FU) /* 只接受7位地址0～0x7F，调用者不要传已经左移后的HAL地址；左移统一在本函数完成。 */
        return APP_IO_INVALID; /* 参数错误直接返回，不获得锁、不触碰硬件、不改输出数据。 */
    if (__get_IPSR() || osKernelGetState() != osKernelRunning) /* IPSR非零表示异常/中断上下文；内核未运行也拒绝，因为后面要使用可阻塞的锁/信号量。 */
        return APP_IO_INVALID; /* 上下文不适合这套任务式事务接口，不能通过延长超时解决。 */
    bus = &s_buses[(unsigned)id]; /* 合法id转换成数组索引，选出它专用的句柄、锁、通知和DMA缓冲。 */
    if (!bus->lock || osMutexAcquire(bus->lock, APP_I2C_TIMEOUT_MS) != osOK) /* 若未初始化或100tick内拿不到总线锁，停止；锁的持有范围包括DMA等待，保护共享中转缓冲。 */
        return APP_IO_BUSY; /* 向上层返回BUSY，允许业务稍后重试；没有把本次调用排入后台队列。 */
    while (osSemaphoreAcquire(bus->completion, 0U) == osOK) /* 开始新传输前再清空残留完成令牌，防止上一次回调导致虚假即时完成。 */
    {
    }
    if (!read) /* 只有写方向需要预先拷入调用者数据；读方向DMA将填入中转区。 */
        memcpy(bus->buffer, data, length); /* 复制length字节到固定SRAM数组，让原数据即使来自CCM也可经中转发送。锁防止另一任务同时改数组。 */
    result = read ? HAL_I2C_Mem_Read_DMA(bus->handle, (uint16_t)(address << 1), reg, /* read=true启动HAL寄存器读DMA；7位address左移1符合HAL地址形式。此行是启动，不是同步得到数据。 */
                                         I2C_MEMADD_SIZE_8BIT, bus->buffer, length) /* 指定寄存器地址宽度8位，DMA目标为中转区，长度按字节；这个接口不支持16位寄存器地址。 */
                  : HAL_I2C_Mem_Write_DMA(bus->handle, (uint16_t)(address << 1), reg, /* read=false走寄存器写DMA，地址同样只在这里左移一次。 */
                                          I2C_MEMADD_SIZE_8BIT, bus->buffer, length); /* 发送刚复制到中转区的length字节；不能在完成前释放总线锁让其他事务覆盖它。 */
    if (result != HAL_OK) /* 启动立即失败时不等完成信号，否则可能等待一个根本没启动的DMA。 */
        status = result == HAL_BUSY ? APP_IO_BUSY : APP_IO_ERROR; /* HAL_BUSY映射BUSY，其他启动失败映射ERROR；保留业务层可区分的原因类别。 */
    else if (osSemaphoreAcquire(bus->completion, APP_I2C_TIMEOUT_MS) != osOK) /* 只有启动成功才等待完成令牌，最多100tick；等待期间当前任务阻塞让其他任务运行，不是CPU忙等。 */
        status = APP_IO_TIMEOUT; /* 没有及时拿到令牌，标为TIMEOUT，下一段将停止旧传输并恢复外设。 */
    else if (HAL_I2C_GetError(bus->handle) != HAL_I2C_ERROR_NONE) /* 即使拿到令牌也检查HAL错误，因为错误回调与成功回调共享通知信号量。 */
        status = APP_IO_ERROR; /* 检测到硬件错误时覆盖为ERROR；不能把信号量唤醒直接当作成功。 */
    if (hal_error) *hal_error = HAL_I2C_GetError(bus->handle); /* 仍持总线锁，恢复尚未清理HAL状态。 */
    if (status != APP_IO_OK) {
        app_i2c_evidence_t *d=&s_i2c_evidence[(unsigned)id];
        if(id==APP_I2C_SENSORS && address==0x38U) {
            uint32_t mask=__get_PRIMASK();__disable_irq();
            ++s_touch_bus_error[0];s_touch_bus_error[1]=(uint32_t)status;
            s_touch_bus_error[2]=HAL_I2C_GetError(bus->handle);s_touch_bus_error[3]=reg;
            s_touch_bus_error[4]=app_i2c_lines(bus->handle);__set_PRIMASK(mask);
        }
        if(!d->failures) {
            d->hal_error=HAL_I2C_GetError(bus->handle); d->first_status=(uint32_t)status;
            d->address=address;d->reg=reg;
        }
        __DMB(); ++d->failures;
        app_i2c_recover(bus);
    }
    else if (read) /* 成功且是读方向才把接收数据交给调用者；失败时不把未完成数据当有效输出。 */
        memcpy(data, bus->buffer, length); /* 从DMA SRAM中转区复制到调用者data，length早已校验不超过数组。 */
    (void)osMutexRelease(bus->lock); /* 事务收尾后才释放外层总线锁，后续请求现在可以复用中转区。 */
    return status; /* 返回经过启动、完成、HAL错误检查后的业务状态；OK不是仅仅表示请求入队。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 共享I2C的DMA事务：读取（app_i2c_read）。
 * EN: Shared I2C DMA transactions: read (app_i2c_read).
 * 参数 / Parameters: app_i2c_bus_t bus, uint8_t address, uint8_t reg, void *data, uint16_t length
 * 返回类型 / Return type: app_io_result_t
 * 阅读下游调用 / Follow calls: app_i2c_transfer
 */
app_io_result_t app_i2c_read(app_i2c_bus_t bus, uint8_t address, uint8_t reg, void *data, /* 对外读接口保留业务类型，调用者不需要知道HAL句柄和信号量。 */
                             uint16_t length) /* length仍为字节；分行只是排版，不改变参数所属函数。 */
{
    return app_i2c_transfer(bus, address, reg, data, length, true, NULL); /* 原样转交参数，true选择接收方向，统一实现避免读写两套错误恢复逻辑漂移；NULL表示不要求诊断副本。 */
}
app_io_result_t app_i2c_read_diagnostic(app_i2c_bus_t bus, uint8_t address, uint8_t reg,
                                      void *data, uint16_t length, uint32_t *hal_error)
{
    return app_i2c_transfer(bus, address, reg, data, length, true, hal_error); /* 复用原有DMA、互斥和有界恢复。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 共享I2C的DMA事务：写入（app_i2c_write）。
 * EN: Shared I2C DMA transactions: write (app_i2c_write).
 * 参数 / Parameters: app_i2c_bus_t bus, uint8_t address, uint8_t reg, const void *data, uint16_t length
 * 返回类型 / Return type: app_io_result_t
 * 阅读下游调用 / Follow calls: app_i2c_transfer
 */
app_io_result_t app_i2c_write(app_i2c_bus_t bus, uint8_t address, uint8_t reg, const void *data, /* 写接口把源数据声明const，承诺不修改调用者内容。 */
                              uint16_t length) /* 写长度字节数，与上层源数组实际容量需要匹配。 */
{
    return app_i2c_transfer(bus, address, reg, (void *)data, length, false, NULL); /* 内部统一接口接受void*，此处去const但read=false只读取调用者数据；正确性依赖内部写分支不向data写入。NULL不要求诊断副本。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 共享I2C的DMA事务中的辅助函数 app_i2c_screen_transfer；具体数据流见下面的调用和返回分支。
 * EN: Helper app_i2c_screen_transfer in Shared I2C DMA transactions; see calls and return branches for its data flow.
 * 参数 / Parameters: I2C_HandleTypeDef *handle, uint8_t address, uint8_t reg, uint8_t *data, uint16_t length, uint8_t read
 * 返回类型 / Return type: HAL_StatusTypeDef
 * 阅读下游调用 / Follow calls: app_i2c_transfer
 */
HAL_StatusTypeDef app_i2c_screen_transfer(I2C_HandleTypeDef *handle, uint8_t address, uint8_t reg, /* 给现有屏幕库提供HAL风格适配，仍要复用业务总线锁，不能绕开仲裁直接访问hi2c。 */
                                          uint8_t *data, uint16_t length, uint8_t read) /* 屏幕库以uint8_t表示读写方向，后面明确转换成bool；length单位仍是字节。 */
{
    app_io_result_t result; /* 暂存业务层返回码，以便转换成屏幕库理解的HAL状态。 */
    app_i2c_bus_t bus; /* 把传入的HAL句柄映射到本模块总线编号。 */
    if (handle == &hi2c1) /* 句柄必须就是CubeMX的hi2c1地址，不能只看寄存器实例相同就接受另一个拷贝。 */
        bus = APP_I2C_SENSORS; /* hi2c1对应传感器总线编号，随后通过s_buses[0]获得锁。 */
    else if (handle == &hi2c2) /* 不是hi2c1时再识别hi2c2。 */
        bus = APP_I2C_CODEC; /* hi2c2对应Codec总线；虽然函数名有screen，适配逻辑仍支持已配置的两条总线。 */
    else /* 其他句柄没有已建立的资源上下文，进入拒绝分支。 */
        return HAL_ERROR; /* 未知句柄返回HAL_ERROR，不尝试猜测总线或创建新句柄。 */
    result = app_i2c_transfer(bus, address, reg, data, length, read != 0U, NULL); /* 调用真正受锁保护的统一事务，read非零视为读；这里保留原7位地址，不再额外左移。NULL不要求诊断副本。 */
    /* FT6336的ID/触点快照读可在恢复后重试一次；写操作和其他从机不自动重放。 */
    if(read && address==0x38U && result!=APP_IO_OK && result!=APP_IO_INVALID)
        result=app_i2c_transfer(bus,address,reg,data,length,true,NULL);
    switch (result) /* 把业务结果转换为旧屏幕库使用的HAL枚举，不能直接强转假定数值相同。 */
    {
    case APP_IO_OK: /* 成功事务分支。 */
        return HAL_OK; /* 向屏幕库报告HAL_OK，表示整个事务已完成并通过错误检查。 */
    case APP_IO_BUSY: /* 忙状态分支，可能是锁竞争或HAL启动时忙。 */
        return HAL_BUSY; /* 映射HAL_BUSY，让上层按其接口处理重试。 */
    case APP_IO_TIMEOUT: /* 超时分支。 */
        return HAL_TIMEOUT; /* 映射HAL_TIMEOUT，保留等待完成超时这一性质。 */
    default: /* 参数错误和其余失败都进入兜底分支。 */
        return HAL_ERROR; /* 映射HAL_ERROR，没有把错误误转成OK。 */
    }
}

bool app_console_port_i2c_diag(char *output, uint16_t capacity)
{
    app_i2c_evidence_t d[2];uint32_t mask;int n;
    if(!output || !capacity) return false;
    mask=__get_PRIMASK();__disable_irq();memcpy(d,s_i2c_evidence,sizeof(d));__set_PRIMASK(mask);
    n=snprintf(output,capacity,"OK I2C_DIAG B0_FAIL=%lu IO=%lu HAL=%08lX ADDR=%02lX REG=%02lX B1_FAIL=%lu IO=%lu HAL=%08lX ADDR=%02lX REG=%02lX\r\n",
      (unsigned long)d[0].failures,(unsigned long)d[0].first_status,(unsigned long)d[0].hal_error,(unsigned long)d[0].address,(unsigned long)d[0].reg,
      (unsigned long)d[1].failures,(unsigned long)d[1].first_status,(unsigned long)d[1].hal_error,(unsigned long)d[1].address,(unsigned long)d[1].reg);
    return n>=0 && n<capacity;
}

void app_i2c_touch_evidence(uint32_t out[6])
{
    uint32_t mask;
    if(!out) return;
    mask=__get_PRIMASK();__disable_irq();
    memcpy(out,s_touch_bus_error,sizeof(s_touch_bus_error));out[5]=s_i2c_bus_clears[0];
    __set_PRIMASK(mask);
}
