/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/app_measure.c
 * ZH: INA226寄存器到物理量换算。有符号电流和溢出范围必须保留；数字采样不能冒充模拟示波器。
 * EN: INA226 register-to-physical-unit conversion.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "app_measure.h" /* 头文件约定输入分流电阻单位微欧、输出电压微伏和电流微安；单位决定下面换算常数。 */
#include <string.h>
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: INA226寄存器到物理量换算：解码（app_measure_decode）。
 * EN: INA226 register-to-physical-unit conversion: decode (app_measure_decode).
 * 参数 / Parameters: const uint8_t bus[2], const uint8_t shunt[2], uint32_t resistance, uint32_t *voltage, int32_t *current
 * 返回类型 / Return type: bool
 * 计时 / Timing: 留意无符号差值与回绕；单位以变量后缀和调用约定为准。 / Observe unsigned differences, wraparound and declared units.
 */
bool app_measure_decode(const uint8_t bus[2], const uint8_t shunt[2], uint32_t resistance, /* bus/shunt各为两个按寄存器顺序读出的字节，resistance是实际分流电阻微欧值。 */
                        uint32_t *voltage, int32_t *current) /* 电压非负用uint32输出；电流允许反向用int32，不能都改成无符号。 */
{
    uint16_t v, s; /* 先保存两个16位寄存器原始码，尚未转换成物理量。 */
    int32_t signed_s; /* 分流电压是有符号补码，需要转换成正负的32位值。 */
    int64_t c; /* 用64位暂存电流乘法结果，避免缩放后超出32位再做范围判断已经太迟。 */
    if (!bus || !shunt || !voltage || !current || !resistance) /* 拒绝空输入/输出和0电阻，特别是除数为0不能进入计算。 */
        return false; /* 参数失败不写输出值。 */
    v = (uint16_t)(((uint16_t)bus[0] << 8) | bus[1]); /* 总线电压寄存器高字节在前，先左移8再或低字节；与WAV小端解析相反。 */
    s = (uint16_t)(((uint16_t)shunt[0] << 8) | shunt[1]); /* 分流电压同样按大端组16位码，符号尚未解释。 */
    if (v & 0x8000U) /* 总线电压最高位不在这里接受的有效范围，遇到该位置1就拒绝异常码。 */
        return false; /* 无效电压原始值时整次解码失败，不输出看似合理电流。 */
    signed_s = s <= 32767U ? (int32_t)s : (int32_t)s - 65536; /* 0～32767直接为正，其余减65536成为负数，明确补码解释而不依赖把uint16直接转int16的实现行为。 */
    c = (int64_t)signed_s * 2500000 / resistance; /* 分流电压每码2.5微伏，除微欧电阻得到微安，需要乘2500000；先转64位再乘防溢出，整数除法会截断。 */
    if (c > INT32_MAX || c < INT32_MIN) /* 换算结果超出int32可表示范围则拒绝，不能强转变成错误符号。 */
        return false; /* 溢出返回false，调用方应标无效而不是沿用作新测量。 */
    *voltage = (uint32_t)v * 1250U; /* 总线码乘1250得到微伏；例如码800对应1,000,000微伏即1V。 */
    *current = (int32_t)c; /* 已检查范围后转int32写出有符号微安。 */
    return true; /* 所有输入及数值范围通过；精度仍取决于电阻实值、器件误差和校准。 */
}

void app_measure_zero_reset(app_measure_zero_t *zero)
{
    if (zero) memset(zero, 0, sizeof(*zero)); /* 恢复未经调零的原始电流。 */
}
void app_measure_zero_begin(app_measure_zero_t *zero, uint32_t now_ms, uint32_t bus_uv)
{
    if (!zero) return;
    app_measure_zero_reset(zero);
    zero->started_ms = now_ms;
    zero->reference_uv = bus_uv;
    zero->status = APP_ZERO_SAMPLING; /* 由用户确认空载后开始，不能自行猜测负载已断开。 */
}
void app_measure_zero_poll(app_measure_zero_t *zero, uint32_t now_ms)
{
    if (zero && zero->status == APP_ZERO_SAMPLING &&
        (uint32_t)(now_ms-zero->started_ms) >= 5000U)
        zero->status = APP_ZERO_TIMEOUT; /* 无新样本时也必须退出，减法允许毫秒计数回绕。 */
}
void app_measure_zero_feed(app_measure_zero_t *zero, bool valid, uint32_t bus_uv, int32_t raw_ua)
{
    uint32_t difference, tolerance;
    if (!zero || (zero->status != APP_ZERO_SAMPLING && zero->status != APP_ZERO_APPLIED)) return;
    if (!valid) { zero->status = APP_ZERO_UNAVAILABLE; return; }
    difference = bus_uv > zero->reference_uv ? bus_uv-zero->reference_uv : zero->reference_uv-bus_uv;
    tolerance = zero->reference_uv/50U;
    if (tolerance < 50000U) tolerance = 50000U; /* 同工况容许2%或50mV波动；换电源后撤销旧零点。 */
    if (difference > tolerance) { zero->status = APP_ZERO_VOLTAGE_CHANGED; return; }
    if (zero->status == APP_ZERO_APPLIED) return;
    if (raw_ua < -2000 || raw_ua > 2000) { zero->status = APP_ZERO_TOO_LARGE; return; }
    if (!zero->count) zero->minimum = zero->maximum = raw_ua;
    if (raw_ua < zero->minimum) zero->minimum = raw_ua;
    if (raw_ua > zero->maximum) zero->maximum = raw_ua;
    zero->sum += raw_ua; /* 每点已限±2000uA，8点累加不会溢出。 */
    if (++zero->count < 8U) return;
    if (zero->maximum-zero->minimum > 750) { zero->status = APP_ZERO_UNSTABLE; return; }
    zero->offset_ua = zero->sum >= 0 ? (zero->sum+4)/8 : -((-zero->sum+4)/8);
    zero->status = APP_ZERO_APPLIED; /* 保留正负零偏；仅减偏移，不改变电流增益或电压值。 */
}
int32_t app_measure_zero_apply(const app_measure_zero_t *zero, int32_t raw_ua)
{
    int64_t corrected;
    if (!zero || zero->status != APP_ZERO_APPLIED) return raw_ua;
    corrected = (int64_t)raw_ua-zero->offset_ua;
    if (corrected > INT32_MAX) return INT32_MAX;
    if (corrected < INT32_MIN) return INT32_MIN;
    return (int32_t)corrected; /* 负值原样保留，不能掩盖反向电流或零点附近的噪声。 */
}
