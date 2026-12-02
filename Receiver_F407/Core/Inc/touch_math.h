#ifndef HIL_TOUCH_MATH_H
#define HIL_TOUCH_MATH_H
typedef struct { float x[3], y[3]; int valid; } TouchMap;
int TouchMap_Fit(TouchMap *map, const int raw[3][2], const int screen[3][2]);
int TouchMap_Apply(const TouchMap *map, int rx, int ry, int *x, int *y);
#endif
