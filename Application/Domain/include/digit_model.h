/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/digit_model.h
 * ZH: 28×28手写数字轻量推理。固定形状量化权重与两层运算，分数差只是置信参考，不是概率。
 * EN: Lightweight 28 by 28 digit inference.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef DIGIT_MODEL_H
#define DIGIT_MODEL_H
#include <stdint.h>
/* 28x28 grayscale, white ink / black background. Scores are logits, not calibrated confidence. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 将784个像素通过32个隐藏单元和10个输出评分，返回最高分数字并给出分差。
 * EN: Evaluate 784 pixels through 32 hidden units and ten output scores; return the best digit and score margin.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int Digit_Predict(const uint8_t pixels[784], float *margin);
/* Tight ink bounding box -> 20x20 fit -> intensity centroid at center of 28x28. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 28×28手写数字轻量推理中的辅助函数 Digit_Prepare；具体数据流见下面的调用和返回分支。
 * EN: Helper Digit_Prepare in Lightweight 28 by 28 digit inference; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
int Digit_Prepare(const uint8_t ink[784], uint8_t out[784]);
#endif
