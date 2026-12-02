/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tests/test_boot_ab.c
 * ZH: boot_ab 主机测试替身/断言。测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。
 * EN: Host test fixtures and assertions for boot_ab.
 * 上下文 / Context: 电脑测试环境；模拟外设不等于物理外设。 / Host test context; simulated peripherals are not physical hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "boot_ab.h"
#include "monocypher-ed25519.h"

uint8_t update_public_key[32];
static uint8_t secret[64], records[2][512], images[2][4096];
static uint8_t package[4096], header[256], scratch[1024];
static unsigned cursor, mutations, cut_at, torn_bytes;
static int read_fail, corrupt_write;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: boot_ab 主机测试替身/断言中的辅助函数 put32；具体数据流见下面的调用和返回分支。
 * EN: Helper put32 in Host test fixtures and assertions for boot_ab; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t *p, uint32_t v
 * 返回类型 / Return type: void
 */
static void put32(uint8_t *p, uint32_t v)
{
    unsigned i;
    for (i = 0; i < 4; i++)
        p[i] = (uint8_t)(v >> (8 * i));
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: boot_ab 主机测试替身/断言：刷新状态（refresh）。
 * EN: Host test fixtures and assertions for boot_ab: refresh state (refresh).
 * 返回类型 / Return type: void
 */
static void refresh(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: boot_ab 主机测试替身/断言中的辅助函数 progress；具体数据流见下面的调用和返回分支。
 * EN: Helper progress in Host test fixtures and assertions for boot_ab; see calls and return branches for its data flow.
 * 返回类型 / Return type: void
 */
static void progress(void)
{
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: boot_ab 主机测试替身/断言中的辅助函数 address；具体数据流见下面的调用和返回分支。
 * EN: Helper address in Host test fixtures and assertions for boot_ab; see calls and return branches for its data flow.
 * 参数 / Parameters: uint32_t a, unsigned n
 * 返回类型 / Return type: uint8_t *
 * 阅读下游调用 / Follow calls: BootAB_Record, BootAB_Base, assert
 */
static uint8_t *address(uint32_t a, unsigned n)
{
    unsigned i;
    for (i = 0; i < 2; i++)
    {
        if (a >= BootAB_Record(i) && a + n <= BootAB_Record(i) + sizeof(records[i]))
            return records[i] + a - BootAB_Record(i);
        if (a >= BootAB_Base(i) && a + n <= BootAB_Base(i) + sizeof(images[i]))
            return images[i] + a - BootAB_Base(i);
    }
    assert(0);
    return NULL;
}
/* Emulate NOR programming, including a failed callback after a partial write. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: boot_ab 主机测试替身/断言：写入（write_flash）。
 * EN: Host test fixtures and assertions for boot_ab: write (write_flash).
 * 参数 / Parameters: uint32_t a, const uint8_t *data, uint32_t n
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: address, assert
 */
static int write_flash(uint32_t a, const uint8_t *data, uint32_t n)
{
    uint8_t *p = address(a, n);
    unsigned i, limit = n;
    int failed = ++mutations == cut_at;
    if (failed && torn_bytes < limit)
        limit = torn_bytes;
    for (i = 0; i < limit; i++)
    {
        assert((p[i] & data[i]) == data[i]);
        p[i] &= data[i];
    }
    if (corrupt_write && a == UPDATE_APP_B_BASE)
        p[20] ^= 1;
    return !failed;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: boot_ab 主机测试替身/断言中的辅助函数 word；具体数据流见下面的调用和返回分支。
 * EN: Helper word in Host test fixtures and assertions for boot_ab; see calls and return branches for its data flow.
 * 参数 / Parameters: uint32_t a, uint32_t v
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: put32, write_flash
 */
static int word(uint32_t a, uint32_t v)
{
    uint8_t b[4];
    put32(b, v);
    return write_flash(a, b, 4);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: boot_ab 主机测试替身/断言中的辅助函数 erase；具体数据流见下面的调用和返回分支。
 * EN: Helper erase in Host test fixtures and assertions for boot_ab; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned first, unsigned count
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: assert, memset
 */
static int erase(unsigned first, unsigned count)
{
    unsigned slot = first >= 16, n;
    uint8_t *p;
    assert((first == 4 || first == 16) ? count == 1 : ((first == 5 || first == 17) && count == 7));
    p = (first == 4 || first == 16) ? records[slot] : images[slot];
    n = (first == 4 || first == 16) ? sizeof(records[slot]) : sizeof(images[slot]);
    if (++mutations == cut_at)
    {
        memset(p, 255, n / 2);
        return 0;
    }
    memset(p, 255, n);
    return 1;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: boot_ab 主机测试替身/断言：读取（read_package）。
 * EN: Host test fixtures and assertions for boot_ab: read (read_package).
 * 参数 / Parameters: uint8_t *p, uint32_t n
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: assert, memcpy
 */
static int read_package(uint8_t *p, uint32_t n)
{
    if (read_fail)
        return 0;
    assert(cursor + n <= sizeof(package));
    memcpy(p, package + cursor, n);
    cursor += n;
    return 1;
}
static BootABWriter writer = {{{records[0], records[1]}, {images[0], images[1]}, word, refresh},
                              erase,
                              write_flash,
                              read_package,
                              progress};
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: boot_ab 主机测试替身/断言中的辅助函数 signed_header；具体数据流见下面的调用和返回分支。
 * EN: Helper signed_header in Host test fixtures and assertions for boot_ab; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t *h, const uint8_t *image, unsigned slot, unsigned version
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memset, memcpy, put32, BootAB_Base, crypto_sha512, crypto_ed25519_sign
 */
static void signed_header(uint8_t *h, const uint8_t *image, unsigned slot, unsigned version)
{
    memset(h, 0, 256);
    memcpy(h, "LTOYUPD1", 8);
    put32(h + 8, UPDATE_FORMAT);
    put32(h + 12, UPDATE_BOARD_ID);
    put32(h + 16, version);
    put32(h + 20, sizeof(package));
    put32(h + 24, BootAB_Base(slot));
    crypto_sha512(h + 32, image, sizeof(package));
    crypto_ed25519_sign(h + 96, secret, h, 96);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: boot_ab 主机测试替身/断言中的辅助函数 fixture；具体数据流见下面的调用和返回分支。
 * EN: Helper fixture in Host test fixtures and assertions for boot_ab; see calls and return branches for its data flow.
 * 参数 / Parameters: unsigned active
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memset, put32, BootAB_Base, signed_header, memcpy
 */
static void fixture(unsigned active)
{
    unsigned i, target = 1 - active;
    memset(records, 255, sizeof(records));
    memset(images, 255, sizeof(images));
    for (i = 0; i < sizeof(package); i++)
        images[active][i] = (uint8_t)i;
    put32(images[active], 0x20030000);
    put32(images[active] + 4, BootAB_Base(active) + 9);
    signed_header(records[active], images[active], active, 1);
    put32(records[active] + AB_COMMIT_OFFSET, UPDATE_COMMIT);
    put32(records[active] + AB_CONFIRMED_OFFSET, AB_CONFIRM_MAGIC);
    memcpy(package, images[active], sizeof(package));
    put32(package + 4, BootAB_Base(target) + 9);
    signed_header(header, package, target, 2);
    cursor = mutations = cut_at = torn_bytes = 0;
    read_fail = corrupt_write = 0;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: boot_ab 主机测试替身/断言：程序/测试入口（main）。
 * EN: Host test fixtures and assertions for boot_ab: program/test entry (main).
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: crypto_ed25519_key_pair, assert, Update_HeaderValid, Update_VectorsAt, BootAB_Valid, BootAB_Select, fixture, BootAB_Install, memcmp, put32 ...
 */
int main(void)
{
    unsigned active, point, partial, count;
    uint8_t seed[32] = {0}, backup[256];
    crypto_ed25519_key_pair(secret, update_public_key, seed);
    assert(!Update_HeaderValid(NULL));
    assert(!Update_VectorsAt(NULL, 0, UPDATE_APP_BASE));
    assert(!BootAB_Valid(NULL, 0));
    assert(!BootAB_Valid(&writer.flash, 2));
    assert(BootAB_Select(NULL) == -1);
    for (active = 0; active < 2; active++)
    {
        fixture(active);
        assert(!BootAB_Install(&writer, active, active, header, scratch));
        assert(!mutations);
        assert(BootAB_Install(&writer, active, 1 - active, header, scratch));
        count = mutations;
        for (point = 1; point <= count; point++)
            for (partial = 0; partial <= 4; partial++)
            {
                fixture(active);
                cut_at = point;
                torn_bytes = partial;
                assert(!BootAB_Install(&writer, active, 1 - active, header, scratch));
                cut_at = 0;
                assert(BootAB_Valid(&writer.flash, active));
                /* A fully persisted commit may be reported failed; either complete
                 * new image or old confirmed image must remain bootable. */
                assert(BootAB_Select(&writer.flash) >= 0);
                assert(!memcmp(images[active] + 8, package + 8, sizeof(package) - 8));
            }
        fixture(active);
        assert(BootAB_Install(&writer, active, 1 - active, header, scratch));
        for (point = 0; point < AB_MAX_ATTEMPTS; point++)
            assert(BootAB_Select(&writer.flash) == (int)(1 - active));
        assert(BootAB_Select(&writer.flash) == (int)active);
        fixture(active);
        assert(BootAB_Install(&writer, active, 1 - active, header, scratch));
        put32(records[1 - active] + AB_CONFIRMED_OFFSET, AB_CONFIRM_MAGIC);
        for (point = 0; point < 6; point++)
            assert(BootAB_Select(&writer.flash) == (int)(1 - active));
        put32(records[1 - active] + AB_REJECTED_OFFSET, AB_REJECT_MAGIC);
        assert(BootAB_Select(&writer.flash) == (int)active);
    }
    fixture(0);
    memcpy(backup, header, 256);
    for (point = 0; point < 256; point++)
    {
        header[point] ^= 1;
        assert(!Update_HeaderValid(header));
        header[point] ^= 1;
    }
    assert(!memcmp(header, backup, 256));
    read_fail = 1;
    assert(!BootAB_Install(&writer, 0, 1, header, scratch));
    assert(BootAB_Select(&writer.flash) == 0);
    fixture(0);
    corrupt_write = 1;
    assert(!BootAB_Install(&writer, 0, 1, header, scratch));
    assert(BootAB_Select(&writer.flash) == 0);
    fixture(0);
    assert(BootAB_Install(&writer, 0, 1, header, scratch));
    cut_at = mutations + 1;
    assert(BootAB_Select(&writer.flash) == 0);
    cut_at = 0;
    put32(records[1] + AB_ATTEMPTS_OFFSET, 0xFFFFFFFDU);
    assert(BootAB_Select(&writer.flash) == 0);
    images[0][24] ^= 1;
    assert(BootAB_Select(&writer.flash) == -1);
    puts("PASS A/B: real Ed25519/SHA512, all header bytes, both slots, NOR partial writes/erase "
         "cuts, commit-last, read failure, corrupt image, three trials, confirmation, rejection, "
         "counter failure/corruption");
    return 0;
}
