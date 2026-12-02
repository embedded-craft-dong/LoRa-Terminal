#include "touch_math.h"
static float Abs(float x) { return x < 0 ? -x : x; }
int TouchMap_Fit(TouchMap *m, const int r[3][2], const int s[3][2])
{
    float dx1, dy1, dx2, dy2, det;
    int axis, i;
    m->valid = 0;
    for (i = 0; i < 3; ++i)
        if (r[i][0] < 10 || r[i][0] > 4085 || r[i][1] < 10 || r[i][1] > 4085 ||
            s[i][0] < 0 || s[i][0] > 319 || s[i][1] < 0 || s[i][1] > 479) return 0;
    dx1 = (float)(r[1][0] - r[0][0]); dy1 = (float)(r[1][1] - r[0][1]);
    dx2 = (float)(r[2][0] - r[0][0]); dy2 = (float)(r[2][1] - r[0][1]);
    det = dx1 * dy2 - dx2 * dy1;
    if (Abs(det) < 200000.0f) return 0;
    for (axis = 0; axis < 2; ++axis) {
        float *c = axis ? m->y : m->x;
        float ds1 = (float)(s[1][axis] - s[0][axis]);
        float ds2 = (float)(s[2][axis] - s[0][axis]);
        c[0] = (ds1 * dy2 - ds2 * dy1) / det;
        c[1] = (dx1 * ds2 - dx2 * ds1) / det;
        c[2] = s[0][axis] - c[0] * r[0][0] - c[1] * r[0][1];
        if (Abs(c[0]) > 2.0f || Abs(c[1]) > 2.0f) return 0;
    }
    m->valid = 1;
    return 1;
}
int TouchMap_Apply(const TouchMap *m, int rx, int ry, int *x, int *y)
{
    float fx, fy;
    if (!m->valid || rx < 0 || rx > 4095 || ry < 0 || ry > 4095) return 0;
    fx = m->x[0] * rx + m->x[1] * ry + m->x[2];
    fy = m->y[0] * rx + m->y[1] * ry + m->y[2];
    /* Reject rather than clamp: clamping would hide calibration failures. */
    if (fx < -32 || fx > 351 || fy < -48 || fy > 527) return 0;
    *x = (int)(fx + (fx < 0 ? -0.5f : 0.5f));
    *y = (int)(fy + (fy < 0 ? -0.5f : 0.5f));
    return 1;
}
