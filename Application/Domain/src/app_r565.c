/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/app_r565.c
 * ZH: RGB565图片头校验与等比例适配。尺寸与实际文件长度必须一致，防止损坏图片导致越界读取。
 * EN: RGB565 header validation and aspect fitting.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_r565.h" /* 引入项目R565图片格式与等比缩放接口，不解析JPEG/PNG。 */
#include <string.h> /* 用memcmp检查4字节文件魔数，不要求header含字符串结束零。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: RGB565图片头校验与等比例适配中的辅助函数 app_r565_header；具体数据流见下面的调用和返回分支。
 * EN: Helper app_r565_header in RGB565 header validation and aspect fitting; see calls and return branches for its data flow.
 * 参数 / Parameters: const uint8_t header[12], uint32_t bytes, uint16_t *width, uint16_t *height
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: memcmp
 */
bool app_r565_header(const uint8_t header[12], uint32_t bytes, uint16_t *width, uint16_t *height) /* 传入至少12字节头和整个文件字节数，输出原始图像宽高。 */
{
    uint16_t w, h; /* 先把候选尺寸存在局部，全部验证通过再修改外部输出。 */
    if (!header || !width || !height || memcmp(header, "R565", 4U)) /* 拒绝空输入/输出及非R565魔数；短路防止NULL参与比较。 */
        return false; /* 不是本格式就失败，不猜测像素布局。 */
    w = (uint16_t)(header[4] | ((uint16_t)header[5] << 8)); /* 头偏移4/5按小端拼宽度，单位像素。 */
    h = (uint16_t)(header[6] | ((uint16_t)header[7] << 8)); /* 偏移6/7拼高度。 */
    if (!w || !h || w > 320U || h > 320U || bytes != 12U + (uint32_t)w * h * 2U) /* 宽高不能零、各不超过320；总长度必须恰好12头字节加w×h×2，RGB565每像素2字节，先转32位避免中间乘法过窄。 */
        return false; /* 尺寸/长度不匹配拒绝，避免行读取越过文件边界。 */
    *width = w; /* 输出已验证宽度。 */
    *height = h; /* 输出已验证高度。 */
    return true; /* 说明头和总长度符合此解析器要求；保留头字段未在此进一步校验。 */
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: RGB565图片头校验与等比例适配中的辅助函数 app_r565_fit；具体数据流见下面的调用和返回分支。
 * EN: Helper app_r565_fit in RGB565 header validation and aspect fitting; see calls and return branches for its data flow.
 * 参数 / Parameters: uint16_t sw, uint16_t sh, uint16_t mw, uint16_t mh, uint16_t *w, uint16_t *h
 * 返回类型 / Return type: void
 */
void app_r565_fit(uint16_t sw, uint16_t sh, uint16_t mw, uint16_t mh, uint16_t *w, uint16_t *h) /* 计算原图sw/sh放进最大mw/mh后的尺寸，只缩小不过度放大；不是执行像素重采样。 */
{
    if (!w || !h) /* 调用方必须提供两个输出地址。 */
        return; /* 缺输出时直接返回，避免写NULL。 */
    if (!sw || !sh || !mw || !mh) /* 任一输入维度为0不能做比例除法。 */
    {
        *w = *h = 0U; /* 无有效图像/框时两个结果都置0，调用者应跳过绘制。 */
        return; /* 结束无效输入分支。 */
    }
    *w = sw; /* 初始输出等于原宽，未超框就保持原尺寸。 */
    *h = sh; /* 原高同样保留。 */
    if (*w > mw) /* 宽度超上限才按宽缩小。 */
    {
        *h = (uint16_t)((uint32_t)*h * mw / *w); /* 高度按新宽比例缩小，乘法先用uint32，整数除法可能截断。必须先算高再覆盖旧宽。 */
        *w = mw; /* 宽更新为框最大宽。 */
    }
    if (*h > mh) /* 经过宽约束后高度仍超限，再以高为约束缩一遍。 */
    {
        *w = (uint16_t)((uint32_t)*w * mh / *h); /* 宽按新高比例缩小，使用当前尺寸保持比例近似。 */
        *h = mh; /* 高度变成框最大高。 */
    }
    if (!*w) /* 极端细长图经整数截断可能宽变0。 */
        *w = 1U; /* 有效输入至少保留1像素宽，避免后续除零或空绘制。 */
    if (!*h) /* 同理检测高度是否被截成0。 */
        *h = 1U; /* 至少1像素高；这会带来极端比例时的量化误差。 */
}
