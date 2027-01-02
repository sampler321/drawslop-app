/* The window on a desktop without Wayland: X11, with XInput 2 for pens, fingers and touchpads. Part of wl_shim.c: what comes in here goes through the
   same functions as what Wayland tells. libX11 and libXi are only looked for when they are needed. */
#pragma once
#include <dlfcn.h>
#include <locale.h>
#include <stdio.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/XKBlib.h>
#include <X11/cursorfont.h>
#include <X11/extensions/XInput2.h>

#define X_ALL(F) F(XOpenDisplay) F(XCloseDisplay) F(XCreateWindow) F(XDestroyWindow) F(XMapWindow) F(XSetWMProtocols) F(XInternAtom) F(XChangeProperty) \
    F(XGetWindowProperty) F(XSetClassHint) F(XSetWMNormalHints) F(XStoreName) F(XSendEvent) F(XFlush) F(XPending) F(XNextEvent) F(XFilterEvent) F(XFree) \
    F(XCreateFontCursor) F(XCreatePixmapCursor) F(XCreateBitmapFromData) F(XFreePixmap) F(XDefineCursor) F(XResourceManagerString) F(XQueryExtension) \
    F(XGetEventData) F(XFreeEventData) F(XSetErrorHandler) F(XSetIOErrorHandler) F(XOpenIM) F(XCloseIM) F(XCreateIC) F(XDestroyIC) F(XSetICFocus) F(XUnsetICFocus) F(XGetIMValues) \
    F(Xutf8LookupString) F(XSetLocaleModifiers) F(XkbSetDetectableAutoRepeat) F(XkbGetAutoRepeatRate) F(XkbLookupKeySym) F(XkbKeycodeToKeysym) F(XkbKeysymToModifiers) F(XCreateColormap) \
    F(XGetSelectionOwner) F(XSetSelectionOwner) F(XConvertSelection) F(XCheckTypedWindowEvent) F(XDeleteProperty) F(XMaxRequestSize) F(XExtendedMaxRequestSize)
#define XI_ALL(F) F(XIQueryVersion) F(XISelectEvents) F(XIQueryDevice) F(XIFreeDeviceInfo) F(XIGetProperty)
#define X_KEEP(n) __typeof__(&n) n;

#define X_DEVS 64
struct x_dev {
    int id, pen, eraser, pad, touch, rolls, turns;
    struct pen_tool tool;
    Time told; /* when it last said something */
    int at[4]; double lo[4], hi[4], now[4]; /* pressure, tilt both ways, turned; at: which valuator, -1 none */
    int roll_at[2]; double roll_by[2], roll_was[2]; int roll_known[2]; /* across, down */
};
static struct {
    struct { X_ALL(X_KEEP) XI_ALL(X_KEEP) } f;
    void *lib, *libi;
    Display *d;
    Window w;
    XIM im;
    XIC ic;
    int xi, op, on; /* xi: which XInput 2 it is, and op the number its events come under; on: -1 when the connection is gone */
    Atom protocols, closes, ping, state, full, name, utf8;
    Cursor cur[5];
    unsigned char down[256];
    struct x_dev dev[X_DEVS];
    int devs, last;
    uint32_t roll_t;
} g_x;

int32_t dslx_x_on(void) { return g_x.on; }
void *dslx_x_display(void) { return g_x.d; }
unsigned long dslx_x_window(void) { return g_x.w; }
unsigned long dslx_x_visual(void) { return DefaultVisual(g_x.d, DefaultScreen(g_x.d))->visualid; }

static int x_error(Display *d, XErrorEvent *e) {
    (void)d;
    static int said;
    if (said++ < 10) fprintf(stderr, "[drawslop] X error %d for request %d.%d\n", e->error_code, e->request_code, e->minor_code);
    return 0;
}
/* The connection is gone. Xlib would end the program right here; the app wants to put the drawing away first. */
static int x_gone(Display *d) { (void)d; return 0; } /* the one it has says so, and ends the program by itself */
static void x_lost(Display *d, void *u) { (void)d; (void)u; g_wl.closing = 1; g_x.on = -1; }

static int x_load(void) {
    g_x.lib = dlopen("libX11.so.6", RTLD_NOW | RTLD_LOCAL);
    if (!g_x.lib) return 0;
#define X_GET(n) if (!(*(void **)&g_x.f.n = dlsym(g_x.lib, #n))) return 0;
    X_ALL(X_GET)
#undef X_GET
    g_x.libi = dlopen("libXi.so.6", RTLD_NOW | RTLD_LOCAL);
    if (!g_x.libi) return 1;
#define X_GET(n) if (!(*(void **)&g_x.f.n = dlsym(g_x.libi, #n))) { dlclose(g_x.libi); g_x.libi = NULL; return 1; }
    XI_ALL(X_GET)
#undef X_GET
    return 1;
}

/* What the screen shows a second, in thousandths. Asked once: with several screens X11 tells the rate of the first. */
static int32_t x_mhz(void) {
    static int32_t v = -1;
    if (v >= 0 || g_x.on != 1) return v > 0 ? v : 0;
    v = 0;
    void *l = dlopen("libXrandr.so.2", RTLD_NOW | RTLD_LOCAL);
    if (!l) return 0;
    void *(*ask)(Display *, Window) = NULL; short (*rate)(void *) = NULL; void (*drop)(void *) = NULL;
    *(void **)&ask = dlsym(l, "XRRGetScreenInfo"); *(void **)&rate = dlsym(l, "XRRConfigCurrentRate"); *(void **)&drop = dlsym(l, "XRRFreeScreenConfigInfo");
    void *c = ask && rate && drop ? ask(g_x.d, RootWindow(g_x.d, DefaultScreen(g_x.d))) : NULL;
    if (c) { v = rate(c) * 1000; drop(c); }
    if (v < 0) v = 0;
    return v; /* the library stays: X calls it when the connection ends */
}

/* ---- what is plugged in */
static struct x_dev *x_dev(int id) {
    for (int i = 0; i < g_x.devs; i++) if (g_x.dev[i].id == id) return &g_x.dev[i];
    return NULL;
}
static int x_named(const char *a, const char *b) { return a && strcasestr(a, b) != NULL; }
static void x_devices(void) {
    int n = 0;
    XIDeviceInfo *v = g_x.f.XIQueryDevice(g_x.d, XIAllDevices, &n);
    if (!v) return;
    const char *said[4] = { "Abs Pressure", "Abs Tilt X", "Abs Tilt Y", "Abs Wheel" };
    Atom of[4];
    for (int i = 0; i < 4; i++) of[i] = g_x.f.XInternAtom(g_x.d, said[i], False);
    g_x.devs = 0;
    for (int i = 0; i < n && g_x.devs < X_DEVS; i++) {
        if (v[i].use != XISlavePointer && v[i].use != XIFloatingSlave) continue;
        struct x_dev *q = &g_x.dev[g_x.devs++];
        memset(q, 0, sizeof *q);
        q->id = v[i].deviceid;
        for (int k = 0; k < 4; k++) q->at[k] = -1;
        q->roll_at[0] = q->roll_at[1] = -1;
        for (int c = 0; c < v[i].num_classes; c++) {
            const XIAnyClassInfo *any = v[i].classes[c];
            if (any->type == XIValuatorClass) {
                const XIValuatorClassInfo *u = (const XIValuatorClassInfo *)any;
                for (int k = 0; k < 4; k++) if (u->label == of[k] && u->max > u->min) {
                    q->at[k] = u->number; q->lo[k] = u->min; q->hi[k] = u->max; q->now[k] = u->value;
                }
            } else if (any->type == XIScrollClass) {
                const XIScrollClassInfo *s = (const XIScrollClassInfo *)any;
                const int k = s->scroll_type == XIScrollTypeVertical;
                q->roll_at[k] = s->number;
                q->roll_by[k] = s->increment != 0 ? s->increment : 1;
                q->rolls = 1;
            } else if (any->type == XITouchClass) {
                q->touch = ((const XITouchClassInfo *)any)->mode == XIDirectTouch;
            }
        }
        q->pen = q->at[0] >= 0 && !q->touch && !x_named(v[i].name, "touch");
        q->eraser = q->pen && x_named(v[i].name, "eraser");
        /* An art pen turns from -900 to 899; the wheel of an airbrush starts at 0. */
        q->turns = q->at[3] >= 0 && q->lo[3] < 0;
        q->tool.has_turn = q->turns;
        q->pad = q->rolls && (x_named(v[i].name, "touchpad") || x_named(v[i].name, "trackpad") || x_named(v[i].name, "glidepoint") || x_named(v[i].name, "synaptics"));
        q->tool.is_eraser = q->eraser;
        q->tool.has_pressure = 1;
        /* One driver makes a device of every pen, with its number at the end of the name: "... Pen (0x8012b3c4)". */
        const char *no = q->pen && v[i].name ? strstr(v[i].name, "(0x") : NULL;
        if (no) q->tool.key = (uint32_t)strtoul(no + 1, NULL, 16);
    }
    g_x.f.XIFreeDeviceInfo(v);
}
static void x_choose(void) {
    unsigned char m[XIMaskLen(XI_LASTEVENT)] = { 0 }, all[XIMaskLen(XI_LASTEVENT)] = { 0 };
    XISetMask(m, XI_Motion); XISetMask(m, XI_ButtonPress); XISetMask(m, XI_ButtonRelease); XISetMask(m, XI_Enter); XISetMask(m, XI_Leave);
    if (g_x.xi >= 2) { XISetMask(m, XI_TouchBegin); XISetMask(m, XI_TouchUpdate); XISetMask(m, XI_TouchEnd); }
#ifdef XI_GesturePinchBegin
    if (g_x.xi >= 4) { XISetMask(m, XI_GesturePinchBegin); XISetMask(m, XI_GesturePinchUpdate); XISetMask(m, XI_GesturePinchEnd); }
#endif
    XISetMask(all, XI_HierarchyChanged);
    XISetMask(all, XI_DeviceChanged);
    XIEventMask v[2] = { { XIAllMasterDevices, sizeof m, m }, { XIAllDevices, sizeof all, all } };
    g_x.f.XISelectEvents(g_x.d, g_x.w, v, 1);
    g_x.f.XISelectEvents(g_x.d, DefaultRootWindow(g_x.d), v + 1, 1);
}

/* ---- pen, mouse and fingers */
static wl_fixed_t x_fix(double v) { return wl_fixed_from_double(v / g_wl.scale); }
static void x_mods(uint32_t m) { g_wl.mods = (m & ControlMask ? 8u : 0) | (m & ShiftMask ? 16u : 0) | (m & Mod1Mask ? 32u : 0); }

/* Where the pointer is, rounded as ptr_motion does it: a hair of difference would be one more move. */
static void x_at(double x, double y) { g_wl.ptr_x = (float)wl_fixed_to_double(x_fix(x)) * g_wl.scale; g_wl.ptr_y = (float)wl_fixed_to_double(x_fix(y)) * g_wl.scale; }

/* The other driver has one device for all pens, and says beside it which of them is near: tablet, last number, last kind, number now, kind now. */
static void x_which(struct x_dev *q) {
    Atom type = None, of = g_x.f.XInternAtom(g_x.d, "Wacom Serial IDs", True);
    int form = 0;
    unsigned long n = 0, more = 0;
    unsigned char *v = NULL;
    if (of == None || g_x.f.XIGetProperty(g_x.d, q->id, of, 0, 5, False, AnyPropertyType, &type, &form, &n, &more, &v) != Success) return;
    if (v && form == 32 && n >= 4 && ((const uint32_t *)v)[3]) q->tool.key = ((const uint32_t *)v)[3];
    if (v) g_x.f.XFree(v);
}
static void x_pen(struct x_dev *q, const XIDeviceEvent *e) {
    /* Asked when it comes near or has been still for a while, never while it draws. */
    if (g_x.d && (!q->told || e->time - q->told > 400) && !g_wl.pen_down) x_which(q);
    q->told = e->time ? e->time : 1;
    /* Only what changed is told, so the rest is as it was. */
    const double *v = e->valuators.values;
    for (int i = 0; i < e->valuators.mask_len * 8; i++) {
        if (!XIMaskIsSet(e->valuators.mask, i)) continue;
        for (int k = 0; k < 4; k++) if (q->at[k] == i) q->now[k] = *v;
        v++;
    }
    g_wl.pen_in_prox = 1;
    tool_motion(&q->tool, NULL, x_fix(e->event_x), x_fix(e->event_y));
    double p = (q->now[0] - q->lo[0]) / (q->hi[0] - q->lo[0]);
    tool_pressure(&q->tool, NULL, (uint32_t)(65535 * (p < 0 ? 0 : p > 1 ? 1 : p)));
    /* Both drivers tell degrees, some as whole numbers and some finer. */
    if (q->at[1] >= 0 && q->at[2] >= 0) {
        double by[2];
        for (int k = 0; k < 2; k++) { const double far = fmax(fabs(q->lo[k + 1]), fabs(q->hi[k + 1])); by[k] = far > 100 ? 64 / far : 1; }
        tool_tilt(&q->tool, NULL, wl_fixed_from_double(q->now[1] * by[0]), wl_fixed_from_double(q->now[2] * by[1]));
    }
    if (q->turns) { double r = (q->now[3] - q->lo[3]) / (q->hi[3] - q->lo[3]) * 360 - 180; tool_rotation(&q->tool, NULL, wl_fixed_from_double(r < 0 ? r + 360 : r)); }
    if (e->evtype == XI_ButtonPress || e->evtype == XI_ButtonRelease) {
        const int down = e->evtype == XI_ButtonPress;
        if (e->detail == 1) { if (down) tool_down(&q->tool, NULL, 0); else tool_up(&q->tool, NULL); }
        else if (e->detail == 2 || e->detail == 3) tool_button(&q->tool, NULL, 0, e->detail == 3 ? BTN_STYLUS2 : BTN_STYLUS, (uint32_t)down);
    }
    tool_frame(&q->tool, NULL, (uint32_t)e->time);
}
static void x_roll(struct x_dev *q, const XIDeviceEvent *e) {
    const double *v = e->valuators.values;
    double by[2] = { 0, 0 };
    for (int i = 0; i < e->valuators.mask_len * 8; i++) {
        if (!XIMaskIsSet(e->valuators.mask, i)) continue;
        for (int k = 0; k < 2; k++) if (q->roll_at[k] == i) {
            /* It is a place, not a step; and it moves on while the pointer is elsewhere. */
            if (q->roll_known[k]) by[k] = (*v - q->roll_was[k]) / q->roll_by[k];
            q->roll_was[k] = *v;
            q->roll_known[k] = 1;
        }
        v++;
    }
    if (by[0] == 0 && by[1] == 0) return;
    if ((uint32_t)e->time - g_x.roll_t > 200) g_wl.roll.on = 0; /* nobody says that the fingers were lifted */
    g_x.roll_t = (uint32_t)e->time;
    g_wl.roll.source = q->pad ? WL_POINTER_AXIS_SOURCE_FINGER : WL_POINTER_AXIS_SOURCE_WHEEL;
    ptr_axis(NULL, NULL, (uint32_t)e->time, WL_POINTER_AXIS_HORIZONTAL_SCROLL, wl_fixed_from_double(by[0] * 15));
    ptr_axis(NULL, NULL, (uint32_t)e->time, WL_POINTER_AXIS_VERTICAL_SCROLL, wl_fixed_from_double(by[1] * 15));
    ptr_frame(NULL, NULL);
}
static void x_rolls_anew(void) {
    int n = 0;
    for (int i = 0; i < g_x.devs; i++) if (g_x.dev[i].rolls) {
        struct x_dev *q = &g_x.dev[i];
        XIDeviceInfo *v = g_x.f.XIQueryDevice(g_x.d, q->id, &n);
        if (!v) continue;
        for (int c = 0; n && c < v->num_classes; c++) if (v->classes[c]->type == XIValuatorClass) {
            const XIValuatorClassInfo *u = (const XIValuatorClassInfo *)v->classes[c];
            for (int k = 0; k < 2; k++) if (q->roll_at[k] == u->number) { q->roll_was[k] = u->value; q->roll_known[k] = 1; }
        }
        g_x.f.XIFreeDeviceInfo(v);
    }
}
static void x_input(const XGenericEventCookie *c) {
    if (c->evtype == XI_HierarchyChanged) { x_devices(); x_rolls_anew(); return; }
    if (c->evtype == XI_DeviceChanged) { if (((const XIDeviceChangedEvent *)c->data)->reason == XIDeviceChange) { x_devices(); x_rolls_anew(); } return; }
    if (c->evtype == XI_Enter || c->evtype == XI_Leave) {
        const XIEnterEvent *e = (const XIEnterEvent *)c->data;
        if (e->mode != XINotifyNormal && e->mode != XINotifyUngrab) return;
        if (c->evtype == XI_Enter) { x_at(e->event_x, e->event_y); x_rolls_anew(); }
        else {
            const struct x_dev *q = x_dev(e->sourceid);
            if (q && q->pen) { if (!g_wl.pen_down) tool_prox_out(NULL, NULL); } else ptr_leave(NULL, NULL, 0, NULL);
        }
        return;
    }
#ifdef XI_GesturePinchBegin
    if (c->evtype >= XI_GesturePinchBegin && c->evtype <= XI_GesturePinchEnd) {
        const XIGesturePinchEvent *e = (const XIGesturePinchEvent *)c->data;
        x_mods((uint32_t)e->mods.effective);
        if (c->evtype == XI_GesturePinchBegin) pinch_begin(NULL, NULL, 0, (uint32_t)e->time, NULL, (uint32_t)e->detail);
        else if (c->evtype == XI_GesturePinchUpdate) pinch_update(NULL, NULL, (uint32_t)e->time, x_fix(e->delta_x), x_fix(e->delta_y), wl_fixed_from_double(e->scale), wl_fixed_from_double(e->delta_angle));
        return;
    }
#endif
    const XIDeviceEvent *e = (const XIDeviceEvent *)c->data;
    if (c->evtype < XI_ButtonPress || c->evtype > XI_TouchEnd) return;
    x_mods((uint32_t)e->mods.effective);
    const uint32_t t = (uint32_t)e->time;
    if (c->evtype == XI_TouchBegin) { touch_down(NULL, NULL, 0, t, NULL, e->detail, x_fix(e->event_x), x_fix(e->event_y)); return; }
    if (c->evtype == XI_TouchUpdate) { touch_motion(NULL, NULL, t, e->detail, x_fix(e->event_x), x_fix(e->event_y)); return; }
    if (c->evtype == XI_TouchEnd) { touch_motion(NULL, NULL, t, e->detail, x_fix(e->event_x), x_fix(e->event_y)); touch_up(NULL, NULL, 0, t, e->detail); return; }
    struct x_dev *q = x_dev(e->sourceid);
    if (q && q->touch && (e->flags & XIPointerEmulated)) return;
    if (q && q->pen) { x_pen(q, e); return; }
    if (c->evtype == XI_Motion) {
        if (q && q->rolls) x_roll(q, e);
        const float x = g_wl.ptr_x, y = g_wl.ptr_y;
        x_at(e->event_x, e->event_y);
        if (x != g_wl.ptr_x || y != g_wl.ptr_y) ptr_motion(NULL, NULL, t, x_fix(e->event_x), x_fix(e->event_y));
        return;
    }
    x_at(e->event_x, e->event_y);
    const uint32_t down = c->evtype == XI_ButtonPress;
    if (e->detail >= 4 && e->detail <= 7) {
        /* A wheel that only knows clicks; from others the same comes as x_roll. */
        if (!down || (e->flags & XIPointerEmulated) || e->detail > 5) return;
        g_wl.roll.source = WL_POINTER_AXIS_SOURCE_WHEEL;
        ptr_axis_discrete(NULL, NULL, WL_POINTER_AXIS_VERTICAL_SCROLL, e->detail == 4 ? -1 : 1);
        ptr_axis(NULL, NULL, t, WL_POINTER_AXIS_VERTICAL_SCROLL, 0);
        ptr_frame(NULL, NULL);
        return;
    }
    if (e->detail == 8 || e->detail == 9) ptr_button(NULL, NULL, 0, t, e->detail == 8 ? BTN_SIDE : BTN_EXTRA, down);
    if (e->detail >= 1 && e->detail <= 3) ptr_button(NULL, NULL, 0, t, e->detail == 1 ? BTN_LEFT : e->detail == 2 ? BTN_MIDDLE : BTN_RIGHT, down);
}

/* ---- keys */
static void x_text(const char *s, uint32_t t) {
    for (const unsigned char *q = (const unsigned char *)s; *q;) {
        uint32_t c = *q++;
        int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
        if (more) c &= 0x3Fu >> more;
        while (more-- && (*q & 0xC0) == 0x80) c = c << 6 | (*q++ & 0x3F);
        if (c == 10) c = 13;
        if ((c >= 32 && c != 127) || c == 8 || c == 13 || c == 27) key_say(13, c, g_wl.mods, t);
    }
}
static uint32_t x_sign(uint32_t key) {
    return xkb_keysym_to_utf32(xkb_keysym_to_upper((xkb_keysym_t)g_x.f.XkbKeycodeToKeysym(g_x.d, (KeyCode)(key + 8), 0, 0)));
}
static void x_key(XKeyEvent *e) {
    g_wl.sign_of = x_sign;
    const uint32_t code = e->keycode & 255, key = code - 8;
    const int down = e->type == KeyPress;
    KeySym sym = 0;
    unsigned int used = 0;
    x_mods(e->state);
    if (code == 0) { /* not a key: what an input method put together */
        char b[256]; Status s = 0;
        int n = g_x.ic && down ? g_x.f.Xutf8LookupString(g_x.ic, e, b, sizeof b - 1, &sym, &s) : 0;
        if (n > 0 && (s == XLookupChars || s == XLookupBoth)) { b[n] = 0; x_text(b, (uint32_t)e->time); }
        return;
    }
    if (down && g_x.down[code]) return; /* the same key again: key_again() does that, with the pauses of the desktop */
    g_x.down[code] = (unsigned char)down;
    g_x.f.XkbLookupKeySym(g_x.d, (KeyCode)code, e->state, &used, &sym);
    uint32_t vk = xkb_keysym_to_vk((xkb_keysym_t)sym);
    if (!vk && xkb_keysym_to_utf32((xkb_keysym_t)sym) < 128) vk = xkb_keysym_to_vk((xkb_keysym_t)g_x.f.XkbKeycodeToKeysym(g_x.d, (KeyCode)code, (e->state >> 13) & 3, 0));
    if (key_fixed(key, vk)) vk = key_fixed(key, vk);
    if (!vk && xkb_keysym_to_utf32((xkb_keysym_t)sym) >= 128) {
        for (unsigned g = 0; g < 4 && !vk; g++) vk = xkb_keysym_to_vk((xkb_keysym_t)g_x.f.XkbKeycodeToKeysym(g_x.d, (KeyCode)code, g, 0));
        if (!vk) vk = key_place(key);
    }
    if (key < KEYS) { if (down) g_wl.held[key] = vk; else { vk = g_wl.held[key]; g_wl.held[key] = 0; } }
    if (vk) key_say(down ? 5 : 6, vk, g_wl.mods, (uint32_t)e->time);
    uint32_t said = 0;
    if (down && !(g_wl.mods & 8)) {
        char b[256]; int n = 0; Status s = 0;
        if (g_x.ic && g_wl.words_want) {
            n = g_x.f.Xutf8LookupString(g_x.ic, e, b, sizeof b - 1, &sym, &s);
            if (s != XLookupChars && s != XLookupBoth) n = 0;
            b[n > 0 ? n : 0] = 0;
            x_text(b, (uint32_t)e->time);
            if (n == 1) said = (unsigned char)b[0];
        } else {
            said = xkb_keysym_to_utf32((xkb_keysym_t)sym);
            if ((said >= 32 && said != 127) || said == 8 || said == 13 || said == 27) key_say(13, said, g_wl.mods, (uint32_t)e->time);
            else said = 0;
        }
    }
    /* What the key itself changes is not in its own event yet. */
    const uint32_t bit = vk == 17 ? 8 : vk == 16 ? 16 : vk == 18 ? 32 : 0;
    if (bit) g_wl.mods = down ? g_wl.mods | bit : g_wl.mods & ~bit;
    if (!down) { if (key == g_wl.rep_key) g_wl.rep_at = 0; }
    else if ((vk || said) && !bit && g_wl.rep_rate > 0) {
        g_wl.rep_key = key; g_wl.rep_vk = vk; g_wl.rep_ch = said == 27 ? 0 : said;
        g_wl.rep_at = mono_ns() + (uint64_t)g_wl.rep_wait * 1000000ull;
    }
}

/* ---- the window */
static void x_cursor(void) {
    static const unsigned kinds[5] = { XC_left_ptr, 0, XC_fleur, XC_hand2, XC_crosshair };
    const uint32_t k = g_wl.cursor_kind < 5 ? g_wl.cursor_kind : 0;
    if (!g_x.cur[k]) {
        if (k != 1) g_x.cur[k] = g_x.f.XCreateFontCursor(g_x.d, kinds[k]);
        else {
            static const char none[1] = { 0 };
            XColor c = { 0 };
            Pixmap p = g_x.f.XCreateBitmapFromData(g_x.d, g_x.w, none, 1, 1);
            g_x.cur[k] = g_x.f.XCreatePixmapCursor(g_x.d, p, p, &c, &c, 0, 0);
            g_x.f.XFreePixmap(g_x.d, p);
        }
    }
    g_x.f.XDefineCursor(g_x.d, g_x.w, g_x.cur[k]);
}
static void x_title(const char *s) {
    g_x.f.XStoreName(g_x.d, g_x.w, s);
    g_x.f.XChangeProperty(g_x.d, g_x.w, g_x.name, g_x.utf8, 8, PropModeReplace, (const unsigned char *)s, (int)strlen(s));
    g_x.f.XFlush(g_x.d);
}
static void x_full(void) {
    XEvent e = { 0 };
    e.xclient.type = ClientMessage;
    e.xclient.window = g_x.w;
    e.xclient.message_type = g_x.state;
    e.xclient.format = 32;
    e.xclient.data.l[0] = g_wl.fullscreen;
    e.xclient.data.l[1] = (long)g_x.full;
    e.xclient.data.l[3] = 1;
    g_x.f.XSendEvent(g_x.d, DefaultRootWindow(g_x.d), False, SubstructureNotifyMask | SubstructureRedirectMask, &e);
    g_x.f.XFlush(g_x.d);
}
static void x_full_now(void) {
    Atom type; int form; unsigned long n = 0, more; unsigned char *v = NULL;
    if (g_x.f.XGetWindowProperty(g_x.d, g_x.w, g_x.state, 0, 64, False, XA_ATOM, &type, &form, &n, &more, &v) != Success) return;
    g_wl.fullscreen = 0;
    for (unsigned long i = 0; v && form == 32 && i < n; i++) if (((Atom *)v)[i] == g_x.full) g_wl.fullscreen = 1;
    if (v) g_x.f.XFree(v);
}
static void clip_x_asked(XSelectionRequestEvent *q);
static void clip_drop(void);
static void x_event(XEvent *e) {
    if (e->type == GenericEvent) {
        if (e->xcookie.extension == g_x.op && g_x.f.XGetEventData(g_x.d, &e->xcookie)) { x_input(&e->xcookie); g_x.f.XFreeEventData(g_x.d, &e->xcookie); }
        return;
    }
    switch (e->type) {
        case KeyPress: case KeyRelease: x_key(&e->xkey); break;
        case FocusIn: if (g_x.ic) g_x.f.XSetICFocus(g_x.ic); break;
        case FocusOut:
            if (e->xfocus.mode == NotifyGrab || e->xfocus.mode == NotifyUngrab) break;
            if (g_x.ic) g_x.f.XUnsetICFocus(g_x.ic);
            memset(g_x.down, 0, sizeof g_x.down);
            kb_leave(NULL, NULL, 0, NULL);
            break;
        case ConfigureNotify:
            g_wl.logical_w = (float)e->xconfigure.width / g_wl.scale;
            g_wl.logical_h = (float)e->xconfigure.height / g_wl.scale;
            update_phys_dims();
            break;
        case SelectionRequest: clip_x_asked(&e->xselectionrequest); break;
        case SelectionClear: clip_drop(); break;
        case PropertyNotify: if (e->xproperty.atom == g_x.state) x_full_now(); break;
        case ClientMessage:
            if (e->xclient.message_type != g_x.protocols) break;
            if ((Atom)e->xclient.data.l[0] == g_x.closes) xdg_toplevel_close(NULL, NULL);
            else if ((Atom)e->xclient.data.l[0] == g_x.ping) {
                e->xclient.window = DefaultRootWindow(g_x.d);
                g_x.f.XSendEvent(g_x.d, e->xclient.window, False, SubstructureNotifyMask | SubstructureRedirectMask, e);
            }
            break;
    }
}
static int32_t x_poll(int timeout_ms, int32_t also_queued) {
    if (g_x.on < 0) return -1;
    XEvent e;
    for (int i = 0; i < 2; i++) {
        while (g_x.on > 0 && g_x.f.XPending(g_x.d) > 0) {
            g_x.f.XNextEvent(g_x.d, &e);
            if (g_x.on < 0) return -1;
            if (e.type == MappingNotify) continue; /* Xkb keeps the keys up to date by itself */
            /* Only in a field: an input method would take the shortcuts for letters. */
            if (g_wl.words_want && g_x.ic && g_x.f.XFilterEvent(&e, None)) continue;
            x_event(&e);
        }
        if (g_x.on < 0) return -1;
        if (i) break;
        if (g_wl.q_head != g_wl.q_tail && !also_queued) timeout_ms = 0;
        timeout_ms = until_key(timeout_ms);
        struct pollfd p = { .fd = ConnectionNumber(g_x.d), .events = POLLIN, .revents = 0 };
        const int r = poll(&p, 1, timeout_ms);
        if (r < 0 && errno != EINTR) { g_wl.closing = 1; return -1; }
        if (r <= 0) break;
    }
    key_again();
    return 0;
}

/* How much larger everything is to be: what the desktop tells all programs, 96 dots an inch being as it is. */
static float x_scale(void) {
    const char *s = g_x.f.XResourceManagerString(g_x.d), *at = s ? strstr(s, "Xft.dpi:") : NULL;
    float k = at ? (float)atof(at + 8) / 96 : 0;
    if (!(k > 0.4f)) { const char *g = getenv("GDK_SCALE"); k = g ? (float)atof(g) : 1; }
    return k < 1 || !(k < 8) ? 1 : k;
}
static int32_t x_open(void) {
    memset(&g_x, 0, sizeof g_x);
    if (!getenv("DISPLAY") || !x_load()) return 0;
    setlocale(LC_CTYPE, "");
    g_x.d = g_x.f.XOpenDisplay(NULL);
    if (!g_x.d) return 0;
    g_x.on = 1;
    g_x.f.XSetErrorHandler(x_error);
    void (*gone)(Display *, void (*)(Display *, void *), void *) = NULL;
    *(void **)&gone = dlsym(g_x.lib, "XSetIOErrorExitHandler"); /* since 2021 */
    if (gone) { g_x.f.XSetIOErrorHandler(x_gone); gone(g_x.d, x_lost, NULL); }

    g_wl.scale = x_scale();
    const int scr = DefaultScreen(g_x.d);
    float w = g_wl.logical_w * g_wl.scale, h = g_wl.logical_h * g_wl.scale;
    w = fminf(w, (float)DisplayWidth(g_x.d, scr)); h = fminf(h, (float)DisplayHeight(g_x.d, scr));
    g_wl.logical_w = w / g_wl.scale; g_wl.logical_h = h / g_wl.scale;
    XSetWindowAttributes a = { 0 };
    a.event_mask = KeyPressMask | KeyReleaseMask | FocusChangeMask | StructureNotifyMask | PropertyChangeMask;
    a.background_pixmap = None;
    a.bit_gravity = NorthWestGravity;
    g_x.w = g_x.f.XCreateWindow(g_x.d, RootWindow(g_x.d, scr), 0, 0, (unsigned)w, (unsigned)h, 0, CopyFromParent, InputOutput, CopyFromParent, CWEventMask | CWBackPixmap | CWBitGravity, &a);

#define X_ATOM(n) g_x.f.XInternAtom(g_x.d, n, False)
    g_x.protocols = X_ATOM("WM_PROTOCOLS"); g_x.closes = X_ATOM("WM_DELETE_WINDOW"); g_x.ping = X_ATOM("_NET_WM_PING");
    g_x.state = X_ATOM("_NET_WM_STATE"); g_x.full = X_ATOM("_NET_WM_STATE_FULLSCREEN"); g_x.name = X_ATOM("_NET_WM_NAME"); g_x.utf8 = X_ATOM("UTF8_STRING");
    Atom both[2] = { g_x.closes, g_x.ping };
    g_x.f.XSetWMProtocols(g_x.d, g_x.w, both, 2);
    long pid = getpid();
    g_x.f.XChangeProperty(g_x.d, g_x.w, X_ATOM("_NET_WM_PID"), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&pid, 1);
#undef X_ATOM
    char one[] = "drawslop", two[] = "Drawslop";
    XClassHint c = { one, two };
    g_x.f.XSetClassHint(g_x.d, g_x.w, &c);
    XSizeHints z = { 0 };
    z.flags = PMinSize;
    z.min_width = z.min_height = (int)fminf(600 * g_wl.scale, fminf(w, h));
    g_x.f.XSetWMNormalHints(g_x.d, g_x.w, &z);
    x_title("Drawslop");

    int ev = 0, er = 0, big = 2, small = 4;
    if (g_x.libi && g_x.f.XQueryExtension(g_x.d, "XInputExtension", &g_x.op, &ev, &er) && g_x.f.XIQueryVersion(g_x.d, &big, &small) == Success && big == 2) {
        g_x.xi = small;
        x_choose();
        x_devices();
    } else { fprintf(stderr, "[drawslop] this X server has no XInput 2: no pen, no mouse\n"); return 0; }

    Bool had = False;
    g_x.f.XkbSetDetectableAutoRepeat(g_x.d, True, &had);
    unsigned wait = 0, step = 0;
    g_x.f.XkbGetAutoRepeatRate(g_x.d, XkbUseCoreKbd, &wait, &step);
    g_wl.rep_wait = wait ? (int32_t)wait : 400;
    g_wl.rep_rate = step ? (int32_t)(1000 / step) : 25;
    if (g_wl.rep_rate < 1) g_wl.rep_rate = 1;
    if (g_x.f.XSetLocaleModifiers("")) g_x.im = g_x.f.XOpenIM(g_x.d, NULL, NULL, NULL);
    if (!g_x.im && g_x.f.XSetLocaleModifiers("@im=none")) g_x.im = g_x.f.XOpenIM(g_x.d, NULL, NULL, NULL);
    if (g_x.im) g_x.ic = g_x.f.XCreateIC(g_x.im, XNInputStyle, XIMPreeditNothing | XIMStatusNothing, XNClientWindow, g_x.w, XNFocusWindow, g_x.w, NULL);

    g_x.f.XMapWindow(g_x.d, g_x.w);
    x_cursor();
    update_phys_dims();
    x_poll(50, 0);
    g_wl.resized = 0;
    g_wl.open = 1;
    return 1;
}
static void x_close(void) {
    if (g_x.d && g_x.on >= 0) {
        if (g_x.ic) g_x.f.XDestroyIC(g_x.ic);
        if (g_x.im) g_x.f.XCloseIM(g_x.im);
        if (g_x.w) g_x.f.XDestroyWindow(g_x.d, g_x.w);
        g_x.f.XCloseDisplay(g_x.d);
    }
    memset(&g_x, 0, sizeof g_x);
}
