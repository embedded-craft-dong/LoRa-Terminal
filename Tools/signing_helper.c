/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Tools/signing_helper.c
 * ZH: signing_helper 工程工具。在电脑上运行，输入/路径/退出状态要检查；不会成为FreeRTOS中的一个任务。
 * EN: Project tool: signing_helper.
 * 上下文 / Context: 电脑端工具，不在MCU执行。 / Host-side tooling, not MCU execution.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "monocypher-ed25519.h"
#include "monocypher.h"
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <io.h>
/* Fixed-size binary stdin/stdout. Private input is never echoed or persisted. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: signing_helper 工程工具：程序/测试入口（main）。
 * EN: Project tool: signing_helper: program/test entry (main).
 * 参数 / Parameters: int argc,char **argv
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: _setmode, _fileno, strcmp, fread, getchar, crypto_ed25519_check, crypto_ed25519_key_pair, fwrite, crypto_ed25519_sign, crypto_wipe
 */
int main(int argc,char **argv)
{
    unsigned char seed[32],sk[64],pk[32],sig[64],msg[96];int result=1;
    _setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
    if(argc!=2)return 2;
    if(!strcmp(argv[1],"verify"))
    {
        if(fread(pk,1,32,stdin)!=32 || fread(sig,1,64,stdin)!=64 || fread(msg,1,96,stdin)!=96 || getchar()!=EOF)return 2;
        return crypto_ed25519_check(sig,pk,msg,96)==0 ? 0:1;
    }
    if(fread(seed,1,32,stdin)!=32)return 2;
    crypto_ed25519_key_pair(sk,pk,seed);
    if(!strcmp(argv[1],"public") && getchar()==EOF)result=fwrite(pk,1,32,stdout)==32?0:1;
    else if(!strcmp(argv[1],"sign") && fread(msg,1,96,stdin)==96 && getchar()==EOF)
    {crypto_ed25519_sign(sig,sk,msg,96);result=fwrite(sig,1,64,stdout)==64?0:1;}
    crypto_wipe(sk,sizeof(sk));crypto_wipe(seed,sizeof(seed));return result;
}
