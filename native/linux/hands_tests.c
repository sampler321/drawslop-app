/* What pen, fingers and keys become, without a desktop: the listeners of wl_shim.c are called as Wayland would.
   clang -Inative -Itarget/linux/wl native/linux/hands_tests.c target/linux/c_obj/[!wh]*-protocol.o $(pkg-config --cflags --libs wayland-client wayland-egl wayland-cursor xkbcommon) -lm -ldl -o target/linux/hands && target/linux/hands */
#include "linux/wl_shim.c"
#include <stdio.h>
static int bad;
#define IS(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); bad++; } } while (0)
#define F(x) wl_fixed_from_double(x)
static DsEv e;
static int next(void) { memset(&e, 0, sizeof e); return dslx_wl_pop_event(&e); }

int main(void) {
    g_wl.scale = 2;
    /* The system takes three fingers away, one of which had gone already. */
    touch_down(0, 0, 1, 1, 0, 0, F(10), F(20));
    touch_down(0, 0, 1, 1, 0, 1, F(30), F(40));
    touch_down(0, 0, 1, 1, 0, 5, F(50), F(60));
    touch_up(0, 0, 1, 1, 1);
    for (int i = 0; i < 4; i++) IS(next());
    touch_cancel(0, 0);
    IS(next() && e.kind == 11 && e.dev == 2 && e.id == 1 && e.flags == 128 && e.x == 20 && e.y == 40);
    IS(next() && e.kind == 11 && e.dev == 2 && e.id == 6 && e.flags == 128 && e.x == 100);
    IS(!next());
    touch_down(0, 0, 1, 1, 0, 0, F(1), F(1));
    IS(next() && e.kind == 1 && e.id == 1);
    touch_up(0, 0, 1, 1, 0);
    IS(next() && e.kind == 3 && !next());

    /* A pen that knows how hard it is pressed: nothing is nothing. One that does not gets the middle. */
    struct pen_tool pen = {0}, stick = {0};
    tool_cap(&pen, 0, ZWP_TABLET_TOOL_V2_CAPABILITY_TILT);
    IS(!pen.has_pressure);
    tool_cap(&pen, 0, ZWP_TABLET_TOOL_V2_CAPABILITY_PRESSURE);
    struct pen_tool *t[2] = {&pen, &stick};
    for (int i = 0; i < 2; i++) {
        tool_prox_in(t[i], 0, 1, 0, 0);
        tool_motion(t[i], 0, F(5), F(6)); tool_frame(t[i], 0, 1);
        IS(next() && e.kind == 10 && e.dev == 1 && e.x == 10 && e.p == 0);
        tool_down(t[i], 0, 1); if (!i) tool_pressure(t[i], 0, 65535); tool_frame(t[i], 0, 2);
        IS(next() && e.kind == 1 && e.p == (i ? .5f : 1));
        tool_motion(t[i], 0, F(7), F(6)); if (!i) tool_pressure(t[i], 0, 0); tool_frame(t[i], 0, 3);
        IS(next() && e.kind == 2 && e.p == (i ? .5f : 0));
        tool_up(t[i], 0); tool_frame(t[i], 0, 4);
        IS(next() && e.kind == 3 && !next());
        tool_prox_out(t[i], 0);
        IS(next() && e.kind == 14 && !next());
    }

    /* A pen that is taken away while it draws, or that lifts and leaves in one moment: the line ends first. */
    for (int i = 0; i < 2; i++) {
        tool_prox_in(&pen, 0, 1, 0, 0); tool_motion(&pen, 0, F(5), F(6)); tool_down(&pen, 0, 1); tool_frame(&pen, 0, 2);
        IS(next() && e.kind == 1);
        if (i) tool_up(&pen, 0);
        tool_prox_out(&pen, 0); tool_frame(&pen, 0, 3);
        IS(next() && e.kind == 3 && e.x == 10); IS(next() && e.kind == 14 && e.dev == 1 && !next());
    }
    /* A mouse that is unplugged with its button down lets go; one that hangs still does nothing. */
    ptr_motion(0, 0, 1, F(20), F(30)); IS(next() && e.kind == 10);
    ptr_button(0, 0, 1, 2, BTN_LEFT, 1); IS(next() && e.kind == 1);
    pointer_gone(); IS(next() && e.kind == 3 && e.x == 40 && e.y == 60 && !next());
    ptr_motion(0, 0, 3, F(25), F(30)); IS(next() && e.kind == 10 && !next());
    pointer_gone(); IS(!next());
    /* The desktop took the mouse away with its button down, and it comes back with none. */
    ptr_button(0, 0, 1, 2, BTN_LEFT, 1); IS(next() && e.kind == 1);
    ptr_enter(0, 0, 2, 0, F(100), F(30)); IS(next() && e.kind == 3 && e.x == 50 && !next());
    ptr_button(0, 0, 1, 2, BTN_LEFT, 1); IS(next() && e.kind == 1 && e.x == 200);
    ptr_button(0, 0, 1, 2, BTN_LEFT, 0); IS(next() && e.kind == 3 && !next());
    /* As many dots on another screen, but half as many points twice as large: that is another size too. */
    g_wl.logical_w = 2000; g_wl.logical_h = 1400; g_wl.scale = 1; update_phys_dims(); g_wl.resized = 0; while (next()) {}
    g_wl.logical_w = 1000; g_wl.logical_h = 700; g_wl.scale = 2; update_phys_dims();
    IS(g_wl.resized && g_wl.phys_w == 2000 && g_wl.phys_h == 1400 && next() && e.kind == 8 && !next());
    g_wl.resized = 0; update_phys_dims(); IS(!g_wl.resized && !next());

    /* Space is held while the window loses the keyboard: it goes up. Shift let go before the key: the key goes up as what it went down as. */
    g_wl.xkb_ctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    g_wl.xkb_keymap = xkb_keymap_new_from_names(g_wl.xkb_ctx, 0, XKB_KEYMAP_COMPILE_NO_FLAGS);
    IS(g_wl.xkb_keymap != 0);
    if (g_wl.xkb_keymap) {
        g_wl.xkb_state = xkb_state_new(g_wl.xkb_keymap);
        kb_key(0, 0, 1, 1, KEY_SPACE, 1);
        IS(next() && e.kind == 5 && e.key == 32); IS(next() && e.kind == 13 && e.key == 32);
        kb_leave(0, 0, 1, 0);
        IS(next() && e.kind == 6 && e.key == 32 && !next());
        kb_key(0, 0, 1, 1, KEY_1, 1);
        IS(next() && e.kind == 5 && e.key == '1'); IS(next() && e.kind == 13);
        kb_modifiers(0, 0, 1, 1 << xkb_keymap_mod_get_index(g_wl.xkb_keymap, XKB_MOD_NAME_SHIFT), 0, 0, 0);
        kb_key(0, 0, 1, 1, KEY_1, 0);
        IS(next() && e.kind == 6 && e.key == '1' && !next());
        kb_leave(0, 0, 1, 0);
        IS(!next());
    }

    /* Words from the keyboard on the screen: letter by letter, also those of more than one byte, and only while a field is open. */
    words_commit(0, 0, "x"); words_done(0, 0, 1);
    IS(!next());
    dslx_wl_typing(2);
    words_commit(0, 0, "a\xC3\xA9\xE6\xBC\xA2\xF0\x9F\x8E\xA8\n"); words_delete(0, 0, 1, 0); words_done(0, 0, 1);
    const uint32_t say[6] = {8, 'a', 0xE9, 0x6F22, 0x1F3A8, 13};
    for (int i = 0; i < 6; i++) IS(next() && e.kind == 13 && e.key == say[i]);
    IS(!next());
    words_commit(0, 0, 0); words_done(0, 0, 2); IS(!next());
    { char many[1200]; memset(many, 0, sizeof many); for (int i = 0; i < 1000; i += 2) memcpy(many + i, "\xC3\xA9", 2); words_commit(0, 0, many); words_done(0, 0, 3); int n = 0; while (next()) { IS(e.key == 0xE9); n++; } IS(n > 100 && n <= 255); }
    dslx_wl_typing(0);

    /* A click of the wheel is one step; two fingers on a touchpad move the page, with Ctrl they zoom, and pinching zooms and turns by what is new. */
    g_wl.mods = 0;
    g_wl.ptr_x = 40; g_wl.ptr_y = 60;
    ptr_axis_source(0, 0, WL_POINTER_AXIS_SOURCE_WHEEL); ptr_axis_discrete(0, 0, 0, 1); ptr_axis(0, 0, 9, 0, F(10)); ptr_frame(0, 0);
    IS(next() && e.kind == 4 && e.p == -1 && e.x == 40 && !next());
    ptr_axis_source(0, 0, WL_POINTER_AXIS_SOURCE_FINGER); ptr_axis(0, 0, 9, 0, F(3)); ptr_axis(0, 0, 9, 1, F(-2)); ptr_frame(0, 0);
    IS(next() && e.kind == 15 && e.flags == 64 && e.tx == 4 && e.ty == -6 && e.p == 0 && e.y == 60 && !next());
    ptr_axis_source(0, 0, WL_POINTER_AXIS_SOURCE_FINGER); ptr_axis(0, 0, 9, 0, F(3)); ptr_frame(0, 0);
    IS(next() && e.kind == 15 && e.flags == 0 && !next());
    ptr_axis_source(0, 0, WL_POINTER_AXIS_SOURCE_FINGER); ptr_axis_stop(0, 0, 9, 0); ptr_frame(0, 0);
    IS(!next());
    g_wl.mods = 8;
    ptr_axis_source(0, 0, WL_POINTER_AXIS_SOURCE_FINGER); ptr_axis(0, 0, 9, 0, F(-50)); ptr_frame(0, 0);
    IS(next() && e.kind == 15 && e.flags == 72 && e.tx == 0 && e.ty == 0 && fabsf(e.p - .5f) < 1e-6f && !next());
    g_wl.mods = 0;
    pinch_begin(0, 0, 1, 9, 0, 2);
    pinch_update(0, 0, 9, F(1), F(0), F(2), F(90));
    IS(next() && e.kind == 15 && e.flags == 64 && e.tx == 2 && fabsf(e.p - logf(2)) < 1e-6f && fabsf(e.tw - 1.5707963f) < 1e-5f && !next());
    pinch_update(0, 0, 9, F(0), F(0), F(1), F(0));
    IS(next() && e.flags == 0 && fabsf(e.p + logf(2)) < 1e-6f && e.tw == 0 && !next());
    ptr_button(0, 0, 1, 9, BTN_LEFT, 1); IS(next() && e.kind == 1);
    pinch_update(0, 0, 9, F(0), F(0), F(2), F(0)); IS(!next()); /* not under a line that is being drawn */
    ptr_button(0, 0, 1, 9, BTN_LEFT, 0); IS(next() && e.kind == 3 && !next());

    /* A held key says itself again after a while; Ctrl+D as well; a key that is up says nothing. */
    if (g_wl.xkb_state) {
        kb_repeat_info(0, 0, 50, 30);
        kb_key(0, 0, 1, 1, KEY_BACKSPACE, 1);
        IS(next() && e.kind == 5 && e.key == 8); IS(next() && e.kind == 13);
        key_again(); IS(!next());
        usleep(40000); key_again();
        IS(next() && e.kind == 5 && e.key == 8 && (e.flags & 64)); IS(next() && e.kind == 13 && e.key == 8);
        key_again(); IS(!next());
        kb_key(0, 0, 1, 1, KEY_BACKSPACE, 0); usleep(40000); key_again();
        IS(next() && e.kind == 6 && !next());
        kb_key(0, 0, 1, 1, KEY_LEFTSHIFT, 1); usleep(40000); key_again();
        IS(next() && e.kind == 5 && !next()); kb_key(0, 0, 1, 1, KEY_LEFTSHIFT, 0); next();
        kb_modifiers(0, 0, 1, 1 << xkb_keymap_mod_get_index(g_wl.xkb_keymap, XKB_MOD_NAME_CTRL), 0, 0, 0);
        kb_key(0, 0, 1, 1, KEY_D, 1); usleep(40000); key_again();
        IS(next() && e.kind == 5 && e.key == 'D' && !(e.flags & 64)); IS(next() && e.kind == 5 && e.key == 'D' && (e.flags & 64) && !next()); /* the app knows that this is still one copy */
        kb_leave(0, 0, 1, 0); IS(next() && e.kind == 6 && !next());
        kb_key(0, 0, 1, 1, KEY_Z, 1); next(); kb_leave(0, 0, 1, 0); next();
        /* A Russian keyboard: letters are typed as they are, and shortcuts are where they are on an American one. */
        const struct xkb_rule_names ru = { .layout = "ru" };
        struct xkb_keymap *m = xkb_keymap_new_from_names(g_wl.xkb_ctx, &ru, XKB_KEYMAP_COMPILE_NO_FLAGS);
        if (m) {
            g_wl.xkb_keymap = m; g_wl.xkb_state = xkb_state_new(m);
            kb_key(0, 0, 1, 1, KEY_Z, 1);
            IS(next() && e.kind == 5 && e.key == 'Z'); IS(next() && e.kind == 13 && e.key == 0x44f);
            kb_key(0, 0, 1, 1, KEY_Z, 0); IS(next() && e.kind == 6 && e.key == 'Z' && !next());
            IS(key_vk(KEY_M) == 'M' && key_vk(KEY_A) == 'A' && key_vk(KEY_L) == 'L' && key_vk(KEY_P) == 'P' && key_vk(KEY_LEFTBRACE) == 219 && key_vk(KEY_1) == '1');
        }
    }

    /* Keys with signs, page up, and the numbers at the side; with Shift it is still the same key. */
    if (g_wl.xkb_state) {
        const struct { const char *at; uint32_t key, vk, sign; } rows[] = {
            {"us", KEY_PAGEUP, 33, 0}, {"us", KEY_PAGEDOWN, 34, 0}, {"us", KEY_SEMICOLON, 186, 0}, {"us", KEY_EQUAL, 187, 0}, {"us", KEY_COMMA, 188, 0}, {"us", KEY_MINUS, 189, 0}, {"us", KEY_DOT, 190, 0},
            {"us", KEY_SLASH, 191, 0}, {"us", KEY_GRAVE, 192, 0}, {"us", KEY_BACKSLASH, 220, 0}, {"us", KEY_APOSTROPHE, 222, 0}, {"us", KEY_LEFTBRACE, 219, '['}, {"us", KEY_RIGHTBRACE, 221, ']'}, {"us", KEY_7, '7', 0},
            {"fr", KEY_1, '1', 0}, {"fr", KEY_6, '6', 0}, {"fr", KEY_0, '0', 0}, {"fr", KEY_Q, 'A', 0}, {"fr", KEY_LEFTBRACE, 219, 0}, {"de", KEY_LEFTBRACE, 219, 0xDC}, {"de", KEY_RIGHTBRACE, 221, '+'}, {"de", KEY_Y, 'Z', 0},
            {"ru", KEY_SEMICOLON, 0, 0}, {"ru", KEY_Z, 'Z', 0}, {"ru", KEY_LEFTBRACE, 219, 0x425}, {"pl", KEY_S, 'S', 0} };
        for (unsigned i = 0; i < sizeof rows / sizeof *rows; i++) {
            const struct xkb_rule_names n = { .layout = rows[i].at };
            struct xkb_keymap *m = xkb_keymap_new_from_names(g_wl.xkb_ctx, &n, XKB_KEYMAP_COMPILE_NO_FLAGS);
            if (!m) continue;
            g_wl.xkb_keymap = m; g_wl.xkb_state = xkb_state_new(m);
            const uint32_t flat = key_vk(rows[i].key);
            xkb_state_update_mask(g_wl.xkb_state, 1u << xkb_keymap_mod_get_index(m, XKB_MOD_NAME_SHIFT), 0, 0, 0, 0, 0);
            const uint32_t up = key_vk(rows[i].key);
            xkb_state_update_mask(g_wl.xkb_state, 0, 0, 0, 0, 0, 0);
            if (rows[i].vk && (flat != rows[i].vk || up != rows[i].vk)) { printf("FAILED %s key %u: %u, with Shift %u, not %u\n", rows[i].at, rows[i].key, flat, up, rows[i].vk); bad++; }
            if (rows[i].sign && dslx_wl_key_sign(rows[i].vk) != rows[i].sign) { printf("FAILED %s key %u has the sign %u\n", rows[i].at, rows[i].key, dslx_wl_key_sign(rows[i].vk)); bad++; }
            /* AltGr types a Polish letter, and that is no Ctrl. */
            if (!strcmp(rows[i].at, "pl")) {
                const xkb_mod_index_t alt = xkb_keymap_mod_get_index(m, "Mod5");
                if (alt != XKB_MOD_INVALID) { kb_modifiers(0, 0, 1, 1u << alt, 0, 0, 0); IS(!(g_wl.mods & 8)); kb_key(0, 0, 1, 1, KEY_S, 1); IS(next() && e.kind == 5); IS(next() && e.kind == 13 && e.key == 0x15B && !next()); kb_key(0, 0, 1, 1, KEY_S, 0); next(); kb_modifiers(0, 0, 1, 0, 0, 0, 0); }
            }
        }
        /* A sign is typed once. */
        const struct xkb_rule_names us = { .layout = "us" };
        g_wl.xkb_keymap = xkb_keymap_new_from_names(g_wl.xkb_ctx, &us, XKB_KEYMAP_COMPILE_NO_FLAGS); g_wl.xkb_state = xkb_state_new(g_wl.xkb_keymap);
        kb_key(0, 0, 1, 1, KEY_SEMICOLON, 1); IS(next() && e.kind == 5 && e.key == 186); IS(next() && e.kind == 13 && e.key == ';' && !next());
        kb_key(0, 0, 1, 1, KEY_SEMICOLON, 0); IS(next() && e.kind == 6 && e.key == 186 && !next());
    }
    /* An accent and a letter: one letter, in a field for words only. On an American international keyboard ' is one of those, and with a space it is itself. */
    {
        const struct xkb_rule_names intl = { .layout = "us", .variant = "intl" };
        setenv("LC_ALL", "en_US.UTF-8", 1);
        g_wl.xkb_keymap = xkb_keymap_new_from_names(g_wl.xkb_ctx, &intl, XKB_KEYMAP_COMPILE_NO_FLAGS);
        IS(g_wl.xkb_keymap != 0); g_wl.xkb_state = xkb_state_new(g_wl.xkb_keymap);
        const struct { uint32_t a, b, makes; } two[] = { {KEY_APOSTROPHE, KEY_E, 0xE9}, {KEY_GRAVE, KEY_A, 0xE0}, {KEY_APOSTROPHE, KEY_SPACE, '\''} };
        dslx_wl_typing(1);
        for (unsigned i = 0; i < 3; i++) {
            uint32_t typed[8]; int n = 0;
            kb_key(0, 0, 1, 1, two[i].a, 1); kb_key(0, 0, 1, 1, two[i].a, 0); kb_key(0, 0, 1, 1, two[i].b, 1); kb_key(0, 0, 1, 1, two[i].b, 0);
            while (next()) if (e.kind == 13 && n < 8) typed[n++] = e.key;
            if (n != 1 || typed[0] != two[i].makes) { printf("FAILED accent %u: %d letters, the first %x\n", i, n, n ? typed[0] : 0); bad++; }
        }
        kb_key(0, 0, 1, 1, KEY_E, 1); IS(next() && e.kind == 5); IS(next() && e.kind == 13 && e.key == 'e' && !next()); kb_key(0, 0, 1, 1, KEY_E, 0); next();
        dslx_wl_typing(0);
        kb_key(0, 0, 1, 1, KEY_APOSTROPHE, 1); kb_key(0, 0, 1, 1, KEY_APOSTROPHE, 0); while (next()) {}
        kb_key(0, 0, 1, 1, KEY_E, 1); IS(next() && e.kind == 5 && e.key == 'E'); IS(next() && e.kind == 13 && e.key == 'e'); kb_key(0, 0, 1, 1, KEY_E, 0); while (next()) {}
    }
    /* A laptop of 1920 by 1080 dots at 200 %: no window larger than that, and none that has to be. */
    {
        float w = 0, h = 0;
        g_wl.screens[0] = (struct screen){ .out = (struct wl_output *)1, .w = 1920, .h = 1080, .scale = 2, .on = 1 };
        IS(room(&w, &h) && w == 960 && h == 540);
        g_wl.screens[0].turned = 1; IS(room(&w, &h) && w == 540 && h == 960);
        xdg_toplevel_configure_bounds(0, 0, 960, 500); IS(room(&w, &h) && w == 960 && h == 500);
        g_wl.logical_w = 1280; g_wl.logical_h = 800; xdg_toplevel_configure(0, 0, 0, 0, 0); IS(g_wl.logical_w == 960 && g_wl.logical_h == 500);
        xdg_toplevel_configure(0, 0, 700, 900, 0); IS(g_wl.logical_w == 700 && g_wl.logical_h == 900);
        g_wl.screens[0] = (struct screen){ 0 }; g_wl.room_w = g_wl.room_h = 0; IS(!room(&w, &h));
    }
    /* The buttons at the thumb are keys. */
    ptr_button(0, 0, 1, 1, BTN_SIDE, 1); IS(next() && e.kind == 5 && e.key == 5); ptr_button(0, 0, 1, 1, BTN_SIDE, 0); IS(next() && e.kind == 6 && e.key == 5 && !next());
    ptr_button(0, 0, 1, 1, BTN_EXTRA, 1); IS(next() && e.kind == 5 && e.key == 6); ptr_button(0, 0, 1, 1, BTN_EXTRA, 0); IS(next() && e.kind == 6 && !next());

    /* What is clicked while a file window is open is not for the page; that the window should close is. */
    ptr_button(0, 0, 1, 1, BTN_LEFT, 1);
    ptr_motion(0, 0, 1, F(3), F(3));
    ptr_button(0, 0, 1, 1, BTN_LEFT, 0);
    xdg_toplevel_close(0, 0);
    q_drop_input();
    IS(next() && e.kind == 3); IS(next() && e.kind == 9 && !next());

    /* Points that are read at once keep the times at which they were made. */
    now_ms(); usleep(60000);
    { int off = 0; /* over and over: a clock that is rounded twice is wrong only now and then */
      for (int k = 0; k < 20000; k++) {
        const uint32_t n = (uint32_t)(mono_ns() / 1000000ull); g_wl.last_t = 0;
        for (uint32_t i = 0; i < 4; i++) touch_motion(0, 0, n - 3 + i, 0, F(i), F(1));
        for (int i = 0; i < 4; i++) { if (!next()) off++; else if (e.t != n - 3 + i - (uint32_t)(g_wl.t0_ns / 1000000ull)) off++; } }
      IS(off == 0); }
    touch_motion(0, 0, 5, 0, F(1), F(1)); /* another clock */
    IS(next() && now_ms() - e.t < 50);
    touch_motion(0, 0, (uint32_t)(mono_ns() / 1000000ull) - 5000, 0, F(1), F(1)); /* longer ago than the app is there */
    IS(next());

    /* A pen on X11: pressure, tilt and turning between the ends the driver tells, and only what changed. */
    {
        g_wl.scale = 1; g_wl.pen_in_prox = 0; g_wl.pen_pending_kind = 0; g_wl.pen_dirty = 0; g_wl.mods = 0;
        struct x_dev q = { .id = 9, .pen = 1, .eraser = 1, .turns = 1, .at = { 2, 3, 4, 5 }, .lo = { 0, -64, -64, -900 }, .hi = { 2048, 63, 63, 899 } };
        q.tool.is_eraser = 1; q.tool.has_pressure = 1; q.tool.has_turn = 1;
        tool_hw_id(&q.tool, 0, 0, 2083); IS(q.tool.key == 2083);
        tool_hw_serial(&q.tool, 0, 0, 77); tool_hw_id(&q.tool, 0, 0, 2083); IS(q.tool.key == 77);
        g_x.dev[0] = q; g_x.devs = 1;
        double v[6] = { 0, 0, 1024, 30, -20, -900 };
        unsigned char m[1] = { 63 };
        XIDeviceEvent x = { .evtype = XI_ButtonPress, .detail = 1, .sourceid = 9, .event_x = 100.5, .event_y = 50.25, .valuators = { 1, m, v } };
        x.mods.effective = ControlMask;
        XGenericEventCookie c = { .evtype = XI_ButtonPress, .data = &x };
        x_input(&c);
        IS(next() && e.kind == 1 && e.dev == 1 && e.x == 100.5f && e.y == 50.25f && fabsf(e.p - .5f) < .001f && e.tx == 30 && e.ty == -20 && e.flags == (1 | 8) && e.key == 77 && fabsf(e.tw - 180) < .1f);
        double w[1] = { 2048 };
        m[0] = 4; x.evtype = c.evtype = XI_Motion; x.detail = 0; x.valuators.values = w; x.mods.effective = 0; x.event_x = 101;
        x_input(&c);
        IS(next() && e.kind == 2 && e.p == 1 && e.tx == 30 && e.flags == 1 && !next());
        x.evtype = c.evtype = XI_ButtonRelease; x.detail = 1; m[0] = 0;
        x_input(&c);
        IS(next() && e.kind == 3 && e.p == 0 && !next());
        /* A pen that can not tell says nothing, also after one that could. */
        g_x.dev[0].tool.has_turn = g_x.dev[0].turns = 0; x.evtype = c.evtype = XI_Motion; x.detail = 0; x.event_x = 103; m[0] = 0;
        x_input(&c);
        IS(next() && e.tw == 0 && !next());
    }
    printf(bad ? "%d failed\n" : "all good\n", bad);
    return bad != 0;
}
