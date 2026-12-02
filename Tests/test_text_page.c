/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_text_page.c
 * ZH: text_page 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for text_page.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_text_page.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: text_page 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for text_page: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: memset, memcpy, app_text_page, assert, memcmp, strcmp, puts
 */
int main(void)
{
    unsigned offset, split;
    unsigned char data[1500];
    char result[1600], page[484];
    for (split = 0; split < 4; ++split)
    {
        unsigned n = 0, used = 0;
        memset(data, 'x', 479U + split);
        n = 479U + split;
        memcpy(data + n, "\xE4\xB8\xAD\xF0\x9F\x98\x80", 7);
        n += 7;
        memset(data + n, 'z', 600);
        n += 600;
        for (offset = 0; offset < n; offset += APP_TEXT_PAGE_BYTES)
        {
            unsigned len = n - offset;
            if (len > APP_TEXT_READ_BYTES)
                len = APP_TEXT_READ_BYTES;
            size_t got = app_text_page(data + offset, len, offset == 0, page, sizeof(page));
            memcpy(result + used, page, got);
            used += (unsigned)got;
        }
        assert(used == n && !memcmp(result, data, n));
    }
    assert(app_text_page((const unsigned char *)"\xEF\xBB\xBF"
                                                "abc",
                         6, true, page, sizeof(page)) == 3 &&
           !strcmp(page, "abc"));
    app_text_page((const unsigned char *)"\xED\xA0\x80\xC0\xAF", 5, true, page, sizeof(page));
    assert(!strcmp(page, "?????"));
    app_text_page((const unsigned char *)"\xE4\xB8", 2, true, page, sizeof(page));
    assert(!strcmp(page, "??"));
    assert(app_text_page(data, 484, true, page, sizeof(page)) == 0);
    assert(app_text_page(data, 10, true, page, 1) == 0 && page[0] == 0);
    puts("PASS: UTF-8 fixed page reassembly, CJK/4-byte boundary, BOM, malformed/truncated input, "
         "capacities");
    return 0;
}
