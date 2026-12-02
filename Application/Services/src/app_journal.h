/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_journal.h
 * ZH: 双副本持久化事务。序号选择新记录，CRC检错，同步关闭后读回；保存期间的新修改不能被旧快照清除。
 * EN: Two-record persistence journal.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_JOURNAL_H /* 头文件保护入口，同一编译单元重复包含时不再定义一次结构体。 */
#define APP_JOURNAL_H /* 首次包含时登记保护宏，后续包含跳过到endif。 */
#include "app_storage.h" /* 持久化状态机通过存储请求邮箱工作，需要通道和请求类型，不直接依赖FatFs。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 双副本持久化事务中的辅助函数 bool；具体数据流见下面的调用和返回分支。
 * EN: Helper bool in Two-record persistence journal; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
typedef bool (*app_journal_validate_fn)(const void *); /* 验证函数指针：接收只读记录地址，业务模块检查格式/CRC等并返回bool；泛型journal不认识每种记录布局。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 双副本持久化事务中的辅助函数 void；具体数据流见下面的调用和返回分支。
 * EN: Helper void in Two-record persistence journal; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
typedef void (*app_journal_seal_fn)(void *, uint32_t); /* 封装函数指针：允许修改记录副本并写入指定序号/校验；第二参数uint32_t是要写的新序号。 */
/* UI-owner reusable double-record journal. No pointers cross storage requests. */
typedef struct /* 定义一份持久化实例，设置/笔记等可各持有一个，不共享同一组状态变量。 */
{
    app_storage_client_t channel; /* 本实例使用哪个存储邮箱，文件操作完成从同一通道取回。 */
    const char *paths[2]; /* 两个持久化文件的路径地址，字符串本身必须比journal活得久，初始化只保存指针不复制。 */
    void *value, *copy; /* value指向业务当前值，copy指向固定工作副本；二者必须是不同的有效缓冲，大小至少bytes。 */
    unsigned bytes; /* 一份完整记录的字节数，决定读写总量和文件长度校验。 */
    app_journal_validate_fn validate; /* 业务校验回调，用于判定读回的记录是否有效。 */
    app_journal_seal_fn seal; /* 业务封装回调，用于给待写副本填格式/序号/CRC等信息。 */
    unsigned state, slot, active, offset, revision, save_revision; /* state是流程阶段；slot是本次访问副本；active是已接受的副本；offset是分块进度；revision是内存编辑版本；save_revision是本次写入快照版本。 */
    uint32_t generation, sequence, changed_at; /* generation是SD挂载代次；sequence是磁盘记录新旧序号；changed_at是延迟保存的时间基准，三者不可混用。 */
    bool pending, seen, loaded, dirty, error, valid, failed; /* pending表示请求待回复；seen表示已见当前卷；loaded表示加载流程完成；dirty表示未保存修改；error为最近保存失败；valid为已有可信副本；failed为当前多步事务失败。 */
} app_journal_t; /* 结构体类型结束；包含指针，因此浅拷贝实例并不会复制业务缓冲。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 双副本持久化事务：初始化（app_journal_init）。
 * EN: Two-record persistence journal: initialize (app_journal_init).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_journal_init(app_journal_t *j, app_storage_client_t channel, const char *a, const char *b, /* 初始化接口接受实例、专用通道与两个固定路径；调用方负责路径长度和寿命。 */
                      void *value, void *copy, unsigned bytes, app_journal_validate_fn validate, /* 交入业务内存、工作副本、完整长度和校验方法；不是让journal动态malloc。 */
                      app_journal_seal_fn seal); /* 最后交入封装回调，负责业务记录格式，journal只协调流程。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 双副本持久化事务中的辅助函数 app_journal_changed；具体数据流见下面的调用和返回分支。
 * EN: Helper app_journal_changed in Two-record persistence journal; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_journal_changed(app_journal_t *j); /* 业务编辑后调用，标脏并增加revision，防异步保存误清新修改。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 推进加载/写入/同步/关闭/读回状态；保存的是快照，revision变化时保留新的dirty。
 * EN: Advance load/write/sync/close/readback; a changed revision keeps newer edits dirty.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_journal_step(app_journal_t *j); /* 周期推进一步，不需要一次阻塞完成所有磁盘操作。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 双副本持久化事务：判断空闲状态（app_journal_idle）。
 * EN: Two-record persistence journal: check idle state (app_journal_idle).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_journal_idle(const app_journal_t *j); /* 查询是否没有待回复且可安全视作空闲；无SD但仍dirty也可能返回true，不等于数据已落盘。 */
#endif /* 结束头文件保护条件。 */
