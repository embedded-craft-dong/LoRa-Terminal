/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/app_wav.h
 * ZH: PCM WAV文件头。文件头中的字节长度、采样率和声道必须与实际数据一致。
 * EN: PCM WAV headers.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_WAV_H /* 防止WAV接口头重复展开。 */
#define APP_WAV_H /* 登记已包含标记。 */
#include <stdbool.h> /* 解析返回true/false所需类型。 */
#include <stdint.h> /* 文件长度和采样率使用32位，原始头用8位字节。 */
/* 旧录音使用标准44字节头；新录音用JUNK将PCM对齐到512字节，音频仍为单声道PCM16。 */
/* 只检查available_bytes内实际读到的前缀；data块的PCM内容不必位于此前缀中。
 * 成功后输出Hz、PCM字节数和PCM起始偏移；失败保持三个输出不变。
 * 支持跳过有界RIFF附加块及其奇数字节填充，不接受PCM以外或扩展fmt格式。 */
bool app_wav_parse_pcm16_mono(const uint8_t *header, uint32_t available_bytes,
                            uint32_t file_bytes, uint32_t *sample_rate,
                            uint32_t *data_bytes, uint32_t *data_offset);
/* 下面保留只接受固定44字节布局的旧接口；读取新录音必须使用上面的有界解析器。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: PCM WAV文件头中的辅助函数 app_wav_pcm16_mono；具体数据流见下面的调用和返回分支。
 * EN: Helper app_wav_pcm16_mono in PCM WAV headers; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_wav_pcm16_mono(const uint8_t header[44], uint32_t file_bytes, uint32_t *sample_rate, /* 解析固定44字节PCM16单声道头；file_bytes是实际整个文件长度，sample_rate是成功后的Hz输出，不会改硬件采样时钟。 */
                        uint32_t *data_bytes); /* data_bytes输出PCM区字节数，除2才是本格式采样个数；失败不能用输出当新结果。 */
#endif /* 结束WAV头保护。 */
