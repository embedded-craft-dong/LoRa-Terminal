/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/app_text_page.c
 * ZH: UTF-8分页边界。多字节字符不能在中间截断；需要保留跨页字节。
 * EN: UTF-8 page boundaries.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_text_page.h"
#include <stdint.h>
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: UTF-8分页边界中的辅助函数 app_text_page；具体数据流见下面的调用和返回分支。
 * EN: Helper app_text_page in UTF-8 page boundaries; see calls and return branches for its data flow.
 * 参数 / Parameters: const unsigned char *data, size_t size, bool first, char *out, size_t cap
 * 返回类型 / Return type: size_t
 */
size_t app_text_page(const unsigned char *data, size_t size, bool first, char *out, size_t cap)
{
    size_t i = 0U, used = 0U;
    if (!out || !cap)
        return 0U;
    out[0] = 0;
    if (!data || size > APP_TEXT_READ_BYTES)
        return 0U;
    if (first && size >= 3U && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF)
        i = 3U;
    if (!first)
        while (i < size && i < 3U && (data[i] & 0xC0U) == 0x80U)
            ++i;
    while (i < size && i < APP_TEXT_PAGE_BYTES)
    {
        unsigned n = 1U, j;
        uint32_t code = data[i];
        bool valid = true;
        if (code >= 0xC2U && code <= 0xDFU)
        {
            n = 2U;
            code &= 31U;
        }
        else if (code >= 0xE0U && code <= 0xEFU)
        {
            n = 3U;
            code &= 15U;
        }
        else if (code >= 0xF0U && code <= 0xF4U)
        {
            n = 4U;
            code &= 7U;
        }
        else if (code >= 128U)
            valid = false;
        if (i + n > size)
            valid = false;
        if (valid)
            for (j = 1U; j < n; ++j)
            {
                if ((data[i + j] & 0xC0U) != 0x80U)
                {
                    valid = false;
                    break;
                }
                code = (code << 6U) | (data[i + j] & 63U);
            }
        if ((n == 2U && code < 0x80U) || (n == 3U && code < 0x800U) ||
            (n == 4U && code < 0x10000U) || code > 0x10FFFFU ||
            (code >= 0xD800U && code <= 0xDFFFU))
            valid = false;
        if (!valid)
        {
            if (used + 1U >= cap)
                break;
            out[used++] = '?';
            ++i;
            continue;
        }
        if (used + n >= cap)
            break;
        for (j = 0U; j < n; ++j)
            out[used++] = (char)data[i + j];
        if (n == 1U && code < 32U && code != '\n' && code != '\r' && code != '\t')
            out[used - 1U] = ' ';
        i += n;
    }
    out[used] = 0;
    return used;
}
