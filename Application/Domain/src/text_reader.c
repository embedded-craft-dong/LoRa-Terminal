/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/text_reader.c
 * ZH: 文本和编码读取辅助。编码边界与显示页大小不同，不能简单按字符指针随意截断。
 * EN: Text and encoding helpers.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "text_reader.h"
#include <string.h>
#include <ctype.h>
/* 有界纯文本提取器，不执行HTML/脚本，不加载图片、CSS或第三方资源。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 文本和编码读取辅助中的辅助函数 Text_Extract；具体数据流见下面的调用和返回分支。
 * EN: Helper Text_Extract in Text and encoding helpers; see calls and return branches for its data flow.
 * 参数 / Parameters: const char *in, size_t n, char *out, size_t cap
 * 返回类型 / Return type: size_t
 * 阅读下游调用 / Follow calls: tolower, strncmp, strlen, memcmp
 */
size_t Text_Extract(const char *in, size_t n, char *out, size_t cap)
{
    size_t i = 0, j = 0, k;
    char tag[24];
    int hidden = 0, newline = 0;
    if (!cap)
        return 0;
    while (i < n && j + 1 < cap)
    {
        unsigned char c = in[i++];
        if (c == '<')
        {
            k = 0;
            while (i < n && in[i] != '>')
            {
                if (k + 1 < sizeof(tag))
                    tag[k++] = (char)tolower((unsigned char)in[i]);
                i++;
            }
            if (i < n)
                i++;
            tag[k] = 0;
            if (!strncmp(tag, "script", 6) || !strncmp(tag, "style", 5))
                hidden = 1;
            if (!strncmp(tag, "/script", 7) || !strncmp(tag, "/style", 6))
                hidden = 0;
            if (!strncmp(tag, "/p", 2) || !strncmp(tag, "br", 2) || !strncmp(tag, "/div", 4) ||
                !strncmp(tag, "/li", 3) || !strncmp(tag, "/h", 2))
                newline = 1;
            continue;
        }
        if (hidden)
            continue;
        if (c == '&')
        {
            static const char *entity[] = {"amp;", "lt;", "gt;", "quot;", "apos;", "nbsp;"};
            static const char replace[] = "&<>\"' ";
            unsigned e;
            for (e = 0; e < 6; e++)
                if (n - i >= strlen(entity[e]) && !memcmp(in + i, entity[e], strlen(entity[e])))
                {
                    c = replace[e];
                    i += strlen(entity[e]);
                    break;
                }
        }
        if (c < 32 && c != '\n' && c != '\r' && c != '\t')
            continue;
        if (newline && j && out[j - 1] != '\n')
        {
            out[j++] = '\n';
            if (j + 1 >= cap)
                break;
        }
        newline = 0;
        if (c == '\n' || c == '\r' || c == '\t' || c == ' ')
        {
            if (!j || out[j - 1] == ' ' || out[j - 1] == '\n')
                continue;
            c = ' ';
        }
        out[j++] = (char)c;
    }
    while (j && (out[j - 1] == ' ' || out[j - 1] == '\n'))
        j--;
    /* 截断时移除未完成的UTF8尾字符。 */
    if (j)
    {
        size_t start = j - 1;
        unsigned need;
        while (start && ((unsigned char)out[start] & 0xC0) == 0x80)
            start--;
        need = ((unsigned char)out[start] & 0xF8) == 0xF0   ? 4
               : ((unsigned char)out[start] & 0xF0) == 0xE0 ? 3
               : ((unsigned char)out[start] & 0xE0) == 0xC0 ? 2
                                                            : 1;
        if (j - start < need)
            j = start;
    }
    out[j] = 0;
    return j;
}
