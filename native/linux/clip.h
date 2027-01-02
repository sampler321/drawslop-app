/* The clipboard of Wayland and of X11. Part of wl_shim.c. */
#pragma once
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <sys/stat.h>
#define CLIP_MOST (256u << 20) /* more than this is not taken */
#define CLIP_WAIT 3000 /* ms another program may take to answer */

static void clip_drop(void) { g_clip.own = 0; free(g_clip.px); g_clip.px = NULL; g_clip.len = 0; }
/* ---- what it is, and the file it becomes */
static int clip_svg(const char *s, size_t n) {
    size_t i = 0;
    while (i < n && strchr(" \t\r\n\xEF\xBB\xBF", s[i]) && s[i]) i++;
    return i < n && s[i] == '<' && memmem(s, n < 4000 ? n : 4000, "<svg", 4) != NULL;
}
static int clip_file(const char *dir, const char *end, const char *d, size_t n, char *path, size_t m) {
    if (snprintf(path, m, "%s/pasted.%s", dir, end) >= (int)m) return 0;
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    const int ok = fwrite(d, 1, n, f) == n;
    if (fclose(f) || !ok) { remove(path); return 0; }
    return 1;
}
/* The first file of a list of them, when it is one that can be laid in a drawing. */
static int clip_named(const char *d, size_t n, char *path, size_t m) {
    size_t i = 0, k = 0;
    while (i < n) {
        size_t e = i;
        while (e < n && d[e] != '\n' && d[e] != '\r' && d[e]) e++;
        if (e - i > 8 && !memcmp(d + i, "file://", 7)) {
            i += 7;
            while (i < e && d[i] != '/') i++; /* the name of this computer */
            while (i < e && k + 1 < m) {
                unsigned v;
                if (d[i] == '%' && i + 2 < e && sscanf((char[]){ d[i + 1], d[i + 2], 0 }, "%2x", &v) == 1) { path[k++] = (char)v; i += 3; }
                else path[k++] = d[i++];
            }
            path[k] = 0;
            const char *dot = strrchr(path, '.');
            const char *ok[] = { "svg", "png", "jpg", "jpeg", "jfif", "bmp", "tif", "tiff", "gif", "webp", "heic", "heif", "avif" };
            struct stat s;
            for (size_t q = 0; dot && q < sizeof ok / sizeof *ok; q++) if (!strcasecmp(dot + 1, ok[q])) return !stat(path, &s) && S_ISREG(s.st_mode);
            return 0;
        }
        i = e + 1;
    }
    return 0;
}
/* In this order: shapes before pictures, and a picture as it is before one that lost something. */
static const struct { const char *kind, *end; } CLIP_WANT[] = {
    { "image/svg+xml", "svg" }, { "image/svg", "svg" }, { "image/x-inkscape-svg", "svg" }, { "text/uri-list", "" },
    { "text/plain;charset=utf-8", "?" }, { "UTF8_STRING", "?" }, { "text/plain", "?" }, /* ?: only when those words are an SVG */
    { "image/png", "png" }, { "image/webp", "webp" }, { "image/jpeg", "jpg" }, { "image/tiff", "tiff" }, { "image/bmp", "bmp" }, { "image/gif", "gif" },
};
typedef char *(*clip_read)(const char *kind, size_t *n);
typedef int (*clip_has)(const char *kind);
static int clip_take(clip_has has, clip_read get, const char *dir, char *path, size_t m) {
    for (size_t i = 0; i < sizeof CLIP_WANT / sizeof *CLIP_WANT; i++) {
        if (!has(CLIP_WANT[i].kind)) continue;
        size_t n = 0;
        char *d = get(CLIP_WANT[i].kind, &n);
        const char *end = CLIP_WANT[i].end;
        int ok = 0;
        if (d && n) {
            while (*end != 'p' && n && !d[n - 1]) n--; /* words may end in a nought */
            if (!*end) ok = clip_named(d, n, path, m);
            else if (*end != '?' || clip_svg(d, n)) ok = clip_file(dir, *end == '?' ? "svg" : end, d, n, path, m);
        }
        free(d);
        if (ok) return 1;
    }
    return 0;
}

/* ---- Wayland */
static void offer_kind(void *u, struct wl_data_offer *o, const char *kind) {
    (void)o;
    struct clip_offer *c = (struct clip_offer *)u;
    if (c->n < CLIP_KINDS && strlen(kind) < sizeof c->kind[0]) strcpy(c->kind[c->n++], kind);
}
static void offer_actions(void *u, struct wl_data_offer *o, uint32_t a) { (void)u; (void)o; (void)a; }
static const struct wl_data_offer_listener offer_l = { .offer = offer_kind, .source_actions = offer_actions, .action = offer_actions };
static void offer_end(struct clip_offer **c) { if (*c) { wl_data_offer_destroy((*c)->o); free(*c); *c = NULL; } }
static void dev_offer(void *u, struct wl_data_device *d, struct wl_data_offer *o) {
    (void)u; (void)d;
    offer_end(&g_clip.next);
    g_clip.next = calloc(1, sizeof *g_clip.next);
    if (!g_clip.next) { wl_data_offer_destroy(o); return; }
    g_clip.next->o = o;
    wl_data_offer_add_listener(o, &offer_l, g_clip.next);
}
/* Something is dragged over the window: that is not taken here. */
static void dev_enter(void *u, struct wl_data_device *d, uint32_t serial, struct wl_surface *s, wl_fixed_t x, wl_fixed_t y, struct wl_data_offer *o) {
    (void)u; (void)d; (void)s; (void)x; (void)y;
    if (o) wl_data_offer_accept(o, serial, NULL);
}
static void dev_leave(void *u, struct wl_data_device *d) { (void)u; (void)d; offer_end(&g_clip.next); }
static void dev_motion(void *u, struct wl_data_device *d, uint32_t t, wl_fixed_t x, wl_fixed_t y) { (void)u; (void)d; (void)t; (void)x; (void)y; }
static void dev_drop(void *u, struct wl_data_device *d) { dev_leave(u, d); }
static void dev_selection(void *u, struct wl_data_device *d, struct wl_data_offer *o) {
    (void)u; (void)d;
    offer_end(&g_clip.now);
    if (o && g_clip.next && g_clip.next->o == o) { g_clip.now = g_clip.next; g_clip.next = NULL; }
    g_clip.at++;
}
static const struct wl_data_device_listener clip_dev_l = { .data_offer = dev_offer, .enter = dev_enter, .leave = dev_leave, .motion = dev_motion, .drop = dev_drop, .selection = dev_selection };
static int wl_has(const char *kind) {
    for (int i = 0; g_clip.now && i < g_clip.now->n; i++) if (!strcasecmp(g_clip.now->kind[i], kind)) return 1;
    return 0;
}
static char *wl_get(const char *kind, size_t *n) {
    int p[2];
    if (pipe2(p, O_CLOEXEC)) return NULL;
    wl_data_offer_receive(g_clip.now->o, kind, p[1]);
    wl_display_flush(g_wl.display);
    close(p[1]);
    char *d = NULL;
    size_t room = 0;
    const uint64_t until = mono_ns() + CLIP_WAIT * 1000000ull;
    for (;;) {
        if (*n + 65536 > room) {
            room = room ? room * 2 : 1u << 20;
            char *q = room <= CLIP_MOST ? realloc(d, room) : NULL;
            if (!q) { free(d); d = NULL; break; }
            d = q;
        }
        struct pollfd f = { .fd = p[0], .events = POLLIN, .revents = 0 };
        const uint64_t now = mono_ns();
        const int r = now < until ? poll(&f, 1, (int)((until - now) / 1000000ull) + 1) : 0;
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) { free(d); d = NULL; break; }
        const ssize_t k = read(p[0], d + *n, room - *n);
        if (k < 0 && errno == EINTR) continue;
        if (k < 0) { free(d); d = NULL; }
        if (k <= 0) break;
        *n += (size_t)k;
    }
    close(p[0]);
    return d;
}
/* Another program reads at its own pace, or never: the app does not wait for that. */
struct clip_out { int fd; size_t n; uint8_t d[]; };
static void *clip_write(void *u) {
    struct clip_out *c = (struct clip_out *)u;
    for (size_t i = 0; i < c->n;) {
        const ssize_t k = write(c->fd, c->d + i, c->n - i);
        if (k < 0 && errno == EINTR) continue;
        if (k <= 0) break;
        i += (size_t)k;
    }
    close(c->fd);
    free(c);
    return NULL;
}
static void src_target(void *u, struct wl_data_source *s, const char *kind) { (void)u; (void)s; (void)kind; }
static void src_send(void *u, struct wl_data_source *s, const char *kind, int32_t fd) {
    (void)u; (void)s; (void)kind;
    struct clip_out *c = g_clip.px ? malloc(sizeof *c + g_clip.len) : NULL;
    if (!c) { close(fd); return; }
    c->fd = fd; c->n = g_clip.len;
    memcpy(c->d, g_clip.px, g_clip.len);
    /* A reader that goes away must not end the app: no signal for it in that thread. */
    sigset_t pipes, was;
    sigemptyset(&pipes); sigaddset(&pipes, SIGPIPE);
    pthread_sigmask(SIG_BLOCK, &pipes, &was);
    pthread_t t;
    if (pthread_create(&t, NULL, clip_write, c)) { close(fd); free(c); } else pthread_detach(t);
    pthread_sigmask(SIG_SETMASK, &was, NULL);
}
static void src_gone(void *u, struct wl_data_source *s) {
    (void)u;
    if (g_clip.src == s) { g_clip.src = NULL; clip_drop(); }
    wl_data_source_destroy(s);
}
static void src_none(void *u, struct wl_data_source *s) { (void)u; (void)s; }
static void src_action(void *u, struct wl_data_source *s, uint32_t a) { (void)u; (void)s; (void)a; }
static const struct wl_data_source_listener clip_src_l = { .target = src_target, .send = src_send, .cancelled = src_gone, .dnd_drop_performed = src_none, .dnd_finished = src_none, .action = src_action };

/* ---- X11 */
#define X_CLIP(n) g_x.f.XInternAtom(g_x.d, n, False)
static Atom g_kinds[64];
static int g_kinds_n;
/* Waits for the answer of whoever has the clipboard. */
static int clip_x_wait(int type, XEvent *e) {
    for (int i = 0; i < CLIP_WAIT / 5; i++) {
        if (g_x.on <= 0) return 0;
        if (g_x.f.XCheckTypedWindowEvent(g_x.d, g_x.w, type, e)) return 1;
        usleep(5000);
    }
    return 0;
}
static char *clip_x_part(Atom prop, Atom *type, size_t *n) {
    int form = 0;
    unsigned long k = 0, left = 0;
    unsigned char *v = NULL;
    *n = 0;
    if (g_x.f.XGetWindowProperty(g_x.d, g_x.w, prop, 0, CLIP_MOST / 4, True, AnyPropertyType, type, &form, &k, &left, &v) != Success || !v) return NULL;
    *n = form == 32 ? k * sizeof(long) : form == 16 ? k * 2 : k; /* numbers of 32 bits come as longs */
    char *d = malloc(*n + 1);
    if (d) memcpy(d, v, *n);
    g_x.f.XFree(v);
    return d;
}
static char *clip_x_get(Atom kind, size_t *n) {
    const Atom prop = X_CLIP("DRAWSLOP_CLIP"), bits = X_CLIP("INCR");
    XEvent e;
    while (g_x.f.XCheckTypedWindowEvent(g_x.d, g_x.w, SelectionNotify, &e)) {} /* an answer that came too late for the one before */
    g_x.f.XDeleteProperty(g_x.d, g_x.w, prop);
    g_x.f.XConvertSelection(g_x.d, X_CLIP("CLIPBOARD"), kind, prop, g_x.w, CurrentTime);
    g_x.f.XFlush(g_x.d);
    if (!clip_x_wait(SelectionNotify, &e) || e.xselection.property == None) return NULL;
    Atom type = None;
    while (g_x.f.XCheckTypedWindowEvent(g_x.d, g_x.w, PropertyNotify, &e)) if (e.xproperty.atom == g_x.state) x_full_now();
    char *d = clip_x_part(prop, &type, n);
    if (!d || type != bits) return d;
    /* A large one comes in pieces, each after the one before was taken away; an empty one is the end. */
    free(d); d = NULL; *n = 0;
    g_x.f.XFlush(g_x.d);
    for (;;) {
        if (!clip_x_wait(PropertyNotify, &e)) { free(d); return NULL; }
        if (e.xproperty.atom == g_x.state) x_full_now();
        if (e.xproperty.atom != prop || e.xproperty.state != PropertyNewValue) continue;
        size_t k = 0;
        char *q = clip_x_part(prop, &type, &k);
        g_x.f.XFlush(g_x.d);
        if (!q || !k) { free(q); return d; }
        char *all = *n + k <= CLIP_MOST ? realloc(d, *n + k) : NULL;
        if (!all) { free(d); free(q); return NULL; }
        d = all;
        memcpy(d + *n, q, k);
        *n += k;
        free(q);
    }
}
static int x_has(const char *kind) {
    const Atom a = X_CLIP(kind);
    for (int i = 0; i < g_kinds_n; i++) if (g_kinds[i] == a) return 1;
    return 0;
}
static char *x_get(const char *kind, size_t *n) { return clip_x_get(X_CLIP(kind), n); }
/* Another program asks for what is there. */
static void clip_x_asked(XSelectionRequestEvent *q) {
    XEvent a = { 0 };
    const Atom kinds = X_CLIP("TARGETS"), png = X_CLIP("image/png");
    const Atom prop = q->property == None ? q->target : q->property;
    a.xselection.type = SelectionNotify;
    a.xselection.requestor = q->requestor; a.xselection.selection = q->selection; a.xselection.target = q->target; a.xselection.time = q->time;
    a.xselection.property = None;
    long most = g_x.f.XExtendedMaxRequestSize(g_x.d);
    if (!most) most = g_x.f.XMaxRequestSize(g_x.d);
    if (q->target == kinds) {
        Atom v[2] = { kinds, png };
        g_x.f.XChangeProperty(g_x.d, q->requestor, prop, XA_ATOM, 32, PropModeReplace, (unsigned char *)v, g_clip.px ? 2 : 1);
        a.xselection.property = prop;
    } else if (q->target == png && g_clip.px && g_clip.len < (size_t)most * 4 - 64) {
        g_x.f.XChangeProperty(g_x.d, q->requestor, prop, png, 8, PropModeReplace, g_clip.px, (int)g_clip.len);
        a.xselection.property = prop;
    }
    g_x.f.XSendEvent(g_x.d, q->requestor, False, 0, &a);
    g_x.f.XFlush(g_x.d);
}
static int clip_x_own(void) {
    const Atom c = X_CLIP("CLIPBOARD");
    g_x.f.XSetSelectionOwner(g_x.d, c, g_x.w, CurrentTime);
    return g_clip.own = g_x.f.XGetSelectionOwner(g_x.d, c) == g_x.w;
}

/* Makes this app the one that copied last, with something of this kind. */
static int clip_wl_own(const char *kind) {
    if (!g_clip.dev || !g_wl.serial) return 0;
    if (g_clip.src) { wl_data_source_destroy(g_clip.src); g_clip.src = NULL; }
    clip_drop();
    g_clip.src = wl_data_device_manager_create_data_source(g_clip.mgr);
    wl_data_source_add_listener(g_clip.src, &clip_src_l, NULL);
    wl_data_source_offer(g_clip.src, kind);
    wl_data_device_set_selection(g_clip.dev, g_clip.src, g_wl.serial);
    wl_display_flush(g_wl.display);
    return 1;
}

/* ---- for the app */
void dslx_clip_mine(void) {
    /* X11 does not tell how often it changed. Whoever copied last has it, so this app takes it, with nothing in it for others. */
    if (g_x.on > 0) { clip_drop(); clip_x_own(); return; }
    /* Nor does Wayland: whatever is there is told anew whenever the window gets the keyboard back. */
    g_clip.mine = g_clip.at;
    clip_wl_own("application/x-drawslop");
}
int32_t dslx_clip_take(const char *dir, char *path, size_t n) {
    if (g_x.on > 0) {
        const Window w = g_x.f.XGetSelectionOwner(g_x.d, X_CLIP("CLIPBOARD"));
        if (w == None || w == g_x.w) return 0;
        size_t k = 0;
        char *d = clip_x_get(X_CLIP("TARGETS"), &k);
        g_kinds_n = (int)(k / sizeof(long));
        if (g_kinds_n > 64) g_kinds_n = 64;
        for (int i = 0; d && i < g_kinds_n; i++) { long v; memcpy(&v, d + (size_t)i * sizeof v, sizeof v); g_kinds[i] = (Atom)v; }
        if (!d) g_kinds_n = 0;
        free(d);
        return clip_take(x_has, x_get, dir, path, n);
    }
    if (!g_wl.display || g_clip.src || g_clip.at == g_clip.mine || !g_clip.now) return 0;
    return clip_take(wl_has, wl_get, dir, path, n);
}
int32_t dslx_clip_give(const char *png) {
    FILE *f = fopen(png, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    rewind(f);
    uint8_t *d = n > 0 && (size_t)n <= CLIP_MOST ? malloc((size_t)n) : NULL;
    const int ok = d && fread(d, 1, (size_t)n, f) == (size_t)n;
    fclose(f);
    if (!ok) { free(d); return 0; }
    if (g_x.on > 0) { clip_drop(); g_clip.px = d; g_clip.len = (size_t)n; if (clip_x_own()) return 1; clip_drop(); return 0; }
    if (!clip_wl_own("image/png")) { free(d); return 0; }
    g_clip.px = d; g_clip.len = (size_t)n;
    return 1;
}
static void clip_close(void) {
    offer_end(&g_clip.now);
    offer_end(&g_clip.next);
    if (g_clip.src) wl_data_source_destroy(g_clip.src);
    if (g_clip.dev) wl_data_device_destroy(g_clip.dev);
    if (g_clip.mgr) wl_data_device_manager_destroy(g_clip.mgr);
    clip_drop();
    memset(&g_clip, 0, sizeof g_clip);
}
