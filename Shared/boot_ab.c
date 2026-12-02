/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Shared/boot_ab.c
 * ZH: A/B启动选择与断电安全安装。新镜像验证后最后写提交字；有限试运行次数防止坏镜像永久循环。
 * EN: A/B selection and power-loss-aware installation.
 * 上下文 / Context: Bootloader和应用共用的数据/算法，不能依赖UI对象。 / Bootloader/application shared data and algorithms must not depend on UI objects.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "boot_ab.h" /* 引入A/B记录位置和操作回调契约，同一算法可给Bootloader和主程序复用。 */
#include <string.h> /* 安装后用memcmp核对Flash记录与原始头是否逐字节一致。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: A/B启动选择与断电安全安装中的辅助函数 BootAB_Base；具体数据流见下面的调用和返回分支。
 * EN: Helper BootAB_Base in A/B selection and power-loss-aware installation; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned slot
 * 返回类型 / Return type: uint32_t
 */
uint32_t BootAB_Base(unsigned slot) /* 把槽位编号变成镜像基地址；这是布局映射，不访问Flash。 */
{
    return slot ? UPDATE_APP_B_BASE : UPDATE_APP_BASE; /* 0选择A地址，任何非0选择B地址；函数自身不验证slot≤1，调用者不能把非法编号当已验证。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: A/B启动选择与断电安全安装中的辅助函数 BootAB_Record；具体数据流见下面的调用和返回分支。
 * EN: Helper BootAB_Record in A/B selection and power-loss-aware installation; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned slot
 * 返回类型 / Return type: uint32_t
 */
uint32_t BootAB_Record(unsigned slot) /* 映射槽位到其元数据记录地址，记录与镜像在不同Flash区域。 */
{
    return slot ? UPDATE_RECORD_B_BASE : UPDATE_RECORD_BASE; /* 同样以0/非0选择A/B元数据地址，范围验证留给上层。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: A/B启动选择与断电安全安装：校验有效性（BootAB_Valid）。
 * EN: A/B selection and power-loss-aware installation: validate (BootAB_Valid).
 * 参数 / Parameters: const BootAB *s, unsigned slot
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: Update_Read32, BootAB_Base, Update_ImageValid
 */
int BootAB_Valid(const BootAB *s, unsigned slot) /* 验证某槽是否可启动；它组合提交标记、拒绝标记、装载地址和镜像校验。 */
{
    const uint8_t *r; /* r暂存对应记录指针，减少后续重复下标。 */
    if (!s || slot > 1U || !s->record[slot] || !s->image[slot]) /* 先拒绝空存储接口、非法槽号及空记录/镜像指针；短路顺序保证slot>1时不越界取数组。 */
        return 0; /* 不可验证即返回0，不能视作有效备用镜像。 */
    r = s->record[slot]; /* r借用目标记录内存，没有复制256字节头。 */
    return Update_Read32(r + AB_COMMIT_OFFSET) == UPDATE_COMMIT && /* 只有末尾提交字已写成UPDATE_COMMIT才认为安装完成；安装中断前未写它就不能启动。 */
           Update_Read32(r + AB_REJECTED_OFFSET) == 0xFFFFFFFFU && /* 拒绝字段必须仍为擦除态FFFFFFFF；任何已写内容均不再接受，并非只识别一个拒绝魔数。 */
           Update_Read32(r + 24) == BootAB_Base(slot) && Update_ImageValid(r, s->image[slot]); /* 头偏移24的链接基址必须等于本槽地址，且Update_ImageValid完整检查通过。镜像不能随意从A拷到B仍按A链接地址运行。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: A/B启动选择与断电安全安装中的辅助函数 confirmed；具体数据流见下面的调用和返回分支。
 * EN: Helper confirmed in A/B selection and power-loss-aware installation; see calls and return branches for its data flow.
 * 参数 / Parameters: const BootAB *s, unsigned slot
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: Update_Read32
 */
static int confirmed(const BootAB *s, unsigned slot) /* 内部辅助判断某槽已被运行中的应用确认。 */
{
    return Update_Read32(s->record[slot] + AB_CONFIRMED_OFFSET) == AB_CONFIRM_MAGIC; /* 只比较确认标记；这里不验证槽号和指针，因此只能在调用者已确认valid的槽上使用。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 选择校验有效的较新镜像；未确认镜像消耗有限尝试次数，失败回退已确认槽。
 * EN: Select the newer valid image; consume bounded trial attempts and fall back to a confirmed slot.
 * 参数 / Parameters: const BootAB *s
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: BootAB_Valid, Update_Read32, confirmed, word, BootAB_Record, refresh
 */
int BootAB_Select(const BootAB *s) /* 选择本次启动槽，必要时持久化一次试运行计数；会写Flash，不是纯只读查询。 */
{
    int valid[2], best = -1, other, i; /* valid存两个槽的有效性，best初值−1表示尚未找到候选；other为另一槽。 */
    uint32_t attempts, next; /* attempts是旧试运行位图，next是本轮准备烧写的新位图。 */
    if (!s || !s->word || !s->refresh) /* 必须能写一个Flash字且能刷新读取视图，否则无法安全记录启动尝试。 */
        return -1; /* 接口不完整返回−1，调用者应进入恢复路径，不可当槽0。 */
    valid[0] = BootAB_Valid(s, 0); /* 先完整验证A。 */
    valid[1] = BootAB_Valid(s, 1); /* 再完整验证B。 */
    for (i = 0; i < 2; i++) /* 按A后B遍历，决定最高版本候选。 */
        if (valid[i] && /* 无效槽不参与版本比较，防读取坏记录。 */
            (best < 0 || Update_Read32(s->record[i] + 16) > Update_Read32(s->record[best] + 16))) /* 尚无候选或当前槽版本数值更大才取代；这是普通大于比较，不支持版本数环绕，同版本保留先遇到的A。 */
            best = i; /* best保存当前槽下标，不保存版本号。 */
    if (best < 0) /* 两槽都没通过就没有正常启动目标。 */
        return -1; /* 返回−1报告无可用镜像。 */
    if (confirmed(s, best)) /* 最高版本若已确认，不需再消耗试运行额度。 */
        return best; /* 直接选择已确认镜像。 */
    other = 1 - best; /* 0变1、1变0，得到回滚候选。 */
    attempts = Update_Read32(s->record[best] + AB_ATTEMPTS_OFFSET); /* 读取最高版本槽的尝试标记，默认擦除态全1。 */
    /* 低三位每次清掉一个。只允许规范序列，损坏状态不能获得额外尝试。 */
    if (attempts == 0xFFFFFFFFU) /* 完全未尝试时匹配全1。 */
        next = 0xFFFFFFFEU; /* 第一次清最低位，得到FFFFFFFE；Flash允许1变0，避免为计数每次擦扇区。 */
    else if (attempts == 0xFFFFFFFEU) /* 已尝试一次则匹配FE。 */
        next = 0xFFFFFFFCU; /* 再清第二位得到FC，记录第二次。 */
    else if (attempts == 0xFFFFFFFCU) /* 已尝试两次则匹配FC。 */
        next = 0xFFFFFFF8U; /* 再清第三位得到F8，记录第三次。 */
    else
        return valid[other] && confirmed(s, other) ? other : -1; /* 其余位图（包括三次用完或异常写值）不再试；只有另一槽有效且已确认才回滚，否则返回−1。 */
    if (!s->word(BootAB_Record(best) + AB_ATTEMPTS_OFFSET, next)) /* 必须先持久化这次尝试再启动，防每次上电都被当成首次尝试。 */
        return valid[other] && confirmed(s, other) ? other : -1; /* 写入失败同样只回退到有效且已确认的另一槽；不冒险无限启动未确认镜像。 */
    s->refresh(); /* 写后要求平台刷新Flash读取相关状态，使后面读回不是旧视图。 */
    if (Update_Read32(s->record[best] + AB_ATTEMPTS_OFFSET) != next) /* 核对真实读回是否等于next，不能只信写函数成功码。 */
        return valid[other] && confirmed(s, other) ? other : -1; /* 读回不符也走已确认备用槽或失败路径。 */
    return best; /* 尝试次数已经持久化，返回best让Bootloader跳转；应用还需在健康窗口后确认。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 擦写非活动槽、验证镜像和记录，最后写提交字，让未完成写入保持不可启动。
 * EN: Erase/program the inactive slot, verify image/metadata and write the commit marker last.
 * 参数 / Parameters: const BootABWriter *w, unsigned active, unsigned target, const uint8_t *header, uint8_t *scratch
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: Update_HeaderValid, Update_Read32, BootAB_Base, BootAB_Record, erase, progress, read, write, refresh, Update_ImageValid ...
 */
int BootAB_Install(const BootABWriter *w, unsigned active, unsigned target, const uint8_t *header, /* 将升级镜像安装到非活动槽；通过回调隔离SD/传输源与Flash实现。 */
                   uint8_t *scratch) /* header为已读取头，scratch为至少1024字节临时块；签名只收到指针，不自动检测容量。 */
{
    uint32_t size, pos = 0, n, base, record; /* size是总镜像长度，pos从0推进，n是每次块长，base/record为目标Flash地址。 */
    unsigned first; /* first保存目标镜像首扇区编号。 */
    if (!w || !header || !scratch || !w->erase || !w->write || !w->read || /* 必须存在writer、头和scratch，以及擦除/写入/输入读取回调。 */
        !w->progress || !w->flash.word || !w->flash.refresh || /* 还必须有进度回调和Flash单字写、刷新回调，确保整个流程可报告进展并最终提交。 */
        active > 1 || target > 1 || target == active || !Update_HeaderValid(header) || /* 活动槽和目标槽只能0或1，且不能相同；同时验证升级头，避免擦掉正在运行的镜像。 */
        Update_Read32(header + 24) != BootAB_Base(target)) /* 升级包中链接基地址必须与目标槽一致；选B槽就必须使用为B链接的镜像。 */
        return 0; /* 前置条件失败，尚未进入擦除，返回失败。 */
    if (!w->flash.record[target] || !w->flash.image[target]) /* 目标记录和镜像的映射读指针必须存在，后面需要读回验证。 */
        return 0; /* 缺读回地址则拒绝安装。 */
    base = BootAB_Base(target); /* 获取目标镜像地址。 */
    record = BootAB_Record(target); /* 获取目标元数据地址。 */
    first = target ? 17 : 5; /* 布局特定：B首扇区17，A首扇区5；移植另一芯片或分区必须连同扇区表审核，不能只改基址。 */
    size = Update_Read32(header + 20); /* 从头偏移20读取镜像字节数，头验证负责限制合法范围。 */
    if (!w->erase(first - 1, 1) || !w->erase(first, 7)) /* 先擦前一扇区的记录，再擦连续7个镜像扇区；中途失败时目标未提交，活动槽保持不动。 */
        return 0; /* 擦除失败停止，不继续往未知擦除状态写数据。 */
    while (pos < size) /* 只要已处理pos小于size就继续取块。 */
    {
        w->progress(); /* 每块前调用进度回调，具体喂狗/心跳由平台提供；不意味着网络/SD本身一定及时。 */
        n = size - pos; /* 本轮先取全部剩余长度。 */
        if (n > 1024) /* 超过scratch块容量1024则限制本轮。 */
            n = 1024; /* 最多读取和烧写1024字节，最后一块可以更短。 */
        if (!w->read(scratch, n) || !w->write(base + pos, scratch, n)) /* 从输入读n字节到scratch，成功才写到base+pos；输入源的当前位置由read回调维护。 */
            return 0; /* 读或写任一失败立即退出，不能写提交标记。 */
        pos += n; /* 只在完整块成功后推进pos，防漏写或跳过失败块。 */
    }
    w->flash.refresh(); /* 镜像全部写完后刷新读视图，为校验Flash内容准备。 */
    if (!Update_ImageValid(header, w->flash.image[target]) || /* 用头验证Flash里实际镜像，不仅验证下载缓存。 */
        !w->write(record, header, UPDATE_HEADER_SIZE)) /* 镜像验证成功才把完整升级头写入记录区，&&式短路通过||体现。 */
        return 0; /* 校验或写头失败都停止，目标仍未提交。 */
    w->flash.refresh(); /* 写头之后再次刷新读取状态。 */
    if (memcmp(w->flash.record[target], header, UPDATE_HEADER_SIZE)) /* memcmp非0表示Flash头和输入头不一致，即使写回调报成功也不能提交。 */
        return 0; /* 发现差异返回失败。 */
    if (!w->flash.word(record + AB_COMMIT_OFFSET, UPDATE_COMMIT)) /* 最后单独写提交字，只有至此才允许BootAB_Valid把新槽视为完整安装。 */
        return 0; /* 提交写失败不能报告成功。 */
    w->flash.refresh(); /* 最后刷新读视图，准备读回提交字。 */
    return Update_Read32(w->flash.record[target] + AB_COMMIT_OFFSET) == UPDATE_COMMIT; /* 返回实际提交标记是否匹配；成功代表安装并提交完成，不代表新应用已经通过试运行确认。 */
}
