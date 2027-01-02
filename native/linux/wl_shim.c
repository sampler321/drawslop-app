#define _GNU_SOURCE
#include "wl_shim.h"

#include <errno.h>
#include <linux/input-event-codes.h>
#include <math.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#include <wayland-client.h>
#include <wayland-cursor.h>
#include <wayland-egl.h>
#include <xkbcommon/xkbcommon.h>
#include <xkbcommon/xkbcommon-compose.h>

#include "xdg-shell-client-protocol.h"
#include "tablet-v2-client-protocol.h"
#include "pointer-gestures-client-protocol.h"
#include "text-input-client-protocol.h"
#include "viewporter-client-protocol.h"
#include "fractional-scale-v1-client-protocol.h"
#include "xdg-decoration-client-protocol.h"

#define SCREENS 12
#define EV_CAP 2048
#define MAX_TABLET_TOOLS 16
#define MAX_TOUCH_POINTS 16
#define KEYS 768

struct pen_tool {
    struct zwp_tablet_tool_v2 *tool;
    int32_t is_eraser;
    int32_t has_pressure;
    int32_t has_turn;
    uint32_t key; /* which pen this is, 0 when nobody tells */
    uint32_t near_serial; /* of when it last came near: with that the pointer under it may be changed */
};
/* The picture of a pointer. The mouse and the pen need one each. */
struct pointer_pic { struct wl_surface *surface; struct wp_viewport *viewport; };

struct touch_pt {
    int32_t active;
    int32_t id;
    float x, y;
};

static struct {
    struct wl_display *display;
    struct wl_registry *registry;
    struct wl_compositor *compositor;
    struct wl_shm *shm;
    struct wl_seat *seat;
    struct wl_pointer *pointer;
    struct wl_keyboard *keyboard;
    struct wl_touch *touch;
    struct wl_surface *surface;
    struct wl_egl_window *egl_window;
    struct xdg_wm_base *xdg_wm_base;
    struct xdg_surface *xdg_surface;
    struct xdg_toplevel *xdg_toplevel;
    struct wp_viewporter *viewporter;
    struct wp_viewport *viewport;
    struct wp_fractional_scale_manager_v1 *frac_mgr;
    struct wp_fractional_scale_v1 *frac_scale;
    int frac_told; /* it has said how large things are */
    struct zxdg_decoration_manager_v1 *frame_mgr;
    struct zxdg_toplevel_decoration_v1 *frame;
    float room_w, room_h; /* how large a window may be here, as the desktop says; 0: it does not */
    int32_t least_w, least_h; /* the smallest it was told */
    struct zwp_tablet_manager_v2 *tablet_mgr;
    struct zwp_text_input_manager_v3 *words_mgr;
    struct zwp_text_input_v3 *words;
    int words_here, words_want; /* the desktop lets this window have words; the app has a field open: 1 a search, 2 a name */
    char words_new[512]; /* what comes with the next done */
    uint32_t words_back;
    struct zwp_pointer_gestures_v1 *gestures;
    struct zwp_pointer_gesture_pinch_v1 *pinch;
    struct { double x, y; int32_t clicks; uint32_t source, time; int any, on; } roll; /* what a wheel or two fingers did in this frame; on: the fingers are still down */
    float pinch_was; /* how far apart the fingers were at the last step, 1 where they came down */
    int pinch_new;
    struct zwp_tablet_seat_v2 *tablet_seat;
    struct pen_tool tools[MAX_TABLET_TOOLS];
    struct pen_tool *pen_near; /* the one that is over the window */

    struct wl_cursor_theme *cursor_theme;
    struct pointer_pic mouse_pic, pen_pic;
    uint32_t pointer_serial, serial; /* serial: of the last key or button, which is what lets a program put something on the clipboard */
    uint32_t cursor_kind;
    uint32_t cursor_applied_serial;
    uint32_t cursor_applied_kind;
    int32_t cursor_theme_scale;

    struct xkb_context *xkb_ctx;
    struct xkb_keymap *xkb_keymap;
    struct xkb_state *xkb_state;
    struct xkb_compose_table *parts_of; /* what an accent and a letter make together */
    struct xkb_compose_state *parts;
    int parts_asked;
    uint32_t mods;
    uint32_t held[KEYS]; /* what each key that is down was said to be */
    uint32_t rep_key, rep_vk, rep_ch; /* the key that is held, and what it says again */
    uint64_t rep_at; /* when it says it next, 0: nothing is held */
    int32_t rep_rate, rep_wait; /* as the desktop has it: times a second, and how long before the first; the first is 0 until it was told */
    struct wl_callback *frame_cb;
    struct screen { struct wl_output *out; uint32_t name; int32_t mhz; int on; int32_t scale, w, h, turned; } screens[SCREENS]; /* mhz: thousandths of a picture a second; on: the window is on it */
    float dims_w, dims_h, dims_scale; /* what phys_w and phys_h were worked out from */

    float logical_w, logical_h;
    float scale;
    uint32_t phys_w, phys_h;
    uint32_t egl_w, egl_h;
    int32_t configured;
    int32_t resized;
    int32_t fullscreen;
    int32_t closing;
    int32_t open;

    /* Pointer state */
    float ptr_x, ptr_y;
    uint32_t ptr_buttons;
    uint32_t ptr_down_flags;
    uint32_t last_ptr_kind;
    float last_ptr_x, last_ptr_y;
    uint32_t last_ev_t;

    /* Tablet stylus state */
    int32_t pen_in_prox; int32_t pen_left; /* out of reach, to be said when its line has ended */
    int32_t pen_down;
    uint32_t pen_barrel;
    uint32_t (*sign_of)(uint32_t); /* X11 asks in its own way */
    uint32_t pen_pending_kind;
    float pen_x, pen_y, pen_p, pen_tx, pen_ty, pen_tw;
    int32_t pen_dirty;

    /* Touch state */
    struct touch_pt touches[MAX_TOUCH_POINTS];

    /* Ring buffer */
    DsEv q[EV_CAP];
    uint32_t q_head;
    uint32_t q_tail;
    uint64_t t0_ns;
    uint32_t last_t;
} g_wl;

static uint64_t mono_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

/* In whole ticks of the clock the desktop counts on: rounded by itself, a sample would be a millisecond off now and then. */
static uint32_t ms_at(uint64_t n) {
    if (g_wl.t0_ns == 0) g_wl.t0_ns = n;
    return (uint32_t)(n / 1000000ull - g_wl.t0_ns / 1000000ull);
}
static uint32_t now_ms(void) { return ms_at(mono_ns()); }

static void q_push_raw(DsEv ev) {
    /* Coalesce consecutive mouse hover-only events so stale hover never piles up. */
    if (ev.kind == 10 && ev.dev == 0 && g_wl.q_head != g_wl.q_tail) {
        uint32_t prev = (g_wl.q_tail + EV_CAP - 1) % EV_CAP;
        if (g_wl.q[prev].kind == 10 && g_wl.q[prev].dev == 0) {
            g_wl.q[prev] = ev;
            return;
        }
    }
    uint32_t next = (g_wl.q_tail + 1) % EV_CAP;
    if (next == g_wl.q_head) {
        g_wl.q_head = (g_wl.q_head + 1) % EV_CAP;
    }
    g_wl.q[g_wl.q_tail] = ev;
    g_wl.q_tail = next;
}

static void q_push(DsEv ev) {
    /* When it happened, not when it was read: several points of a pen come at once, and with one time for all a line is smoothed wrongly.
       Desktops count on the clock mono_ns() reads; a time that does not fit that is left alone. */
    const uint64_t n = mono_ns();
    uint32_t t = ms_at(n);
    if (ev.t) {
        uint32_t ago = (uint32_t)(n / 1000000ull) - ev.t;
        if (ago < 60000 && ago <= t) t -= ago; /* also when the app was busy for a while: with one time for all, a whole line is a dot */
        if (t < g_wl.last_t) t = g_wl.last_t;
    }
    g_wl.last_t = t;
    if (ev.dev == 0 && (ev.kind == 1 || ev.kind == 2 || ev.kind == 3)) {
        if (t <= g_wl.last_ev_t) t = g_wl.last_ev_t + 1;
        /* mouseWay parity: emit final move before release if pointer moved since last sample. */
        if (ev.kind == 3 && (g_wl.last_ptr_kind == 1 || g_wl.last_ptr_kind == 2) &&
            (ev.x != g_wl.last_ptr_x || ev.y != g_wl.last_ptr_y)) {
            DsEv mv = ev;
            mv.kind = 2;
            mv.t = t;
            q_push_raw(mv);
            t += 1;
        }
        g_wl.last_ev_t = t;
        g_wl.last_ptr_kind = ev.kind;
        g_wl.last_ptr_x = ev.x;
        g_wl.last_ptr_y = ev.y;
    }
    ev.t = t;
    q_push_raw(ev);
}

static uint32_t xkb_keysym_to_vk(xkb_keysym_t sym) {
    if (sym >= XKB_KEY_a && sym <= XKB_KEY_z) return (uint32_t)(sym - 32);
    if (sym >= XKB_KEY_A && sym <= XKB_KEY_Z) return (uint32_t)sym;
    if (sym >= XKB_KEY_0 && sym <= XKB_KEY_9) return (uint32_t)sym;
    if (sym >= XKB_KEY_KP_0 && sym <= XKB_KEY_KP_9) return (uint32_t)(sym - XKB_KEY_KP_0 + '0');
    switch (sym) {
        case XKB_KEY_space:        return 32;
        case XKB_KEY_bracketleft:
        case XKB_KEY_braceleft:    return 219; /* VK_OEM_4 */
        case XKB_KEY_bracketright:
        case XKB_KEY_braceright:   return 221; /* VK_OEM_6 */
        case XKB_KEY_BackSpace:    return 8;
        case XKB_KEY_Tab:
        case XKB_KEY_ISO_Left_Tab: return 9;
        case XKB_KEY_Return:
        case XKB_KEY_KP_Enter:     return 13;
        case XKB_KEY_Escape:       return 27;
        case XKB_KEY_Delete:
        case XKB_KEY_KP_Delete:    return 46;
        case XKB_KEY_Left:
        case XKB_KEY_KP_Left:      return 37;
        case XKB_KEY_Up:
        case XKB_KEY_KP_Up:        return 38;
        case XKB_KEY_Right:
        case XKB_KEY_KP_Right:     return 39;
        case XKB_KEY_Down:
        case XKB_KEY_KP_Down:      return 40;
        case XKB_KEY_Home:
        case XKB_KEY_KP_Home:      return 36;
        case XKB_KEY_End:
        case XKB_KEY_KP_End:       return 35;
        case XKB_KEY_Page_Up:
        case XKB_KEY_KP_Page_Up:   return 33;
        case XKB_KEY_Page_Down:
        case XKB_KEY_KP_Page_Down: return 34;
        case XKB_KEY_semicolon:    return 186;
        case XKB_KEY_equal:
        case XKB_KEY_plus:
        case XKB_KEY_KP_Equal:
        case XKB_KEY_KP_Add:       return 187;
        case XKB_KEY_comma:        return 188;
        case XKB_KEY_minus:
        case XKB_KEY_KP_Subtract:  return 189;
        case XKB_KEY_period:       return 190;
        case XKB_KEY_slash:        return 191;
        case XKB_KEY_grave:        return 192;
        case XKB_KEY_backslash:    return 220;
        case XKB_KEY_apostrophe:   return 222;
        case XKB_KEY_F1:           return 112;
        case XKB_KEY_F2:           return 113;
        case XKB_KEY_F3:           return 114;
        case XKB_KEY_F4:           return 115;
        case XKB_KEY_F5:           return 116;
        case XKB_KEY_F6:           return 117;
        case XKB_KEY_F7:           return 118;
        case XKB_KEY_F8:           return 119;
        case XKB_KEY_F9:           return 120;
        case XKB_KEY_F10:          return 121;
        case XKB_KEY_F11:          return 122;
        case XKB_KEY_F12:          return 123;
        case XKB_KEY_Shift_L:
        case XKB_KEY_Shift_R:      return 16;
        case XKB_KEY_Control_L:
        case XKB_KEY_Control_R:    return 17;
        case XKB_KEY_Alt_L:
        case XKB_KEY_Alt_R:        return 18;
        default:                   return 0;
    }
}

static void update_phys_dims(void) {
    float sc = g_wl.scale > 0.25f ? g_wl.scale : 1.0f;
    float fpw = floorf(g_wl.logical_w * sc + 0.5f);
    float fph = floorf(g_wl.logical_h * sc + 0.5f);
    if (fpw < 64.0f) fpw = 64.0f;
    if (fph < 64.0f) fph = 64.0f;
    uint32_t pw = (uint32_t)fpw;
    uint32_t ph = (uint32_t)fph;
    /* On another screen as many dots can be half as many points twice as large. */
    if (pw != g_wl.phys_w || ph != g_wl.phys_h || g_wl.logical_w != g_wl.dims_w || g_wl.logical_h != g_wl.dims_h || sc != g_wl.dims_scale) {
        g_wl.dims_w = g_wl.logical_w; g_wl.dims_h = g_wl.logical_h; g_wl.dims_scale = sc;
        g_wl.phys_w = pw;
        g_wl.phys_h = ph;
        g_wl.resized = 1;
        if (g_wl.viewport && g_wl.logical_w >= 1.0f && g_wl.logical_h >= 1.0f) {
            wp_viewport_set_destination(g_wl.viewport, (int32_t)g_wl.logical_w, (int32_t)g_wl.logical_h);
        } else if (g_wl.surface) {
            int32_t isc = (int32_t)floorf(sc + 0.5f);
            if (isc < 1) isc = 1;
            wl_surface_set_buffer_scale(g_wl.surface, isc);
        }
        if (g_wl.egl_window && (pw != g_wl.egl_w || ph != g_wl.egl_h)) {
            wl_egl_window_resize(g_wl.egl_window, (int)pw, (int)ph, 0, 0);
            g_wl.egl_w = pw;
            g_wl.egl_h = ph;
        }
        DsEv ev = {0};
        ev.kind = 8;
        ev.x = (float)pw;
        ev.y = (float)ph;
        q_push(ev);
    }
}

int32_t dslx_x_on(void);
static void x_cursor(void);
/* Paints the pointer of this moment; x and y: the point of it that points. */
static int pointer_paint(struct pointer_pic *c, int32_t *x, int32_t *y) {
    int32_t isc = (int32_t)floorf((g_wl.scale > 0.25f ? g_wl.scale : 1.0f) + 0.5f);
    if (isc < 1) isc = 1;
    if (g_wl.cursor_theme && g_wl.cursor_theme_scale != isc) {
        wl_cursor_theme_destroy(g_wl.cursor_theme);
        g_wl.cursor_theme = NULL;
    }
    if (!g_wl.cursor_theme && g_wl.shm) {
        /* As large as the desktop has them: somebody may need large ones. */
        const char *z = getenv("XCURSOR_SIZE");
        const int want = z ? atoi(z) : 0;
        g_wl.cursor_theme = wl_cursor_theme_load(getenv("XCURSOR_THEME"), (want >= 8 && want <= 256 ? want : 24) * isc, g_wl.shm);
        g_wl.cursor_theme_scale = isc;
    }
    if (!c->surface && g_wl.compositor) {
        c->surface = wl_compositor_create_surface(g_wl.compositor);
        if (c->surface && g_wl.viewporter) c->viewport = wp_viewporter_get_viewport(g_wl.viewporter, c->surface);
    }
    if (!g_wl.cursor_theme || !c->surface) return 0;

    const char *names[3] = {"left_ptr", "default", NULL};
    if (g_wl.cursor_kind == 2) { names[0] = "fleur"; names[1] = "move"; names[2] = "grabbing"; }
    else if (g_wl.cursor_kind == 3) { names[0] = "hand2"; names[1] = "pointer"; names[2] = "left_ptr"; }
    else if (g_wl.cursor_kind == 4) { names[0] = "crosshair"; names[1] = "cross"; names[2] = "left_ptr"; }

    struct wl_cursor *cur = NULL;
    for (int i = 0; i < 3 && names[i] && !cur; i++) {
        cur = wl_cursor_theme_get_cursor(g_wl.cursor_theme, names[i]);
    }
    if (!cur || cur->image_count == 0) return 0;
    struct wl_cursor_image *img = cur->images[0];
    struct wl_buffer *buf = wl_cursor_image_get_buffer(img);
    if (!buf) return 0;
    const int32_t w = (int32_t)img->width, h = (int32_t)img->height;
    /* A theme has a few sizes only, and gives the nearest: 64 where 72 was asked for at 300 %. That is no multiple of 3, and then the desktop cuts the app off. */
    if (c->viewport) wp_viewport_set_destination(c->viewport, w / isc > 0 ? w / isc : 1, h / isc > 0 ? h / isc : 1);
    else { while (isc > 1 && (w % isc || h % isc)) isc--; wl_surface_set_buffer_scale(c->surface, isc); }
    wl_surface_attach(c->surface, buf, 0, 0);
    wl_surface_damage(c->surface, 0, 0, w, h);
    wl_surface_commit(c->surface);
    *x = (int32_t)img->hotspot_x / isc; *y = (int32_t)img->hotspot_y / isc;
    return 1;
}
static void apply_cursor(void) {
    if (dslx_x_on()) { x_cursor(); return; }
    if (!g_wl.pointer || !g_wl.pointer_serial) return;
    if (g_wl.cursor_applied_serial == g_wl.pointer_serial &&
        g_wl.cursor_applied_kind == g_wl.cursor_kind) {
        return;
    }
    g_wl.cursor_applied_serial = g_wl.pointer_serial;
    g_wl.cursor_applied_kind = g_wl.cursor_kind;

    if (g_wl.cursor_kind == 1) {
        wl_pointer_set_cursor(g_wl.pointer, g_wl.pointer_serial, NULL, 0, 0);
        return;
    }
    int32_t x, y;
    if (pointer_paint(&g_wl.mouse_pic, &x, &y)) wl_pointer_set_cursor(g_wl.pointer, g_wl.pointer_serial, g_wl.mouse_pic.surface, x, y);
}
/* The same under a pen. Without it the desktop shows an arrow there, on top of the ring of the brush. */
static void pen_cursor(void) {
    struct pen_tool *p = g_wl.pen_near;
    if (!p || !p->tool) return;
    int32_t x = 0, y = 0;
    if (g_wl.cursor_kind == 1) zwp_tablet_tool_v2_set_cursor(p->tool, p->near_serial, NULL, 0, 0);
    else if (pointer_paint(&g_wl.pen_pic, &x, &y)) zwp_tablet_tool_v2_set_cursor(p->tool, p->near_serial, g_wl.pen_pic.surface, x, y);
}

/* How much room there is for a window: what the desktop says, or else the screen. At 200 % a laptop is only 960 by 540 points. */
static int room(float *w, float *h) {
    *w = g_wl.room_w; *h = g_wl.room_h;
    for (int here = 1; here >= 0 && (*w < 1 || *h < 1); here--)
        for (int i = 0; i < SCREENS; i++) {
            const struct screen *s = &g_wl.screens[i];
            if (!s->out || (here && !s->on) || s->w < 1 || s->h < 1) continue;
            const float k = s->scale > 1 ? (float)s->scale : 1;
            *w = fmaxf(*w, (float)(s->turned ? s->h : s->w) / k); *h = fmaxf(*h, (float)(s->turned ? s->w : s->h) / k);
        }
    return *w >= 1 && *h >= 1;
}
/* No window smaller than the buttons need, but never more than there is room for. */
static void least_size(void) {
    float w, h;
    if (!g_wl.xdg_toplevel) return;
    if (!room(&w, &h)) w = h = 600;
    const int32_t a = (int32_t)fminf(600, w), b = (int32_t)fminf(600, h);
    if (a == g_wl.least_w && b == g_wl.least_h) return;
    g_wl.least_w = a; g_wl.least_h = b;
    xdg_toplevel_set_min_size(g_wl.xdg_toplevel, a, b);
}

/* ---- xdg-shell listeners ---- */
static void xdg_wm_base_ping(void *data, struct xdg_wm_base *wm, uint32_t serial) {
    (void)data;
    xdg_wm_base_pong(wm, serial);
}
static const struct xdg_wm_base_listener xdg_wm_base_l = { .ping = xdg_wm_base_ping };

static void xdg_surface_configure(void *data, struct xdg_surface *surf, uint32_t serial) {
    (void)data;
    xdg_surface_ack_configure(surf, serial);
    g_wl.configured = 1;
    update_phys_dims();
    if (g_wl.surface) wl_surface_commit(g_wl.surface);
}
static const struct xdg_surface_listener xdg_surface_l = { .configure = xdg_surface_configure };

static void xdg_toplevel_configure(void *data, struct xdg_toplevel *tl, int32_t w, int32_t h, struct wl_array *states) {
    (void)data; (void)tl;
    float rw, rh;
    if (w > 0 && h > 0) {
        g_wl.logical_w = (float)w;
        g_wl.logical_h = (float)h;
    } else if (room(&rw, &rh)) { /* as large as the app likes, and that is never more than fits */
        g_wl.logical_w = fminf(g_wl.logical_w, rw);
        g_wl.logical_h = fminf(g_wl.logical_h, rh);
    }
    least_size();
    if (states) {
        int32_t fs = 0;
        uint32_t *st;
        wl_array_for_each(st, states) {
            if (*st == XDG_TOPLEVEL_STATE_FULLSCREEN) fs = 1;
        }
        g_wl.fullscreen = fs;
    }
}
static void xdg_toplevel_close(void *data, struct xdg_toplevel *tl) {
    (void)data; (void)tl;
    g_wl.closing = 1;
    DsEv ev = {0};
    ev.kind = 9;
    q_push(ev);
}
#ifdef XDG_TOPLEVEL_CONFIGURE_BOUNDS_SINCE_VERSION
static void xdg_toplevel_configure_bounds(void *data, struct xdg_toplevel *tl, int32_t w, int32_t h) {
    (void)data; (void)tl;
    g_wl.room_w = w > 0 && h > 0 ? (float)w : 0;
    g_wl.room_h = w > 0 && h > 0 ? (float)h : 0;
}
#endif
#ifdef XDG_TOPLEVEL_WM_CAPABILITIES_SINCE_VERSION
static void xdg_toplevel_wm_caps(void *data, struct xdg_toplevel *tl, struct wl_array *caps) {
    (void)data; (void)tl; (void)caps;
}
#endif
static const struct xdg_toplevel_listener xdg_toplevel_l = {
    .configure = xdg_toplevel_configure,
    .close = xdg_toplevel_close,
#ifdef XDG_TOPLEVEL_CONFIGURE_BOUNDS_SINCE_VERSION
    .configure_bounds = xdg_toplevel_configure_bounds,
#endif
#ifdef XDG_TOPLEVEL_WM_CAPABILITIES_SINCE_VERSION
    .wm_capabilities = xdg_toplevel_wm_caps,
#endif
};

/* ---- fractional-scale-v1 listener ---- */
static void frac_preferred_scale(void *data, struct wp_fractional_scale_v1 *fs, uint32_t scale) {
    (void)data; (void)fs;
    if (scale > 0) {
        g_wl.scale = (float)scale / 120.0f;
        g_wl.frac_told = 1;
        update_phys_dims();
    }
}
static const struct wp_fractional_scale_v1_listener frac_scale_l = {
    .preferred_scale = frac_preferred_scale,
};

/* ---- wl_pointer listener ---- */
/* The mouse is unplugged, or its battery is empty, with a button down: nobody says any more that it comes up, and the next mouse would go on with the line. The line ends where it was. */
static void pointer_gone(void) {
    if (!g_wl.ptr_buttons) return;
    DsEv ev = {0};
    ev.kind = 3; ev.id = 1; ev.flags = g_wl.ptr_down_flags | g_wl.mods; ev.p = 0.5f;
    ev.t = (uint32_t)(mono_ns() / 1000000ull);
    ev.x = g_wl.ptr_x; ev.y = g_wl.ptr_y;
    g_wl.ptr_buttons = 0;
    g_wl.ptr_down_flags = 0;
    q_push(ev);
}
static void ptr_enter(void *data, struct wl_pointer *p, uint32_t serial, struct wl_surface *s, wl_fixed_t sx, wl_fixed_t sy) {
    (void)data; (void)p; (void)s;
    /* It comes in with a button down as far as is known here: the desktop took it away in the middle of a line, as when the scale of the screen changes, and did not say when it came up.
       The next line then went on with that one, and was lost. */
    pointer_gone();
    g_wl.pointer_serial = serial;
    g_wl.ptr_x = (float)wl_fixed_to_double(sx) * g_wl.scale;
    g_wl.ptr_y = (float)wl_fixed_to_double(sy) * g_wl.scale;
    apply_cursor();
}
static void ptr_leave(void *data, struct wl_pointer *p, uint32_t serial, struct wl_surface *s) {
    (void)data; (void)p; (void)serial; (void)s;
    if (!g_wl.ptr_buttons) {
        DsEv ev = {0};
        ev.kind = 14;
        ev.dev = 0;
        ev.id = 1;
        q_push(ev);
    }
}
static void ptr_motion(void *data, struct wl_pointer *p, uint32_t time, wl_fixed_t sx, wl_fixed_t sy) {
    (void)data; (void)p;
    g_wl.ptr_x = (float)wl_fixed_to_double(sx) * g_wl.scale;
    g_wl.ptr_y = (float)wl_fixed_to_double(sy) * g_wl.scale;
    DsEv ev = {0};
    ev.kind = g_wl.ptr_buttons ? 2 : 10;
    ev.dev = 0;
    ev.id = 1;
    ev.flags = (g_wl.ptr_buttons ? g_wl.ptr_down_flags : 0) | g_wl.mods;
    ev.t = time;
    ev.x = g_wl.ptr_x;
    ev.y = g_wl.ptr_y;
    ev.p = 0.5f;
    q_push(ev);
}
static void key_say(uint32_t kind, uint32_t key, uint32_t flags, uint32_t time);
static void ptr_button(void *data, struct wl_pointer *p, uint32_t serial, uint32_t time, uint32_t button, uint32_t state) {
    (void)data; (void)p; g_wl.serial = serial;
    uint32_t bit = 0, flag = 0;
    if (button == BTN_LEFT) { bit = 1; flag = 0; }
    else if (button == BTN_RIGHT) { bit = 2; flag = 2; }
    else if (button == BTN_MIDDLE) { bit = 4; flag = 4; }
    else {
        /* The two at the thumb are keys, with the numbers Windows has for them. Some mice call them back and forward. */
        const uint32_t k = button == BTN_SIDE || button == BTN_BACK ? 5 : button == BTN_EXTRA || button == BTN_FORWARD ? 6 : 0;
        if (k) key_say(state ? 5 : 6, k, g_wl.mods, time);
        return;
    }

    int was_any = g_wl.ptr_buttons != 0;
    if (state) g_wl.ptr_buttons |= bit;
    else g_wl.ptr_buttons &= ~bit;
    int now_any = g_wl.ptr_buttons != 0;

    DsEv ev = {0};
    ev.dev = 0;
    ev.id = 1;
    ev.t = time;
    ev.x = g_wl.ptr_x;
    ev.y = g_wl.ptr_y;
    ev.p = 0.5f;
    if (state && !was_any) {
        g_wl.ptr_down_flags = flag;
        ev.kind = 1;
        ev.flags = flag | g_wl.mods;
        q_push(ev);
    } else if (!state && !now_any) {
        ev.kind = 3;
        ev.flags = g_wl.ptr_down_flags | g_wl.mods;
        g_wl.ptr_down_flags = 0;
        q_push(ev);
    }
}
/* Two fingers on a touchpad move, zoom and turn the page, see App.trackpad; as on the Mac. */
static void pad_moved(uint32_t time, float dx, float dy, float zoom, float turn, int fresh) {
    if (g_wl.ptr_buttons) return;
    DsEv ev = {0};
    ev.kind = 15;
    ev.id = 1;
    ev.flags = g_wl.mods | (fresh ? 64 : 0);
    ev.t = time;
    ev.x = g_wl.ptr_x;
    ev.y = g_wl.ptr_y;
    ev.tx = dx * g_wl.scale;
    ev.ty = dy * g_wl.scale;
    ev.p = zoom;
    ev.tw = turn;
    q_push(ev);
}
static void ptr_frame(void *data, struct wl_pointer *p) {
    (void)data; (void)p;
    if (!g_wl.roll.any) return;
    const double x = g_wl.roll.x, y = g_wl.roll.y;
    const int32_t clicks = g_wl.roll.clicks;
    const uint32_t from = g_wl.roll.source, time = g_wl.roll.time;
    const int fresh = !g_wl.roll.on;
    memset(&g_wl.roll, 0, sizeof g_wl.roll);
    g_wl.roll.source = from; /* said once by some, and it stays true */
    if (from == WL_POINTER_AXIS_SOURCE_FINGER || from == WL_POINTER_AXIS_SOURCE_CONTINUOUS) {
        g_wl.roll.on = 1;
        if (g_wl.mods & 8) pad_moved(time, 0, 0, (float)(-y * .01), 0, fresh);
        else pad_moved(time, (float)-x, (float)-y, 0, 0, fresh);
        return;
    }
    if (y == 0 && !clicks) return;
    DsEv ev = {0};
    ev.kind = 4;
    ev.dev = 0;
    ev.id = 1;
    ev.flags = g_wl.mods;
    ev.t = time;
    ev.x = g_wl.ptr_x;
    ev.y = g_wl.ptr_y;
    ev.p = clicks ? (float)-clicks : (float)(-y / 15.0); /* a click of the wheel is one step, however far a desktop scrolls for it */
    q_push(ev);
}
static void ptr_axis(void *data, struct wl_pointer *p, uint32_t time, uint32_t axis, wl_fixed_t value) {
    if (axis == WL_POINTER_AXIS_VERTICAL_SCROLL) g_wl.roll.y += wl_fixed_to_double(value);
    else g_wl.roll.x += wl_fixed_to_double(value);
    g_wl.roll.time = time;
    g_wl.roll.any = 1;
    if (p && wl_pointer_get_version(p) < WL_POINTER_FRAME_SINCE_VERSION) ptr_frame(data, p); /* an old desktop never says that this was all */
}
static void ptr_axis_source(void *data, struct wl_pointer *p, uint32_t s) { (void)data; (void)p; g_wl.roll.source = s; }
static void ptr_axis_stop(void *data, struct wl_pointer *p, uint32_t t, uint32_t a) { (void)data; (void)p; (void)t; (void)a; g_wl.roll.on = 0; }
static void ptr_axis_discrete(void *data, struct wl_pointer *p, uint32_t a, int32_t d) { (void)data; (void)p; if (a == WL_POINTER_AXIS_VERTICAL_SCROLL) g_wl.roll.clicks += d; }
#ifdef WL_POINTER_AXIS_VALUE120_SINCE_VERSION
static void ptr_axis_value120(void *data, struct wl_pointer *p, uint32_t a, int32_t v) { (void)data; (void)p; (void)a; (void)v; }
#endif
#ifdef WL_POINTER_AXIS_RELATIVE_DIRECTION_SINCE_VERSION
static void ptr_axis_rel_dir(void *data, struct wl_pointer *p, uint32_t a, uint32_t d) { (void)data; (void)p; (void)a; (void)d; }
#endif

static const struct wl_pointer_listener ptr_l = {
    .enter = ptr_enter,
    .leave = ptr_leave,
    .motion = ptr_motion,
    .button = ptr_button,
    .axis = ptr_axis,
    .frame = ptr_frame,
    .axis_source = ptr_axis_source,
    .axis_stop = ptr_axis_stop,
    .axis_discrete = ptr_axis_discrete,
#ifdef WL_POINTER_AXIS_VALUE120_SINCE_VERSION
    .axis_value120 = ptr_axis_value120,
#endif
#ifdef WL_POINTER_AXIS_RELATIVE_DIRECTION_SINCE_VERSION
    .axis_relative_direction = ptr_axis_rel_dir,
#endif
};

/* ---- pinching on a touchpad ---- */
static void pinch_begin(void *d, struct zwp_pointer_gesture_pinch_v1 *g, uint32_t serial, uint32_t time, struct wl_surface *s, uint32_t fingers) {
    (void)d; (void)g; (void)serial; (void)time; (void)s; (void)fingers;
    g_wl.pinch_was = 1;
    g_wl.pinch_new = 1;
}
static void pinch_update(void *d, struct zwp_pointer_gesture_pinch_v1 *g, uint32_t time, wl_fixed_t dx, wl_fixed_t dy, wl_fixed_t scale, wl_fixed_t turn) {
    (void)d; (void)g;
    const float now = fmaxf((float)wl_fixed_to_double(scale), .01f);
    pad_moved(time, (float)wl_fixed_to_double(dx), (float)wl_fixed_to_double(dy), logf(now / fmaxf(g_wl.pinch_was, .01f)), (float)(wl_fixed_to_double(turn) * 3.14159265358979 / 180), g_wl.pinch_new);
    g_wl.pinch_was = now;
    g_wl.pinch_new = 0;
}
static void pinch_end(void *d, struct zwp_pointer_gesture_pinch_v1 *g, uint32_t serial, uint32_t time, int32_t cancelled) { (void)d; (void)g; (void)serial; (void)time; (void)cancelled; }
static const struct zwp_pointer_gesture_pinch_v1_listener pinch_l = {
    .begin = pinch_begin,
    .update = pinch_update,
    .end = pinch_end,
};
/* The seat and the gestures come in any order. */
static void pinch_ask(void) {
    if (g_wl.pinch || !g_wl.gestures || !g_wl.pointer) return;
    g_wl.pinch = zwp_pointer_gestures_v1_get_pinch_gesture(g_wl.gestures, g_wl.pointer);
    zwp_pointer_gesture_pinch_v1_add_listener(g_wl.pinch, &pinch_l, NULL);
}

/* ---- wl_keyboard listener (xkbcommon) ---- */
/* The letter where that key is on an American keyboard. */
static uint32_t key_place(uint32_t key) {
    static const char rows[] = "QWERTYUIOP\0\0\0\0ASDFGHJKL\0\0\0\0\0ZXCVBNM";
    if (key == KEY_LEFTBRACE) return 219;
    if (key == KEY_RIGHTBRACE) return 221;
    return key >= KEY_Q && key <= KEY_M ? (uint32_t)(unsigned char)rows[key - KEY_Q] : 0;
}
/* The keys that go by their place whatever is printed on them, as on Windows: the row of numbers, which types & and e with an accent in France, and the two right of P,
   unless those are letters or the keyboard has [ and ] of its own there. 0: it goes by what it types. */
static uint32_t key_fixed(uint32_t key, uint32_t vk) {
    if (key >= KEY_1 && key <= KEY_0) return key == KEY_0 ? '0' : '1' + key - KEY_1;
    if ((key == KEY_LEFTBRACE || key == KEY_RIGHTBRACE) && !(vk >= 'A' && vk <= 'Z')) return vk == 219 || vk == 221 ? vk : key_place(key);
    return 0;
}
/* The key as a shortcut. On a keyboard without Latin letters Ctrl+Z is still the key that has Z in one of its other layouts, or where Z is on an American one. */
static uint32_t key_vk(uint32_t key) {
    const xkb_keycode_t code = (xkb_keycode_t)(key + 8);
    const xkb_keysym_t sym = xkb_state_key_get_one_sym(g_wl.xkb_state, code);
    uint32_t vk = xkb_keysym_to_vk(sym);
    if (key_fixed(key, vk)) return key_fixed(key, vk);
    if (!vk && xkb_keysym_to_utf32(sym) < 128) {
        /* A sign that Shift turned into another one is still that key. */
        const xkb_keysym_t *v;
        const xkb_layout_index_t at = xkb_state_key_get_layout(g_wl.xkb_state, code);
        return at != XKB_LAYOUT_INVALID && xkb_keymap_key_get_syms_by_level(g_wl.xkb_keymap, code, at, 0, &v) == 1 ? xkb_keysym_to_vk(v[0]) : 0;
    }
    if (vk) return vk;
    const xkb_layout_index_t n = xkb_keymap_num_layouts_for_key(g_wl.xkb_keymap, code);
    for (xkb_layout_index_t i = 0; i < n; i++) {
        const xkb_keysym_t *v;
        if (xkb_keymap_key_get_syms_by_level(g_wl.xkb_keymap, code, i, 0, &v) == 1 && (vk = xkb_keysym_to_vk(v[0]))) return vk;
    }
    return key_place(key);
}
static void key_say(uint32_t kind, uint32_t key, uint32_t flags, uint32_t time) {
    DsEv ev = {0};
    ev.kind = kind;
    ev.flags = flags;
    ev.key = key;
    ev.t = time;
    q_push(ev);
}
/* Wayland leaves it to the program to say a held key again. */
static void key_again(void) {
    if (!g_wl.rep_at) return;
    const uint64_t n = mono_ns();
    if (n < g_wl.rep_at) return;
    /* What goes on while a key is held, and what happens once, the app knows. */
    if (g_wl.rep_vk && g_wl.rep_vk != 27) key_say(5, g_wl.rep_vk, g_wl.mods | 64, (uint32_t)(n / 1000000ull));
    if (g_wl.rep_ch && !(g_wl.mods & 8)) key_say(13, g_wl.rep_ch, g_wl.mods, (uint32_t)(n / 1000000ull));
    g_wl.rep_at = n + 1000000000ull / (uint64_t)g_wl.rep_rate; /* counted from now: after a pause they do not all come at once */
}
static void kb_keymap(void *data, struct wl_keyboard *kb, uint32_t format, int32_t fd, uint32_t size) {
    (void)data; (void)kb;
    if (format != WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1 || size == 0) {
        if (fd >= 0) close(fd);
        return;
    }
    char *map = mmap(NULL, size, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);
    if (map == MAP_FAILED) return;
    if (!g_wl.xkb_ctx) g_wl.xkb_ctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    if (g_wl.xkb_state) { xkb_state_unref(g_wl.xkb_state); g_wl.xkb_state = NULL; }
    if (g_wl.xkb_keymap) { xkb_keymap_unref(g_wl.xkb_keymap); g_wl.xkb_keymap = NULL; }
    if (g_wl.xkb_ctx) {
        g_wl.xkb_keymap = xkb_keymap_new_from_string(
            g_wl.xkb_ctx, map, XKB_KEYMAP_FORMAT_TEXT_V1, XKB_KEYMAP_COMPILE_NO_FLAGS);
    }
    munmap(map, size);
    if (g_wl.xkb_keymap) g_wl.xkb_state = xkb_state_new(g_wl.xkb_keymap);
}
static void kb_enter(void *data, struct wl_keyboard *kb, uint32_t serial, struct wl_surface *s, struct wl_array *keys) {
    (void)data; (void)kb; (void)serial; (void)s; (void)keys;
}
static void kb_leave(void *data, struct wl_keyboard *kb, uint32_t serial, struct wl_surface *s) {
    (void)data; (void)kb; (void)serial; (void)s;
    g_wl.mods = 0;
    g_wl.rep_at = 0;
    /* Nobody says any more when they are let go: Space would hold the page for ever. */
    for (uint32_t i = 0; i < KEYS; i++) {
        if (!g_wl.held[i]) continue;
        DsEv ev = {0};
        ev.kind = 6;
        ev.key = g_wl.held[i];
        g_wl.held[i] = 0;
        q_push(ev);
    }
}
static void words_letter(uint32_t c) {
    DsEv ev = {0};
    ev.kind = 13;
    ev.key = c;
    q_push(ev);
}
static void words_put(const char *s) {
    for (const unsigned char *q = (const unsigned char *)s; *q;) {
        uint32_t c = *q++;
        int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
        if (more) c &= 0x3Fu >> more;
        while (more-- && (*q & 0xC0) == 0x80) c = c << 6 | (*q++ & 0x3F);
        if (c == 10) c = 13;
        if (c == 13 || (c >= 32 && c != 127)) words_letter(c);
    }
}
/* An accent and then a letter are one letter; on an American international keyboard ' and " are such accents too. Wayland leaves that to the program where no input method does it.
   Only in a field for words. True: this key is a part of one, or ended one, and is not to be typed by itself. */
static int parts_take(xkb_keysym_t sym) {
    if (!g_wl.words_want) { if (g_wl.parts) xkb_compose_state_reset(g_wl.parts); return 0; }
    if (!g_wl.parts_asked && g_wl.xkb_ctx) {
        g_wl.parts_asked = 1;
        const char *at = getenv("LC_ALL");
        if (!at || !*at) at = getenv("LC_CTYPE");
        if (!at || !*at) at = getenv("LANG");
        const char *ask[2] = { at && *at && strcmp(at, "C") && strcmp(at, "POSIX") ? at : "en_US.UTF-8", "en_US.UTF-8" };
        for (int i = 0; i < 2 && !g_wl.parts_of; i++) g_wl.parts_of = xkb_compose_table_new_from_locale(g_wl.xkb_ctx, ask[i], XKB_COMPOSE_COMPILE_NO_FLAGS);
        if (g_wl.parts_of) g_wl.parts = xkb_compose_state_new(g_wl.parts_of, XKB_COMPOSE_STATE_NO_FLAGS);
    }
    if (!g_wl.parts || xkb_compose_state_feed(g_wl.parts, sym) == XKB_COMPOSE_FEED_IGNORED) return 0;
    const enum xkb_compose_status now = xkb_compose_state_get_status(g_wl.parts);
    if (now == XKB_COMPOSE_NOTHING) return 0;
    if (now == XKB_COMPOSE_COMPOSED) {
        char b[64];
        const int n = xkb_compose_state_get_utf8(g_wl.parts, b, sizeof b);
        if (n > 0 && n < (int)sizeof b) words_put(b);
    }
    if (now != XKB_COMPOSE_COMPOSING) xkb_compose_state_reset(g_wl.parts);
    return 1;
}
static void kb_key(void *data, struct wl_keyboard *kb, uint32_t serial, uint32_t time, uint32_t key, uint32_t state) {
    (void)data; (void)kb; g_wl.serial = serial;
    if (!g_wl.xkb_state) return;
    xkb_keycode_t xkb_code = (xkb_keycode_t)(key + 8);
    uint32_t vk = key_vk(key), said = 0;
    if (key < KEYS) {
        /* A key goes up as what it went down as, also when Shift changed in between. */
        if (state == WL_KEYBOARD_KEY_STATE_PRESSED) g_wl.held[key] = vk;
        else { vk = g_wl.held[key]; g_wl.held[key] = 0; }
    }
    if (vk != 0) {
        DsEv ev = {0};
        ev.kind = (state == WL_KEYBOARD_KEY_STATE_PRESSED) ? 5u : 6u;
        ev.flags = g_wl.mods;
        ev.key = vk;
        ev.t = time;
        q_push(ev);
    }

    if (state == WL_KEYBOARD_KEY_STATE_PRESSED && !(g_wl.mods & 8) && !parts_take(xkb_state_key_get_one_sym(g_wl.xkb_state, xkb_code))) {
        uint32_t ch = xkb_state_key_get_utf32(g_wl.xkb_state, xkb_code);
        if ((ch >= 32 && ch != 127) || ch == 8 || ch == 13 || ch == 27) {
            DsEv cev = {0};
            cev.kind = 13;
            cev.flags = g_wl.mods;
            cev.key = said = ch;
            cev.t = time;
            q_push(cev);
        }
    }
    if (state != WL_KEYBOARD_KEY_STATE_PRESSED) {
        if (key == g_wl.rep_key) g_wl.rep_at = 0;
    } else if (xkb_keymap_key_repeats(g_wl.xkb_keymap, xkb_code) && (vk || said) && g_wl.rep_rate > 0) {
        g_wl.rep_key = key;
        g_wl.rep_vk = vk;
        g_wl.rep_ch = said == 27 ? 0 : said;
        g_wl.rep_at = mono_ns() + (uint64_t)g_wl.rep_wait * 1000000ull;
    }
}
static void kb_modifiers(void *data, struct wl_keyboard *kb, uint32_t serial, uint32_t dep, uint32_t lat, uint32_t lock, uint32_t group) {
    (void)data; (void)kb; (void)serial;
    if (!g_wl.xkb_state) return;
    xkb_state_update_mask(g_wl.xkb_state, dep, lat, lock, 0, 0, group);
    uint32_t m = 0;
    if (xkb_state_mod_name_is_active(g_wl.xkb_state, XKB_MOD_NAME_CTRL, XKB_STATE_MODS_EFFECTIVE) > 0) m |= 8;
    if (xkb_state_mod_name_is_active(g_wl.xkb_state, XKB_MOD_NAME_SHIFT, XKB_STATE_MODS_EFFECTIVE) > 0) m |= 16;
    if (xkb_state_mod_name_is_active(g_wl.xkb_state, XKB_MOD_NAME_ALT, XKB_STATE_MODS_EFFECTIVE) > 0) m |= 32;
    g_wl.mods = m;
}
static void kb_repeat_info(void *data, struct wl_keyboard *kb, int32_t rate, int32_t delay) {
    (void)data; (void)kb;
    g_wl.rep_rate = rate;
    g_wl.rep_wait = delay > 0 ? delay : 1;
    if (rate <= 0) g_wl.rep_at = 0;
}
static const struct wl_keyboard_listener kb_l = {
    .keymap = kb_keymap,
    .enter = kb_enter,
    .leave = kb_leave,
    .key = kb_key,
    .modifiers = kb_modifiers,
    .repeat_info = kb_repeat_info,
};

/* ---- the desktop's own keyboard on the screen, and what puts words together: accents, Chinese, Japanese ---- */
static void words_say(void) {
    if (!g_wl.words || !g_wl.words_here) return;
    if (g_wl.words_want) {
        zwp_text_input_v3_enable(g_wl.words);
        zwp_text_input_v3_set_content_type(g_wl.words, ZWP_TEXT_INPUT_V3_CONTENT_HINT_NONE, ZWP_TEXT_INPUT_V3_CONTENT_PURPOSE_NORMAL);
    } else zwp_text_input_v3_disable(g_wl.words);
    zwp_text_input_v3_commit(g_wl.words);
}
static void words_enter(void *d, struct zwp_text_input_v3 *w, struct wl_surface *s) {
    (void)d; (void)w; (void)s;
    g_wl.words_here = 1;
    if (g_wl.words_want) words_say();
}
static void words_leave(void *d, struct zwp_text_input_v3 *w, struct wl_surface *s) {
    (void)d; (void)w; (void)s;
    g_wl.words_here = 0;
}
static void words_part(void *d, struct zwp_text_input_v3 *w, const char *t, int32_t a, int32_t b) { (void)d; (void)w; (void)t; (void)a; (void)b; }
static void words_commit(void *d, struct zwp_text_input_v3 *w, const char *t) {
    (void)d; (void)w;
    size_t n = t ? strlen(t) : 0;
    if (n >= sizeof g_wl.words_new) { /* never half a letter */
        n = sizeof g_wl.words_new - 1;
        while (n && ((unsigned char)t[n] & 0xC0) == 0x80) n--;
    }
    if (n) memcpy(g_wl.words_new, t, n);
    g_wl.words_new[n] = 0;
}
static void words_delete(void *d, struct zwp_text_input_v3 *w, uint32_t before, uint32_t after) { (void)d; (void)w; (void)after; g_wl.words_back = before < 256 ? before : 256; }
static void words_done(void *d, struct zwp_text_input_v3 *w, uint32_t serial) {
    (void)d; (void)w; (void)serial;
    if (g_wl.words_want) {
        for (uint32_t i = 0; i < g_wl.words_back; i++) words_letter(8);
        words_put(g_wl.words_new);
    }
    g_wl.words_back = 0;
    g_wl.words_new[0] = 0;
}
static const struct zwp_text_input_v3_listener words_l = {
    .enter = words_enter,
    .leave = words_leave,
    .preedit_string = words_part,
    .commit_string = words_commit,
    .delete_surrounding_text = words_delete,
    .done = words_done,
};
void dslx_wl_typing(uint32_t on) {
    if (g_wl.words_want == (int)on && !on) return; /* asked again: it may have been closed */
    g_wl.words_want = (int)on;
    words_say();
}

/* ---- wl_touch listener ---- */
static void touch_set(int32_t id, float x, float y) {
    int free_idx = -1;
    for (int i = 0; i < MAX_TOUCH_POINTS; i++) {
        if (g_wl.touches[i].active && g_wl.touches[i].id == id) {
            g_wl.touches[i].x = x;
            g_wl.touches[i].y = y;
            return;
        }
        if (!g_wl.touches[i].active && free_idx < 0) free_idx = i;
    }
    if (free_idx >= 0) {
        g_wl.touches[free_idx].active = 1;
        g_wl.touches[free_idx].id = id;
        g_wl.touches[free_idx].x = x;
        g_wl.touches[free_idx].y = y;
    }
}

static void touch_take(int32_t id, float *out_x, float *out_y) {
    for (int i = 0; i < MAX_TOUCH_POINTS; i++) {
        if (g_wl.touches[i].active && g_wl.touches[i].id == id) {
            *out_x = g_wl.touches[i].x;
            *out_y = g_wl.touches[i].y;
            g_wl.touches[i].active = 0;
            return;
        }
    }
}

static void touch_down(void *data, struct wl_touch *t, uint32_t serial, uint32_t time, struct wl_surface *s, int32_t id, wl_fixed_t x, wl_fixed_t y) {
    (void)data; (void)t; g_wl.serial = serial; (void)s;
    float fx = (float)wl_fixed_to_double(x) * g_wl.scale;
    float fy = (float)wl_fixed_to_double(y) * g_wl.scale;
    touch_set(id, fx, fy);
    DsEv ev = {0};
    ev.kind = 1; ev.dev = 2; ev.id = (uint32_t)(id + 1); ev.flags = g_wl.mods; ev.t = time;
    ev.x = fx;
    ev.y = fy;
    ev.p = 0.5f;
    q_push(ev);
}
static void touch_up(void *data, struct wl_touch *t, uint32_t serial, uint32_t time, int32_t id) {
    (void)data; (void)t; (void)serial;
    float fx = 0.0f, fy = 0.0f;
    touch_take(id, &fx, &fy);
    DsEv ev = {0};
    ev.kind = 3; ev.dev = 2; ev.id = (uint32_t)(id + 1); ev.flags = g_wl.mods; ev.t = time;
    ev.x = fx;
    ev.y = fy;
    ev.p = 0.5f;
    q_push(ev);
}
static void touch_motion(void *data, struct wl_touch *t, uint32_t time, int32_t id, wl_fixed_t x, wl_fixed_t y) {
    (void)data; (void)t;
    float fx = (float)wl_fixed_to_double(x) * g_wl.scale;
    float fy = (float)wl_fixed_to_double(y) * g_wl.scale;
    touch_set(id, fx, fy);
    DsEv ev = {0};
    ev.kind = 2; ev.dev = 2; ev.id = (uint32_t)(id + 1); ev.flags = g_wl.mods; ev.t = time;
    ev.x = fx;
    ev.y = fy;
    ev.p = 0.5f;
    q_push(ev);
}
static void touch_frame(void *data, struct wl_touch *t) { (void)data; (void)t; }
static void touch_cancel(void *data, struct wl_touch *t) {
    (void)data; (void)t;
    /* Every finger that is down, by the number it came with, or the app goes on believing in it. */
    for (int i = 0; i < MAX_TOUCH_POINTS; i++) {
        if (!g_wl.touches[i].active) continue;
        DsEv ev = {0};
        ev.kind = 11; ev.dev = 2; ev.id = (uint32_t)(g_wl.touches[i].id + 1); ev.flags = 128;
        ev.x = g_wl.touches[i].x;
        ev.y = g_wl.touches[i].y;
        g_wl.touches[i].active = 0;
        q_push(ev);
    }
}
static void touch_shape(void *data, struct wl_touch *t, int32_t id, wl_fixed_t maj, wl_fixed_t min) { (void)data; (void)t; (void)id; (void)maj; (void)min; }
static void touch_orient(void *data, struct wl_touch *t, int32_t id, wl_fixed_t o) { (void)data; (void)t; (void)id; (void)o; }

static const struct wl_touch_listener touch_l = {
    .down = touch_down,
    .up = touch_up,
    .motion = touch_motion,
    .frame = touch_frame,
    .cancel = touch_cancel,
    .shape = touch_shape,
    .orientation = touch_orient,
};

/* ---- tablet-v2 stylus listener (pressure, tilt, rotation, eraser, barrel) ---- */
static void tool_type(void *data, struct zwp_tablet_tool_v2 *tool, uint32_t type) {
    (void)tool;
    struct pen_tool *pt = (struct pen_tool *)data;
    if (pt) pt->is_eraser = (type == ZWP_TABLET_TOOL_V2_TYPE_ERASER) ? 1 : 0;
}
/* The number of this one pen; its two ends have the same. */
static void tool_hw_serial(void *d, struct zwp_tablet_tool_v2 *t, uint32_t hi, uint32_t lo) {
    (void)t;
    struct pen_tool *pt = (struct pen_tool *)d;
    if (pt && (hi | lo)) pt->key = (lo ^ hi * 16777619u) ? (lo ^ hi * 16777619u) : 1;
}
/* A pen without a number of its own at least says which kind it is. */
static void tool_hw_id(void *d, struct zwp_tablet_tool_v2 *t, uint32_t hi, uint32_t lo) {
    (void)t;
    struct pen_tool *pt = (struct pen_tool *)d;
    if (pt && !pt->key) pt->key = lo ^ hi * 16777619u;
}
static void tool_cap(void *d, struct zwp_tablet_tool_v2 *t, uint32_t c) {
    (void)t;
    struct pen_tool *pt = (struct pen_tool *)d;
    if (pt && c == ZWP_TABLET_TOOL_V2_CAPABILITY_PRESSURE) pt->has_pressure = 1;
    if (pt && c == ZWP_TABLET_TOOL_V2_CAPABILITY_ROTATION) pt->has_turn = 1;
}
static void tool_done(void *d, struct zwp_tablet_tool_v2 *t) { (void)d; (void)t; }
static void tool_removed(void *d, struct zwp_tablet_tool_v2 *t) {
    struct pen_tool *pt = (struct pen_tool *)d;
    if (pt && pt->tool == t) {
        pt->tool = NULL;
        if (g_wl.pen_near == pt) g_wl.pen_near = NULL;
        pt->is_eraser = 0;
    }
    if (t) zwp_tablet_tool_v2_destroy(t);
}
static void tool_prox_in(void *d, struct zwp_tablet_tool_v2 *t, uint32_t serial, struct zwp_tablet_v2 *tab, struct wl_surface *s) {
    (void)tab; (void)s;
    struct pen_tool *pt = (struct pen_tool *)d;
    if (pt && t) { pt->near_serial = serial; g_wl.pen_near = pt; pen_cursor(); }
    g_wl.pen_in_prox = 1;
    g_wl.pen_p = 0.0f;
}
static void pen_gone(void) {
    g_wl.pen_left = 0;
    g_wl.pen_barrel = 0;
    DsEv ev = {0};
    ev.kind = 14; ev.dev = 1; ev.id = 1;
    q_push(ev);
}
static void tool_prox_out(void *d, struct zwp_tablet_tool_v2 *t) {
    (void)d; (void)t;
    g_wl.pen_in_prox = 0;
    g_wl.pen_near = NULL;
    /* Taken away while it draws, or lifted in the same moment: first the line ends, in the frame that follows. Said the other way round the ring of the brush stayed on the page. */
    if (g_wl.pen_down) { g_wl.pen_pending_kind = 3; g_wl.pen_dirty = 1; }
    g_wl.pen_down = 0;
    if (g_wl.pen_pending_kind) { g_wl.pen_left = 1; return; }
    pen_gone();
}
static void tool_down(void *d, struct zwp_tablet_tool_v2 *t, uint32_t serial) {
    (void)d; (void)t; g_wl.serial = serial;
    g_wl.pen_down = 1;
    g_wl.pen_pending_kind = 1;
    g_wl.pen_dirty = 1;
}
static void tool_up(void *d, struct zwp_tablet_tool_v2 *t) {
    (void)d; (void)t;
    g_wl.pen_down = 0;
    g_wl.pen_pending_kind = 3;
    g_wl.pen_dirty = 1;
}
static void tool_motion(void *d, struct zwp_tablet_tool_v2 *t, wl_fixed_t x, wl_fixed_t y) {
    (void)d; (void)t;
    g_wl.pen_x = (float)wl_fixed_to_double(x) * g_wl.scale;
    g_wl.pen_y = (float)wl_fixed_to_double(y) * g_wl.scale;
    g_wl.pen_dirty = 1;
}
static void tool_pressure(void *d, struct zwp_tablet_tool_v2 *t, uint32_t p) {
    (void)d; (void)t;
    g_wl.pen_p = (float)p / 65535.0f;
    g_wl.pen_dirty = 1;
}
static void tool_distance(void *d, struct zwp_tablet_tool_v2 *t, uint32_t dist) { (void)d; (void)t; (void)dist; }
static void tool_tilt(void *d, struct zwp_tablet_tool_v2 *t, wl_fixed_t tx, wl_fixed_t ty) {
    (void)d; (void)t;
    g_wl.pen_tx = (float)wl_fixed_to_double(tx);
    g_wl.pen_ty = (float)wl_fixed_to_double(ty);
    g_wl.pen_dirty = 1;
}
static void tool_rotation(void *d, struct zwp_tablet_tool_v2 *t, wl_fixed_t rot) {
    (void)d; (void)t;
    g_wl.pen_tw = (float)wl_fixed_to_double(rot);
    g_wl.pen_dirty = 1;
}
static void tool_slider(void *d, struct zwp_tablet_tool_v2 *t, int32_t pos) { (void)d; (void)t; (void)pos; }
static void tool_wheel(void *d, struct zwp_tablet_tool_v2 *t, wl_fixed_t deg, int32_t clicks) { (void)d; (void)t; (void)deg; (void)clicks; }
static void tool_button(void *d, struct zwp_tablet_tool_v2 *t, uint32_t serial, uint32_t button, uint32_t state) {
    (void)d; (void)t; (void)serial;
    if (button == BTN_STYLUS || button == BTN_STYLUS2) {
        /* 512 with it: it is the second of two. */
        g_wl.pen_barrel = state ? button == BTN_STYLUS2 ? 2u | 512u : 2u : 0u;
    }
}
static void tool_frame(void *d, struct zwp_tablet_tool_v2 *t, uint32_t time) {
    (void)t;
    if (!g_wl.pen_dirty) return;
    struct pen_tool *pt = (struct pen_tool *)d;
    int32_t is_eraser = pt ? pt->is_eraser : 0;
    DsEv ev = {0};
    ev.kind = g_wl.pen_pending_kind ? g_wl.pen_pending_kind : (g_wl.pen_down ? 2u : 10u);
    ev.dev = 1;
    ev.id = 1;
    ev.flags = (is_eraser ? 1u : 0u) | g_wl.pen_barrel | g_wl.mods;
    ev.t = time;
    ev.x = g_wl.pen_x;
    ev.y = g_wl.pen_y;
    /* No pressure at all is a line that runs out thin; only a pen that can not tell gets the middle. */
    ev.p = g_wl.pen_down ? (pt && pt->has_pressure ? g_wl.pen_p : 0.5f) : 0.0f;
    ev.tx = g_wl.pen_tx;
    ev.ty = g_wl.pen_ty;
    /* Not what another pen said last. */
    ev.tw = pt && pt->has_turn ? g_wl.pen_tw : 0.0f;
    ev.key = pt ? pt->key : 0;
    g_wl.pen_pending_kind = 0;
    g_wl.pen_dirty = 0;
    q_push(ev);
    if (g_wl.pen_left) pen_gone();
}

static const struct zwp_tablet_tool_v2_listener tool_l = {
    .type = tool_type,
    .hardware_serial = tool_hw_serial,
    .hardware_id_wacom = tool_hw_id,
    .capability = tool_cap,
    .done = tool_done,
    .removed = tool_removed,
    .proximity_in = tool_prox_in,
    .proximity_out = tool_prox_out,
    .down = tool_down,
    .up = tool_up,
    .motion = tool_motion,
    .pressure = tool_pressure,
    .distance = tool_distance,
    .tilt = tool_tilt,
    .rotation = tool_rotation,
    .slider = tool_slider,
    .wheel = tool_wheel,
    .button = tool_button,
    .frame = tool_frame,
};

static void tseat_tablet_added(void *d, struct zwp_tablet_seat_v2 *s, struct zwp_tablet_v2 *tab) {
    (void)d; (void)s;
    if (tab) zwp_tablet_v2_destroy(tab);
}
static void tseat_tool_added(void *d, struct zwp_tablet_seat_v2 *s, struct zwp_tablet_tool_v2 *tool) {
    (void)d; (void)s;
    if (!tool) return;
    for (int i = 0; i < MAX_TABLET_TOOLS; i++) {
        if (!g_wl.tools[i].tool) {
            g_wl.tools[i].tool = tool;
            g_wl.tools[i].is_eraser = 0;
            g_wl.tools[i].has_pressure = 0;
            g_wl.tools[i].has_turn = 0;
            g_wl.tools[i].key = 0;
            zwp_tablet_tool_v2_add_listener(tool, &tool_l, &g_wl.tools[i]);
            return;
        }
    }
    zwp_tablet_tool_v2_destroy(tool);
}
static void tseat_pad_added(void *d, struct zwp_tablet_seat_v2 *s, struct zwp_tablet_pad_v2 *pad) {
    (void)d; (void)s;
    if (pad) zwp_tablet_pad_v2_destroy(pad);
}
static const struct zwp_tablet_seat_v2_listener tablet_seat_l = {
    .tablet_added = tseat_tablet_added,
    .tool_added = tseat_tool_added,
    .pad_added = tseat_pad_added,
};

/* ---- wl_seat & wl_registry ---- */
static void seat_capabilities(void *data, struct wl_seat *seat, uint32_t caps) {
    (void)data;
    if ((caps & WL_SEAT_CAPABILITY_POINTER) && !g_wl.pointer) {
        g_wl.pointer = wl_seat_get_pointer(seat);
        wl_pointer_add_listener(g_wl.pointer, &ptr_l, NULL);
        pinch_ask();
    } else if (!(caps & WL_SEAT_CAPABILITY_POINTER) && g_wl.pointer) {
        if (g_wl.pinch) zwp_pointer_gesture_pinch_v1_destroy(g_wl.pinch);
        g_wl.pinch = NULL;
        wl_pointer_destroy(g_wl.pointer);
        g_wl.pointer = NULL;
        pointer_gone();
    }
    if ((caps & WL_SEAT_CAPABILITY_KEYBOARD) && !g_wl.keyboard) {
        g_wl.keyboard = wl_seat_get_keyboard(seat);
        wl_keyboard_add_listener(g_wl.keyboard, &kb_l, NULL);
    } else if (!(caps & WL_SEAT_CAPABILITY_KEYBOARD) && g_wl.keyboard) {
        wl_keyboard_destroy(g_wl.keyboard);
        g_wl.keyboard = NULL;
        kb_leave(NULL, NULL, 0, NULL);
    }
    if ((caps & WL_SEAT_CAPABILITY_TOUCH) && !g_wl.touch) {
        g_wl.touch = wl_seat_get_touch(seat);
        wl_touch_add_listener(g_wl.touch, &touch_l, NULL);
    } else if (!(caps & WL_SEAT_CAPABILITY_TOUCH) && g_wl.touch) {
        wl_touch_destroy(g_wl.touch);
        g_wl.touch = NULL;
        touch_cancel(NULL, NULL);
    }
}
static void seat_name(void *data, struct wl_seat *seat, const char *name) { (void)data; (void)seat; (void)name; }
static const struct wl_seat_listener seat_l = {
    .capabilities = seat_capabilities,
    .name = seat_name,
};

/* ---- the screens: how many pictures a second each one shows */
static void out_geometry(void *data, struct wl_output *o, int32_t x, int32_t y, int32_t w, int32_t h, int32_t sub, const char *make, const char *model, int32_t turn) {
    (void)data; (void)o; (void)x; (void)y; (void)w; (void)h; (void)sub; (void)make; (void)model;
    ((struct screen *)data)->turned = turn & 1;
}
static void out_mode(void *data, struct wl_output *o, uint32_t flags, int32_t w, int32_t h, int32_t mhz) {
    (void)o;
    struct screen *s = (struct screen *)data;
    if (flags & WL_OUTPUT_MODE_CURRENT) { s->mhz = mhz; s->w = w; s->h = h; }
}
/* How large things are, on a desktop that only knows whole steps (GNOME before 44, older sway): those of the screen the window is on, the finest of several. Without it everything was painted
   for 100 % there, and blown up by the desktop: blurred. Before the window is on any, the finest there is:
   a newer desktop says it finer (see above), but only once the window is there, and it opened at 100 % and then jumped. */
static void scale_of_screens(void) {
    if (g_wl.frac_told || !g_wl.compositor || (!g_wl.viewport && wl_compositor_get_version(g_wl.compositor) < WL_SURFACE_SET_BUFFER_SCALE_SINCE_VERSION)) return;
    int32_t here = 0, any = 1;
    for (int i = 0; i < SCREENS; i++) if (g_wl.screens[i].out) {
        const int32_t k = g_wl.screens[i].scale;
        if (k > any) any = k;
        if (g_wl.screens[i].on && k > here) here = k;
    }
    g_wl.scale = (float)(here ? here : any);
    if (g_wl.surface) update_phys_dims();
}
static void out_scale(void *data, struct wl_output *o, int32_t k) { (void)o; ((struct screen *)data)->scale = k < 1 ? 1 : k; if (g_wl.open) scale_of_screens(); }
static void out_done(void *data, struct wl_output *o) { (void)data; (void)o; }
static const struct wl_output_listener out_l = { .geometry = out_geometry, .mode = out_mode, .done = out_done, .scale = out_scale };
static void surface_on(struct wl_output *o, int on) {
    int any = 0;
    for (int i = 0; i < SCREENS; i++) { if (o && g_wl.screens[i].out == o) g_wl.screens[i].on = on; any |= g_wl.screens[i].on; }
    if (any) scale_of_screens(); /* off the last one (put away) it stays as it is */
}
static void surface_enter(void *data, struct wl_surface *s, struct wl_output *o) { (void)data; (void)s; surface_on(o, 1); }
static void surface_leave(void *data, struct wl_surface *s, struct wl_output *o) { (void)data; (void)s; surface_on(o, 0); }
static const struct wl_surface_listener surface_l = { .enter = surface_enter, .leave = surface_leave };

/* What there is of the clipboard, see clip.h. */
#define CLIP_KINDS 48
struct clip_offer { struct wl_data_offer *o; int n; char kind[CLIP_KINDS][80]; };
static struct {
    struct wl_data_device_manager *mgr;
    struct wl_data_device *dev;
    struct wl_data_source *src; /* what this app put there, for as long as it is the last */
    struct clip_offer *now, *next; /* what another put there, and one that is just being told about */
    uint8_t *px; size_t len; /* the picture this app gives */
    uint32_t at, mine; /* how often it changed, and how often that was when something was last copied in the app */
    int own; /* X11: it is this app's */
} g_clip;
static void reg_global(void *data, struct wl_registry *reg, uint32_t name, const char *iface, uint32_t version) {
    (void)data;
    if (strcmp(iface, wl_compositor_interface.name) == 0) {
        uint32_t v = version < 4 ? version : 4;
        g_wl.compositor = wl_registry_bind(reg, name, &wl_compositor_interface, v);
    } else if (strcmp(iface, wl_shm_interface.name) == 0) {
        g_wl.shm = wl_registry_bind(reg, name, &wl_shm_interface, 1);
    } else if (strcmp(iface, xdg_wm_base_interface.name) == 0) {
        uint32_t v = version < 4 ? version : 4; /* 4: says how much room there is */
        g_wl.xdg_wm_base = wl_registry_bind(reg, name, &xdg_wm_base_interface, v);
        xdg_wm_base_add_listener(g_wl.xdg_wm_base, &xdg_wm_base_l, NULL);
    } else if (strcmp(iface, wl_seat_interface.name) == 0) {
        uint32_t v = version < 5 ? version : 5;
        g_wl.seat = wl_registry_bind(reg, name, &wl_seat_interface, v);
        wl_seat_add_listener(g_wl.seat, &seat_l, NULL);
    } else if (strcmp(iface, wp_viewporter_interface.name) == 0) {
        g_wl.viewporter = wl_registry_bind(reg, name, &wp_viewporter_interface, 1);
    } else if (strcmp(iface, wp_fractional_scale_manager_v1_interface.name) == 0) {
        g_wl.frac_mgr = wl_registry_bind(reg, name, &wp_fractional_scale_manager_v1_interface, 1);
    } else if (strcmp(iface, zxdg_decoration_manager_v1_interface.name) == 0) {
        g_wl.frame_mgr = wl_registry_bind(reg, name, &zxdg_decoration_manager_v1_interface, 1);
    } else if (strcmp(iface, zwp_tablet_manager_v2_interface.name) == 0) {
        g_wl.tablet_mgr = wl_registry_bind(reg, name, &zwp_tablet_manager_v2_interface, 1);
    } else if (strcmp(iface, zwp_text_input_manager_v3_interface.name) == 0) {
        g_wl.words_mgr = wl_registry_bind(reg, name, &zwp_text_input_manager_v3_interface, 1);
    } else if (strcmp(iface, wl_data_device_manager_interface.name) == 0) {
        g_clip.mgr = wl_registry_bind(reg, name, &wl_data_device_manager_interface, 1);
    } else if (strcmp(iface, zwp_pointer_gestures_v1_interface.name) == 0) {
        g_wl.gestures = wl_registry_bind(reg, name, &zwp_pointer_gestures_v1_interface, 1);
        pinch_ask();
    } else if (strcmp(iface, wl_output_interface.name) == 0) {
        for (int i = 0; i < SCREENS; i++) {
            struct screen *s = &g_wl.screens[i];
            if (s->out) continue;
            *s = (struct screen){ .out = wl_registry_bind(reg, name, &wl_output_interface, version < 2 ? version : 2), .name = name, .scale = 1 };
            wl_output_add_listener(s->out, &out_l, s);
            break;
        }
    }
}
static void reg_global_remove(void *data, struct wl_registry *reg, uint32_t name) {
    (void)data; (void)reg;
    for (int i = 0; i < SCREENS; i++) if (g_wl.screens[i].out && g_wl.screens[i].name == name) {
        wl_output_destroy(g_wl.screens[i].out);
        g_wl.screens[i] = (struct screen){ 0 };
    }
}
static const struct wl_registry_listener reg_l = {
    .global = reg_global,
    .global_remove = reg_global_remove,
};

/* When the held key is due again, if that is sooner. */
static int until_key(int timeout_ms) {
    if (!g_wl.rep_at || !timeout_ms) return timeout_ms;
    const uint64_t n = mono_ns();
    const int left = n >= g_wl.rep_at ? 0 : (int)((g_wl.rep_at - n + 999999ull) / 1000000ull);
    return timeout_ms < 0 || left < timeout_ms ? left : timeout_ms;
}

#include "x11.h"
#include "clip.h"

/* ---- Public C shim API: Wayland, or X11 when there is none ---- */
static int32_t wl_open_(uint32_t init_w, uint32_t init_h) {
    memset(&g_wl, 0, sizeof(g_wl));
    g_wl.logical_w = init_w > 0 ? (float)init_w : 1280.0f;
    g_wl.logical_h = init_h > 0 ? (float)init_h : 800.0f;
    g_wl.scale = 1.0f;
    g_wl.t0_ns = mono_ns();

    g_wl.display = wl_display_connect(NULL);
    if (!g_wl.display) return 0;

    g_wl.registry = wl_display_get_registry(g_wl.display);
    wl_registry_add_listener(g_wl.registry, &reg_l, NULL);
    wl_display_roundtrip(g_wl.display);

    if (!g_wl.compositor || !g_wl.xdg_wm_base) {
        dslx_wl_close();
        return 0;
    }

    g_wl.surface = wl_compositor_create_surface(g_wl.compositor);
    if (!g_wl.surface) {
        dslx_wl_close();
        return 0;
    }
    wl_surface_add_listener(g_wl.surface, &surface_l, NULL);

    if (g_wl.viewporter) {
        g_wl.viewport = wp_viewporter_get_viewport(g_wl.viewporter, g_wl.surface);
    }
    if (g_wl.frac_mgr) {
        g_wl.frac_scale = wp_fractional_scale_manager_v1_get_fractional_scale(g_wl.frac_mgr, g_wl.surface);
        wp_fractional_scale_v1_add_listener(g_wl.frac_scale, &frac_scale_l, NULL);
    }
    if (g_wl.tablet_mgr && g_wl.seat) {
        g_wl.tablet_seat = zwp_tablet_manager_v2_get_tablet_seat(g_wl.tablet_mgr, g_wl.seat);
        zwp_tablet_seat_v2_add_listener(g_wl.tablet_seat, &tablet_seat_l, NULL);
    }

    if (g_wl.words_mgr && g_wl.seat) {
        g_wl.words = zwp_text_input_manager_v3_get_text_input(g_wl.words_mgr, g_wl.seat);
        zwp_text_input_v3_add_listener(g_wl.words, &words_l, NULL);
    }

    if (g_clip.mgr && g_wl.seat) { g_clip.dev = wl_data_device_manager_get_data_device(g_clip.mgr, g_wl.seat); wl_data_device_add_listener(g_clip.dev, &clip_dev_l, NULL); }

    g_wl.xdg_surface = xdg_wm_base_get_xdg_surface(g_wl.xdg_wm_base, g_wl.surface);
    xdg_surface_add_listener(g_wl.xdg_surface, &xdg_surface_l, NULL);
    g_wl.xdg_toplevel = xdg_surface_get_toplevel(g_wl.xdg_surface);
    xdg_toplevel_add_listener(g_wl.xdg_toplevel, &xdg_toplevel_l, NULL);
    xdg_toplevel_set_title(g_wl.xdg_toplevel, "Drawslop");
    xdg_toplevel_set_app_id(g_wl.xdg_toplevel, "drawslop");
    least_size();
    /* The bar with the name and the cross above the window: KDE and most others put one there, but only when asked. */
    if (g_wl.frame_mgr) {
        g_wl.frame = zxdg_decoration_manager_v1_get_toplevel_decoration(g_wl.frame_mgr, g_wl.xdg_toplevel);
        zxdg_toplevel_decoration_v1_set_mode(g_wl.frame, ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE);
    }
    wl_surface_commit(g_wl.surface);

    wl_display_roundtrip(g_wl.display);
    scale_of_screens();
    update_phys_dims();

    g_wl.egl_window = wl_egl_window_create(g_wl.surface, (int)g_wl.phys_w, (int)g_wl.phys_h);
    if (!g_wl.egl_window) {
        dslx_wl_close();
        return 0;
    }
    g_wl.egl_w = g_wl.phys_w;
    g_wl.egl_h = g_wl.phys_h;
    g_wl.resized = 0;
    g_wl.open = 1;
    return 1;
}

int32_t dslx_wl_open(uint32_t init_w, uint32_t init_h) {
    /* DS_X11=1: that one, also where there is Wayland. */
    const char *x = getenv("DS_X11");
    const int none = !getenv("WAYLAND_DISPLAY") && !getenv("WAYLAND_SOCKET") && !getenv("XDG_RUNTIME_DIR") && getenv("DISPLAY");
    if (!(x && *x == '1') && !none && wl_open_(init_w, init_h)) return 1;
    memset(&g_wl, 0, sizeof(g_wl));
    g_wl.logical_w = init_w > 0 ? (float)init_w : 1280.0f;
    g_wl.logical_h = init_h > 0 ? (float)init_h : 800.0f;
    g_wl.t0_ns = mono_ns();
    if (x_open()) return 1;
    dslx_wl_close();
    return 0;
}

void dslx_wl_close(void) {
    clip_close();
    x_close();
    if (g_wl.frame_cb) wl_callback_destroy(g_wl.frame_cb);
    if (g_wl.xkb_state) xkb_state_unref(g_wl.xkb_state);
    if (g_wl.xkb_keymap) xkb_keymap_unref(g_wl.xkb_keymap);
    if (g_wl.xkb_ctx) xkb_context_unref(g_wl.xkb_ctx);
    if (g_wl.cursor_theme) wl_cursor_theme_destroy(g_wl.cursor_theme);
    for (int i = 0; i < 2; i++) {
        struct pointer_pic *c = i ? &g_wl.pen_pic : &g_wl.mouse_pic;
        if (c->viewport) wp_viewport_destroy(c->viewport);
        if (c->surface) wl_surface_destroy(c->surface);
    }
    if (g_wl.parts) xkb_compose_state_unref(g_wl.parts);
    if (g_wl.parts_of) xkb_compose_table_unref(g_wl.parts_of);
    for (int i = 0; i < MAX_TABLET_TOOLS; i++) {
        if (g_wl.tools[i].tool) zwp_tablet_tool_v2_destroy(g_wl.tools[i].tool);
    }
    if (g_wl.tablet_seat) zwp_tablet_seat_v2_destroy(g_wl.tablet_seat);
    if (g_wl.tablet_mgr) zwp_tablet_manager_v2_destroy(g_wl.tablet_mgr);
    if (g_wl.words) zwp_text_input_v3_destroy(g_wl.words);
    if (g_wl.words_mgr) zwp_text_input_manager_v3_destroy(g_wl.words_mgr);
    if (g_wl.pinch) zwp_pointer_gesture_pinch_v1_destroy(g_wl.pinch);
    if (g_wl.gestures) zwp_pointer_gestures_v1_destroy(g_wl.gestures);
    if (g_wl.pointer) wl_pointer_destroy(g_wl.pointer);
    if (g_wl.keyboard) wl_keyboard_destroy(g_wl.keyboard);
    if (g_wl.touch) wl_touch_destroy(g_wl.touch);
    if (g_wl.seat) wl_seat_destroy(g_wl.seat);
    if (g_wl.frame) zxdg_toplevel_decoration_v1_destroy(g_wl.frame);
    if (g_wl.frame_mgr) zxdg_decoration_manager_v1_destroy(g_wl.frame_mgr);
    if (g_wl.xdg_toplevel) xdg_toplevel_destroy(g_wl.xdg_toplevel);
    if (g_wl.xdg_surface) xdg_surface_destroy(g_wl.xdg_surface);
    if (g_wl.xdg_wm_base) xdg_wm_base_destroy(g_wl.xdg_wm_base);
    if (g_wl.frac_scale) wp_fractional_scale_v1_destroy(g_wl.frac_scale);
    if (g_wl.frac_mgr) wp_fractional_scale_manager_v1_destroy(g_wl.frac_mgr);
    if (g_wl.viewport) wp_viewport_destroy(g_wl.viewport);
    if (g_wl.viewporter) wp_viewporter_destroy(g_wl.viewporter);
    if (g_wl.egl_window) wl_egl_window_destroy(g_wl.egl_window);
    if (g_wl.surface) wl_surface_destroy(g_wl.surface);
    for (int i = 0; i < SCREENS; i++) if (g_wl.screens[i].out) wl_output_destroy(g_wl.screens[i].out);
    if (g_wl.shm) wl_shm_destroy(g_wl.shm);
    if (g_wl.compositor) wl_compositor_destroy(g_wl.compositor);
    if (g_wl.registry) wl_registry_destroy(g_wl.registry);
    if (g_wl.display) wl_display_disconnect(g_wl.display);
    memset(&g_wl, 0, sizeof(g_wl));
}

int32_t dslx_wl_mhz(void) {
    if (g_x.on) return x_mhz();
    int32_t here = 0, any = 0;
    for (int i = 0; i < SCREENS; i++) if (g_wl.screens[i].out) {
        const int32_t m = g_wl.screens[i].mhz;
        if (m > any) any = m;
        if (g_wl.screens[i].on && m > here) here = m;
    }
    return here ? here : any;
}
struct wl_display *dslx_wl_display(void) { return g_wl.display; }
struct wl_surface *dslx_wl_surface(void) { return g_wl.surface; }
struct wl_egl_window *dslx_wl_egl_window(void) { return g_wl.egl_window; }

void dslx_wl_resize_egl(uint32_t phys_w, uint32_t phys_h) {
    if (!g_wl.egl_window) return;
    if (phys_w < 1) phys_w = 1;
    if (phys_h < 1) phys_h = 1;
    if (phys_w != g_wl.egl_w || phys_h != g_wl.egl_h) {
        wl_egl_window_resize(g_wl.egl_window, (int)phys_w, (int)phys_h, 0, 0);
        g_wl.egl_w = phys_w;
        g_wl.egl_h = phys_h;
    }
}

void dslx_wl_dims(uint32_t *out_phys_w, uint32_t *out_phys_h, float *out_scale) {
    if (out_phys_w) *out_phys_w = g_wl.phys_w > 0 ? g_wl.phys_w : 1280u;
    if (out_phys_h) *out_phys_h = g_wl.phys_h > 0 ? g_wl.phys_h : 800u;
    if (out_scale) *out_scale = g_wl.scale > 0.0f ? g_wl.scale : 1.0f;
}

int32_t dslx_wl_take_resized(uint32_t *out_phys_w, uint32_t *out_phys_h, float *out_scale) {
    if (!g_wl.resized) return 0;
    g_wl.resized = 0;
    dslx_wl_dims(out_phys_w, out_phys_h, out_scale);
    return 1;
}

int32_t dslx_wl_is_open(void) { return g_wl.open; }
int32_t dslx_wl_is_closing(void) { return g_wl.closing; }

/* What is printed on the two keys right of P; the other signs are told apart by what they type. */
uint32_t dslx_wl_key_sign(uint32_t k) {
    const uint32_t key = k == 219 ? KEY_LEFTBRACE : k == 221 ? KEY_RIGHTBRACE : 0;
    if (!key) return 0;
    if (g_wl.sign_of) return g_wl.sign_of(key);
    if (!g_wl.xkb_keymap || !g_wl.xkb_state) return 0;
    const xkb_keysym_t *v;
    const xkb_layout_index_t at = xkb_state_key_get_layout(g_wl.xkb_state, key + 8);
    if (at == XKB_LAYOUT_INVALID || xkb_keymap_key_get_syms_by_level(g_wl.xkb_keymap, key + 8, at, 0, &v) != 1) return 0;
    return xkb_keysym_to_utf32(xkb_keysym_to_upper(v[0]));
}
void dslx_wl_set_title(const uint8_t *title, size_t len) {
    if (!g_wl.xdg_toplevel && !g_x.on) return;
    char buf[512];
    size_t n = len < sizeof(buf) - 1 ? len : sizeof(buf) - 1;
    if (n > 0 && title) memcpy(buf, title, n);
    buf[n] = '\0';
    if (g_x.on) { if (g_x.on > 0) x_title(buf); return; }
    xdg_toplevel_set_title(g_wl.xdg_toplevel, buf);
    if (g_wl.display) wl_display_flush(g_wl.display);
}

void dslx_wl_set_cursor(uint32_t kind) {
    if (g_wl.cursor_kind == kind) return;
    g_wl.cursor_kind = kind;
    if (g_x.on >= 0) apply_cursor();
    if (!g_x.on) pen_cursor();
    if (g_x.on > 0) g_x.f.XFlush(g_x.d);
    if (g_wl.display) wl_display_flush(g_wl.display);
}

int32_t dslx_wl_toggle_fullscreen(void) {
    if (g_x.on > 0) {
        g_wl.fullscreen = !g_wl.fullscreen;
        x_full();
        return 1;
    }
    if (!g_wl.xdg_toplevel) return 0;
    g_wl.fullscreen = !g_wl.fullscreen;
    if (g_wl.fullscreen) xdg_toplevel_set_fullscreen(g_wl.xdg_toplevel, NULL);
    else xdg_toplevel_unset_fullscreen(g_wl.xdg_toplevel);
    if (g_wl.display) wl_display_flush(g_wl.display);
    return 1;
}

static int32_t wl_poll_dispatch_(int timeout_ms, int32_t also_queued) {
    if (g_x.on) return x_poll(timeout_ms, also_queued);
    if (!g_wl.display) return -1;
    if (wl_display_dispatch_pending(g_wl.display) < 0) {
        g_wl.closing = 1;
        return -1;
    }
    while (wl_display_prepare_read(g_wl.display) != 0) {
        if (wl_display_dispatch_pending(g_wl.display) < 0) {
            g_wl.closing = 1;
            return -1;
        }
    }
    short events = POLLIN;
    if (wl_display_flush(g_wl.display) < 0) {
        if (errno == EAGAIN) {
            events |= POLLOUT;
        } else {
            wl_display_cancel_read(g_wl.display);
            g_wl.closing = 1;
            return -1;
        }
    }
    if (g_wl.q_head != g_wl.q_tail && !also_queued) {
        timeout_ms = 0;
    }
    timeout_ms = until_key(timeout_ms);
    struct pollfd pfd = { .fd = wl_display_get_fd(g_wl.display), .events = events, .revents = 0 };
    int r = poll(&pfd, 1, timeout_ms);
    if (r < 0) {
        wl_display_cancel_read(g_wl.display);
        if (errno == EINTR) return 0;
        g_wl.closing = 1;
        return -1;
    }
    if (r > 0 && (pfd.revents & POLLOUT)) {
        if (wl_display_flush(g_wl.display) < 0 && errno != EAGAIN) {
            wl_display_cancel_read(g_wl.display);
            g_wl.closing = 1;
            return -1;
        }
    }
    if (r > 0 && (pfd.revents & POLLIN)) {
        if (wl_display_read_events(g_wl.display) < 0) {
            g_wl.closing = 1;
            return -1;
        }
        int dispatched;
        do {
            dispatched = wl_display_dispatch_pending(g_wl.display);
            if (dispatched < 0) {
                g_wl.closing = 1;
                return -1;
            }
        } while (dispatched > 0);
    } else {
        wl_display_cancel_read(g_wl.display);
        if (r > 0 && (pfd.revents & (POLLERR | POLLHUP))) {
            g_wl.closing = 1;
            return -1;
        }
    }
    key_again(); /* after what came in: the key may be up by now */
    return 0;
}

static int32_t wl_poll_dispatch(int timeout_ms) { return wl_poll_dispatch_(timeout_ms, 0); }

static void q_drop_input(void) {
    uint32_t to = g_wl.q_head;
    for (uint32_t i = g_wl.q_head; i != g_wl.q_tail; i = (i + 1) % EV_CAP) {
        uint32_t k = g_wl.q[i].kind;
        if (k == 1 || k == 2 || k == 4 || k == 5 || k == 10 || k == 13) continue;
        g_wl.q[to] = g_wl.q[i];
        to = (to + 1) % EV_CAP;
    }
    g_wl.q_tail = to;
}
void dslx_wl_idle(void) {
    if ((g_wl.display || g_x.on) && wl_poll_dispatch(0) >= 0) q_drop_input();
}

static void frame_done(void *data, struct wl_callback *cb, uint32_t time) {
    (void)data; (void)time;
    if (g_wl.frame_cb == cb) g_wl.frame_cb = NULL;
    wl_callback_destroy(cb);
}
static const struct wl_callback_listener frame_l = { .done = frame_done };

void dslx_wl_frame_ask(void) {
    if (!g_wl.surface || g_wl.frame_cb) return;
    g_wl.frame_cb = wl_surface_frame(g_wl.surface); /* goes along with the next picture */
    if (g_wl.frame_cb) wl_callback_add_listener(g_wl.frame_cb, &frame_l, NULL);
}
void dslx_wl_frame_wait(uint32_t most_ms) {
    const uint64_t until = mono_ns() + (uint64_t)most_ms * 1000000ull;
    while (g_wl.frame_cb) {
        const uint64_t n = mono_ns();
        if (n >= until || wl_poll_dispatch_((int)((until - n + 999999ull) / 1000000ull), 1) < 0) return;
    }
}

int32_t dslx_wl_pump(uint32_t wait_ms) {
    return wl_poll_dispatch((int)wait_ms);
}

int32_t dslx_wl_peek(void) {
    if (g_wl.q_head != g_wl.q_tail) return 1;
    if (wl_poll_dispatch(0) < 0) return -1;
    return (g_wl.q_head != g_wl.q_tail) ? 1 : 0;
}

int32_t dslx_wl_pop_event(DsEv *out) {
    if (!out || g_wl.q_head == g_wl.q_tail) return 0;
    *out = g_wl.q[g_wl.q_head];
    g_wl.q_head = (g_wl.q_head + 1) % EV_CAP;
    static int hear = -1; /* DS_HEAR=1: writes down all that comes in, for a pen that does odd things */
    if (hear < 0) hear = getenv("DS_HEAR") != NULL;
    if (hear) fprintf(stderr, "[drawslop] heard %u from %u.%u flags %u key %u at %.2f %.2f press %.3f tilt %.1f %.1f turn %.2f, %u ms\n", out->kind, out->dev, out->id, out->flags, out->key, out->x, out->y, out->p, out->tx, out->ty, out->tw, out->t);
    return 1;
}
