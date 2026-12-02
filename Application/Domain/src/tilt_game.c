/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Domain/src/tilt_game.c
 * ZH: 倾斜迷宫的碰撞与运动。游戏模型不依赖LVGL，传入姿态后计算下一状态。
 * EN: Tilt-maze motion and collision.
 * 上下文 / Context: 调用方持有状态；纯算法不自行调度或访问硬件。 / Caller-owned state; algorithms do not schedule tasks or access hardware.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#include "tilt_game.h"
void Tilt_ScreenAxes(int16_t raw_x, int16_t raw_y, int landscape, int *x, int *y)
{
    /* 板载X轴与竖屏向右相反，Y轴保持。先修正安装方向，再旋转屏幕坐标。
       LCD方向1的触点映射为(y, 239-x)，向量只保留(y, -x)。 */
    int portrait_x = -(int)raw_x;
    *x = landscape ? (int)raw_y : portrait_x;
    *y = landscape ? -portrait_x : (int)raw_y;
}
/* Logical playfield 0..1000, ball radius 35. No heap, physics bounded per update. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 倾斜迷宫的碰撞与运动中的辅助函数 Tilt_Reset；具体数据流见下面的调用和返回分支。
 * EN: Helper Tilt_Reset in Tilt-maze motion and collision; see calls and return branches for its data flow.
 * 参数 / Parameters: TiltGame*g
 * 返回类型 / Return type: void
 */
void Tilt_Reset(TiltGame*g){g->x=g->y=100;g->vx=g->vy=0;g->won=0;}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 倾斜迷宫的碰撞与运动中的辅助函数 limit；具体数据流见下面的调用和返回分支。
 * EN: Helper limit in Tilt-maze motion and collision; see calls and return branches for its data flow.
 * 参数 / Parameters: int x,int n
 * 返回类型 / Return type: int
 */
static int limit(int x,int n){return x>n?n:(x< -n?-n:x);}
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 倾斜迷宫的碰撞与运动：推进一个状态机步骤（Tilt_Step）。
 * EN: Tilt-maze motion and collision: advance one state-machine step (Tilt_Step).
 * 参数 / Parameters: TiltGame*g,int ax,int ay,unsigned ms
 * 返回类型 / Return type: void
 * 阅读下游调用 / Follow calls: limit
 */
void Tilt_Step(TiltGame*g,int ax,int ay,unsigned ms)
{
    int x,y;if(g->won)return;if(ms>80)ms=80;
    ax=limit(ax,4000);ay=limit(ay,4000);
    g->vx=limit((g->vx*7)/8+ax/128,40);g->vy=limit((g->vy*7)/8+ay/128,40);
    x=g->x+g->vx*(int)ms/40;y=g->y+g->vy*(int)ms/40;
    if(x<35){x=35;g->vx=0;}if(x>965){x=965;g->vx=0;}
    if(y<35){y=35;g->vy=0;}if(y>965){y=965;g->vy=0;}
    if((x<685 && y>295 && y<385)||(x>315 && y>615 && y<705)){x=g->x;y=g->y;g->vx=g->vy=0;}
    g->x=x;g->y=y;if(x>850 && y>850)g->won=1;
}
