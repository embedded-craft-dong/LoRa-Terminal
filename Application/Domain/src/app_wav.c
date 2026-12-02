/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/app_wav.c
 * ZH: PCM WAV文件头。文件头中的字节长度、采样率和声道必须与实际数据一致。
 * EN: PCM WAV headers.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_wav.h" /* 定义本工程接受的PCM16单声道WAV解析接口，不是支持所有WAV变体的通用解码器。 */
#include <string.h> /* 比较RIFF/WAVE等标识使用memcmp，比较固定字节而非依赖零结尾字符串。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: PCM WAV文件头：取得（get32）。
 * EN: PCM WAV headers: get (get32).
 * 参数 / Parameters: const uint8_t *p
 * 返回类型 / Return type: uint32_t
 */
static uint32_t get32(const uint8_t *p) /* 小端32位读取辅助，避免对未对齐字节缓冲直接转uint32指针。 */
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); /* 最低字节不移位，其余左移8/16/24后或起来；每项先转uint32，保证高位移位按无符号解释。 */
}
bool app_wav_parse_pcm16_mono(const uint8_t *h, uint32_t available, uint32_t file_bytes,
                            uint32_t *rate, uint32_t *bytes, uint32_t *offset)
{
    uint32_t end, pos = 12U, hz = 0U; /* end限定RIFF容器，pos逐块前进，hz仅在fmt通过后有效。 */
    bool have_fmt = false; /* data之前必须已有唯一、完整且受支持的fmt块。 */
    if (!h || !rate || !bytes || !offset || available < 12U || available > file_bytes ||
        file_bytes < 12U || memcmp(h, "RIFF", 4U) || memcmp(h + 8U, "WAVE", 4U))
        return false; /* 先核实实际前缀长度，之后才允许读取RIFF字段。 */
    end = get32(h + 4U);
    if (end < 4U || end > file_bytes - 8U)
        return false; /* 减法先检查容器上限，避免恶意RIFF长度在加8时回绕。 */
    end += 8U; /* RIFF长度不包含最前面的标识和长度字段。 */
    while (pos < end)
    {
        uint32_t n, body, padded;
        if (end - pos < 8U || pos > available || available - pos < 8U)
            return false; /* 每次读取块标识及长度前同时检查文件边界和已读取前缀。 */
        n = get32(h + pos + 4U);
        body = pos + 8U; /* 前面的容器边界检查保证此加法不会溢出。 */
        if (n > end - body)
            return false; /* 子块不得声明超出RIFF容器的内容。 */
        padded = n;
        if (n & 1U)
        {
            if (n == end - body)
                return false; /* 奇数块的一个对齐字节也必须包含在RIFF中。 */
            ++padded; /* 上述剩余容量检查保证加一仍有界。 */
        }
        if (!memcmp(h + pos, "fmt ", 4U))
        {
            if (have_fmt || n != 16U || available - body < 16U)
                return false; /* 不猜测重复fmt或未读全的格式声明。body不大于available。 */
            hz = get32(h + body + 4U);
            if (h[body] != 1U || h[body + 1U] || h[body + 2U] != 1U ||
                h[body + 3U] || !hz || hz > 192000U ||
                get32(h + body + 8U) != hz * 2U || h[body + 12U] != 2U ||
                h[body + 13U] || h[body + 14U] != 16U || h[body + 15U])
                return false; /* 仅接受PCM1、单声道16位、每帧2字节以及一致的字节率。 */
            have_fmt = true;
        }
        else if (!memcmp(h + pos, "data", 4U))
        {
            if (!have_fmt || (n & 1U))
                return false; /* 每个PCM16样本需要完整两字节，且必须先确定格式。 */
            *rate = hz;
            *bytes = n;
            *offset = body; /* PCM可能未读入内存；调用方必须从这个真实偏移读取。 */
            return true; /* 只解析文件结构，不尝试证明PCM内容或尾部附加块正确。 */
        }
        pos = body + padded; /* 已在容器剩余容量内校验，跳过JUNK等块和奇数填充。 */
    }
    return false; /* 扫描完容器仍没有data块。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: PCM WAV文件头中的辅助函数 app_wav_pcm16_mono；具体数据流见下面的调用和返回分支。
 * EN: Helper app_wav_pcm16_mono in PCM WAV headers; see calls and return branches for its data flow.
 * 参数 / Parameters: const uint8_t h[44], uint32_t file_bytes, uint32_t *rate, uint32_t *bytes
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memcmp, get32
 */
bool app_wav_pcm16_mono(const uint8_t h[44], uint32_t file_bytes, uint32_t *rate, uint32_t *bytes) /* h需实际至少44字节，file_bytes给整个文件长度；输出采样率与数据区长度。参数数组写[44]不会替调用者做容量检查。 */
{
    uint32_t n, hz; /* 局部保存数据长度n和采样率hz，全部校验通过才写给外部。 */
    if (!h || !rate || !bytes || file_bytes < 44U || memcmp(h, "RIFF", 4U) || /* 先判输入/输出指针及最小文件长度，然后验证开头RIFF标志；||短路防空指针被memcmp访问。 */
        memcmp(h + 8U, "WAVEfmt ", 8U) || memcmp(h + 36U, "data", 4U) || get32(h + 16U) != 16U || /* 要求固定位置的WAVEfmt、data及16字节fmt块，因此含额外chunk或扩展fmt的合法WAV也会被拒绝。 */
        h[20] != 1U || h[21] || h[22] != 1U || h[23] || h[32] != 2U || h[33] || h[34] != 16U || /* 要求PCM格式1、单声道1、块对齐2字节、位深低字节16；相邻高字节须零。 */
        h[35]) /* 位深高字节也须零，完整表达16bit而不是仅低字节碰巧为16。 */
        return false; /* 头部格式不符合就返回false，不试图猜测并解码。 */
    n = get32(h + 40U); /* 读取data长度字段，单位字节，不是采样个数。 */
    hz = get32(h + 24U); /* 读取采样率Hz，决定播放时每秒处理多少样本。 */
    if (!hz || hz > 192000U || get32(h + 28U) != hz * 2U || (n & 1U) || n > file_bytes - 44U || /* 拒绝0或超过192kHz；字节率应hz×2；数据长度必须偶数且放得进文件减44的剩余区。 */
        get32(h + 4U) < 36U || n > get32(h + 4U) - 36U || get32(h + 4U) > file_bytes - 8U) /* RIFF大小至少36，data不得超出其声明容量，RIFF自身也不能超出实际文件减8；先检查下限再减避免无符号下溢。 */
        return false; /* 任一长度/比例异常即拒绝，防越界读或错误播放时长。 */
    *rate = hz; /* 校验通过后才输出采样率；具体硬件能否播放该率还要由音频服务检查。 */
    *bytes = n; /* 输出可读PCM数据字节数。 */
    return true; /* 该固定布局PCM头可接受，不代表全部音频采样内容已经检查。 */
}
