#pragma once
#include <stdint.h>
#include <stddef.h>
#include "../host.h"
#ifdef __cplusplus
extern "C" {
#endif
struct wl_display;
struct wl_surface;
struct wl_egl_window;

/* Opens the window: on Wayland, or else on X11. All that follows is for either. */
int32_t dslx_wl_open(uint32_t init_w, uint32_t init_h);
void    dslx_wl_close(void);
struct wl_display    *dslx_wl_display(void);
struct wl_surface    *dslx_wl_surface(void);
struct wl_egl_window *dslx_wl_egl_window(void);
/* Whether it is an X11 window, and then what EGL needs of it. */
int32_t dslx_x_on(void);
void   *dslx_x_display(void);
unsigned long dslx_x_window(void);
unsigned long dslx_x_visual(void);
void    dslx_wl_resize_egl(uint32_t phys_w, uint32_t phys_h);
void    dslx_wl_dims(uint32_t *out_phys_w, uint32_t *out_phys_h, float *out_scale);
int32_t dslx_wl_take_resized(uint32_t *out_phys_w, uint32_t *out_phys_h, float *out_scale);
/* How many thousandths of a picture a second the screen shows that the window is on, 0 when nobody says. */
int32_t dslx_wl_mhz(void);
int32_t dslx_wl_is_open(void);
int32_t dslx_wl_is_closing(void);
uint32_t dslx_wl_key_sign(uint32_t key);
void    dslx_wl_set_title(const uint8_t *title, size_t len);
void    dslx_wl_set_cursor(uint32_t kind);
/* A field for words is open (1, 2) or not (0): the desktop shows its keyboard on the screen, if it has one. */
void    dslx_wl_typing(uint32_t on);
int32_t dslx_wl_toggle_fullscreen(void);
int32_t dslx_wl_pump(uint32_t wait_ms);
int32_t dslx_wl_peek(void);
/* Answers the desktop while a file window is open. What is clicked and typed meanwhile is not for the page. */
void    dslx_wl_idle(void);
/* Ask to be told when the screen wants the picture after the next one, and wait for that, at most so many ms. */
void    dslx_wl_frame_ask(void);
void    dslx_wl_frame_wait(uint32_t most_ms);
int32_t dslx_wl_pop_event(DsEv *out);
/* The clipboard, see ds_clip. take: the file that was made for it in this folder, or that it names. give: a PNG. Both answer whether it worked. */
void    dslx_clip_mine(void);
int32_t dslx_clip_take(const char *dir, char *path, size_t n);
int32_t dslx_clip_give(const char *png);
#ifdef __cplusplus
}
#endif
