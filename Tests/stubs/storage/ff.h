/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/stubs/storage/ff.h
 * ZH: ff 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for ff.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef FAKE_FF_H
#define FAKE_FF_H
#include <stdint.h>
typedef unsigned UINT;
typedef uint16_t WCHAR;
#define _LFN_UNICODE 0
#define _CODE_PAGE 936
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ff 主机测试替身/断言中的辅助函数 ff_convert；具体数据流见下面的调用和返回分支。
 * EN: Helper ff_convert in Host test fixtures and assertions for ff; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
WCHAR ff_convert(WCHAR,UINT);
typedef unsigned char BYTE;
typedef enum {FR_OK,FR_DISK_ERR,FR_INVALID_PARAMETER,FR_TOO_MANY_OPEN_FILES,FR_INVALID_OBJECT,FR_DENIED,FR_EXIST} FRESULT;
typedef struct {uint32_t size;} FIL;
typedef struct {int unused;} FATFS;
typedef struct {int unused;} DIR;
typedef struct {char fname[256];BYTE fattrib;} FILINFO;
#define AM_DIR 16
#define FA_CREATE_ALWAYS 8
#define FA_READ 1
#define FA_WRITE 2
#define FA_CREATE_NEW 4
#define f_size(f) ((f)->size)
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ff 主机测试替身/断言中的辅助函数 f_mount；具体数据流见下面的调用和返回分支。
 * EN: Helper f_mount in Host test fixtures and assertions for ff; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
FRESULT f_mount(FATFS*,const char*,BYTE);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ff 主机测试替身/断言：打开（f_open）。
 * EN: Host test fixtures and assertions for ff: open (f_open).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
FRESULT f_open(FIL*,const char*,BYTE);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ff 主机测试替身/断言：关闭/释放（f_close）。
 * EN: Host test fixtures and assertions for ff: close/release (f_close).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
FRESULT f_close(FIL*);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ff 主机测试替身/断言：读取（f_read）。
 * EN: Host test fixtures and assertions for ff: read (f_read).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
FRESULT f_read(FIL*,void*,UINT,UINT*);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ff 主机测试替身/断言：写入（f_write）。
 * EN: Host test fixtures and assertions for ff: write (f_write).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
FRESULT f_write(FIL*,const void*,UINT,UINT*);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ff 主机测试替身/断言中的辅助函数 f_lseek；具体数据流见下面的调用和返回分支。
 * EN: Helper f_lseek in Host test fixtures and assertions for ff; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
FRESULT f_lseek(FIL*,uint32_t);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ff 主机测试替身/断言中的辅助函数 f_sync；具体数据流见下面的调用和返回分支。
 * EN: Helper f_sync in Host test fixtures and assertions for ff; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
FRESULT f_sync(FIL*);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ff 主机测试替身/断言中的辅助函数 f_mkdir；具体数据流见下面的调用和返回分支。
 * EN: Helper f_mkdir in Host test fixtures and assertions for ff; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
FRESULT f_mkdir(const char*);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ff 主机测试替身/断言中的辅助函数 f_opendir；具体数据流见下面的调用和返回分支。
 * EN: Helper f_opendir in Host test fixtures and assertions for ff; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
FRESULT f_opendir(DIR*,const char*);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ff 主机测试替身/断言中的辅助函数 f_readdir；具体数据流见下面的调用和返回分支。
 * EN: Helper f_readdir in Host test fixtures and assertions for ff; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
FRESULT f_readdir(DIR*,FILINFO*);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ff 主机测试替身/断言中的辅助函数 f_closedir；具体数据流见下面的调用和返回分支。
 * EN: Helper f_closedir in Host test fixtures and assertions for ff; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
FRESULT f_closedir(DIR*);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: ff 主机测试替身/断言中的辅助函数 f_rename；具体数据流见下面的调用和返回分支。
 * EN: Helper f_rename in Host test fixtures and assertions for ff; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
FRESULT f_rename(const char*,const char*);
#endif
