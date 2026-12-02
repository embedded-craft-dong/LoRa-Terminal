/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_storage_service.c
 * ZH: SD文件请求邮箱与卷状态。请求按值复制；generation区分不同挂载周期；磁盘操作不占用邮箱锁。
 * EN: SD request mailboxes and volume state.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
/*它不是直接操作 SDIO 寄存器的驱动，也不是 FatFs 本身，而是整个工程的“文件操作调度员”*/
//工程里很多模块都要访问 SD 卡：
/*音频：写录音
照片：读图片
字体：读中文字形
设置：保存配置
网络：读取要上传的文件
升级：读取固件*/        //如果每个任务都直接调用文件系统，就需要处理复杂的并发访问、插拔卡和休眠协调。
//本工程采用：
/*业务任务提交请求
        ↓
各自的请求邮箱
        ↓
存储任务统一执行文件操作
        ↓
结果写回各自邮箱
        ↓
业务任务取走结果*/
/*每个通道同一时间只放一笔请求。
提交成功，只代表请求已接收，不代表文件操作成功。
必须取走回复，这个通道才能再接下一笔请求。*/
/*显示刷新	                    文件请求
借用调用者的像素缓冲	    复制调用者的请求内容
完成后调用回调	            完成后等待调用者来取回复
缓冲在完成前不能复用	    请求提交成功后，原请求变量可以复用
*/
//通道不是文件路径，也不是文件句柄
//当前有 10 个通道编号：    可以把通道理解为“某个业务专用的服务窗口”。
/*编号	        用途
0           AUDIO，音频
1           MEDIA，媒体
2           SETTINGS，设置
3           UPDATE，升级内部工作器      UPDATE 通道不接受公开邮箱提交，供存储任务内部的升级工作器使用。
4           FONT，字体
5           LIFE，笔记/生活记录
6           CLOUD，云上传文件来源
7           RADIO，无线文件传输
8           PERSONAL，个人数据
9           PC，电脑文件助手  */
#include "app_runtime.h" /* 借runtime发布卷快照、报告存储任务进展，不把文件句柄暴露给UI。 */
#include "app_platform.h" /* 使用卡检测、时间和故障入口，这些硬件动作由平台实现。 */
#include "app_storage.h" /* 取得文件请求、回复、通道与状态契约，本服务据此调度。 */
#include "app_storage_port.h"
#include "app_usb_storage.h" /* 引入底层挂载/卸载/执行接口，真正FatFs调用在平台层，服务只协调拥有权。 */
#include "cmsis_os2.h" /* 提供邮箱互斥锁与任务等待API。 */
#include "app_power.h" /* 与休眠握手协调，等其他业务停稳再卸载SD。 */
#include "app_update_internal.h" /* 升级工作器只能由存储任务推进，因此包含内部接口，不开放外部UPDATE邮箱。 */
#include <string.h> /* 为路径字符串比较、长度检查及回复清零提供声明。 */
/*IDLE → QUEUED → RUNNING → DONE → IDLE
   提交       执行       完成      取回复*/
typedef enum /* 枚举描述一个通道的生命周期，不是SD卡挂载状态；两种状态不要混用。 */
{
    SLOT_IDLE,          //空闲，可以提交。 /* 邮箱可接新请求的唯一状态，默认静态零初始化也得到此枚举值。 */
    SLOT_QUEUED,        //请求已进入邮箱，尚未执行。 /* 请求已复制进邮箱但尚未执行；submit成功到此，不代表写卡成功。 */
    SLOT_RUNNING,       //存储任务正在执行。 /* 存储任务已取走请求并在执行；生产者不能覆盖它，消费者也不能提前拿结果。 */
    SLOT_DONE           //已经有结果，但调用者还没有取走 /* 结果可取但邮箱还不能接下一笔，必须take消费后回IDLE。 */
} slot_state_t; /* 将上述四种生命周期命名slot_state_t，用于每个邮箱自己的state字段。 */
typedef struct      //一个邮箱里面有什么 /* 把一条请求和其结果与生命周期放在同一对象，保持一通道最多一笔未消费事务。 */
{
    slot_state_t state;             //当前状态。 /* 控制这个邮箱能否提交/执行/取回复，所有跨任务修改需要持s_lock。 */
    union { /* QUEUED时存请求，RUNNING已复制到工作器栈，DONE时才存回复；两者不会同时存活。 / State-separated lifetimes. */
        app_file_request_t request; /* 请求仍按值复制，调用者可复用原对象。 / Copied request. */
        app_file_reply_t reply; /* 完成后覆盖请求，take前一直保留。 / Reply replaces the consumed request. */
    } payload;
} storage_slot_t; /* 为邮箱对象命名storage_slot_t。 */
static storage_slot_t s_slots[APP_STORAGE_CLIENT_COUNT];        //每个通道一个邮箱 /* 为每个业务通道分配固定一个邮箱，避免运行中反复分配请求内存。 */
static osMutexId_t s_lock;                                      //邮箱互斥锁  其他任务会提交、取回复，存储任务会取请求、写回复。这些操作可能交错，因此修改共享邮箱时要用锁。 /* 所有邮箱共享短时互斥锁；锁不应覆盖耗时FatFs操作，否则别的业务连提交都被磁盘阻塞。 */
static app_storage_snapshot_t s_snapshot;                       //当前存储卷状态 /* 存储任务拥有的当前卷状态，向runtime发布副本给其他任务读。 */
static bool s_previous_present;                                 //上次是否检测到卡 /* 记住上次检测到的插卡状态，才能识别新插入和拔出边沿。 */
static uint32_t s_retry_ms;                                     //挂载重试时间基准 /* 最近挂载尝试的毫秒基准，用于失败后5秒再试，避免每2tick反复挂载。 */
static uint16_t s_media_read_done; /* 分片之间缓存仍属存储；只在最终回复归还。 / Preserve borrowed lifetime. */
static bool s_usb_owned;
/* 仅storage owner修改文件模式；录放音都按已成功打开的SD文件保护，不猜测UI状态。 */
static bool s_audio_read_open, s_write_open[APP_STORAGE_CLIENT_COUNT];
static app_storage_diag_t s_diag; /* 持s_lock发布/读取，计时不占用邮箱锁。 */

static void file_modes_reset(void)
{
    s_audio_read_open = false; /* 换代后旧文件句柄不能继续阻止新介质写入。 */
    memset(s_write_open, 0, sizeof(s_write_open));
    osMutexAcquire(s_lock, osWaitForever);
    s_diag.audio_read_open = false;
    s_diag.audio_write_open = false;
    osMutexRelease(s_lock);
}

static bool request_may_write(unsigned client, app_file_operation_t operation)
{
    /* 可写FIL的READ/SEEK/重新OPEN也不能绕过保护：后端可能冲刷其脏缓存。 */
    if (s_write_open[client]) return true;
    return operation == APP_FILE_CREATE_NEW || operation == APP_FILE_REPLACE ||
           operation == APP_FILE_WRITE || operation == APP_FILE_WRITE_BULK || operation == APP_FILE_SYNC ||
           operation == APP_FILE_MKDIR || operation == APP_FILE_RENAME;
}

static void file_mode_complete(unsigned client, app_file_operation_t operation, app_file_status_t status)
{
    if (operation == APP_FILE_CLOSE)
    {
        s_write_open[client] = false; /* 当前后端在关闭失败时也撤销FIL，不保留失效句柄。 */
        if (client == APP_STORAGE_AUDIO) s_audio_read_open = false;
    }
    else if (status == APP_FILE_OK && (operation == APP_FILE_OPEN_READ ||
             operation == APP_FILE_CREATE_NEW || operation == APP_FILE_REPLACE))
    {
        s_write_open[client] = operation != APP_FILE_OPEN_READ;
        if (client == APP_STORAGE_AUDIO) s_audio_read_open = !s_write_open[client];
    } /* 打开失败保留原模式；当前后端拒绝覆盖已打开句柄。 */
}

bool app_storage_diag_read(app_storage_diag_t *out)
{
    if (!out || !s_lock || osMutexAcquire(s_lock, 0U) != osOK) return false;
    *out = s_diag; /* 只取已发布快照，不访问FatFs或SD。 */
    osMutexRelease(s_lock);
    return true;
}
static unsigned s_next_client;                                  //下轮优先检查哪个通道 /* 轮转起点，下次从上次服务通道的后一个开始，降低固定低编号独占机会。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: SD文件请求邮箱与卷状态：校验有效性（valid_client）。
 * EN: SD request mailboxes and volume state: validate (valid_client).
 * 参数 / Parameters: app_storage_client_t client
 * 返回类型 / Return type: bool
 */
static bool valid_client(app_storage_client_t client)   //这里只判断编号范围，不判断这个通道有没有权限执行某种操作 /* 仅检查编号范围的私有辅助函数，不验证通道具体操作权限。 */
{
    return (unsigned)client < APP_STORAGE_CLIENT_COUNT; //先转无符号，也能把通常的负编号变成一个很大的数，从而拒绝它。 /* 把负枚举值转成较大无符号数，再与通道数比较，一次拒绝负数和上界越界。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: SD文件请求邮箱与卷状态：校验有效性（app_storage_path_valid）。
 * EN: SD request mailboxes and volume state: validate (app_storage_path_valid).
 * 参数 / Parameters: const char *path
 * 返回类型 / Return type: bool
 */
bool app_storage_path_valid(const char *path)       //检查一条路径 /* 验证服务允许的相对路径格式，不证明文件存在，也不执行磁盘访问。 */
{       //输入字符串，返回格式是否符合本服务的要求。
    unsigned i, segment = 0U;       //准备字符下标与路径段长度 /* i扫描字节；segment保存当前两斜杠之间的字节数，用于拒绝空段、点和双点。 */
    if (!path || !path[0] || path[0] == '/')        //遇到 /，就结束一段。 三种情况拒绝：空指针、空字符串、开头是 / /* 短路拒绝空指针、空字符串和以/开头的绝对路径；先判空才能安全读path[0]。 */
        return false;   //因此这里要求的是相对路径，例如：voice/REC0001.wav  不是：/voice/REC0001.wav /* 格式前提失败，直接返回false，没有打开任何文件。 */
    for (i = 0U; i < APP_STORAGE_PATH_BYTES; ++i)       //最多扫描 96 字节 /* 最多扫描APP_STORAGE_PATH_BYTES个字节，要求缓冲在这范围可读并能遇到合法零结束。 */
    {       //如果在这 96 字节内找不到合法结束位置，最后会返回失败。因此正常路径最多使用 95 个内容字节，留一个字节给 '\0'。
        char c = path[i];       //取一个字符 /* 取当前路径字节；UTF-8可能一字多字节，这里不是逐中文字符解码。 */
        if (c == '/' || c == '\0')//是否遇到段末尾   /：后面还有下一段。     '\0'：整个字符串结束 /* 斜杠或零是段的结束位置，必须在此判断刚才那一段是否允许。 */
        {
            if (!segment || (segment == 1U && path[i - 1U] == '.') || /* 空段被拒绝；长度恰好1且上一字节为点也拒绝。&&短路确保i-1只在至少有一个字节时读取。 */
                (segment == 2U && path[i - 1U] == '.' && path[i - 2U] == '.'))  //拒绝空段、. 和 .. /* 长度2且末两字节是双点则拒绝路径回退；短路也保护i-2不在不足两字节时访问。 */
                return false; /* 任一非法段使整条路径失败，不能跳过后继续使用。 */
            /*在这个分支里，c 只可能是 / 或 '\0'。
            !c 成立，说明是 '\0'，整个路径检查完毕。*/
            if (!c) //合法到达字符串结束，返回成功 /* 本分支c只可能是斜杠或零；!c代表已经到字符串末尾。 */
                return true; /* 最后一段合法且遇到零，整条路径可接受；不意味着操作权限也通过。 */
            segment = 0U;   //开始计算下一段  如果刚才遇到的是 /，清空段长度，继续检查下一段。 /* 遇到斜杠后清段长度，下一普通字节开始新段。 */
        }
        else        //普通字符的检查 /* 未遇到分隔/结束，就按普通路径字节验证。 */
        {
            if ((unsigned char)c < 32U || c == ':' || c == '\\' || c == '*' || c == '?' || c == '"')    //拒绝数值小于 32 的控制字符和如上。 /* 转换unsigned char再比32，避免有符号char把UTF-8高位字节误判控制字符；同时拒绝冒号、反斜杠、通配符和双引号。 */
                return false; /* 不接受该字节，整个路径失败，不静默替换字符。 */
            ++segment;      //这个字符通过，当前段长度加 1。 /* 记录当前段多了一个有效字节，供段末检查使用。 */
        }
    }
    return false;           //扫描完仍没合法结束，拒绝   例如路径数组塞满 96 个字节，却没有字符串结束符，就到这里。 /* 最大长度内始终没合法结束，返回false；允许内容至多容量减1，为零终止留位置。 */

}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: SD文件请求邮箱与卷状态：启动/初始化（app_storage_start）。
 * EN: SD request mailboxes and volume state: start/initialize (app_storage_start).
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: osMutexNew
 */
bool app_storage_start(void) /* 仅创建邮箱同步资源，真正挂载SD在存储任务的service_step，不把二者混成一步。 */
{
    const osMutexAttr_t attr = {.name = "storage_mailboxes", .attr_bits = osMutexPrioInherit};  //初始化邮箱锁 osMutexPrioInherit 是优先级继承。 /* 创建具优先级继承的互斥锁，保护短邮箱操作；并不让慢卡执行本身变快。 */
    /*高优先级任务被低优先级持锁任务挡住时，系统可以临时提高持锁任务的优先级，让它尽快完成并释放锁*/  //它不是保证磁盘更快，而是缓解锁竞争中的优先级倒置问题。
    /*osMutexRecursive 递归互斥锁 **同一个任务可以多次 `osMutexAcquire` 拿锁，不会死锁**，内部维护计数器，拿一次 + 1，释放一次 - 1；必须释放相同次数锁才真正解开*/
    /*osMutexRobust 健壮互斥锁 **如果持有锁的任务意外崩溃 / 退出，RTOS 会自动把这个 mutex 标记为 “受损”，下一个获取锁的任务会拿到特殊错误码，不会永久卡死锁*/ /* 原注释关于osMutexRobust与当前适配不符：本工程CMSIS-FreeRTOS适配在osMutexNew中拒绝Robust标志，不能按POSIX受损锁错误码理解；这里只启用了PrioInherit。 */
    if (s_lock)     //拒绝重复初始化  已有锁就不再创建第二把。 /* 已有锁时拒绝重复初始化，避免创建第二把锁把原请求状态割裂。 */
        return false; /* 返回false不是幂等成功，runtime启动流程必须保证仅调用一次。 */
    s_lock = osMutexNew(&attr);     //创建互斥锁 /* 向RTOS申请锁对象，NULL意味着资源不足或创建失败。 */
    return s_lock != NULL;          //返回是否创建成功 /* 检查实际句柄是否建立；不代表SD存在或挂载成功。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 复制文件请求到空闲邮箱；成功仅表示入队，不表示文件操作完成。
 * EN: Copy a request into an idle mailbox; acceptance does not mean file I/O completed.
 * 参数 / Parameters: app_storage_client_t client, const app_file_request_t *request
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: valid_client, app_storage_path_valid, strlen, strcmp, osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_storage_submit(app_storage_client_t client, const app_file_request_t *request) //业务任务提交请求 ：哪个业务通道。一张填写好的请求表。 /* 对客户端提供非阻塞提交：将请求复制进专用邮箱，true只表示已接受，结果要再take。 */
{   //true → 请求已被邮箱接收       false → 本次没有接收
    bool accepted = false;  //默认还没有接收 /* 默认未接受，只有后面拿到空闲槽并复制完成才改true。 */
    bool bulk = request && (request->operation == APP_FILE_READ_BULK ||
                            request->operation == APP_FILE_READ_AT_BULK);
    bool write_bulk = request && request->operation == APP_FILE_WRITE_BULK;
    if (!s_lock || !valid_client(client) || client == APP_STORAGE_UPDATE || !request ||//依次拒绝： 存储服务尚未初始化。通道编号无效。外部提交到 UPDATE 专用通道。请求指针为空。 /* 先保证服务存在、通道合法且不是内部UPDATE、请求指针有效，后续才能解引用request并索引邮箱。 */
        (unsigned)request->operation > APP_FILE_WRITE_BULK ||//操作编号超出当前枚举范围。 /* 操作枚举转无符号后检查上界，防负值或未知指令进入底层。 */
        (!bulk && !write_bulk && request->size_bytes > APP_STORAGE_BLOCK_BYTES) ||
        (write_bulk && (client != APP_STORAGE_AUDIO || !request->write_buffer ||
                       !request->size_bytes || request->size_bytes > APP_STORAGE_BULK_BYTES ||
                       (uintptr_t)request->write_buffer > UINTPTR_MAX - request->size_bytes)) ||
        (bulk && ((client != APP_STORAGE_AUDIO && client != APP_STORAGE_MEDIA) ||
                  !request->read_buffer || !request->size_bytes ||
                  request->size_bytes > APP_STORAGE_BULK_BYTES ||
                  (uintptr_t)request->read_buffer > UINTPTR_MAX - request->size_bytes)))//单次数据长度超过 512 字节。 /* 所有事务的数据字节数不得超过固定块容量；这也是后面复制/执行的边界。 */
        return false;       //这些 || 同样有短路作用，保证空请求指针时不会继续访问其字段。 /* 参数阶段失败立即拒绝，不改邮箱，也不占用锁。 */
    if ((request->operation == APP_FILE_OPEN_READ || request->operation == APP_FILE_CREATE_NEW ||   //需要路径的操作，检查路径 /* 这些操作会使用path，因此需要路径校验；读已有句柄数据等操作不在此列表。 */
         request->operation == APP_FILE_MKDIR || request->operation == APP_FILE_DIR_OPEN || //需要路径的包括：打开文件 新建文件 创建目录 打开目录 覆盖式打开文件 重命名 /* 创建目录和打开目录也需要合法相对路径。 */
         request->operation == APP_FILE_REPLACE || request->operation == APP_FILE_RENAME) && /* 替换与重命名源路径同样检查；此处结束操作类别OR组，再与下一行非法路径条件联合。 */
        !app_storage_path_valid(request->path)) /* 被列出的路径操作若路径不合法，进入拒绝分支。 */
        return false; /* 拒绝格式错误，不在后台修正或截断路径。 */
    if (request->operation == APP_FILE_RENAME &&    //重命名的额外检查     /* 重命名还涉及目标路径和权限，单独增加更严格校验。 */
        ((client != APP_STORAGE_RADIO && client != APP_STORAGE_PC && client != APP_STORAGE_MEDIA) ||    //只有 RADIO、PC、MEDIA 通道允许重命名。 /* 只允许RADIO、PC、MEDIA三类通道请求重命名；这是业务权限白名单，不是通道编号验证。 */
         request->size_bytes < 2 || request->size_bytes > APP_STORAGE_PATH_BYTES ||    //新路径占 2～96 字节。至少一个内容字符加一个结束符 /* 目标路径存于data，长度须在2到路径容量之间，包含至少一字节名字和一个零结尾。 */
         request->data[request->size_bytes - 1] != 0 ||                                //声明的最后一个字节必须是零 /* 声明的最后一字节必须为零；上行短路已保证size>=2，避免size-1下溢。 */
         !app_storage_path_valid((const char *)request->data) ||                       //新路径也必须通过路径检查 /* 把data解释为字符数组，再应用同样的相对路径规则，不能允许目标通过..逃逸。 */
         strlen((const char *)request->data) + 1U != request->size_bytes))             //真实字符串长度加结束符，必须恰好等于声明长度      strlen() 不计算结尾的零，所以这里要加 1。 /* strlen不含结尾零，所以加1应等于声明长度；拒绝中间早终止后仍夹带多余字节的目标。 */
        return false; /* 任一重命名额外条件失败就不接收请求。 */
    // 允许范围是：
    /*通道	        此处允许的范围
     SETTINGS	    通过路径检查的路径
     LIFE	        通过路径检查的路径
     PERSONAL	    通过路径检查的路径
     MEDIA	        仅两个天气缓存文件名
      PC	         仅指定接收临时文件路径
    其他通道	        不允许*/
    if (request->operation == APP_FILE_REPLACE && client != APP_STORAGE_SETTINGS && /* REPLACE会覆盖文件，先豁免设置通道，否则继续检查其他获准通道。 */
        client != APP_STORAGE_LIFE && client != APP_STORAGE_PERSONAL && /* 生活与个人记录通道也允许替换；这两行与后面均为AND，全部“不在白名单”才拒绝。 */
        !(client == APP_STORAGE_MEDIA && /* MEDIA不是全路径获准，它只有下一行两个特定天气缓存文件例外。 */
          (!strcmp(request->path, "weather_a.bin") || !strcmp(request->path, "weather_b.bin"))) &&              //strcmp(a, b)字符串相等时返回 0，所以：!strcmp(a, b)表示“两个字符串相等”。 /* strcmp相等返回0，因此!strcmp表示命中weather_a.bin或weather_b.bin，允许轮换缓存写入。 */
        !(client == APP_STORAGE_PC && !strcmp(request->path, "inbox/receive.part"))) /* PC只允许替换指定收件临时文件inbox/receive.part，不给任意文件覆盖权。 */
        return false; /* 落在REPLACE白名单之外则拒绝；这不是完整操作系统级隔离，只是服务入口限制。 */
    if (osMutexAcquire(s_lock, 0U) != osOK)         //尝试立即拿锁   第二个参数 0U 表示不等待。 /* 尝试立即拿邮箱锁，等待参数0表示不阻塞；业务自己决定稍后重试。 */
        return false;           //锁被其他人占着，就立刻返回失败，让业务任务以后再试。 /* 锁竞争也返回false，与参数错误共用布尔失败，调用者无法仅凭此值区分原因。 */
    if (!app_usb_storage_busy() && !s_usb_owned && s_slots[client].state == SLOT_IDLE)     //只有空闲邮箱才能接收  QUEUED、RUNNING、DONE 都不能接新请求。尤其是 DONE：必须先取走旧结果。 /* 只有IDLE才接受，DONE必须先被取走，防止未读结果被下一笔覆盖。 */
    {/*复制内容包括：操作类型
     代次
     偏移和长度
     整块路径数组
     整块数据数组*/     //因此成功提交后，调用者可以修改或复用原请求变量，不会改变邮箱里的副本。
        s_slots[client].payload.request = *request;     //复制整份请求 /* 结构体赋值复制请求的内嵌数组和标量；调用者提交成功后可以复用原请求对象。 */
        s_slots[client].state = SLOT_QUEUED;    //标记已排队 /* 复制完再标为QUEUED，消费者拿锁后看到队列状态时请求已经完整。 */
        accepted = true;                        //标记接收成功 /* 记录接收成功，注意此刻还没有执行FatFs操作。 */
    }
    osMutexRelease(s_lock);                     //释放邮箱锁 /* 无论槽忙还是接收成功都释放锁，为存储任务或其他客户端让出邮箱访问。 */
    return accepted;                            //返回提交结果 /* 返回是否接收，不返回磁盘执行状态。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 只取走已完成邮箱中的回复，随后通道才重新可用。
 * EN: Consume a completed reply before the mailbox can be reused.
 * 参数 / Parameters: app_storage_client_t client, app_file_reply_t *reply
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: valid_client, osMutexAcquire, osMutexRelease
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 */
bool app_storage_take(app_storage_client_t client, app_file_reply_t *reply) //业务任务取走回复 /* 客户端取完成结果；只有取成功才释放该通道，下次才能提交。 */
{
    bool ready = false;                                                     //默认还没有结果可取 /* 默认还没结果，只在DONE分支设为true。 */
    if (!s_lock || !valid_client(client) || !reply || osMutexAcquire(s_lock, 0U) != osOK)   //检查参数并立即尝试拿锁 /* 检查初始化/通道/输出指针，再不等待地拿锁；任一失败都不访问邮箱。 */
        return false;   //失败可能意味着：存储服务尚未初始化。通道编号无效。回复指针为空。锁被其他人占着。 /* 本次取不到，调用者不能使用reply当作新结果。 */
    if (s_slots[client].state == SLOT_DONE)     //必须是 DONE  只有完整回复准备好，才允许取。 /* 只有DONE可读，QUEUED/RUNNING不代表结果有效。 */
    {
        *reply = s_slots[client].payload.reply;             //把回复复制给调用者 /* 先把结果复制到调用方对象，之后才能把邮箱开放给下一笔。 */
        s_slots[client].state = SLOT_IDLE;          //邮箱恢复空闲   这一步之后，才允许下次提交。 注意：邮箱空闲不等于文件被关闭。 /* 消费完成，状态回IDLE；不擦除旧数据也安全，因为下一笔会按状态覆盖。 */
        ready = true;           //标记取到回复 /* 标记这次实际取到了结果；不是表示文件操作本身成功，仍要检查reply.status。 */
    }
    osMutexRelease(s_lock);     //解锁并返回 /* 所有正常路径释放邮箱锁。 */
    return ready; /* 通知调用者是否获得有效新回复。 */
    //还要分清：
    /*take返回true → 成功拿到了结果
    reply.status为OK → 文件操作成功*/
}
/* 单次执行便于主机故障注入；只能由 storage 任务串行调用。锁内绝不访问磁盘。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 检测SD挂载周期并轮转处理一个请求；拒绝旧generation，磁盘执行放在锁外。
 * EN: Detect media changes and process one request fairly; reject stale generations and perform I/O outside the lock.
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_platform_sd_present, app_platform_time_ms, app_runtime_storage_publish, app_storage_port_mount, app_storage_port_unmount, osMutexAcquire, osMutexRelease, memset, app_storage_port_execute, app_platform_fault ...
 * 并发 / Concurrency: 进入共享状态前先检查加锁结果；退出路径要释放。 / Check lock acquisition and release on exit paths.
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
/* Entered only between completed disk transactions by the sole storage owner.
 * Publishing a cancellation returns every borrowed source/destination: no DMA can still
 * access it. Consumers may take their reply later; no callback is invoked here. */
static bool usb_storage_step(bool present)
{
    unsigned i;
    if(!s_usb_owned && app_usb_storage_wants_card())
    {
        uint32_t error;
        if(osMutexAcquire(s_lock,osWaitForever)!=osOK) return true;
        s_usb_owned=true;s_snapshot.state=APP_STORAGE_ABSENT;
        s_snapshot.error=0U;++s_snapshot.generation;
        for(i=0U;i<APP_STORAGE_CLIENT_COUNT;++i)
        {
            if(s_slots[i].state==SLOT_QUEUED)
            {
                memset(&s_slots[i].payload.reply,0,sizeof(app_file_reply_t));
                s_slots[i].payload.reply.status=APP_FILE_STALE_MEDIA;
                s_slots[i].payload.reply.generation=s_snapshot.generation;
                s_slots[i].state=SLOT_DONE;
            }
        }
        s_media_read_done=0U;
        osMutexRelease(s_lock);
        file_modes_reset(); /* USB接管取消延期请求后，旧本地句柄全部失效。 */
        app_runtime_storage_publish(&s_snapshot);
        app_update_step(&s_snapshot,false);
        error=present?app_storage_port_share():1U;
        if(!present) app_storage_port_unmount();
        app_usb_storage_claim(error);
    }
    if(!s_usb_owned) return false;
    app_usb_storage_worker(present);
    if(app_usb_storage_can_release())
    {
        app_usb_storage_released();s_usb_owned=false;
        s_previous_present=false; /* Fresh mount even though the card never moved. */
        return false;
    }
    return true;
}

void app_storage_service_step(void)     //检查插拔卡与挂载 /* 存储拥有者执行的一小步：检查介质，再最多服务一个邮箱，再推进内部升级。其他任务不能并发调用它。 */
{
    bool present = app_platform_sd_present();       //读取本轮基础信息  SD卡是否在位 /* 读取当前卡检测，物理有卡不等于文件系统已挂载成功。 */
    uint32_t now_ms = app_platform_time_ms();       //当前时间。 /* 本轮统一时间基准，用于挂载重试间隔。 */
    unsigned n;         //后面遍历通道用的下标。 /* 扫描通道的循环计数，不保留为跨轮状态。 */
    if (usb_storage_step(present)) return;
    if (present && (!s_previous_present || (s_snapshot.state == APP_STORAGE_ERROR &&//什么时候尝试挂载？当前有卡并且满足以下之一：上次没卡 或者上次挂载失败且距离重试基准至少5秒 /* 新检测到卡立即挂载；已有卡但状态ERROR时还需下一行重试间隔成立。 */
                                            (uint32_t)(now_ms - s_retry_ms) >= 5000U))) /* 距上次尝试至少5秒才重试，减少坏卡造成的高频挂载压力。 */
    {
        s_snapshot.state = APP_STORAGE_MOUNTING;        //先标记挂载中 /* 先把状态设MOUNTING，其他任务可区分正在挂载与无卡。 */
        app_runtime_storage_publish(&s_snapshot);       //发布状态  其他任务可以读取到“挂载中”，UI 也可以显示对应文字。 /* 发布挂载中快照，不让UI在整个挂载过程只看到旧READY状态。 */
        file_modes_reset(); /* 首次挂载及错误重试均建立新文件会话。 */
        s_snapshot.error = app_storage_port_mount();    //真正执行挂载  调用平台 FatFs 适配。 /* 实际调用底层挂载并保存其错误码；这是磁盘操作，可能耗时。 */
        s_snapshot.state = s_snapshot.error == 0U ? APP_STORAGE_READY : APP_STORAGE_ERROR;  //更新最终挂载状态 /* 0映射READY，其他映射ERROR；不凭卡检测直接宣布就绪。 */
        ++s_snapshot.generation;        //代次加一  这是防止旧请求误用新存储环境的关键。 ex： /* 每次挂载尝试增加卷代次，即使失败也让旧请求无法误用新介质周期。 */
        /*第7代卡环境下产生请求
            → 拔卡、重新挂载
            → 当前代次变为9
            → 第7代请求不能继续执行 */
        s_retry_ms = now_ms;        //记录重试时间基准  使用本轮开始时记录的时间，供后续失败重试间隔判断。 /* 记下本次尝试的时间，供下一次5秒重试使用。 */
        app_runtime_storage_publish(&s_snapshot);       //发布挂载结果 /* 发布最终挂载结果与新generation。 */
    }
    else if (!present && s_previous_present)        //检测到拔卡  当前没卡、上次有卡，说明发生了移除。 /* 先前有卡而现在没卡，识别拔卡边沿，避免每轮都重复卸载。 */
    {   //卸载并发布
        app_storage_port_unmount();             //让底层存储卷和旧句柄失效。 /* 让平台关闭/清理卷与句柄，停止旧介质访问。 */
        file_modes_reset(); /* 拔卡立即解除延期门控，旧请求仍由generation/NO_MEDIA归还。 */
        s_snapshot.state = APP_STORAGE_ABSENT;              //状态设为无卡 /* 对外状态变ABSENT。 */
        s_snapshot.error = 0U;                  //清除快照里的错误码。 /* 无卡不是沿用上次挂载错误码，此处清零错误字段。 */
        ++s_snapshot.generation;                //代次增加。 /* 拔卡也切换代次，使旧请求即使后来插同一张卡也不能继续当有效。 */
        app_runtime_storage_publish(&s_snapshot);               //发布新状态 /* 发布拔卡结果，业务随后能看到无卡与新代次。 */
    }   //核对 卸载实现可知，拔卡后不会再挨个尝试关闭旧文件并回写，因为卡已经不在  因此正常休眠必须在卸载前由业务完成 SYNC/CLOSE，不能依靠卸载“自动保存一切”。
    s_previous_present = present;       //保存本轮插卡状态 /* 保存本次检测值，下一轮才能识别边沿。 */
    for (n = 0U; n < APP_STORAGE_CLIENT_COUNT; ++n) //轮流处理一个邮箱请求/最多检查所有通道一次 /* 最多检查每个业务通道一次，寻找一个排队事务。 */
    {
        unsigned client = (s_next_client + n) % APP_STORAGE_CLIENT_COUNT;   //计算当前要检查的通道 /* 从s_next_client轮转取模，不总优先编号0；更新起点后长期轮询更公平。 */
        // 假设下一轮从通道 7 开始，检查顺序就是：7 → 8 → 9 → 0 → 1 → 2 → 3 → 4 → 5 → 6
        app_file_request_t request;     //准备本地请求和回复 /* 把选中请求复制到任务栈，磁盘执行时就不依赖共享邮箱中的可变对象。 */
        bool media_bulk, reject_busy = false;
        uint32_t started_ms, elapsed_ms; /* 文件事务时间不含排队等待。 */
        app_file_reply_t reply;                                 //存储任务会先复制请求到自己的局部变量，再释放邮箱锁，之后执行磁盘操作。 /* 在局部回复里构造结果，完成后再短锁发布。 */
        if (osMutexAcquire(s_lock, osWaitForever) != osOK)      //等待拿到邮箱锁  与公开提交接口不同，存储工作器这里允许等待锁。 /* 消费者等待邮箱锁，生产者应只短时持锁；osWaitForever说明这条路径并非自身有超时保证。 */
            return; /* 拿锁失败不访问共享邮箱，结束本轮step。 */
        /* 音频先于所有已排队通道；音频暂时无请求时仍服务只读照片/字体。 */
        if (s_slots[APP_STORAGE_AUDIO].state == SLOT_QUEUED)
            client = APP_STORAGE_AUDIO;
        if (s_slots[client].state != SLOT_QUEUED)               //没排队就跳过 /* 不是QUEUED就没有可执行的新请求，DONE也不重新执行。 */
        {
            osMutexRelease(s_lock);     //先释放锁。 /* 跳到下一个通道前必须解锁。 */
            continue;                   //检查下一个通道。   注意一定是先解锁再跳过，否则后面所有访问都会被卡住。 /* 继续扫描下一个通道，不是退出存储任务。 */
        }
        request = s_slots[client].payload.request;          //复制请求到本地   把邮箱中的请求复制到存储任务自己的局部变量。 /* 复制完整请求供锁外执行，保持生产者与执行者对象寿命独立。 */
        if (s_snapshot.state == APP_STORAGE_READY && request.generation == s_snapshot.generation &&
            (s_audio_read_open || s_write_open[APP_STORAGE_AUDIO]) &&
            client != APP_STORAGE_AUDIO && request_may_write(client, request.operation))
        {
            if (s_write_open[client] || client == APP_STORAGE_SETTINGS ||
                client == APP_STORAGE_LIFE || client == APP_STORAGE_PERSONAL)
            {
                ++s_diag.deferred; /* 后台保存/已有写句柄延期，同一请求可能多次计数。 */
                osMutexRelease(s_lock);
                continue; /* 保留QUEUED；音频CLOSE/换代/USB接管均可解除等待。 */
            }
            reject_busy = true; /* 新显式写入立即失败，避免导出/传输无提示等到超时。 */
        }
        media_bulk = client == APP_STORAGE_MEDIA &&
            (request.operation == APP_FILE_READ_AT_BULK || request.operation == APP_FILE_READ_BULK);
        /* A 4 KiB CCM request otherwise holds storage through eight sector reads.
         * 照片每次最多读1KiB，再让音频有机会插队；不等整批4KiB读完才调度。 */
        if (media_bulk && request.size_bytes > 1024U) request.size_bytes = 1024U;
        s_slots[client].state = SLOT_RUNNING;       //标记正在执行 /* 标RUNNING防止重复执行和提前take。 */
        osMutexRelease(s_lock);                     //在操作磁盘之前解锁        SD 卡操作可能比内存复制慢得多。如果持着邮箱锁等待磁盘：   /* 释放锁后才进行潜在慢磁盘操作，其他客户端仍可操作自己的邮箱。 */
        // 加锁 → 取出请求 → 标记运行 → 解锁 → 操作磁盘                        音频正在写卡  字体提交不了请求 网络取不了已经完成的回复 其他通道也被无关地堵住
        memset(&reply, 0, sizeof(reply));       //清空回复  避免把未填写的旧数据交给调用者。 /* 清零本次局部回复，防止失败分支带出上次栈内容。 */
        reply.generation = s_snapshot.generation;       //写入当前存储代次  让调用者知道这份处理结果对应当前哪个代次。 /* 回复携带实际执行时卷代次，客户端可检查结果属于哪个介质周期。 */
        started_ms = app_platform_time_ms();
        if (reject_busy) reply.status = APP_FILE_BUSY; /* 未访问后端，也没有创建需要关闭的FIL。 */
        else
        if (s_snapshot.state != APP_STORAGE_READY)      //存储未就绪，返回不可用  这里的 NO_MEDIA 不仅包括物理没卡，也包括没有就绪的挂载状态。 /* 未READY一律不能执行文件操作，无卡/挂载失败都走无介质回复。 */
            reply.status = APP_FILE_NO_MEDIA;           //此时不执行底层文件操作。 /* 把结果设NO_MEDIA，不尝试访问旧句柄。 */
        else if (request.generation != s_snapshot.generation)       //拒绝旧代次请求        例如：请求针对第3代  现在是第5代 /* READY也不够，请求generation必须等于当前卷，拒绝拔插前排队的旧请求。 */
            reply.status = APP_FILE_STALE_MEDIA;            //返回“存储环境已变化”，不能把旧请求执行到当前环境。 /* 标STALE_MEDIA，让调用方重新获取当前介质上下文而不是盲目重试旧请求。 */
        else /* 只有卷就绪且代次一致，才进入实际文件执行。 */
        {
            app_storage_port_execute((app_storage_client_t)client, &request, &reply);       //真正执行文件操作  把通道、本地请求、回复地址交给平台适配。 /* 底层按通道选择自己的句柄，用局部request填reply；业务结果在reply.status，不是函数返回。 */
            file_mode_complete(client, request.operation, reply.status); /* 成功打开后才开始保护。 */
        }
        elapsed_ms = app_platform_time_ms() - started_ms; /* 无符号差兼容tick回绕。 */
        if (osMutexAcquire(s_lock, osWaitForever) != osOK)          //执行结束后，重新拿锁 /* 磁盘执行完重新获得邮箱锁，准备原子发布结果。 */
        {
            app_platform_fault(0x1002U); /* 若无法再拿到锁就不能安全归还结果，走故障复位；这里0x1002与看门狗配置错误复用，单凭故障码不能唯一定位。 */
            return; /* 若fault意外返回，也避免无锁继续写邮箱。 */
        }
        ++s_diag.transactions;
        s_diag.last_ms = elapsed_ms;
        s_diag.last_client = (uint8_t)client;
        s_diag.last_operation = (uint8_t)request.operation;
        if (elapsed_ms > s_diag.max_ms)
        {
            s_diag.max_ms = elapsed_ms;
            s_diag.slow_client = (uint8_t)client;
            s_diag.slow_operation = (uint8_t)request.operation;
        }
        if (client == APP_STORAGE_AUDIO && elapsed_ms > s_diag.audio_max_ms)
            s_diag.audio_max_ms = elapsed_ms;
        s_diag.audio_read_open = s_audio_read_open;
        s_diag.audio_write_open = s_write_open[APP_STORAGE_AUDIO]; /* 录音自身写入/同步/关闭仍优先执行。 */
        if (media_bulk)
        {
            app_file_request_t *remaining = &s_slots[client].payload.request;
            s_media_read_done += reply.size_bytes;
            if (reply.status == APP_FILE_OK && reply.size_bytes == request.size_bytes &&
                remaining->size_bytes > reply.size_bytes)
            {
                remaining->size_bytes -= reply.size_bytes;
                remaining->read_buffer += reply.size_bytes;
                if (remaining->operation == APP_FILE_READ_AT_BULK)
                    remaining->offset_bytes += reply.size_bytes;
                s_slots[client].state = SLOT_QUEUED;
                osMutexRelease(s_lock);
                s_next_client = APP_STORAGE_AUDIO;
                break; /* No partial reply: caller must keep the whole destination alive. */
            }
            reply.size_bytes = s_media_read_done;
            s_media_read_done = 0U;
        }
        s_slots[client].payload.reply = reply;                  //写回复 完整复制结果，包括读取到的数据。 /* 先复制完整回复。 */
        s_slots[client].state = SLOT_DONE;              //标记 DONE  先写完整回复，再发布 DONE 调用者拿锁后看到 DONE，就可以取到准备好的结果。 /* 再置DONE使客户端可取，顺序保证它不会见到未完成回复。 */
        osMutexRelease(s_lock);                         //解锁 /* 释放锁，让take有机会消费结果。 */
        s_next_client = (client + 1U) % APP_STORAGE_CLIENT_COUNT;   //下次从当前通道的下一个开始 /* 下一轮从当前通道后一个开始，固定取模避免越界。 */
        break; /* 每轮只做一项，下一轮先检查拔卡，通道之间轮转避免饿死。 */  //这个 break 只退出通道扫描循环，不退出整个函数。 /* 一轮只执行一笔邮箱请求，限制这一层连续占用；单笔底层耗时仍可能较长。 */
        /*下一轮可以先重新检查拔卡。
        避免某个通道一直霸占执行机会。
        给其他任务运行机会。*/
    }
    {
        //推进升级内部工作器
        app_power_snapshot_t power;     //准备电源快照。 /* 准备读取电源快照，决定内部升级工作器是否允许推进写入。 */
        if (!s_audio_read_open && !s_write_open[APP_STORAGE_AUDIO]) /* 内部升级绕过邮箱，要等录放音文件关闭；传false会执行可写CLOSE，不能当暂停使用。 */
            app_update_step(&s_snapshot, app_power_read(&power) && power.mode == APP_POWER_ACTIVE);//传入当前存储状态，并告知升级模块当前是否活动。 /* 只有成功读到ACTIVE才传true；否则传false让升级按暂停/清理规则处理。内部工作器不走外部UPDATE邮箱。 */
        //第二个参数只有在： 电源快照读取成功 并且模式是ACTIVE 时才为真。
        //为什么升级在这里推进？因为升级检查、读取固件等也涉及文件访问，必须留在存储任务拥有的执行上下文 这也对应前面禁止外部向 UPDATE 邮箱提交的规则。
        // 因此，本轮虽然最多处理一个普通邮箱请求，后面还会推进一次升级工作器。
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: SD文件请求邮箱与卷状态：执行任务循环（app_storage_task）。
 * EN: SD request mailboxes and volume state: run the task loop (app_storage_task).
 * 参数 / Parameters: void *argument
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_power_read, app_update_step, app_storage_port_unmount, app_runtime_storage_publish, app_power_ack, app_runtime_progress, osDelay, app_storage_service_step
 */
void app_storage_task(void *argument)       //存储任务的长期循环  由 RTOS 调度的任务函数。 /* 专用存储任务拥有文件系统，持续推进service_step并参与休眠收尾。 */
{
    bool parked = false;        //记录自己是否已经停驻  这个变量在无限循环外，因此跨循环保留状态 用于：进入同一段休眠期间，只做一次卸载，不要每 40ms 重复卸载。 /* parked标记已做过卸载，避免睡眠等待期间每40tick重复卸载和增加generation。 */
    (void)argument; /* 任务参数未使用，显式转换void只消除告警，不影响任务调度。 */
    for (;;) /* 任务长期循环，不会每一轮重新初始化parked。 */
    {
        app_power_snapshot_t power;     //开始无限循环，准备电源快照 /* 本轮电源副本，拿到它才能知道模式、当前确认位和epoch。 */
        ////所有其他任务准备好，存储才最后退出
        if (app_power_read(&power) && power.mode != APP_POWER_ACTIVE && //成功读取电源状态并且当前不是活动模式 /* 需要成功读到非ACTIVE模式，再判断其他任务是否全部停稳，不能一看到睡眠请求就拔掉文件系统。 */
            (power.acknowledged & ~(1UL << APP_TASK_STORAGE)) ==        //除了存储任务自己，其他参与休眠的任务是否都已经确认？ /* 从已确认位中排除存储任务自己，比较其余业务任务。 */
                (APP_POWER_ALL_TASKS & ~(1UL << APP_TASK_STORAGE)))     //1 << 2 = 二进制000100 ~ 是逐位取反 存储位：000100 取反后：111011 /* 目标掩码也排除自身；其它任务都确认后，存储才做最后卸载。 */
        { //& 是按位与 把确认位图与这个掩码相与，就把存储任务自己的确认位忽略掉，保留其他任务的位 所以本质上比较：其他任务目前的确认位是否等于其他任务应该全部确认的位
            if (!parked)        //只在首次停驻时卸载 /* 第一次进入停放分支才做磁盘收尾；后续只报告进展等待。 */
            {
                app_update_step(&s_snapshot, false);        //让升级工作器走非活动处理  给内部升级工作器一次处理非活动状态的机会。 /* 禁止升级继续推进并给它清理机会，先于卸载文件系统。 */
                app_storage_port_unmount();                 //卸载存储卷 此时依赖其他任务的确认约定：它们应已完成自己需要的同步、关闭和收尾。 /* 卸载卷，清理文件句柄，确保STOP前不留在途文件访问。 */
                file_modes_reset(); /* 休眠卸载也撤销旧文件模式。 */
                s_previous_present = false;                 //把“上次有卡”设为假 这不是说物理卡真的拔掉了 目的是：唤醒后重新进入服务步骤时，即使卡一直插着，也应重新挂载。 /* 让恢复后仍在卡的情况被识别为“新出现”，重新挂载而不是沿用失效状态。 */
                s_snapshot.state = APP_STORAGE_ABSENT;      //对外标记存储不可用 休眠期间，卷已经卸载，业务不应继续把它当成就绪。 /* 休眠卸载也对外发布ABSENT，不宣称SD仍可用。 */
                ++s_snapshot.generation;                    //增加代次  使旧挂载环境下的请求失效。 /* 更换卷代次，淘汰睡眠前未完成业务的旧请求。 */
                app_runtime_storage_publish(&s_snapshot);   //发布状态 /* 公布卸载后状态。 */
                app_power_ack(APP_TASK_STORAGE, power.epoch);//存储任务最后确认  告诉电源管理：本轮存储已经停稳，可以继续完成电源切换。 /* 存储完成自己的收尾后才对当前epoch确认，允许监督进入真正低功耗。 */
                parked = true;                              //记录已经停驻 /* 标已停放，防止重复收尾。 */
            }
            app_runtime_progress(APP_TASK_STORAGE);     //即使停驻也报告进展 没有在读写不是“任务卡死”、它仍要向监督任务报告自己正常运行。 /* 停放仍主动报告任务进度，业务静默不等于任务卡死。 */
            osDelay(40U); /* 停放检查周期40tick，不持续忙等占CPU。 */
            continue;       //跳过普通存储工作  进入无限循环的下一轮，不执行下面的普通服务步骤。 /* 跳到任务下一轮，不再执行service_step重新访问刚卸载的SD。 */
        }
        parked = false;             //正常路径，清除停驻标志    如果没有进入前面的停驻分支（当前是活动态|当前正在准备休眠，但其他任务还没有全部确认），就允许正常推进存储。 /* 不满足停放条件时撤销parked，恢复普通处理。 */
        app_storage_service_step(); //执行一次存储服务 即 检查插拔卡/挂载 轮转处理一个邮箱 推进升级工作器 /* 推进一次介质检查和至多一笔事务。 */
        app_runtime_progress(APP_TASK_STORAGE);     //报告任务进展 /* 本轮正常执行完成后报告进展；如果磁盘卡住，到不了此行就不能假装健康。 */
        osDelay(2U); /* 等待2tick再推进，给其他任务运行机会；不能据此宣称每笔SD操作2ms完成。 */
    }
}
/*为什么存储最后停？ 因为 UI、音频、网络等任务在休眠前，可能仍要
写完最后一块数据
同步文件
关闭文件
取走最后回复*/      //如果存储先停，它们就无法完成收尾。

/*提交OPEN
→ 等OPEN回复
→ 提交READ
→ 等READ回复
→ ……重复读取……
→ 提交CLOSE
→ 等CLOSE回复*/

//整份代码的主线就是：用邮箱隔开调用者与磁盘执行，用代次隔开新旧挂载环境，用最后确认的方式保证存储在休眠收尾中最后退出。
