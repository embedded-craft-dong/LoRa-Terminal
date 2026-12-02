/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_i2c.h
 * ZH: 共享I2C的DMA事务。互斥锁串行化总线，普通SRAM中转缓冲避免DMA访问CCM；信号量等待完成。
 * EN: Shared I2C DMA transactions.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_I2C_H
#define APP_I2C_H
#include <stdbool.h>
#include <stdint.h>
typedef enum
{
    APP_I2C_SENSORS,
    APP_I2C_CODEC
} app_i2c_bus_t;
typedef enum
{
    APP_IO_OK,
    APP_IO_INVALID,
    APP_IO_BUSY,
    APP_IO_TIMEOUT,
    APP_IO_ERROR
} app_io_result_t;
/** 任务接口，内部DMA + 信号量等待；缓冲仅在函数返回前借用。地址为7位。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 共享I2C的DMA事务：读取（app_i2c_read）。
 * EN: Shared I2C DMA transactions: read (app_i2c_read).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
app_io_result_t app_i2c_read(app_i2c_bus_t bus, uint8_t address, uint8_t reg, void *data,
                             uint16_t length);
/* 与普通读取共用锁和恢复路径；错误码在恢复/解锁前复制，属于这一次事务。
 * 未启动事务（参数、上下文或锁失败）时hal_error为0，须同时检查返回状态。 */
app_io_result_t app_i2c_read_diagnostic(app_i2c_bus_t bus, uint8_t address, uint8_t reg,
                                      void *data, uint16_t length, uint32_t *hal_error);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 共享I2C的DMA事务：写入（app_i2c_write）。
 * EN: Shared I2C DMA transactions: write (app_i2c_write).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
app_io_result_t app_i2c_write(app_i2c_bus_t bus, uint8_t address, uint8_t reg, const void *data,
                              uint16_t length);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 共享I2C的DMA事务：启动/初始化（app_i2c_start）。
 * EN: Shared I2C DMA transactions: start/initialize (app_i2c_start).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_i2c_start(void);
#endif
