static lv_obj_t *test_game_board(void) { return lv_obj_get_child(lv_obj_get_child(s_body, 0), 1); }
static lv_obj_t *test_game_ball(void) { return lv_obj_get_child(test_game_board(), 3); }
static lv_obj_t *test_game_key(const char *text)
{
    lv_obj_t *label = find_label(lv_obj_get_child(s_body, 0), text); assert(label);
    return lv_obj_get_parent(label);
}
static void test_game_steps(unsigned count)
{
    while (count--) {
        s_now += 40; lv_tick_inc(40); monitor_sensor.acceleration_sample_ms = app_platform_time_ms();
        app_ui_desktop_poll(); render();
    }
}
static void test_game_ui(void)
{
    app_sensor_snapshot_t previous = monitor_sensor;
    memset(&monitor_sensor, 0, sizeof(monitor_sensor));
    for (unsigned landscape = 0; landscape < 2; ++landscape) {
        visit(UI_GAME); render();
        lv_obj_t *root = lv_obj_get_child(s_body, 0), *ball = test_game_ball();
        lv_area_t board, controls[4], back;
        const char *keys[] = {LV_SYMBOL_LEFT, LV_SYMBOL_RIGHT, LV_SYMBOL_UP, LV_SYMBOL_DOWN};
        lv_obj_get_coords(test_game_board(), &board);
        lv_obj_get_coords(lv_obj_get_child(s_header, 0), &back);
        assert(back.y1 >= 0 && back.y2 < board.y1);
        assert(lv_obj_has_flag(s_status_label, LV_OBJ_FLAG_HIDDEN));
        assert(!lv_obj_has_flag(s_body, LV_OBJ_FLAG_SCROLLABLE) && !lv_obj_has_flag(root, LV_OBJ_FLAG_SCROLLABLE));
        for (unsigned i = 0; i < 4; ++i) {
            lv_obj_get_coords(test_game_key(keys[i]), &controls[i]);
            assert(controls[i].x1 >= 0 && controls[i].x2 < lv_disp_get_hor_res(NULL));
            assert(controls[i].y1 >= 0 && controls[i].y2 < lv_disp_get_ver_res(NULL));
            assert(controls[i].y1 > board.y2 || controls[i].x1 > board.x2);
            assert(controls[i].x2-controls[i].x1 >= 37 && controls[i].y2-controls[i].y1 >= 39);
        }
        assert(controls[0].x2 < controls[3].x1 && controls[3].x2 < controls[1].x1);
        assert(controls[2].x1 == controls[3].x1 && controls[2].y2 < controls[3].y1);
        save(landscape ? "ui_game_landscape.ppm" : "ui_game_portrait.ppm");
        /* Real input: hold right repeatedly, release, and slide off the left key. */
        int x = (controls[1].x1 + controls[1].x2) / 2, y = (controls[1].y1 + controls[1].y2) / 2;
        int start = lv_obj_get_x(ball);
        music_pointer(x, y, true); int pressed = lv_obj_get_x(ball); assert(pressed > start);
        test_game_steps(3); assert(lv_obj_get_x(ball) > pressed);
        music_pointer(x, y, false); int stopped = lv_obj_get_x(ball);
        test_game_steps(3); assert(lv_obj_get_x(ball) == stopped);
        music_pointer((controls[0].x1+controls[0].x2)/2, (controls[0].y1+controls[0].y2)/2, true);
        assert(lv_obj_get_x(ball) < stopped);
        music_pointer(board.x1+5, board.y1+5, true); stopped = lv_obj_get_x(ball);
        test_game_steps(3); assert(lv_obj_get_x(ball) == stopped);
        music_pointer(0, 0, false);
        assert(lv_obj_get_scroll_y(s_body) == 0 && lv_obj_get_scroll_y(root) == 0);
        click_text("重来"); render(); start = lv_obj_get_y(ball);
        music_pointer((controls[3].x1+controls[3].x2)/2, (controls[3].y1+controls[3].y2)/2, true);
        assert(lv_obj_get_y(ball) > start); music_pointer(0, 0, false);
        start = lv_obj_get_y(ball);
        music_pointer((controls[2].x1+controls[2].x2)/2, (controls[2].y1+controls[2].y2)/2, true);
        assert(lv_obj_get_y(ball) < start); music_pointer(0, 0, false);
        /* Full integration through the sensor snapshot, not just a mapping unit test. */
        click_text("重来"); render(); start = lv_obj_get_x(ball);
        monitor_sensor.acceleration_valid = true;
        monitor_sensor.acceleration_x = landscape ? 0 : 2000;
        monitor_sensor.acceleration_y = landscape ? -2000 : 0;
        test_game_steps(1); assert(lv_obj_get_x(ball) < start);
        monitor_sensor.acceleration_valid = false;
        /* Reset actually returns to the same initial position; no held key leaks across navigation. */
        click_text("重来"); render(); assert(lv_obj_get_x(ball) == start);
        lv_event_send(test_game_key(LV_SYMBOL_DOWN), LV_EVENT_PRESSED, NULL);
        visit(UI_HOME); visit(UI_GAME); ball = test_game_ball(); start = lv_obj_get_y(ball);
        test_game_steps(3); assert(lv_obj_get_y(ball) == start);
        music_pointer(220,10,true);music_pointer(220,10,false); /* Neutral point valid in both resolutions. */
        app_ui_rotate(NULL); app_ui_navigation_poll(); app_ui_desktop_poll(); render();
    }
    monitor_sensor = previous; visit(UI_HOME);
    puts("PASS game UI: portrait/landscape bounds, visible field, intuitive directions, real press/hold/release/slide-off, tilt mapping and cleanup");
}
