/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/app_web_text.c
 * ZH: 网页有限正文提取。只提取文字，不执行JavaScript，也不实现完整浏览器。
 * EN: Bounded web text extraction.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_web_text.h"
#include <string.h>
#include <ctype.h>
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 网页有限正文提取中的辅助函数 match；具体数据流见下面的调用和返回分支。
 * EN: Helper match in Bounded web text extraction; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *p, unsigned n, const char *t
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: tolower
 */
static bool match(const char *p, unsigned n, const char *t)
{
    unsigned i;
    for (i = 0; t[i]; ++i)
        if (i >= n || tolower((unsigned char)p[i]) != t[i])
            return false;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 网页有限正文提取中的辅助函数 app_web_text；具体数据流见下面的调用和返回分支。
 * EN: Helper app_web_text in Bounded web text extraction; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *p, unsigned bytes, char *out, unsigned cap
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: match, strlen, memcpy
 */
bool app_web_text(const char *p, unsigned bytes, char *out, unsigned cap)
{
    unsigned i = 0, k = 0;
    bool tag = false, skip = false, space = false;
    if (!p || !out || !cap)
        return false;
    while (i < bytes && k + 1 < cap)
    {
        unsigned char c = (unsigned char)p[i];
        unsigned n = 1, j;
        if (!c)
        {
            out[0] = 0;
            return false;
        }
        if (c == '<')
        {
            if (match(p + i, bytes - i, "<script") || match(p + i, bytes - i, "<style"))
                skip = true;
            if (match(p + i, bytes - i, "</script") || match(p + i, bytes - i, "</style"))
                skip = false;
            tag = true;
            space = true;
            ++i;
            continue;
        }
        if (tag)
        {
            if (c == '>')
                tag = false;
            ++i;
            continue;
        }
        if (skip)
        {
            ++i;
            continue;
        }
        if (c <= 32U)
        {
            space = true;
            ++i;
            continue;
        }
        if (space && k)
        {
            out[k++] = ' ';
            if (k + 1 >= cap)
                break;
        }
        space = false;
        if (c == '&')
        {
            static const char *const entities[] = {"&amp;",  "&lt;",   "&gt;",
                                                   "&quot;", "&apos;", "&nbsp;"};
            static const char values[] = {'&', '<', '>', '"', '\'', ' '};
            for (j = 0; j < 6; ++j)
                if (match(p + i, bytes - i, entities[j]))
                    break;
            if (j < 6)
            {
                out[k++] = values[j];
                i += (unsigned)strlen(entities[j]);
                continue;
            }
        }
        if (c >= 128U)
        {
            n = c >= 0xc2 && c <= 0xdf   ? 2
                : c >= 0xe0 && c <= 0xef ? 3
                : c >= 0xf0 && c <= 0xf4 ? 4
                                         : 0;
            if (!n || i + n > bytes)
            {
                out[0] = 0;
                return false;
            }
            for (j = 1; j < n; ++j)
                if (((unsigned char)p[i + j] & 0xc0) != 0x80)
                {
                    out[0] = 0;
                    return false;
                }
            if (k + n >= cap)
                break;
        }
        memcpy(out + k, p + i, n);
        k += n;
        i += n;
    }
    out[k] = 0;
    return k != 0;
}
