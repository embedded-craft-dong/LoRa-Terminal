/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/include/tilt_game.h
 * ZH: 倾斜迷宫的碰撞与运动。游戏模型不依赖LVGL，传入姿态后计算下一状态。
 * EN: Tilt-maze motion and collision.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef TILT_GAME_H
#define TILT_GAME_H
#include <stdint.h>
typedef struct {int32_t x,y,vx,vy;uint8_t won;} TiltGame;
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 倾斜迷宫的碰撞与运动中的辅助函数 Tilt_Reset；具体数据流见下面的调用和返回分支。
 * EN: Helper Tilt_Reset in Tilt-maze motion and collision; see calls and return branches for its data flow.
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void Tilt_Reset(TiltGame *g);
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 倾斜迷宫的碰撞与运动：推进一个状态机步骤（Tilt_Step）。
 * EN: Tilt-maze motion and collision: advance one state-machine step (Tilt_Step).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void Tilt_Step(TiltGame *g,int ax,int ay,unsigned ms);
/* Raw board axes to the current screen: +x right, +y down. */
void Tilt_ScreenAxes(int16_t raw_x, int16_t raw_y, int landscape, int *x, int *y);
#endif
