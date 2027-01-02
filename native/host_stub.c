// Headless host for non-Windows development: lets `blood test` link the app.
#include "host.h"
#include <string.h>
int32_t ds_open(void){return 0;} void ds_info(DsInfo*i){memset(i,0,sizeof *i);i->w=1280;i->h=800;i->scale=1;}
int64_t ds_peek(DsEv*e,size_t n){(void)e;(void)n;return 0;}
int64_t ds_pump(DsEv*e,size_t n,uint32_t w){(void)e;(void)n;(void)w;return -1;}
void ds_spot(const float*b,size_t n){(void)b;(void)n;}
int32_t ds_letter(uint32_t c,uint32_t f,DsGlyph*g,size_t n){(void)c;(void)f;if(n){memset(g,0,sizeof *g);g->adv=9;}return 1;}
int64_t ds_font_for(const uint8_t*f,size_t n,uint32_t i,uint32_t w,uint32_t t,const uint8_t*s,size_t k,uint8_t*o,size_t m){(void)f;(void)n;(void)i;(void)w;(void)t;(void)s;(void)k;(void)o;(void)m;return 0;}
void ds_glyphs(DsGlyph*g,size_t n){for(size_t i=0;i<n;i++){memset(&g[i],0,sizeof *g);g[i].adv=7;}}
int32_t ds_verts(uint64_t o,const DsVtx*v,size_t n,uint32_t keep){(void)o;(void)v;(void)n;(void)keep;return 1;}
int32_t ds_hands(void){return 0;}
void ds_run(uint32_t s,uint32_t f,const DsVtx*v,size_t n){(void)s;(void)f;(void)v;(void)n;}
void ds_shapes(const DsShape*s,size_t n){(void)s;(void)n;}
void ds_frame(const DsFrame*f,const DsLayer*l,size_t nl,const DsDraw*d,size_t nd,const DsVtx*v,size_t nv,const DsVtx*u,size_t nu,const DsUi*c,size_t nc){(void)f;(void)l;(void)nl;(void)d;(void)nd;(void)v;(void)nv;(void)u;(void)nu;(void)c;(void)nc;}
int32_t ds_export(const uint8_t*p,size_t n,uint32_t w,uint32_t h,const float*o,size_t m){(void)p;(void)n;(void)w;(void)h;(void)o;(void)m;return 0;}
int32_t ds_share(const uint8_t*p,size_t n){(void)p;(void)n;return 0;} int64_t ds_opened(uint8_t*o,size_t n){(void)o;(void)n;return 0;}
int32_t ds_region(const DsFrame*f,const DsLayer*l,size_t nl,const DsDraw*d,size_t nd,uint8_t*o,size_t n){(void)f;(void)l;(void)nl;(void)d;(void)nd;(void)o;(void)n;return 0;}
int32_t ds_region_go(const DsFrame*f,const DsLayer*l,size_t nl,const DsDraw*d,size_t nd){(void)f;(void)l;(void)nl;(void)d;(void)nd;return 0;}
int32_t ds_region_ahead(const DsFrame*f,const DsLayer*l,size_t nl,const DsDraw*d,size_t nd,int32_t from,float left){(void)f;(void)l;(void)nl;(void)d;(void)nd;(void)from;(void)left;return -2;}
int32_t ds_region_get(int32_t i,uint32_t x,uint32_t y,uint32_t w,uint32_t h,uint64_t at,uint64_t row,uint8_t*o,size_t n){(void)i;(void)x;(void)y;(void)w;(void)h;(void)at;(void)row;(void)o;(void)n;return 0;}
int64_t ds_dialog(uint32_t k,uint8_t*o,size_t n){(void)k;const char*q="nothing to pick with";for(size_t i=0;i<20;i++)if(i>=n||o[i]!=(uint8_t)q[i])return 0;return-2;} /* a test that proposes that name gets the answer of a computer without a file window */
int64_t ds_clip(uint32_t k,const uint8_t*p,size_t n,uint8_t*o,size_t m){(void)k;(void)p;(void)n;(void)o;(void)m;return 0;}
int32_t ds_texture(const uint8_t*p,size_t n){(void)p;(void)n;return 0;}
int64_t ds_shader(const uint8_t*s,size_t n,uint8_t*e,size_t m){(void)s;(void)n;(void)e;(void)m;return 0;}
void ds_reveal(const uint8_t*p,size_t n){(void)p;(void)n;} int64_t ds_datadir(uint8_t*o,size_t n){(void)o;(void)n;return 0;}
uint64_t ds_mtime(const uint8_t*p,size_t n){(void)p;(void)n;return 0;}
void ds_menu(uint32_t r,uint32_t k,uint32_t f){(void)r;(void)k;(void)f;} int64_t ds_key_name(uint32_t k,uint8_t*o,size_t n){(void)k;(void)o;(void)n;return 0;} void ds_cursor(uint32_t k){(void)k;} void ds_typing(uint32_t k){(void)k;} int32_t ds_fullscreen(void){return 0;} void ds_title(const uint8_t*p,size_t n){(void)p;(void)n;}
int32_t ds_tile(uint32_t k,uint32_t i,uint32_t w,uint32_t h,const uint8_t*p,size_t n){(void)k;(void)i;(void)w;(void)h;(void)p;(void)n;return 1;} int32_t ds_water(uint32_t s,uint32_t w,uint32_t h,uint32_t a,uint32_t b,uint32_t c,uint32_t d,const uint8_t*p,size_t n){(void)s;(void)w;(void)h;(void)a;(void)b;(void)c;(void)d;(void)p;(void)n;return 1;} int32_t ds_image(uint32_t k,const uint8_t*p,size_t n,uint8_t*o,size_t m){(void)k;(void)p;(void)n;(void)o;(void)m;return 0;}

int64_t ds_files(const uint8_t*p,size_t n,uint8_t*o,size_t m){(void)p;(void)n;(void)o;(void)m;return 0;}
int32_t ds_sheet(uint32_t w,uint32_t h,const uint8_t*p,size_t n){(void)w;(void)h;(void)p;(void)n;return 1;}
int32_t ds_grey(const uint8_t*p,size_t n,uint32_t t,uint8_t*o,size_t m,float*z,size_t k){(void)p;(void)n;(void)t;(void)o;(void)m;(void)z;(void)k;return 0;}
int32_t ds_pic(uint32_t s,const uint8_t*p,size_t n){(void)s;(void)p;(void)n;return 0;}
int32_t ds_put(const uint8_t*p,size_t n,const uint8_t*d,size_t m){(void)p;(void)n;(void)d;(void)m;return -1;}
int32_t ds_backup(uint32_t k,const uint8_t*p,size_t n,const uint8_t*q,size_t m){(void)k;(void)p;(void)n;(void)q;(void)m;return -1;}
int32_t ds_look(uint32_t x,uint32_t y,uint32_t r,float*o,size_t n){(void)x;(void)y;(void)r;(void)o;(void)n;return 0;}
int32_t ds_photo(const uint8_t*p,size_t n,float*s,size_t m){(void)p;(void)n;(void)s;(void)m;return 0;}
uint32_t ds_left(void){return 0;} void ds_leave(void){}
float ds_lights(void){return 0;} void ds_caret(float x,float y,float h){(void)x;(void)y;(void)h;} void ds_bar(float h,const float*b,size_t n){(void)h;(void)b;(void)n;}
void ds_exporting(uint32_t o){(void)o;}
float ds_painted(void){return 1;}
void ds_note(const uint8_t*p,size_t n){(void)p;(void)n;}
void ds_doing(const uint8_t*p,size_t n){(void)p;(void)n;}
void ds_export_log(const uint8_t*p,size_t n,const uint8_t*f,size_t m){(void)p;(void)n;(void)f;(void)m;}
int64_t ds_update(uint32_t k,uint8_t*o,size_t n){(void)k;(void)o;(void)n;return 0;}
