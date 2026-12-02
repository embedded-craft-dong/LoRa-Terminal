/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/digit_model.c
 * ZH: 28×28手写数字轻量推理。固定形状量化权重与两层运算，分数差只是置信参考，不是概率。
 * EN: Lightweight 28 by 28 digit inference.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "digit_model.h"
#include <string.h>
#include "digit_weights.inc"
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 将784个像素通过32个隐藏单元和10个输出评分，返回最高分数字并给出分差。
 * EN: Evaluate 784 pixels through 32 hidden units and ten output scores; return the best digit and score margin.
 * 参数 / Parameters: const uint8_t pixels[784],float *margin
 * 返回类型 / Return type: int
 */
int Digit_Predict(const uint8_t pixels[784],float *margin)
{
    float hidden[32],scores[10], second; int i,j,best=0; int32_t sum;
    for(i=0;i<32;i++) {
        sum=0; for(j=0;j<784;j++) sum+=(int32_t)pixels[j]*digit_w1[i*784+j];
        hidden[i]=sum*(digit_s1/255.0f)+digit_b1[i];
        if(hidden[i]<0) hidden[i]=0;
    }
    for(i=0;i<10;i++) {
        float s=0;
        for(j=0;j<32;j++) s+=hidden[j]*digit_w2[i*32+j];
        scores[i]=s*digit_s2+digit_b2[i];
        if(scores[i]>scores[best]) best=i;
    }
    second=-1e30f;
    for(i=0;i<10;i++) if(i!=best && scores[i]>second) second=scores[i];
    if(margin) *margin=scores[best]-second;
    return best;
}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 28×28手写数字轻量推理中的辅助函数 Digit_Prepare；具体数据流见下面的调用和返回分支。
 * EN: Helper Digit_Prepare in Lightweight 28 by 28 digit inference; see calls and return branches for its data flow.
 * 参数 / Parameters: const uint8_t ink[784],uint8_t out[784]
 * 返回类型 / Return type: int
 * 阅读下游调用 / Follow calls: memset
 */
int Digit_Prepare(const uint8_t ink[784],uint8_t out[784])
{
    int x,y,x0=28,y0=28,x1=-1,y1=-1,w,h,dw,dh,ox,oy;
    unsigned mass=0,mx=0,my=0,points=0;
    memset(out,0,784);
    for(y=0;y<28;y++) for(x=0;x<28;x++) if(ink[y*28+x]) {
        if(x<x0)x0=x;
        if(x>x1)x1=x;
        if(y<y0)y0=y;
        if(y>y1)y1=y;
        points++;
    }
    if(points<4) return 0;
    w=x1-x0+1;h=y1-y0+1;
    dw=w>=h?20:(w*20+h/2)/h; dh=h>=w?20:(h*20+w/2)/w;
    if(dw<1)dw=1;
    if(dh<1)dh=1;
    /* Nearest-neighbour resampling is bounded and deterministic on Cortex-M4. */
    for(y=0;y<dh;y++) for(x=0;x<dw;x++) {
        unsigned v=ink[(y0+y*h/dh)*28+x0+x*w/dw];
        mass+=v;mx+=v*x;my+=v*y;
    }
    if(!mass)return 0;
    ox=14-(int)(mx/mass);oy=14-(int)(my/mass);
    for(y=0;y<dh;y++) for(x=0;x<dw;x++)
        if(x+ox>=0 && x+ox<28 && y+oy>=0 && y+oy<28)
            out[(y+oy)*28+x+ox]=ink[(y0+y*h/dh)*28+x0+x*w/dw];
    return 1;
}
