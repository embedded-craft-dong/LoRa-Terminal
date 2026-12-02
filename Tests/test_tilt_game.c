#include "tilt_game.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    TiltGame g; int x, y;
    /* The board's positive raw X means left in portrait; raw Y already means down. */
    Tilt_ScreenAxes(2000, 0, 0, &x, &y); assert(x == -2000 && y == 0);
    Tilt_ScreenAxes(-2000, 0, 0, &x, &y); assert(x == 2000 && y == 0);
    Tilt_ScreenAxes(0, -2000, 0, &x, &y); assert(x == 0 && y == -2000);
    Tilt_ScreenAxes(0, 2000, 0, &x, &y); assert(x == 0 && y == 2000);
    /* Landscape follows the LCD/touch transform (portrait_y, -portrait_x). */
    Tilt_ScreenAxes(2000, -3000, 1, &x, &y); assert(x == -3000 && y == 2000);
    Tilt_ScreenAxes(-32768, 32767, 0, &x, &y); assert(x == 32768 && y == 32767);
    Tilt_ScreenAxes(-32768, 32767, 1, &x, &y); assert(x == 32767 && y == -32768);
    for (unsigned dir = 0; dir < 4; ++dir) {
        Tilt_Reset(&g); g.x = g.y = 500;
        Tilt_Step(&g, dir == 0 ? -3500 : dir == 1 ? 3500 : 0,
                      dir == 2 ? -3500 : dir == 3 ? 3500 : 0, 40);
        assert((dir == 0 ? g.x < 500 : dir == 1 ? g.x > 500 : g.x == 500));
        assert((dir == 2 ? g.y < 500 : dir == 3 ? g.y > 500 : g.y == 500));
    }
    Tilt_Reset(&g);
    for (int n = 0; n < 100; ++n) Tilt_Step(&g, -4000, -4000, 40);
    assert(g.x == 35 && g.y == 35);
    Tilt_Reset(&g);
    for (int n = 0; n < 100; ++n) Tilt_Step(&g, 0, 3500, 40);
    assert(g.y <= 295 && !g.won); /* First wall still blocks downward motion. */
    /* Follow the two alternating corridors, then reach the lower-right goal. */
    for (int n = 0; n < 40; ++n) Tilt_Step(&g, 3500, 0, 40);
    g.vx = g.vy = 0;
    for (int n = 0; n < 7; ++n) Tilt_Step(&g, 0, 3500, 40);
    assert(g.y > 385 && g.y < 615);
    g.vx = g.vy = 0;
    for (int n = 0; n < 40; ++n) Tilt_Step(&g, -3500, 0, 40);
    g.vx = g.vy = 0;
    for (int n = 0; n < 40; ++n) Tilt_Step(&g, 0, 3500, 40);
    g.vx = g.vy = 0;
    for (int n = 0; n < 40; ++n) Tilt_Step(&g, 3500, 0, 40);
    assert(g.won);
    x = g.x; y = g.y; Tilt_Step(&g, -4000, -4000, 40); assert(g.x == x && g.y == y);
    puts("PASS game axes, directions, bounds, wall collisions and complete route");
    return 0;
}
