/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/app_preferences.c
 * ZH: 设置记录编码和校验。按字节规定格式，兼容旧记录；不直接持久化编译器相关的任意结构。
 * EN: Preference record encoding and validation.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_preferences.h" /* 取得设置结构和固定序列化长度。结构体在RAM中的布局与磁盘格式分开，下面逐字段编码。 */
#include <string.h> /* 需要memset清缓冲、memcpy复制固定字段、memchr检查结尾和strcpy写默认名称。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 设置记录编码和校验：读取（read32）。
 * EN: Preference record encoding and validation: read (read32).
 * 参数 / Parameters: const uint8_t *p
 * 返回类型 / Return type: uint32_t
 */
static uint32_t read32(const uint8_t *p) /* 只在本文件使用的小端读取器；p至少指向4个可读字节，函数没有长度检查。 */
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); /* p[0]放最低8位，其余先转uint32再左移8/16/24位，以或运算拼成32位数；不依赖p对齐，也不依赖CPU直接解引用的字节序。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 设置记录编码和校验：写入（write32）。
 * EN: Preference record encoding and validation: write (write32).
 * 参数 / Parameters: uint8_t *p, uint32_t v
 * 返回类型 / Return type: void
 */
static void write32(uint8_t *p, uint32_t v) /* 把一个32位值写成4字节小端格式；p必须有4字节空间。 */
{
    unsigned i; /* i表示第几个字节，并非位编号。 */
    for (i = 0U; i < 4U; ++i) /* 恰好访问p[0]到p[3]，循环结束i为4。 */
        p[i] = (uint8_t)(v >> (8U * i)); /* 依次右移0、8、16、24位，再截成uint8，留下当前字节；写入顺序与read32相反。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 设置记录编码和校验：计算循环冗余校验（crc32）。
 * EN: Preference record encoding and validation: calculate CRC (crc32).
 * 参数 / Parameters: const uint8_t *p, unsigned bytes
 * 返回类型 / Return type: uint32_t
 */
static uint32_t crc32(const uint8_t *p, unsigned bytes) /* 对给定字节串计算CRC32，供检查设置文件意外损坏；CRC不是防篡改签名。 */
{
    uint32_t crc = 0xFFFFFFFFU; /* CRC初值全1，与最终取反一起属于本格式的算法约定。 */
    unsigned i; /* 内层i统计每字节的8个位。 */
    while (bytes--) /* 取递减前的bytes判断是否处理下一个字节；归零后的无符号回绕不再使用，不会因此多处理一字节。 */
    {
        crc ^= *p++; /* 当前字节异或进crc低8位，然后p移到下一字节。 */
        for (i = 0U; i < 8U; ++i) /* 刚吸收一个字节，按最低位优先推进8轮。 */
            crc = (crc >> 1) ^ ((crc & 1U) ? 0xEDB88320U : 0U); /* 每轮先右移；移出最低位为1时异或反射多项式EDB88320，否则异或0。条件读的是赋值前crc。 */
    }
    return ~crc; /* 对最终32位取反，与存入文件的校验值对应。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 设置记录编码和校验中的辅助函数 app_preferences_defaults；具体数据流见下面的调用和返回分支。
 * EN: Helper app_preferences_defaults in Preference record encoding and validation; see calls and return branches for its data flow.
 * 参数 / Parameters: app_preferences_t *v
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memset, strcpy
 */
void app_preferences_defaults(app_preferences_t *v) /* 为调用者提供一份可使用的默认设置；value必须非空，本函数不检查NULL。 */
{
    memset(v, 0, sizeof(*v)); /* 整结构清零，使横屏、自动旋转、当前城市索引及未用城市都回到0。 */
    v->brightness = v->volume = 65U; /* 音量和亮度一起赋65，单位是百分比范围中的整数，不是PWM寄存器值。 */
    v->city_count = 1U; /* 默认只有一个有效城市，cities[1]以后不参与业务。 */
    v->idle_mode = 1U; /* 1=AOD, 2=STOP */ /* 默认空闲模式为1，对应当前设置契约的AOD。 */
    strcpy(v->cities[0].name, "天津北辰"); /* 将UTF-8名称及结束零复制进32字节名称数组；这个固定文本能容纳，换更长默认名需重新检查容量。 */
    v->cities[0].latitude_e4 = 392200; /* 39.2200度以乘10000整数保存，避免存储格式依赖浮点表示。 */
    v->cities[0].longitude_e4 = 1171300; /* 117.1300度同样乘10000，默认天津北辰坐标。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 设置记录编码和校验：校验有效性（app_preferences_valid）。
 * EN: Preference record encoding and validation: validate (app_preferences_valid).
 * 参数 / Parameters: const app_preferences_t *v
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memchr
 */
bool app_preferences_valid(const app_preferences_t *v) /* 检查一份候选设置能否被业务接受；只验证，不修正调用者数据。 */
{
    unsigned i, j; /* i遍历城市，j遍历当前城市名称字节。 */
    if (!v || v->brightness < 5U || v->brightness > 100U || v->volume > 100U || v->landscape > 1U || /* 先拒绝空指针；亮度只允许5～100、音量允许0～100、landscape只允许0/1。||短路让空指针不会继续被解引用。 */
        !v->city_count || v->city_count > APP_CITY_COUNT || v->selected_city >= v->city_count || /* 城市数须1～8，当前城市索引必须严格小于数量，避免显示/删除时访问不存在的城市。 */
        v->idle_mode < 1U || v->idle_mode > 2U || v->auto_rotate > 1U) /* 空闲模式只允许1或2，auto_rotate只允许0/1；任一条件违背进入下一行失败返回。 */
        return false; /* 候选整体无效，不接受一部分字段再默默修补。 */
    for (i = 0U; i < v->city_count; ++i) /* 只验证city_count个正在使用的城市，未使用槽位不要求名称有效。 */
    {
        const app_city_t *c = &v->cities[i]; /* c指向本轮城市，用const禁止通过c改它；没有复制城市数据。 */
        if (!c->name[0] || !memchr(c->name, 0, sizeof(c->name)) || c->latitude_e4 < -900000 || /* 名称不能为空，且32字节范围内必须出现零结尾；纬度还不能小于−90度。memchr有明确上限，防后面遍历跑出数组。 */
            c->latitude_e4 > 900000 || c->longitude_e4 < -1800000 || c->longitude_e4 > 1800000) /* 纬度不得超过90度，经度限定−180～180度，数值仍是度数乘10000。 */
            return false; /* 任一城市基本字段不合格即整份拒绝。 */
        for (j = 0U; c->name[j]; ++j) /* 名称已经确认有界零结尾，逐字节检查直到结束零。 */
            if ((uint8_t)c->name[j] < 32U) /* 先转uint8避免UTF-8高位字节被有符号char误判为负数；拒绝小于32的控制字节。这不等于完整UTF-8合法性检查。 */
                return false; /* 发现控制字节立即判无效，避免把换行等带进城市展示。 */
    }
    return true; /* 所有被检查条件通过；不保证城市名称真实存在，也不保证坐标能获取天气。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 设置记录编码和校验中的辅助函数 app_preferences_newer；具体数据流见下面的调用和返回分支。
 * EN: Helper app_preferences_newer in Preference record encoding and validation; see calls and return branches for its data flow.
 * 参数 / Parameters: uint32_t a, uint32_t b
 * 返回类型 / Return type: bool
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
bool app_preferences_newer(uint32_t a, uint32_t b) /* 比较保存序号先后，支持uint32环绕，而不是简单a>b。 */
{
    return a != b && (uint32_t)(a - b) < 0x80000000U; /* 相等不算更新；a−b落在半个32位空间之内才认a更新，例如a=0、b=FFFFFFFF时差为1。要求真实序号距离小于2^31，差恰好半圈视为无法判断。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 设置记录编码和校验：编码（app_preferences_encode）。
 * EN: Preference record encoding and validation: encode (app_preferences_encode).
 * 参数 / Parameters: const app_preferences_t *v, uint32_t seq, uint8_t bytes[APP_PREFERENCES_BYTES]
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_preferences_valid, memset, memcpy, write32, crc32
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
bool app_preferences_encode(const app_preferences_t *v, uint32_t seq, /* 把RAM设置和保存序号写成可持久化格式；返回bool表示输入可编码。 */
                            uint8_t bytes[APP_PREFERENCES_BYTES]) /* bytes由调用方提供至少512字节；形参数组写法在C中退化为指针，编译器不会自动验证实际容量。 */
{
    unsigned i; /* i用于城市槽位循环。 */
    if (!bytes || !app_preferences_valid(v)) /* 先检查输出指针，再调用完整字段校验；value为NULL由valid拒绝。 */
        return false; /* 非法输入不开始写输出，原输出缓冲保持原样。 */
    memset(bytes, 0, APP_PREFERENCES_BYTES); /* 先清整512字节，保证保留区和未使用城市槽有确定内容，CRC不包含未初始化垃圾。 */
    memcpy(bytes, "LTP2", 4U); /* 前4字节写LTP2魔数，解码时识别新格式；不写字符串结束零。 */
    write32(bytes + 4U, seq); /* 偏移4～7保存32位序号，供两份记录选择更新者。 */
    bytes[8] = v->brightness; /* 偏移8保存亮度，单字节无需字节序转换。 */
    bytes[9] = v->volume; /* 偏移9保存音量。 */
    bytes[10] = v->landscape; /* 偏移10保存当前横竖屏状态。 */
    bytes[11] = v->city_count; /* 偏移11保存有效城市数量。 */
    bytes[12] = v->selected_city; /* 偏移12保存选中城市下标。 */
    bytes[13] = v->idle_mode; /* 偏移13保存AOD/STOP选择。 */
    bytes[14] = v->auto_rotate; /* 偏移14保存是否自动旋转；偏移15维持保留零。 */
    for (i = 0U; i < v->city_count; ++i) /* 只编码有效城市，未用槽已由memset清零。 */
    {
        uint8_t *p = bytes + 16U + i * 40U; /* 每城市占40字节，从偏移16开始；第i个的首地址是16+40i。 */
        memcpy(p, v->cities[i].name, 32U); /* 名称固定复制32字节，包含结束零及其后数组内容，不是仅复制可见字符。 */
        write32(p + 32U, (uint32_t)v->cities[i].latitude_e4); /* 纬度以32位补码位模式编码；转uint32后由write32按小端落盘，负纬度也有固定表示。 */
        write32(p + 36U, (uint32_t)v->cities[i].longitude_e4); /* 经度放在本城市偏移36～39，和纬度一样采用32位整数。 */
    }
    write32(bytes + APP_PREFERENCES_BYTES - 4U, crc32(bytes, APP_PREFERENCES_BYTES - 4U)); /* 先算前508字节CRC，再将结果放末4字节；校验范围不包含CRC自身。 */
    return true; /* 编码完成，尚未写SD卡；实际持久化由存储服务负责。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 设置记录编码和校验：解码（app_preferences_decode）。
 * EN: Preference record encoding and validation: decode (app_preferences_decode).
 * 参数 / Parameters: const uint8_t bytes[APP_PREFERENCES_BYTES], app_preferences_t *v, uint32_t *seq
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memcmp, read32, crc32, memset, memcpy, app_preferences_valid
 */
bool app_preferences_decode(const uint8_t bytes[APP_PREFERENCES_BYTES], app_preferences_t *v, /* 解析一份文件记录到设置；不是把文件内容强转为C结构体。 */
                            uint32_t *seq) /* sequence输出保存序号，用于上层比较记录先后。 */
{
    app_preferences_t candidate; /* 先解析到栈上candidate，全部验证成功后才更新调用者对象，失败不留下半份设置。 */
    unsigned i, count, crc_offset; /* count是该格式的槽容量，crc_offset是校验字段位置；i遍历格式中的槽位。 */
    if (!bytes || !v || !seq) /* 三个指针都必须有效；接口没有实际输入缓冲长度参数，调用者必须满足格式读取所需容量。 */
        return false; /* 参数缺失返回false，不访问输入输出内容。 */
    if (!memcmp(bytes, "LTP1", 4U)) /* 先比较前4字节是否旧版LTP1；memcmp返回0表示相同，所以用!。 */
    {
        count = 4; /* 旧格式最多4个城市。 */
        crc_offset = 252; /* 旧格式CRC位于偏移252，说明旧记录受校验部分252字节。 */
    }
    else if (!memcmp(bytes, "LTP2", 4U)) /* 不是LTP1再尝试LTP2，保持向后兼容。 */
    {
        count = APP_CITY_COUNT; /* 新格式使用当前8个城市容量。 */
        crc_offset = APP_PREFERENCES_BYTES - 4; /* 新格式CRC位于512−4即508。 */
    }
    else
        return false; /* 两个魔数都不匹配，拒绝未知格式而非猜测。 */
    if (read32(bytes + crc_offset) != crc32(bytes, crc_offset) || bytes[11] > count) /* 检查CRC和声明城市数不超过格式容量；前者发现损坏，后者防用LTP1宣称8城市。 */
        return false; /* 校验失败时不改value和sequence。 */
    memset(&candidate, 0, sizeof(candidate)); /* 初始化整candidate，使未解码的成员有确定值。 */
    candidate.brightness = bytes[8]; /* 读亮度到候选，稍后统一判断范围。 */
    candidate.volume = bytes[9]; /* 读音量，当前不立即应用功放。 */
    candidate.landscape = bytes[10]; /* 读横屏状态，当前不立即旋转屏幕。 */
    candidate.city_count = bytes[11]; /* 保存有效城市数量。 */
    candidate.selected_city = bytes[12]; /* 保存当前城市索引。 */
    candidate.auto_rotate = bytes[14]; /* 读取自动旋转开关。 */
    candidate.idle_mode = bytes[13] ? bytes[13] : 1U; /* older version reserved zero */ /* 偏移13若为0，按历史兼容规则补成AOD的1；其他值暂存后统一校验。 */
    for (i = 0U; i < count; ++i) /* 遍历该格式全部槽容量count，不仅遍历有效城市数；因此输入缓冲必须足够包含这些槽。 */
    {
        const uint8_t *p = bytes + 16U + i * 40U; /* 按与编码相同的16+40i寻址城市记录。 */
        memcpy(candidate.cities[i].name, p, 32U); /* 固定取32字节，不主动补结束零；随后valid负责发现没有结束零的非法名称。 */
        candidate.cities[i].latitude_e4 = (int32_t)read32(p + 32U); /* 读32位再转int32恢复负纬度；超INT32_MAX的转换依赖目标编译器二进制补码行为，不能据此宣称任意C实现完全可移植。 */
        candidate.cities[i].longitude_e4 = (int32_t)read32(p + 36U); /* 按同样方法恢复经度。 */
    }
    if (!app_preferences_valid(&candidate)) /* 对解析结果再次做业务范围验证：CRC正确不代表亮度/城市索引一定合理。 */
        return false; /* 候选字段非法则丢弃，调用者原设置仍不动。 */
    *v = candidate; /* 整结构赋值，至此正式提交已验证候选。 */
    *seq = read32(bytes + 4U); /* 读出序号并一同提交；只有成功解码才更新它。 */
    return true; /* 格式、CRC和字段约束均通过，调用者可以选它为有效设置记录。 */
}
