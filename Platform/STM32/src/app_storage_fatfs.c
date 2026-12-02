/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Platform/STM32/src/app_storage_fatfs.c
 * ZH: SD文件请求邮箱与卷状态。请求按值复制；generation区分不同挂载周期；磁盘操作不占用邮箱锁。
 * EN: SD request mailboxes and volume state.
 * 上下文 / Context: 此层连接HAL/寄存器；任务函数与中断回调上下文不同。 / This layer connects HAL/registers; task functions and ISR callbacks differ.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_storage_port.h"
#include "ff.h"
#include "fatfs.h"
#include <string.h>
/* SDIO can see ordinary SRAM, but never the CPU-only 64KiB CCM bank. Test the
 * entire borrowed range so a boundary-crossing destination also uses bounce. */
static bool bulk_dma_destination(uintptr_t address, unsigned bytes)
{
    return bytes && !(address & 3U) && address >= 0x20000000UL &&
           address < 0x20030000UL && bytes <= 0x20030000UL - address;
}
/* Application paths are UTF-8; CubeMX currently generates OEM936 FatFs APIs.
 * Keep this conversion inside the storage boundary, never return GBK to LVGL. */
#if _LFN_UNICODE != 0 || _CODE_PAGE != 936          //配置不匹配就停止编译
#error "Storage path adapter expects CubeMX FatFs LFN enabled, OEM936, non-Unicode API"
#endif
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: SD文件请求邮箱与卷状态中的辅助函数 path_to_oem；具体数据流见下面的调用和返回分支。
 * EN: Helper path_to_oem in SD request mailboxes and volume state; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *in, char *out, size_t cap
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: ff_convert
 */
/*读UTF-8字节
→ 解出一个Unicode码点
→ 转为CP936并写入输出数组*/
// in	输入 UTF-8 字符串
// out	输出缓冲区
// cap	输出缓冲区总容量，包含结束符空间
static bool path_to_oem(const char *in, char *out, size_t cap)
{
    size_t i = 0U, n = 0U;      //输入已经读到哪个字节。和   输出已经写了多少字节。
    while (i < APP_STORAGE_PATH_BYTES && in[i]) //第 27 行：逐个字符处理，但限制输入长度    没超出路径缓冲范围&&当前字节不是字符串结束符。
    {   //这里的路径缓冲上限是 96 字节。  && 短路保证先判断下标范围，再读取该字节。
        uint32_t c = (uint8_t)in[i++];      //读一个起始字节  
        unsigned need = 0U, j;              //need 初始为 0，适合 ASCII 单字节字符。   j 用于遍历后续字节。
        if (c >= 0xC2U && c <= 0xDFU)       //识别两字节 UTF-8   两字节 UTF-8 的结构是：110xxxxx 10xxxxxx       检查起始字节是否在允许范围。
        {
            need = 1U;          //后面还需要 1 个字节
            c &= 31U;           //保留首字节中真正携带字符信息的低 5 位。  31 的二进制是：00011111
        }
        else if (c >= 0xE0U && c <= 0xEFU)  //识别三字节 UTF-8  三字节格式： 1110xxxx 10xxxxxx 10xxxxxx
        {
            need = 2U;      //后面需要 2 个字节。
            c &= 15U;       //首字节只保留低 4 位。  15 的二进制是：00001111
        }
        else if (c >= 128U)     //拒绝其他高位字节形式
            return false;
        /*这意味着当前转换器：
        接受 ASCII。
        接受符合条件的两字节、三字节 UTF-8。
        不支持四字节 UTF-8，例如许多 emoji。
        不接受孤立的续字节等非法形式。
        这里不是完整支持所有 Unicode 字符的转换器。*/
        for (j = 0; j < need; ++j)      //读取所需续字节    ASCII 的 need=0，循环一次也不执行  三字节字符的 need=2，循环两次。
        {
            uint8_t b;
            if (i >= APP_STORAGE_PATH_BYTES)        //检查边界并取续字节
                return false;
            b = (uint8_t)in[i];
            if ((b & 0xC0U) != 0x80U)           //续字节必须以 10 开头  0xC0 = 11000000 0x80 = 10000000 b & 0xC0 只保留最高两位。合法续字节应该是：10xxxxxx
                return false;
            ++i;        //消费这个字节
            c = (c << 6U) | (b & 63U);      //把低 6 位拼到码点后面
        }
        if ((need == 1U && c < 128U) || (need == 2U && c < 2048U) || (c >= 0xD800U && c <= 0xDFFFU))    //拒绝非规范或非法码点形式
            return false;       //本来一个字节就能表示，不允许绕着用两个字节表示。  本来一两个字节就能表示，不允许用三个字节表示。
        if (c >= 128U)          //把非 ASCII 码点转换成 CP936
        {
            c = ff_convert((WCHAR)c, 0U);       //调用 FatFs 的字符转换函数。   参数 0U：Unicode → OEM 代码页。
            if (!c) //没有对应字符，返回失败。
                return false;
        }
        if (n + (c > 255U ? 2U : 1U) >= cap)        //输出空间够不够？ c > 255：需要输出两个字节 否则：输出一个字节。否则：输出一个字节。
            return false;                           // 为什么是 >= cap，不是 > cap？因为必须留一个字节给字符串结束符。
        if (c > 255U)                               //写出一个或两个字节
            out[n++] = (char)(c >> 8U);             //两个字节时：先写高字节    例如 D6D0：先写D6再写D0
        out[n++] = (char)c;
    }
    if (i == APP_STORAGE_PATH_BYTES)                //到上限仍没结束，拒绝     避免接受没有结束符的满长输入。
        return false;
    out[n] = 0;         //追加字符串结束符
    return true;        //转换成功
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: SD文件请求邮箱与卷状态中的辅助函数 path_from_oem；具体数据流见下面的调用和返回分支。
 * EN: Helper path_from_oem in SD request mailboxes and volume state; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *in, char *out, size_t cap
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: ff_convert
 */
//这次是反方向：
/*FatFs返回的文件名
→ 解出CP936字符
→ 转为Unicode码点
→ 编成UTF-8交给UI*/
static bool path_from_oem(const char *in, char *out, size_t cap)        //把 CP936 文件名转换回 UTF-8
{
    size_t i = 0U, n = 0U;
    while (in[i])
    {
        uint32_t c = (uint8_t)in[i++];
        if (c >= 0x81U && c <= 0xFEU)
        {
            uint8_t b = (uint8_t)in[i];
            if (b < 0x40U || b == 0x7FU || b > 0xFEU)
                return false;
            ++i;
            c = (c << 8U) | b;
        }
        if (c >= 128U)
        {
            c = ff_convert((WCHAR)c, 1U);
            if (!c)
                return false;
        }
        if (n + (c < 128U ? 1U : (c < 2048U ? 2U : 3U)) >= cap)
            return false;
        if (c < 128U)
            out[n++] = (char)c;
        else
        {
            if (c >= 2048U)
            {
                out[n++] = (char)(0xE0U | (c >> 12U));
                out[n++] = (char)(0x80U | ((c >> 6U) & 63U));
            }
            else
                out[n++] = (char)(0xC0U | (c >> 6U));
            out[n++] = (char)(0x80U | (c & 63U));
        }
    }
    out[n] = 0;
    return true;
}
extern void app_sd_transport_reset(void);       //声明外部的 SD 传输复位接口
static FIL s_files[APP_STORAGE_CLIENT_COUNT];   //每个通道一份文件对象
static bool s_open[APP_STORAGE_CLIENT_COUNT];   //对应文件对象是否可使用
static bool s_writable[APP_STORAGE_CLIENT_COUNT];   //打开方式是否可写
static DIR s_dirs[APP_STORAGE_CLIENT_COUNT];    //每个通道一份目录遍历对象
static bool s_dir_open[APP_STORAGE_CLIENT_COUNT]; //目录是否已打开
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: SD文件请求邮箱与卷状态中的辅助函数 app_storage_port_mount；具体数据流见下面的调用和返回分支。
 * EN: Helper app_storage_port_mount in SD request mailboxes and volume state; see calls and return branches for its data flow.
 * 返回类型 / Return type: uint32_t
 * 阅读下游调用 / Follow calls: app_sd_transport_reset, memset, f_mount
 */
uint32_t app_storage_port_mount(void)       //挂载和卸载
{
    app_sd_transport_reset();               //重置 SD 传输状态
    memset(s_open, 0, sizeof(s_open));      //旧文件对象不再可用
    memset(s_dir_open, 0, sizeof(s_dir_open)); //旧目录对象同样失效
    return (uint32_t)f_mount(&SDFatFS, SDPath, 1U);     //注册卷对象并立即尝试挂载
    //&SDFatFS	文件系统卷对象的地址        SDPath	SD 对应逻辑盘路径       1U	立即尝试挂载
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: SD文件请求邮箱与卷状态中的辅助函数 app_storage_port_unmount；具体数据流见下面的调用和返回分支。
 * EN: Helper app_storage_port_unmount in SD request mailboxes and volume state; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_sd_transport_reset, memset, f_mount
 */
uint32_t app_storage_port_share(void)
{
    unsigned i;
    FRESULT first=FR_OK, result;
    for(i=0U;i<APP_STORAGE_CLIENT_COUNT;++i)
    {
        if(s_open[i])
        {
            if(s_writable[i]) { result=f_sync(&s_files[i]);if(first==FR_OK) first=result; }
            result=f_close(&s_files[i]);if(first==FR_OK) first=result;
            s_open[i]=false;
        }
        if(s_dir_open[i])
        {
            result=f_closedir(&s_dirs[i]);if(first==FR_OK) first=result;
            s_dir_open[i]=false;
        }
    }
    /* Never grant raw access when a cached write failed to commit. */
    app_storage_port_unmount();
    return (uint32_t)first;
}

void app_storage_port_unmount(void)     //卸载接口
{   //为什么不能在拔卡后逐个关闭？
    /* 卡已移除，不能再 f_close 尝试回写；旧FIL统一失效。正常休眠须先SYNC/CLOSE。 */
    //清理传输并使对象失效
    app_sd_transport_reset();
    memset(s_open, 0, sizeof(s_open));
    memset(s_dir_open, 0, sizeof(s_dir_open));  
    (void)f_mount(NULL, SDPath, 0U);        //注销文件系统卷
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: SD文件请求邮箱与卷状态中的辅助函数 app_storage_port_execute；具体数据流见下面的调用和返回分支。
 * EN: Helper app_storage_port_execute in SD request mailboxes and volume state; see calls and return branches for its data flow.
 * 参数 / Parameters: app_storage_client_t client, const app_file_request_t *request, app_file_reply_t *reply
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: path_to_oem, f_open, memcpy, f_rename, f_opendir, f_readdir, path_from_oem, strlen, f_closedir, f_mkdir ...
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
//输入请求，填写回复
void app_storage_port_execute(app_storage_client_t client, const app_file_request_t *request,  //哪个通道。要执行什么。
                              app_file_reply_t *reply)          //把结果写到哪里  函数本身没有返回值，因为详细结果写入 reply。
{
    FRESULT result = FR_INVALID_PARAMETER;          //默认认为参数无效  FRESULT 是 FatFs 的结果类型。
    UINT count = 0U;            //实际完成数量初始为零
    FIL *file;                  //准备指向当前通道文件对象
    char path[APP_STORAGE_PATH_BYTES + 4U];     //准备带盘符的路径缓冲 原请求路径容量为 96，这里再增加空间，用于盘符前缀和结束符余量。
                                                                                    /*ex：上层：voice/test.wav    底层：0:/voice/test.wav*/
    //基本防御检查：
    if ((unsigned)client >= APP_STORAGE_CLIENT_COUNT || !request || !reply) //无效通道、空请求、空回复，直接返回。
        return;
    file = &s_files[client];                    //选中当前通道的文件记录  后面所有文件读写都针对这个通道保存的文件对象。
    //初始化几个输出字段：
    reply->status = APP_FILE_BACKEND_ERROR; //操作失败
    reply->size_bytes = 0U;                 //实际处理0字节
    reply->directory = false;               //不是目录
    /* 固定卷前缀，业务层不接触FatFs盘符。请求路径在入队时完成边界检查。 */ //构造固定逻辑盘前缀
    path[0] = SDPath[0];    
    path[1] = ':';
    path[2] = '/';
    if (!path_to_oem(request->path, path + 3U, sizeof(path) - 3U))      //在前缀后面写转换后的路径 path + 3U 表示：从数组下标 3 的位置开始写。
    {       //转换失败则填写错误并返回   这里是显式的“请求路径无效”，不会继续进入后面的统一结果映射。
        reply->status = APP_FILE_INVALID;
        reply->backend_error = FR_INVALID_PARAMETER;
        return;
    }
    //三种打开方式  按操作类型分派
    switch (request->operation)
    {
    case APP_FILE_OPEN_READ:
    case APP_FILE_CREATE_NEW:
    case APP_FILE_REPLACE:
        if (s_open[client])     //一个通道不允许重复打开第二个文件
        {       //如果该通道已有文件打开：
            result = FR_TOO_MANY_OPEN_FILES;        //设置错误。
            break;                                  //跳出这个 switch。
        }
        result =                    //选择打开模式
            f_open(file, path,
                   request->operation == APP_FILE_OPEN_READ
                       ? FA_READ
                       : (FA_WRITE | (request->operation == APP_FILE_REPLACE ? FA_CREATE_ALWAYS
                                                                             : FA_CREATE_NEW)));
        if (result == FR_OK)            //成功才更新通道状态
        {
            s_open[client] = true;      //打开成功，标记可用。
            s_writable[client] = request->operation != APP_FILE_OPEN_READ;      //只读打开则 s_writable=false  另外两种打开方式则为 true。
        }
        break;      //结束当前分支
    case APP_FILE_RENAME:           //重命名
    {   //单独的大括号为这个分支里的局部变量提供作用域。
        char target[APP_STORAGE_PATH_BYTES + 4U];
        memcpy(target, path, 3U);
        if ((client == APP_STORAGE_RADIO || client == APP_STORAGE_PC ||
             client == APP_STORAGE_MEDIA) &&
            !s_open[client] && request->size_bytes > 1U &&
            request->size_bytes <= APP_STORAGE_PATH_BYTES &&
            request->data[request->size_bytes - 1U] == 0 &&
            path_to_oem((const char *)request->data, target + 3U, sizeof(target) - 3U))
            result = f_rename(path, target);
        break;
    }
    case APP_FILE_DIR_OPEN:
        result = s_dir_open[client] ? FR_TOO_MANY_OPEN_FILES : f_opendir(&s_dirs[client], path);
        if (result == FR_OK)
            s_dir_open[client] = true;
        break;
    case APP_FILE_DIR_NEXT:
        if (s_dir_open[client])
        {
            FILINFO info;
            result = f_readdir(&s_dirs[client], &info);
            if (result == FR_OK)
            {
                if (!path_from_oem(info.fname, (char *)reply->data, sizeof(reply->data)))
                    result = FR_INVALID_PARAMETER;
                else
                {
                    count = (UINT)strlen((char *)reply->data);
                    reply->directory = (info.fattrib & AM_DIR) != 0U;
                }
            }
        }
        else
            result = FR_INVALID_OBJECT;
        break;
    case APP_FILE_DIR_CLOSE:
        result = s_dir_open[client] ? f_closedir(&s_dirs[client]) : FR_INVALID_OBJECT;
        s_dir_open[client] = false;
        break;
    case APP_FILE_MKDIR:
        result = f_mkdir(path); /* FR_EXIST交由调用者处理，不掩盖同名普通文件。 */
        break;
    case APP_FILE_CLOSE:
        result = s_open[client] ? f_close(file) : FR_INVALID_OBJECT;
        /* 失败关闭也不继续使用这个FIL；错误由调用方决定恢复/重开。 */
        s_open[client] = false;
        break;
    default:
        if (!s_open[client])
        {
            result = FR_INVALID_OBJECT;
            break;
        }
        switch (request->operation)
        {
        case APP_FILE_READ:
            result = f_read(file, reply->data, request->size_bytes, &count);
            break;
        case APP_FILE_READ_AT:
            result = request->offset_bytes <= f_size(file) ? f_lseek(file, request->offset_bytes)
                                                           : FR_INVALID_PARAMETER;
            if (result == FR_OK)
                result = f_read(file, reply->data, request->size_bytes, &count);
            break;
        case APP_FILE_READ_BULK:
        case APP_FILE_READ_AT_BULK:
        {
            uintptr_t address = (uintptr_t)request->read_buffer;
            unsigned remaining = request->size_bytes;
            bool direct;
            if ((client != APP_STORAGE_AUDIO && client != APP_STORAGE_MEDIA) ||
                !address || !remaining || remaining > APP_STORAGE_BULK_BYTES ||
                address > UINTPTR_MAX - remaining) {
                result = FR_INVALID_PARAMETER;
                break;
            }
            /* F427 SDIO DMA cannot access CCM. The complete range, not just its
             * first address, must be aligned ordinary SRAM for direct f_read.
             * CPU-only CCM destinations reuse the existing SRAM reply scratch.
             * 现有diskio只检测对齐，故绝不把对齐的CCM地址直接传给FatFs。 */
            direct = bulk_dma_destination(address, remaining);
            result = request->operation == APP_FILE_READ_AT_BULK
                         ? (request->offset_bytes <= f_size(file)
                                ? f_lseek(file, request->offset_bytes) : FR_INVALID_PARAMETER)
                         : FR_OK;
            if (result != FR_OK) break;
            if (direct) {
                result = f_read(file, request->read_buffer, remaining, &count);
                break;
            }
            count = 0U;
            while (remaining) {
                UINT part = 0U;
                unsigned batch = remaining > APP_STORAGE_BLOCK_BYTES ? APP_STORAGE_BLOCK_BYTES : remaining;
                result = f_read(file, reply->data, batch, &part);
                if (part > batch) { result = FR_DISK_ERR; break; }
                if (part) memcpy(request->read_buffer + count, reply->data, part);
                count += part;
                remaining -= part;
                if (result != FR_OK || part != batch) break;
            }
            break;
        }
        case APP_FILE_WRITE:
            result = f_write(file, request->data, request->size_bytes, &count);
            if (result == FR_OK && count != request->size_bytes)
                result = FR_DENIED;
            break;
        case APP_FILE_WRITE_BULK:
            /* 保留整个批次给FatFs形成多扇区CMD25，不能拆成512B；CCM无DMA通路。
             * The immutable loan stays owned until the synchronous f_write returns. */
            if (client != APP_STORAGE_AUDIO || !s_writable[client] ||
                request->size_bytes > APP_STORAGE_BULK_BYTES ||
                !bulk_dma_destination((uintptr_t)request->write_buffer, request->size_bytes))
                result = FR_INVALID_PARAMETER;
            else {
                result = f_write(file, request->write_buffer, request->size_bytes, &count);
                if (result == FR_OK && count != request->size_bytes) result = FR_DENIED;
            }
            break;
        case APP_FILE_SEEK:
            /* 不隐式扩展文件，避免FatFs大范围分配阻塞；追加使用当前EOF。 */
            result = request->offset_bytes <= f_size(file) ? f_lseek(file, request->offset_bytes)
                                                           : FR_INVALID_PARAMETER;
            break;
        case APP_FILE_SYNC:
            result = s_writable[client] ? f_sync(file) : FR_OK;
            break;
        default:
            break;
        }
        break;
    }
    reply->backend_error = (uint32_t)result;
    reply->size_bytes = (uint16_t)count;
    reply->file_size_bytes = s_open[client] ? (uint32_t)f_size(file) : 0U;
    reply->status = result == FR_OK      ? APP_FILE_OK
                    : result == FR_EXIST ? APP_FILE_EXISTS
                                         : APP_FILE_BACKEND_ERROR;
}
