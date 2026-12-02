/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_storage.h
 * ZH: SD文件请求邮箱与卷状态。请求按值复制；generation区分不同挂载周期；磁盘操作不占用邮箱锁。
 * EN: SD request mailboxes and volume state.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_STORAGE_H
#define APP_STORAGE_H
#include <stdbool.h>
#include <stdint.h>
#define APP_STORAGE_BLOCK_BYTES 512U
#define APP_STORAGE_BULK_BYTES 4096U /* Bounded borrowed read/write batch; no full-image transaction. */
#define APP_STORAGE_PATH_BYTES 96U
/* 每个通道仅允许一个调用者和一个打开的文件；通道不是文件系统句柄。 */
typedef enum
{
    APP_STORAGE_AUDIO,
    APP_STORAGE_MEDIA,
    APP_STORAGE_SETTINGS,
    APP_STORAGE_UPDATE, /* storage-task update worker only; no public mailbox submissions */
    APP_STORAGE_FONT,   /* UI-owned asynchronous glyph loader, independent of photos. */
    APP_STORAGE_LIFE,
    APP_STORAGE_CLOUD, /* links-owned read-only upload source */
    APP_STORAGE_RADIO, /* links-owned file transfer */
    APP_STORAGE_PERSONAL,
    APP_STORAGE_PC, /* UI-owner bounded USB file assistant */
    APP_STORAGE_LYRICS, /* UI-owner read-only LRC loading; independent of audio/media. */
    APP_STORAGE_CLIENT_COUNT
} app_storage_client_t;
typedef enum
{
    APP_FILE_OPEN_READ,
    APP_FILE_CREATE_NEW,
    APP_FILE_READ,
    APP_FILE_WRITE,
    APP_FILE_SEEK,
    APP_FILE_SYNC,
    APP_FILE_CLOSE,
    APP_FILE_MKDIR,
    APP_FILE_READ_AT, /* offset + READ in one storage transaction. */
    APP_FILE_DIR_OPEN,
    APP_FILE_DIR_NEXT, /* data=UTF-8 name, size excludes NUL; offset reply not used. */
    APP_FILE_DIR_CLOSE,
    APP_FILE_REPLACE, /* Restricted owners/paths; persistent records use redundant CRC copies. */
    APP_FILE_RENAME,  /* RADIO/PC/MEDIA: source path, destination UTF-8 incl NUL. */
    APP_FILE_READ_BULK, /* AUDIO/MEDIA only: sequential read into borrowed read_buffer. */
    APP_FILE_READ_AT_BULK, /* AUDIO/MEDIA only: offset then bounded read into read_buffer. */
    APP_FILE_WRITE_BULK /* AUDIO only: one bounded write from an immutable SRAM loan. */
} app_file_operation_t;
typedef enum
{
    APP_FILE_OK,
    APP_FILE_NO_MEDIA,
    APP_FILE_STALE_MEDIA,
    APP_FILE_INVALID,
    APP_FILE_EXISTS,
    APP_FILE_BACKEND_ERROR,
    APP_FILE_BUSY /* 实时音频占用期间拒绝新的显式写业务；后台配置仍由owner延期保存。 */
} app_file_status_t;
typedef struct
{
    app_file_operation_t operation;
    uint32_t generation; /* 从 app_runtime_storage_read 获取，防止旧请求写入新插入的卡。 */
    uint32_t offset_bytes;
    uint16_t size_bytes;
    char path[APP_STORAGE_PATH_BYTES]; /* 相对路径，例如 voice/REC0001.wav。 */
    uint8_t data[APP_STORAGE_BLOCK_BYTES];
    /* Only BULK reads use this pointer. After submit succeeds the caller must retain
     * the writable region until take, including timeout/stop/media-change cleanup.
     * Storage owns writes during that interval. CCM is copied through SRAM, never DMA.
     * 批读目的区在成功入队至取回回复期间禁止释放或复用；超时不等于底层已停止。 */
    uint8_t *read_buffer;
    /* WRITE_BULK only: 1..4096 bytes in 4-byte-aligned DMA SRAM. From successful
     * submit until take, the caller must not modify/reuse the entire source;
     * timeout/stop/media change never returns ownership before the reply.
     * 批写借用只读源；报文按值复制指针，不复制这段数据。CCM不接受直接批写。 */
    const uint8_t *write_buffer;
} app_file_request_t;
typedef struct
{
    app_file_status_t status;
    uint32_t generation;
    uint32_t backend_error;
    uint32_t file_size_bytes;
    uint16_t size_bytes; /* READ/WRITE/BULK实际完成数量；BULK数据在借用区，data无意义。 */
    bool directory;
    uint8_t data[APP_STORAGE_BLOCK_BYTES];
} app_file_reply_t;
/* 启动时调用一次，先于所有工作任务。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: SD文件请求邮箱与卷状态：启动/初始化（app_storage_start）。
 * EN: SD request mailboxes and volume state: start/initialize (app_storage_start).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_storage_start(void);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: SD文件请求邮箱与卷状态：校验有效性（app_storage_path_valid）。
 * EN: SD request mailboxes and volume state: validate (app_storage_path_valid).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_storage_path_valid(const char *path);
/* 任务上下文，非阻塞。成功后立即允许复用 request；失败表示无效参数或通道忙。
 * submit 成功不代表操作成功；必须 take 回复后才可发下一项。
 * 请求和回复均按值复制；超时方仍须取走回复，不允许将正在执行的写操作假装取消。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 复制文件请求到空闲邮箱；成功仅表示入队，不表示文件操作完成。
 * EN: Copy a request into an idle mailbox; acceptance does not mean file I/O completed.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_storage_submit(app_storage_client_t client, const app_file_request_t *request);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 只取走已完成邮箱中的回复，随后通道才重新可用。
 * EN: Consume a completed reply before the mailbox can be reused.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_storage_take(app_storage_client_t client, app_file_reply_t *reply);
/* 文件事务耗时与延期统计；区别于底层SD单次传输，也不把零错误当成低延迟。 */
typedef struct
{
    uint32_t transactions, last_ms, max_ms, audio_max_ms, deferred;
    uint8_t last_client, last_operation, slow_client, slow_operation;
    bool audio_read_open; /* 已建立的只读音频文件会话；不等于当前DMA正在发声。 */
    bool audio_write_open; /* 录音文件也需要保护，自己的顺序写入仍由同一owner执行。 */
} app_storage_diag_t;
bool app_storage_diag_read(app_storage_diag_t *out); /* 非阻塞复制缓存，不触碰FatFs或SD。 */
#endif
