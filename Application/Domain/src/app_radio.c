/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/app_radio.c
 * ZH: LoRa帧、CRC、ACK与重试。重传必须识别重复帧；CRC是检错，不是身份认证。
 * EN: LoRa frames, CRC, ACK and retries.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_radio.h"
#include <string.h>
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa帧、CRC、ACK与重试：计算循环冗余校验（crc16）。
 * EN: LoRa frames, CRC, ACK and retries: calculate CRC (crc16).
 * 参数 / Parameters: const uint8_t *p, unsigned n
 * 返回类型 / Return type: uint16_t
 */
static uint16_t crc16(const uint8_t *p, unsigned n)
{
    uint16_t c = 0xFFFFU;
    unsigned bit;
    while (n--)
    {
        c ^= (uint16_t)*p++ << 8;
        for (bit = 0U; bit < 8U; ++bit)
            c = (uint16_t)((c & 0x8000U) ? ((uint32_t)c << 1) ^ 0x1021U : ((uint32_t)c << 1));
    }
    return c;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa帧、CRC、ACK与重试中的辅助函数 app_radio_pack；具体数据流见下面的调用和返回分支。
 * EN: Helper app_radio_pack in LoRa frames, CRC, ACK and retries; see calls and return branches for its data flow.
 * 参数 / Parameters: uint8_t *p, uint8_t type, uint8_t seq, const uint8_t *data, unsigned n
 * 返回类型 / Return type: unsigned
 * 阅读下游调用 / Follow calls: memcpy, crc16
 */
unsigned app_radio_pack(uint8_t *p, uint8_t type, uint8_t seq, const uint8_t *data, unsigned n)
{
    uint16_t crc;
    if (!p || n > APP_RADIO_PAYLOAD || (n && !data))
        return 0;
    p[0] = 0xA5U;
    p[1] = 0x5AU;
    p[2] = type;
    p[3] = seq;
    p[4] = (uint8_t)n;
    if (n)
        memcpy(p + 5U, data, n);
    crc = crc16(p + 2U, n + 3U);
    p[n + 5U] = (uint8_t)crc;
    p[n + 6U] = (uint8_t)(crc >> 8);
    return n + 7U;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa帧、CRC、ACK与重试：初始化（app_radio_init）。
 * EN: LoRa frames, CRC, ACK and retries: initialize (app_radio_init).
 * 参数 / Parameters: app_radio_t *r
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: memset
 */
void app_radio_init(app_radio_t *r)
{
    memset(r, 0, sizeof(*r));
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa帧、CRC、ACK与重试中的辅助函数 app_radio_message；具体数据流见下面的调用和返回分支。
 * EN: Helper app_radio_message in LoRa frames, CRC, ACK and retries; see calls and return branches for its data flow.
 * 参数 / Parameters: app_radio_t *r, const uint8_t *text, unsigned n, uint32_t now
 * 返回类型 / Return type: bool
 * 阅读下游调用 / Follow calls: app_radio_pack
 */
bool app_radio_message(app_radio_t *r, const uint8_t *text, unsigned n, uint32_t now)
{
    if (!text || !n || n > APP_RADIO_PAYLOAD || r->waiting)
        return false;
    r->pending_sequence = ++r->sequence;
    r->packet_bytes = (uint8_t)app_radio_pack(r->packet, 1U, r->pending_sequence, text, n);
    r->retries = 0U;
    r->waiting = true;
    r->failed = false;
    r->sent_ms = now - 2500U;
    return true;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa帧、CRC、ACK与重试中的辅助函数 app_radio_discontinuity；具体数据流见下面的调用和返回分支。
 * EN: Helper app_radio_discontinuity in LoRa frames, CRC, ACK and retries; see calls and return branches for its data flow.
 * 参数 / Parameters: app_radio_t *r
 * 返回类型 / Return type: void
 */
void app_radio_discontinuity(app_radio_t *r)
{
    r->used = 0U;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa帧、CRC、ACK与重试：接收（app_radio_receive）。
 * EN: LoRa frames, CRC, ACK and retries: receive (app_radio_receive).
 * 参数 / Parameters: app_radio_t *r, uint8_t b, uint32_t now
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: crc16, memcpy, payload
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
void app_radio_receive(app_radio_t *r, uint8_t b, uint32_t now)
{
    unsigned n;
    uint16_t crc;
    if (r->used && (uint32_t)(now - r->last_byte_ms) > 1000U)
        r->used = 0U;
    r->last_byte_ms = now;
    if (!r->used)
    {
        if (b == 0xA5U)
            r->parser[r->used++] = b;
        return;
    }
    if (r->used == 1U && b != 0x5AU)
    {
        r->used = b == 0xA5U ? 1U : 0U;
        return;
    }
    r->parser[r->used++] = b;
    if (r->used < 5U)
        return;
    n = r->parser[4];
    if (n > APP_RADIO_PAYLOAD)
    {
        r->used = 0U;
        ++r->crc_errors;
        return;
    }
    if (r->used < n + 7U)
        return;
    r->used = 0U;
    crc = crc16(r->parser + 2U, n + 3U);
    if (r->parser[n + 5U] != (uint8_t)crc || r->parser[n + 6U] != (uint8_t)(crc >> 8))
    {
        ++r->crc_errors;
        return;
    }
    if (r->parser[2] == 2U && !n && r->waiting && r->parser[3] == r->pending_sequence)
    {
        r->waiting = false;
        ++r->acknowledged;
    }
    else if (r->parser[2] == 1U)
    {
        r->ack_pending = true;
        r->ack_sequence = r->parser[3];
        if (!r->have_last || r->last_sequence != r->parser[3] || r->last_crc != crc)
        {
            memcpy(r->message, r->parser + 5U, n);
            r->message[n] = 0U;
            ++r->received;
            r->have_last = true;
            r->last_sequence = r->parser[3];
            r->last_crc = crc;
        }
    }
    else if (r->payload)
        r->payload(r->parser[2], r->parser[3], r->parser + 5U, n, now);
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: LoRa帧、CRC、ACK与重试中的辅助函数 app_radio_tick；具体数据流见下面的调用和返回分支。
 * EN: Helper app_radio_tick in LoRa frames, CRC, ACK and retries; see calls and return branches for its data flow.
 * 参数 / Parameters: app_radio_t *r, uint32_t now, app_radio_send_fn send, void *context
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: app_radio_pack, send
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
void app_radio_tick(app_radio_t *r, uint32_t now, app_radio_send_fn send, void *context)
{
    uint8_t ack[7];
    if (r->used && (uint32_t)(now - r->last_byte_ms) > 1000U)
        r->used = 0U;
    if (r->ack_pending)
    {
        app_radio_pack(ack, 2U, r->ack_sequence, NULL, 0U);
        if (send(context, ack, 7U))
            r->ack_pending = false;
    }
    else if (r->waiting && (uint32_t)(now - r->sent_ms) >= 2500U)
    {
        if (r->retries >= 4U)
        {
            r->waiting = false;
            r->failed = true;
        }
        else if (send(context, r->packet, r->packet_bytes))
        {
            ++r->retries;
            r->sent_ms = now;
        }
        /* AUX一直忙也必须最终退出，避免请求永远挂起。 */
        else if ((uint32_t)(now - r->sent_ms) > 12500U)
        {
            r->waiting = false;
            r->failed = true;
        }
    }
}
