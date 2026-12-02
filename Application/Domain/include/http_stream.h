/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/http_stream.h
 * ZH: 增量HTTP响应解析。解析位置跨输入块保留；长度边界与分块编码需要一致处理。
 * EN: Incremental HTTP response parsing.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef HTTP_STREAM_H
#define HTTP_STREAM_H
#include <stdint.h>
typedef struct
{
    char line[1024], content_type[48];
    uint32_t limit, length, received, chunk_left;
    uint16_t used, header_bytes, status;
    uint8_t state, has_length, chunked, done, error;
} HttpStream;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 增量HTTP响应解析：初始化（Http_Init）。
 * EN: Incremental HTTP response parsing: initialize (Http_Init).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void Http_Init(HttpStream *s, uint32_t limit);
/* 1表示该字节是负载，0表示协议字节，-1为拒绝。最后一个负载同时置done。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 增量HTTP响应解析中的辅助函数 Http_Byte；具体数据流见下面的调用和返回分支。
 * EN: Helper Http_Byte in Incremental HTTP response parsing; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int Http_Byte(HttpStream *s, uint8_t byte);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 增量HTTP响应解析：关闭/释放（Http_Close）。
 * EN: Incremental HTTP response parsing: close/release (Http_Close).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int Http_Close(HttpStream *s);
#endif
