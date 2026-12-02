/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Services/src/app_journal.c
 * ZH: 双副本持久化事务。序号选择新记录，CRC检错，同步关闭后读回；保存期间的新修改不能被旧快照清除。
 * EN: Two-record persistence journal.
 * 上下文 / Context: 通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。 / Services coordinate work; read state machines, locks and ownership together.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_journal.h" /* 使用本实例的状态/缓冲/业务回调定义。 */
#include "app_platform.h" /* 延迟保存与失败重试需要统一毫秒时间。 */
#include "app_runtime.h" /* 从runtime读取卷状态和generation，不直接读取卡座GPIO判断文件可用。 */
#include <string.h> /* 用于记录块复制、比较和请求清零，所有长度以字节计。 */
enum /* 内部流程枚举只在本文件使用，不把阶段值暴露为用户操作接口。 */
{
    LOAD_OPEN, /* 先打开一个副本准备加载；枚举值0，初始化清零自然从此阶段起步。 */
    LOAD_READ, /* 按512字节块加载到工作副本。 */
    LOAD_CLOSE, /* 加载结束或失败都先关闭，再评估是否可接受该副本。 */
    IDLE, /* 加载结束后的等待态，无修改不继续读写。 */
    SAVE_OPEN, /* 选另一个副本打开/替换准备保存，避免直接破坏当前有效副本。 */
    SAVE_WRITE, /* 分块写工作快照，不边写边读正在被用户修改的value。 */
    SAVE_SYNC, /* 写完请求同步，错误不能视为已可靠保存。 */
    SAVE_CLOSE, /* 关闭写句柄，成功后仍需读回验证。 */
    VERIFY_OPEN, /* 重新只读打开刚写的副本。 */
    VERIFY_READ, /* 读回每块并与原写快照比较。 */
    VERIFY_CLOSE /* 验证完关闭，再统一标保存成功/失败。 */
};
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 双副本持久化事务：初始化（app_journal_init）。
 * EN: Two-record persistence journal: initialize (app_journal_init).
 * 参数 / Parameters: app_journal_t *j, app_storage_client_t c, const char *a, const char *b, void *v, void *copy, unsigned bytes, app_journal_validate_fn check, app_journal_seal_fn seal
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memset
 */
void app_journal_init(app_journal_t *j, app_storage_client_t c, const char *a, const char *b, /* 初始化一个journal实例，路径和缓冲都由调用者提供，不接管动态分配。 */
                      void *v, void *copy, unsigned bytes, app_journal_validate_fn check, /* v是当前业务值，copy是工作区，bytes决定两者所需容量；check用于验证加载记录。 */
                      app_journal_seal_fn seal) /* seal负责生成待保存记录的序号及校验内容。 */
{
    memset(j, 0, sizeof(*j)); /* 清空实例状态，使pending/dirty/loaded等为false，state落到枚举0即LOAD_OPEN。 */
    j->channel = c; /* 记住专用客户端通道，后续请求和回复必须使用它。 */
    j->paths[0] = a; /* 保存A路径指针，调用者不能传函数返回后失效的栈字符串。 */
    j->paths[1] = b; /* 保存B路径，用于另一份副本。 */
    j->value = v; /* value指向业务实时数据；后续加载成功可能覆盖它，编辑必须按模块同步约定协调。 */
    j->copy = copy; /* copy是加载/写入/验证共用工作区，必须独立于value以隔离异步修改。 */
    j->bytes = bytes; /* 保留记录总长度，控制文件大小匹配与块循环结束。 */
    j->validate = check; /* 保存格式校验回调，不能为空，当前初始化未做空指针校验。 */
    j->seal = seal; /* 保存封装回调，用于给副本写下一版本信息。 */
    j->active = 1; /* 初始active=1，让首次新保存选择0；真正加载到有效副本后会覆盖active。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 双副本持久化事务中的辅助函数 app_journal_changed；具体数据流见下面的调用和返回分支。
 * EN: Helper app_journal_changed in Two-record persistence journal; see calls and return branches for its data flow.
 * 参数 / Parameters: app_journal_t *j
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_platform_time_ms
 */
void app_journal_changed(app_journal_t *j) /* 每次业务值修改都应通知，不能只直接写value而忘记revision。 */
{
    j->dirty = true; /* 标有未落盘修改，即使一次保存正在进行也保持这个事实。 */
    ++j->revision; /* 编辑版本加一，使保存结束能判断用户是否在写入期间又改过。 */
    j->changed_at = app_platform_time_ms(); /* 记录最近编辑时刻，连续修改时延后保存，减少频繁写卡。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 双副本持久化事务：判断空闲状态（app_journal_idle）。
 * EN: Two-record persistence journal: check idle state (app_journal_idle).
 * 参数 / Parameters: const app_journal_t *j
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_runtime_storage_read
 */
bool app_journal_idle(const app_journal_t *j) /* 判断本实例是否可被协调层视为无在途工作，语义不是“所有值已持久化”。 */
{
    app_storage_snapshot_t s; /* 准备读取当前存储状态。 */
    app_runtime_storage_read(&s); /* 取得卷快照，以决定无卡时是否应继续阻止休眠。 */
    return !j->pending && (s.state != APP_STORAGE_READY || (j->state == IDLE && !j->dirty)); /* 必须无pending；无可用卡直接可视为空闲，卡就绪时则必须IDLE且不dirty。故dirty无卡仍可能true。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 双副本持久化事务中的辅助函数 sequence；具体数据流见下面的调用和返回分支。
 * EN: Helper sequence in Two-record persistence journal; see calls and return branches for its data flow.
 * 参数 / Parameters: const void *p
 * 返回类型 / Return type: uint32_t
 */
static uint32_t sequence(const void *p) /* 从业务记录中取序号，假定通用记录格式在偏移4存一个小端uint32。 */
{
    const uint8_t *b = (const uint8_t *)p + 4; /* 先转字节指针再加4，定位第5个字节，避免未对齐uint32_t直接访问。 */
    return b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24); /* 逐字节提升到32位并移位拼小端整数，最高字节左移前显式转换避免有符号提升问题。调用者须保证记录至少8字节。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 双副本持久化事务中的辅助函数 next；具体数据流见下面的调用和返回分支。
 * EN: Helper next in Two-record persistence journal; see calls and return branches for its data flow.
 * 参数 / Parameters: app_journal_t *j
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_journal_changed
 */
static void next(app_journal_t *j) /* 完成一个加载副本后选择下一步：先读另一副本，再进入等待态。 */
{
    if (!j->slot) /* slot=0说明刚处理A，还需要检查B。 */
    {
        j->slot = 1; /* 切到B副本编号1。 */
        j->state = LOAD_OPEN; /* 回到打开阶段，下一次step发B的打开请求。 */
    }
    else /* slot已为1意味着两个副本都处理完，不再反复加载。 */
    {
        j->loaded = true; /* 标加载流程已结束；不代表一定找到有效记录。 */
        /* A blank/replaced card receives a fresh durable record of current defaults. */
        if (!j->valid) /* 两份都没被接受时，现有默认业务值应安排写入。 */
            app_journal_changed(j); /* 通过changed标脏、增revision并记时，稍后保存默认值建立首个有效副本。 */
        j->state = IDLE; /* 进入IDLE，后面根据dirty与延迟决定何时保存。 */
        ++j->revision; /* 加载结束也推进内存revision，使观察者知道初始化/恢复阶段已经改变。无有效副本时前行也加过一次，这是当前实际行为。 */
    }
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 双副本持久化事务中的辅助函数 saved；具体数据流见下面的调用和返回分支。
 * EN: Helper saved in Two-record persistence journal; see calls and return branches for its data flow.
 * 参数 / Parameters: app_journal_t *j, bool ok
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_platform_time_ms
 */
static void saved(app_journal_t *j, bool ok) /* 保存或读回验证结束后的公共收尾，ok决定是否接受新副本。 */
{
    j->error = !ok; /* 把最近保存错误设为成功的反值，允许成功清除旧错误。 */
    if (ok) /* 只有完整保存/验证成功才改变活动副本与序号。 */
    {
        j->active = j->slot; /* 本次写入slot成为活动副本，下一次将写另一份。 */
        j->valid = true; /* 记录现在至少有一份可信记录。 */
        ++j->sequence; /* 持久化序号推进一，和seal写的sequence+1保持一致。 */
        if (j->revision == j->save_revision) /* 只有业务revision仍等于保存快照版本，才可说当前内存已被保存。 */
            j->dirty = false; /* 清dirty；如果用户中途编辑，跳过此行保留新修改等待下一次写。 */
    }
    j->changed_at = app_platform_time_ms(); /* 成功失败都更新等待基线；失败不会每轮立即重写，成功但仍dirty也稍后再存。 */
    j->state = IDLE; /* 回IDLE，由统一延迟策略决定下一次尝试。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 推进加载/写入/同步/关闭/读回状态；保存的是快照，revision变化时保留新的dirty。
 * EN: Advance load/write/sync/close/readback; a changed revision keeps newer edits dirty.
 * 参数 / Parameters: app_journal_t *j
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_runtime_storage_read, app_storage_take, memcpy, validate, sequence, next, saved, memcmp, app_platform_time_ms, seal ...
 * 异步 / Async: 入队成功不是磁盘成功；后续取回复才知道结果。 / Enqueue success is not disk completion; consume the reply.
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
void app_journal_step(app_journal_t *j) /* 每次只收一笔回复并生成下一步请求，长期流程靠反复调用推进，不阻塞等待磁盘。 */
{
    app_storage_snapshot_t sd; /* 当前卷快照。 */
    app_file_reply_t a; /* 取回的文件回复，只有reply=true时其内容才有效。 */
    app_file_request_t q; /* 准备向存储服务提交下一步命令。 */
    bool reply = false, ok; /* 默认本轮未取得回复；ok随后解释文件状态。 */
    unsigned n; /* 本轮块长度，最大512字节。 */
    app_runtime_storage_read(&sd); /* 先读取卷状态，后面generation比对决定旧响应能否继续使用。 */
    if (j->pending) /* 有在途请求就必须先消费，不能另发一笔覆盖同邮箱。 */
    {
        if (!app_storage_take(j->channel, &a)) /* 向本实例通道取回复；尚未完成时不可访问a。 */
            return; /* 本轮停在原阶段，等待下一次调用。 */
        j->pending = false; /* 旧请求已完成并取走，通道空闲。 */
        reply = true; /* 标a有效，后面按当前阶段处理它。 */
    }
    if (sd.state != APP_STORAGE_READY) /* 卷不READY时不发新的文件操作。 */
    {
        j->seen = false; /* 忘记已见卷标志，下次READY必须重新走挂载周期处理。 */
        return; /* 即使之前取到了回复，此时也不继续依赖不可用卷。 */
    }
    if (!j->seen || j->generation != sd.generation) /* 第一次见就绪卷或generation变化，都必须重新协调本实例与新卷。 */
    {
        j->seen = true; /* 记当前已见到就绪卷。 */
        j->generation = sd.generation; /* 绑定新代次，后续命令只针对这一介质周期。 */
        reply = false; /* 抛弃刚取到的旧回复含义，不能拿旧卷的完成事件推动新卷状态机。 */
        if (j->dirty && j->loaded) /* 若已经加载过且内存有新修改，优先保留内存编辑，不重新从卡覆盖。 */
            j->state = IDLE; /* 回IDLE准备把当前脏数据写入新就绪卷。 */
        else /* 否则进行正常副本加载，下面重置加载状态。 */
        {
            j->loaded = false; /* 重新标加载尚未完成。 */
            j->state = LOAD_OPEN; /* 从打开副本开始。 */
            j->slot = 0; /* 先查A槽。 */
            j->active = 1; /* 恢复默认活动槽1，为没有有效副本时首次写A做准备。 */
            j->valid = false; /* 尚未接受新卷上的任何副本。 */
            j->sequence = 0; /* 新卷已接受序号暂为0，候选记录需经校验后更新。 */
        }
    }
    if (reply) /* 仅本轮确实取到同一周期回复才按state解释a。 */
    {
        ok = a.status == APP_FILE_OK; /* 把底层文件结果转换为成功标志，取到回复本身并不代表操作OK。 */
        switch (j->state) /* 当前state表示上一笔提交的是哪种操作，决定如何解读回复字段。 */
        {
        case LOAD_OPEN: /* 处理加载打开回复。 */
            j->offset = 0; /* 每个副本从偏移0开始读。 */
            j->failed = !ok || a.file_size_bytes != j->bytes; /* 打开失败或文件长度不等于完整记录大小都标failed，防截断/旧格式被当有效。 */
            j->state = j->failed ? LOAD_CLOSE : LOAD_READ; /* 失败仍走关闭，成功进入分块读取。 */
            break; /* 结束这个回复分支，不落到下一个case。 */
        case LOAD_READ: /* 处理加载读取回复。 */
            n = j->bytes - j->offset; /* 计算还需读取的字节数，offset应始终不超过bytes。 */
            if (n > 512) /* 剩余超过单块容量时截为一块。 */
                n = 512; /* 本次预期最大512字节，与存储契约一致。 */
            if (!ok || a.size_bytes != n) /* 状态不OK或实际读字节数不足/超出预期都视为本副本失败。 */
            {
                j->failed = true; /* 记住多步加载已失败，后面close成功也不能把它洗成成功。 */
                j->state = LOAD_CLOSE; /* 转关闭收尾，不继续拼不完整数据。 */
                break; /* 跳出switch，本轮后面生成关闭请求。 */
            }
            memcpy((uint8_t *)j->copy + j->offset, a.data, n); /* 把刚读块拷到工作区offset位置，不立刻覆盖业务当前值。 */
            j->offset += n; /* 只有读块正确后才推进偏移。 */
            if (j->offset == j->bytes) /* 恰好读满整条记录时结束读取。 */
                j->state = LOAD_CLOSE; /* 进入关闭阶段，验证将在关闭回复后进行。 */
            break; /* 离开分支；若未读满state仍为LOAD_READ，下方会再发下一块。 */
        case LOAD_CLOSE: /* 加载关闭回复后才能选取候选记录。 */
            if (!j->failed && ok && j->validate(j->copy) && /* 之前没失败、关闭也成功、业务校验通过，三者缺一不可。 */
                (!j->valid || ((uint32_t)(sequence(j->copy) - j->sequence) < 0x80000000U && /* 没有有效副本时可接受第一份；否则用无符号半范围差判断候选是否比已选序号新。 */
                               sequence(j->copy) != j->sequence))) /* 还要排除相等序号，因为差0也小于半范围；序号比较依赖差距不跨半个uint32范围的协议约定。 */
            {
                memcpy(j->value, j->copy, j->bytes); /* 候选通过后才覆盖实时业务值，避免读取一半就污染用户可见状态。 */
                j->sequence = sequence(j->copy); /* 把候选序号设为当前已接受序号。 */
                j->active = j->slot; /* 记住被接受的副本编号，下一次保存写另一份。 */
                j->valid = true; /* 标已经有可信记录。 */
                j->error = false; /* 加载到可信记录后清error提示。 */
            }
            next(j); /* 无论接受与否，都推进另一副本或加载结束，不能因一个文件坏就永远卡住。 */
            break; /* 结束关闭回复分支。 */
        case SAVE_OPEN: /* 保存文件打开/替换操作的结果。 */
            j->offset = 0; /* 从头开始分块写入快照。 */
            j->failed = !ok; /* 记录打开是否失败，供后面关闭收尾判断。 */
            j->state = ok ? SAVE_WRITE : SAVE_CLOSE; /* 打开成功才WRITE，失败则CLOSE清理。 */
            break; /* 不继续执行下一个case。 */
        case SAVE_WRITE: /* 处理上一块写入结果。 */
            n = j->bytes - j->offset; /* 计算本应写出的剩余长度，用来核对回复写了多少。 */
            if (n > 512) /* 超过一块时使用512。 */
                n = 512; /* 本次应写长度限制为512字节。 */
            if (!ok || a.size_bytes != n) /* 不仅要OK，还必须完整写入n字节，部分写不能当成功。 */
            {
                j->failed = true; /* 保留当前保存事务失败标志。 */
                j->state = SAVE_CLOSE; /* 转关闭，不继续写剩余块。 */
                break; /* 结束分支，下方发关闭请求。 */
            }
            j->offset += n; /* 成功写满当前块后推进位置。 */
            if (j->offset == j->bytes) /* 所有字节写完才允许同步。 */
                j->state = SAVE_SYNC; /* 转SYNC，要求文件系统把数据同步，不直接宣布完成。 */
            break; /* 分支结束；未写满会继续SAVE_WRITE。 */
        case SAVE_SYNC: /* 接收同步结果。 */
            j->failed = !ok; /* SYNC错误必须传播，不能被随后成功close掩盖。 */
            j->state = SAVE_CLOSE; /* 无论同步成败都关闭句柄。 */
            break; /* 结束同步分支。 */
        case SAVE_CLOSE: /* 接收写句柄关闭结果。 */
            if (j->failed || !ok) /* 之前有错误或close失败都意味着本次保存不能接受。 */
                saved(j, false); /* 失败收尾，保留dirty并回IDLE延迟重试。 */
            else /* 写/同步/关闭都成功仍需读回验证。 */
                j->state = VERIFY_OPEN; /* 重新打开刚写副本进行验证，不能把“API返回成功”当作内容匹配。 */
            break; /* 结束分支。 */
        case VERIFY_OPEN: /* 接收验证打开结果。 */
            j->offset = 0; /* 验证从0位置开始。 */
            j->failed = !ok || a.file_size_bytes != j->bytes; /* 打开失败或长度不匹配都立即标失败。 */
            j->state = j->failed ? VERIFY_CLOSE : VERIFY_READ; /* 失败走关闭，成功逐块读回。 */
            break; /* 结束分支。 */
        case VERIFY_READ: /* 处理验证读取块。 */
            n = j->bytes - j->offset; /* 还需验证的字节数。 */
            if (n > 512) /* 限制本块大小。 */
                n = 512; /* 每块最多512，匹配回复data容量。 */
            if (!ok || a.size_bytes != n || memcmp(a.data, (uint8_t *)j->copy + j->offset, n)) /* 状态、实际长度和逐字节内容都要符合；memcmp非零表示不同，读回必须等于之前封装的copy。 */
            {
                j->failed = true; /* 记本次验证失败。 */
                j->state = VERIFY_CLOSE; /* 转验证关闭收尾，不继续浪费I/O。 */
                break; /* 结束此分支。 */
            }
            j->offset += n; /* 当前块比对正确才推进验证位置。 */
            if (j->offset == j->bytes) /* 验证满整条记录才完成读回阶段。 */
                j->state = VERIFY_CLOSE; /* 转验证关闭。 */
            break; /* 分支结束；未完成则继续VERIFY_READ。 */
        case VERIFY_CLOSE: /* 读回验证关闭回复。 */
            saved(j, !j->failed && ok); /* 只有没任何验证失败且关闭OK，才让saved接受新副本并可能清dirty。 */
            break; /* 结束验证关闭分支。 */
        default: /* 未列出的阶段没有回复处理动作，避免意外落入其他阶段。 */
            break; /* 保持现有状态，不在这里强行跳转。 */
        }
    }
    if (j->state == IDLE) /* 等待态才检查是否开始新保存，加载/验证中不会重拍工作副本。 */
    {
        if (!j->dirty || (uint32_t)(app_platform_time_ms() - j->changed_at) < 2000) /* 没有修改，或距最近编辑/尝试不足2秒，都暂不写卡；连续编辑会合并为后一次保存。 */
            return; /* 等待下一轮，尚未提交任何新文件命令。 */
        memcpy(j->copy, j->value, j->bytes); /* 拍下当前业务数据到独立copy，后续多块写保持同一版本，不随value变化。 */
        j->seal(j->copy, j->sequence + 1); /* 让业务回调写下一序号与校验到copy，而不修改用户实时value。 */
        j->save_revision = j->revision; /* 记下拍照时revision，保存完成只在版本未变时清dirty。 */
        j->slot = j->active ^ 1U; /* active为0/1，异或1切换到另一份副本，保留上一份有效记录。 */
        j->state = SAVE_OPEN; /* 从替换目标文件开始保存。 */
    }
    memset(&q, 0, sizeof(q)); /* 清下一笔请求，未用字段为0，避免带入上轮栈垃圾。 */
    q.generation = j->generation; /* 将本实例当前卷代次放进请求，底层会拒绝过期命令。 */
    switch (j->state) /* 根据现在阶段构建下一条文件操作，不在这里执行磁盘。 */
    {
    case LOAD_OPEN: /* 加载打开和下一两个阶段共享请求构造。 */
    case VERIFY_OPEN: /* 验证打开也属于只读打开。 */
    case SAVE_OPEN: /* 保存打开需要REPLACE，而非只读。 */
        q.operation = j->state == SAVE_OPEN ? APP_FILE_REPLACE : APP_FILE_OPEN_READ; /* 只在SAVE_OPEN用替换写，其余两个阶段OPEN_READ；原活动副本不被本次覆盖。 */
        strcpy(q.path, j->paths[j->slot]); /* 把所选路径复制进固定请求数组；strcpy不检查容量，依赖初始化给的路径足够短，这是接口前提。 */
        break; /* 结束打开请求构造。 */
    case LOAD_READ: /* 加载读、验证读、保存写共享块长度逻辑。 */
    case VERIFY_READ: /* 验证同样按顺序分块读取。 */
    case SAVE_WRITE: /* 写方向还需要把快照数据复制进请求。 */
        n = j->bytes - j->offset; /* 当前偏移到总长的剩余量。 */
        if (n > 512) /* 超过块上限时截短。 */
            n = 512; /* 块上限512字节。 */
        q.size_bytes = (uint16_t)n; /* 安全转uint16_t，因为n已最多512。 */
        q.operation = j->state == SAVE_WRITE ? APP_FILE_WRITE : APP_FILE_READ; /* 保存阶段WRITE，两个读阶段READ，使用同一通道文件句柄的当前位置。 */
        if (j->state == SAVE_WRITE) /* 只有写方向需要填q.data，读方向由底层回复携带数据。 */
            memcpy(q.data, (uint8_t *)j->copy + j->offset, n); /* 从封装快照的offset复制本块，请求按值提交，局部q稍后可复用。 */
        break; /* 结束读写请求构造。 */
    case SAVE_SYNC: /* 同步阶段只需一个SYNC命令。 */
        q.operation = APP_FILE_SYNC; /* 要求底层同步当前通道打开的文件。 */
        break; /* 结束同步构造。 */
    default: /* 当前合法剩余阶段是各类CLOSE；异常未知state也会走这个默认关闭分支，这是实际容错边界。 */
        q.operation = APP_FILE_CLOSE; /* 构造关闭请求，避免错误路径留下句柄。 */
        break; /* 结束默认分支。 */
    }
    j->pending = app_storage_submit(j->channel, &q); /* 提交成功才置pending，下轮先等回复；失败保持false，阶段不变，下次继续尝试，不假装文件动作完成。 */
}
