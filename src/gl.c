/* Small software GLES1: only what the game imports. Renders 480x320, presents rotated 180. */
#include <pthread.h>
#include <fcntl.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <linux/fb.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include "shims.h"
#include "input.h"
#include "font.h"
#define GW 480
#define GH_MAX 360
#define GH gh                                     /* game screen height: 320 (3:2) or 360 (4:3) */
static int gh = 320;
unsigned long gl_draws;
int gl_trace;
#define RW_MAX 640
#define RH_MAX 480
static uint32_t screen[RW_MAX * RH_MAX];             /* 0xAARRGGBB, row 0 = top */
/* The game always works in 480 x gh. The picture is drawn at rw x rh:
 * "render 0" (normal): rw x rh = 480 x gh, the zoom is applied when the frame is shown.
 * "render 1" (high):   640 x 480, the zoom is applied while drawing, so edges land on real screen pixels. */
int cfg_high;
static int rw = GW, rh = 320, high, zoom_now = 100, started;
static float kx = 1, ky = 1, ox, oy;                 /* drawn = (game - o) * k */
typedef struct { uint32_t *p; int w, h, repeat; } Tex;
static Tex tex[4096]; static unsigned bound, next_tex = 1;
static float mv[32][16], pr[8][16]; static int mvn, prn, mode = 0x1700;
static int vp[4] = {0, 0, GW, 320}, sc[4] = {0, 0, GW, 320};
static int blend_on, sc_on, tex_on, va_on, ta_on, ca_on, bs = 1, bd = 0;
static float col[4] = {1, 1, 1, 1}, clr[4];
static float line_w = 1, point_sz = 1; static int point_round, point_sprite;
static struct Arr { int size, type, stride; const uint8_t *p; } va, ta, ca;

static float *cur(void) { return mode == 0x1701 ? pr[prn] : mv[mvn]; }
static void ident(float *m) { memset(m, 0, 64); m[0] = m[5] = m[10] = m[15] = 1; }
static void mul(const float *b) {
    float *a = cur(), r[16];
    for (int c = 0; c < 4; c++) for (int i = 0; i < 4; i++)
        r[c*4+i] = a[i]*b[c*4] + a[4+i]*b[c*4+1] + a[8+i]*b[c*4+2] + a[12+i]*b[c*4+3];
    memcpy(a, r, 64);
}
static void MatrixMode(int m) { mode = m; }
static void LoadIdentity(void) { ident(cur()); }
static void PushMatrix(void) { if (mode == 0x1701) { if (prn < 7) { memcpy(pr[prn+1], pr[prn], 64); prn++; } } else if (mvn < 31) { memcpy(mv[mvn+1], mv[mvn], 64); mvn++; } }
static void PopMatrix(void) { if (mode == 0x1701) { if (prn) prn--; } else if (mvn) mvn--; }
static void Translatef(float x, float y, float z) { float m[16]; ident(m); m[12] = x; m[13] = y; m[14] = z; mul(m); }
static void Scalef(float x, float y, float z) { float m[16]; ident(m); m[0] = x; m[5] = y; m[10] = z; mul(m); }
static void Rotatef(float deg, float x, float y, float z) {
    float l = sqrtf(x*x+y*y+z*z); if (!l) return; x /= l; y /= l; z /= l;
    float a = deg * 0.01745329f, c = cosf(a), s = sinf(a), t = 1 - c, m[16]; ident(m);
    m[0] = x*x*t+c; m[1] = y*x*t+z*s; m[2] = x*z*t-y*s; m[4] = x*y*t-z*s; m[5] = y*y*t+c; m[6] = y*z*t+x*s;
    m[8] = x*z*t+y*s; m[9] = y*z*t-x*s; m[10] = z*z*t+c; mul(m);
}
static void Orthof(float l, float r, float b, float t, float n, float f) {
    float m[16]; ident(m); m[0] = 2/(r-l); m[5] = 2/(t-b); m[10] = -2/(f-n);
    m[12] = -(r+l)/(r-l); m[13] = -(t+b)/(t-b); m[14] = -(f+n)/(f-n); mul(m);
}
static void Frustumf(float l, float r, float b, float t, float n, float f) {
    float m[16] = {0}; m[0] = 2*n/(r-l); m[5] = 2*n/(t-b); m[8] = (r+l)/(r-l); m[9] = (t+b)/(t-b);
    m[10] = -(f+n)/(f-n); m[11] = -1; m[14] = -2*f*n/(f-n); mul(m);
}
static void MultMatrixf(const float *m) { mul(m); }
static void Viewport(int x, int y, int w, int h) { vp[0] = x; vp[1] = y; vp[2] = w; vp[3] = h; }
static void Scissor(int x, int y, int w, int h) { sc[0] = x; sc[1] = y; sc[2] = w; sc[3] = h; }
static void LineWidth(float w) { line_w = w; }
static void PointSize(float w) { point_sz = w; }
static void cap(int c, int v) { if (c == 0x0b10) point_round = v; else if (c == 0x8861) point_sprite = v; else if (c == 0x0be2) blend_on = v; else if (c == 0x0c11) sc_on = v; else if (c == 0x0de1) tex_on = v; }
static void Enable(int c) { cap(c, 1); }
static void Disable(int c) { cap(c, 0); }
static void client(int c, int v) { if (c == 0x8074) va_on = v; else if (c == 0x8076) ca_on = v; else if (c == 0x8078) ta_on = v; }
static void EnableClient(int c) { client(c, 1); }
static void DisableClient(int c) { client(c, 0); }
static int tsize(int t) { return t == 0x1401 ? 1 : t == 0x1402 ? 2 : 4; }
static void arr(struct Arr *a, int n, int t, int s, const void *p) { a->size = n; a->type = t; a->stride = s ? s : n * tsize(t); a->p = p; }
static void VertexPointer(int n, int t, int s, const void *p) { arr(&va, n, t, s, p); }
static void TexPointer(int n, int t, int s, const void *p) { arr(&ta, n, t, s, p); }
static void ColorPointer(int n, int t, int s, const void *p) { arr(&ca, n, t, s, p); }
static void Color4f(float r, float g, float b, float a) { col[0] = r; col[1] = g; col[2] = b; col[3] = a; }
static void Color4ub(uint8_t r, uint8_t g, uint8_t b, uint8_t a) { Color4f(r/255.f, g/255.f, b/255.f, a/255.f); }
static void ClearColor(float r, float g, float b, float a) { clr[0] = r; clr[1] = g; clr[2] = b; clr[3] = a; }
static void BlendFunc(int s, int d) { bs = s; bd = d; }
static void begin_frame(void);
static void Clear(int mask) {
    if (!(mask & 0x4000)) return;
    begin_frame();
    uint32_t c = 0xff000000u | (int)(clr[0]*255) << 16 | (int)(clr[1]*255) << 8 | (int)(clr[2]*255);
    for (int i = 0; i < rw * rh; i++) screen[i] = c;
}
static void GenTextures(int n, unsigned *ids) { while (n-- > 0) *ids++ = next_tex++; }
static void BindTexture(int t, unsigned id) { (void)t; bound = id < 4096 ? id : 0; }
static void DeleteTextures(int n, const unsigned *ids) { while (n-- > 0) { unsigned i = *ids++; if (i < 4096) { free(tex[i].p); tex[i] = (Tex){0}; } } }
static void TexParameteri(int t, int name, int v) { (void)t; if (name == 0x2802) tex[bound].repeat = v == 0x2901; }
static void TexImage2D(int target, int level, int ifmt, int w, int h, int border, int fmt, int type, const uint8_t *d) {
    (void)target; (void)ifmt; (void)border; if (level) return;
    Tex *t = &tex[bound]; free(t->p); t->w = w; t->h = h; t->p = calloc((size_t)w * h, 4);
    if (!t->p) { puts("out of memory for texture"); t->w = t->h = 0; return; }
    if (!d) return;
    for (int i = 0; i < w * h; i++) {
        int r = 255, g = 255, b = 255, a = 255;
        if (type == 0x1401) {
            if (fmt == 0x1908) { r = d[i*4]; g = d[i*4+1]; b = d[i*4+2]; a = d[i*4+3]; }
            else if (fmt == 0x1907) { r = d[i*3]; g = d[i*3+1]; b = d[i*3+2]; }
            else if (fmt == 0x1906) a = d[i];
            else if (fmt == 0x190a) { r = g = b = d[i*2]; a = d[i*2+1]; }
            else r = g = b = d[i];
        } else {
            unsigned v = ((const uint16_t *)d)[i];
            if (type == 0x8033) { r = (v>>12)*17; g = (v>>8&15)*17; b = (v>>4&15)*17; a = (v&15)*17; }
            else if (type == 0x8034) { r = (v>>11)*255/31; g = (v>>6&31)*255/31; b = (v>>1&31)*255/31; a = v&1 ? 255 : 0; }
            else { r = (v>>11)*255/31; g = (v>>5&63)*255/63; b = (v&31)*255/31; }
        }
        t->p[i] = (uint32_t)a << 24 | r << 16 | g << 8 | b;
    }
}
static void Compressed(int t, int l, int fmt, int w, int h) { (void)t; (void)l; printf("compressed texture not supported: %#x %dx%d\n", fmt, w, h); }

typedef struct { float x, y, u, v, c[4]; } Vtx;
static float attr(const struct Arr *a, int i, int k) {
    const uint8_t *p = a->p + i * a->stride;
    switch (a->type) {
    case 0x1406: { float f; memcpy(&f, p + k*4, 4); return f; }
    case 0x1402: { int16_t s; memcpy(&s, p + k*2, 2); return s; }
    case 0x140c: { int32_t s; memcpy(&s, p + k*4, 4); return s / 65536.f; }
    default: return p[k];
    }
}
/* Zoom: show() enlarges the middle of the finished picture, the same every frame. The HUD would fall
 * outside it, so in a fight its pieces are drawn further in. They are the draws after the health bar or
 * the arrow buttons. */
int gl_zoom = 100;
static int past_scene, fight;   /* fight: frames to stay zoomed after the health bar was last drawn */
static int front_zoom = 100;    /* zoom of the frame in front[] */
static float move_x, move_y, size = 1;              /* a HUD piece is drawn at game * size + move */
/* HUD size on screen, percent; the fight itself is enlarged by gl_zoom. */
#define HUD 120
static float hud_size(int z) { return z > HUD ? (float)HUD / z : 1; }
/* A dark sheet over the whole picture (score screen) means: show everything, move nothing. */
static int dim, was_dim;
/* End of the map: the game's camera stops there, so the zoomed view slides to that side (camera.c).
 * pan = offset from the middle. */
static float pan;
/* The game's pause panel is centred on the whole picture, so the view goes back to the middle while it
 * is up. was_menu (the previous frame's) is used for a whole frame, so HUD and crop always agree. */
static int menu, was_menu;
/* The weapon cycle icon (fist in a ring of arrows) is kept visible at the top right. */
#define ICON 60                                     /* its size, percent of the other HUD pieces */
static int icon_seen;                               /* frames it stays touchable after being drawn there */
static float icon_x, icon_y, icon_s;                /* where its ring centre is drawn, and at what size */
/* Jump mode: recognised by the best score text. Its box, this frame (now_*) and last seen (best_*). */
static int jump_frames, jump_now;
static float now_r, now_t, now_b, best_r, best_t, best_b;
int gl_jump(void) { return fight && jump_frames > 0; }
static int after_bar;                               /* this frame's health bar has been drawn */
static int front_x;                                 /* left edge of the zoomed view in front[] */
static int crop_x(int z) { return (GW - GW * 100 / z) / 2; }
static int view_x(int z) {
    if (z <= 100) return 0;
    int c = crop_x(z), x = c + (was_menu ? 0 : (int)pan), max = GW - GW * 100 / z;
    return x < 0 ? 0 : x > max ? max : x;
}
static void follow(void) {                          /* once per frame, after drawing */
    int side = camera_end();
    if (!fight) { pan = 0; return; }
    if (dim || gl_zoom <= 100) return;
    float want = side * crop_x(gl_zoom);
    pan = pan < want ? fminf(pan + 6, want) : fmaxf(pan - 6, want);
}
static int crop_y(int z) { return (gh - gh * 100 / z) * 15 / 100; }     /* mostly cut the empty ground, keep the sky */
static Vtx vertex(const float *m, int i) {
    float x = attr(&va, i, 0), y = attr(&va, i, 1), z = va.size > 2 ? attr(&va, i, 2) : 0;
    float cx = m[0]*x+m[4]*y+m[8]*z+m[12], cy = m[1]*x+m[5]*y+m[9]*z+m[13], w = m[3]*x+m[7]*y+m[11]*z+m[15];
    if (!w) w = 1;
    Vtx o = {0};
    o.x = vp[0] + (cx/w + 1) * vp[2] / 2; o.y = GH - (vp[1] + (cy/w + 1) * vp[3] / 2);
    o.x = o.x * size + move_x; o.y = o.y * size + move_y;
    if (ta_on) { o.u = attr(&ta, i, 0); o.v = attr(&ta, i, 1); }
    for (int k = 0; k < 4; k++) o.c[k] = ca_on ? attr(&ca, i, k) / (ca.type == 0x1401 ? 255.f : 1) : col[k];
    return o;
}
static inline int factor(int f, int sa, int da) {   /* 0..256 */
    switch (f) { case 0: return 0; case 0x302: return sa + (sa >> 7); case 0x303: return 256 - sa - (sa >> 7);
    case 0x304: return da + (da >> 7); case 0x305: return 256 - da - (da >> 7); default: return 256; }
}
static void begin_frame(void) {                       /* settles size and zoom for one frame */
    if (started) return;
    started = 1;
    high = cfg_high;
    zoom_now = fight && gl_zoom > 100 && !was_dim ? gl_zoom : 100;
    rw = high ? RW_MAX : GW; rh = high ? RH_MAX : gh;
    ox = high ? view_x(zoom_now) : 0; oy = high ? crop_y(zoom_now) : 0;
    kx = high ? (float)rw / (GW * 100 / zoom_now) : 1; ky = high ? (float)rh / (gh * 100 / zoom_now) : 1;
}
static void place_vtx(Vtx *v) { v->x = (v->x - ox) * kx; v->y = (v->y - oy) * ky; }
static int edge(float v, int max) { int i = floorf(v + .5f); return i < 0 ? 0 : i > max ? max : i; }
static void clip(int *l, int *t, int *r, int *b) {  /* the scissor box, in drawn pixels */
    *l = 0; *t = 0; *r = rw; *b = rh;
    if (!sc_on) return;
    *l = edge((sc[0] - ox) * kx, rw); *r = edge((sc[0] + sc[2] - ox) * kx, rw);
    *t = edge((GH - sc[1] - sc[3] - oy) * ky, rh); *b = edge((GH - sc[1] - oy) * ky, rh);
}
static void raster(Vtx a, Vtx b, Vtx c) {
    float area = (b.x-a.x)*(c.y-a.y) - (b.y-a.y)*(c.x-a.x);
    if (area == 0) return;
    if (area < 0) { Vtx t = b; b = c; c = t; area = -area; }
    int x0 = floorf(fminf(a.x, fminf(b.x, c.x))), x1 = ceilf(fmaxf(a.x, fmaxf(b.x, c.x)));
    int y0 = floorf(fminf(a.y, fminf(b.y, c.y))), y1 = ceilf(fmaxf(a.y, fmaxf(b.y, c.y)));
    int cl, ct, cr, cb; clip(&cl, &ct, &cr, &cb);
    if (x0 < cl) x0 = cl;
    if (x1 > cr) x1 = cr;
    if (y0 < ct) y0 = ct;
    if (y1 > cb) y1 = cb;
    const Vtx *v[3] = {&a, &b, &c}; float ex[3], ey[3], e0[3]; int tl[3];
    for (int i = 0; i < 3; i++) {           /* edge i is opposite vertex i */
        const Vtx *p = v[(i+1)%3], *q = v[(i+2)%3];
        ex[i] = p->y - q->y; ey[i] = q->x - p->x;
        e0[i] = ex[i]*(x0+.5f - p->x) + ey[i]*(y0+.5f - p->y);
        tl[i] = ex[i] > 0 || (ex[i] == 0 && ey[i] > 0);
    }
    const Tex *t = tex_on && ta_on && tex[bound].p ? &tex[bound] : 0;
    for (int y = y0; y < y1; y++, e0[0] += ey[0], e0[1] += ey[1], e0[2] += ey[2]) {
        float e[3] = {e0[0], e0[1], e0[2]};
        for (int x = x0; x < x1; x++, e[0] += ex[0], e[1] += ex[1], e[2] += ex[2]) {
            if (e[0] < 0 || e[1] < 0 || e[2] < 0 || (e[0] == 0 && !tl[0]) || (e[1] == 0 && !tl[1]) || (e[2] == 0 && !tl[2])) continue;
            float l0 = e[0]/area, l1 = e[1]/area, l2 = e[2]/area;
            uint32_t s = 0xffffffffu;
            if (t) {
                int u = floorf((l0*a.u + l1*b.u + l2*c.u) * t->w), w = floorf((l0*a.v + l1*b.v + l2*c.v) * t->h);
                if (t->repeat) { u %= t->w; w %= t->h; if (u < 0) u += t->w; if (w < 0) w += t->h; }
                else { u = u < 0 ? 0 : u >= t->w ? t->w-1 : u; w = w < 0 ? 0 : w >= t->h ? t->h-1 : w; }
                s = t->p[w * t->w + u];
            }
            int sa = (s >> 24) * a.c[3], sr = (s >> 16 & 255) * a.c[0], sg = (s >> 8 & 255) * a.c[1], sb = (s & 255) * a.c[2];
            uint32_t *d = &screen[y*rw + x];
            if (blend_on) {
                if (sa == 0 && bs != 1) continue;
                int da = *d >> 24, fs = factor(bs, sa, da), fd = factor(bd, sa, da);
                sr = (sr*fs + (int)(*d >> 16 & 255)*fd) >> 8; sg = (sg*fs + (int)(*d >> 8 & 255)*fd) >> 8; sb = (sb*fs + (int)(*d & 255)*fd) >> 8;
                if (sr > 255) sr = 255;
                if (sg > 255) sg = 255;
                if (sb > 255) sb = 255;
            }
            *d = 0xff000000u | sr << 16 | sg << 8 | sb;
        }
    }
}
static void triangle(Vtx a, Vtx b, Vtx c) { place_vtx(&a); place_vtx(&b); place_vtx(&c); raster(a, b, c); }
/* Fast path: an upright rectangle with one colour (almost every sprite). Anything else goes to triangle(). */
int gl_fast = 1;
static int rect(const Vtx *v) {                  /* v[0..5]: the two triangles of a quad */
    float x0 = v[0].x, x1 = x0, y0 = v[0].y, y1 = y0;
    for (int i = 1; i < 6; i++) { x0 = fminf(x0, v[i].x); x1 = fmaxf(x1, v[i].x); y0 = fminf(y0, v[i].y); y1 = fmaxf(y1, v[i].y); }
    if (x1 - x0 < .01f || y1 - y0 < .01f) return 0;
    float u[2] = {0}, w[2] = {0}; int su = 0, sw = 0, seen[2] = {0};
    for (int i = 0; i < 6; i++) {
        int cx = fabsf(v[i].x - x1) < .01f, cy = fabsf(v[i].y - y1) < .01f;
        if ((!cx && fabsf(v[i].x - x0) >= .01f) || (!cy && fabsf(v[i].y - y0) >= .01f)) return 0;
        if (seen[i/3] & 1 << (cx + 2*cy)) return 0;
        seen[i/3] |= 1 << (cx + 2*cy);
        if (!(su & 1 << cx)) { u[cx] = v[i].u; su |= 1 << cx; } else if (fabsf(u[cx] - v[i].u) > 1e-5f) return 0;
        if (!(sw & 1 << cy)) { w[cy] = v[i].v; sw |= 1 << cy; } else if (fabsf(w[cy] - v[i].v) > 1e-5f) return 0;
        if (memcmp(v[i].c, v[0].c, sizeof v[0].c)) return 0;
    }
    int m0 = 15 ^ seen[0], m1 = 15 ^ seen[1];   /* the corners left out must be opposite */
    if (!((m0 == 1 && m1 == 8) || (m0 == 8 && m1 == 1) || (m0 == 2 && m1 == 4) || (m0 == 4 && m1 == 2))) return 0;

    int cl, ct, cr, cb; clip(&cl, &ct, &cr, &cb);
    int xa = ceilf(x0 - .5f), xb = ceilf(x1 - .5f), ya = ceilf(y0 - .5f), yb = ceilf(y1 - .5f);
    if (xa < cl) xa = cl;
    if (xb > cr) xb = cr;
    if (ya < ct) ya = ct;
    if (yb > cb) yb = cb;
    if (xa >= xb || ya >= yb) return 1;

    const Tex *t = tex_on && ta_on && tex[bound].p ? &tex[bound] : 0;
    static const uint32_t white = 0xffffffffu;
    int tw = t ? t->w : 1, th = t ? t->h : 1, repeat = t && t->repeat;
    const uint32_t *texels = t ? t->p : &white;
    static uint16_t col_of[RW_MAX];                  /* texture column for each screen column */
#define TEXEL(out, f, size) { int k = floorf(f); if (repeat) { k %= size; if (k < 0) k += size; } else k = k < 0 ? 0 : k >= size ? size-1 : k; out = k; }
    float du = (u[1] - u[0]) / (x1 - x0), dv = (w[1] - w[0]) / (y1 - y0);
    for (int x = xa; x < xb; x++) TEXEL(col_of[x], (u[0] + (x + .5f - x0) * du) * tw, tw)
    int m[4], plain = 1;                         /* colour, 0..256 */
    for (int k = 0; k < 4; k++) { float c = v[0].c[k]; m[k] = c <= 0 ? 0 : c >= 1 ? 256 : (int)(c * 256 + .5f); plain &= m[k] == 256; }
    int premult = blend_on && bs == 1 && bd == 0x303, alpha = blend_on && bs == 0x302 && bd == 0x303;

    for (int y = ya; y < yb; y++) {
        int row; TEXEL(row, (w[0] + (y + .5f - y0) * dv) * th, th)
        const uint32_t *src = texels + row * tw; uint32_t *d = &screen[y*rw];
        for (int x = xa; x < xb; x++) {
            uint32_t s = src[col_of[x]];
            if (!plain) s = (((s >> 24) * m[3]) >> 8) << 24 | (((s >> 16 & 255) * m[0]) >> 8) << 16
                          | (((s >> 8 & 255) * m[1]) >> 8) << 8 | (((s & 255) * m[2]) >> 8);
            unsigned sa = s >> 24;
            if (!blend_on) { d[x] = s | 0xff000000u; continue; }
            if (premult) {
                if (sa == 255) { d[x] = s; continue; }
                if (!s) continue;
                unsigned fd = 256 - sa - (sa >> 7), o = d[x];
                uint32_t rb = (s & 0xff00ff) + ((((o & 0xff00ff) * fd) >> 8) & 0xff00ff);
                uint32_t g = (s & 0x00ff00) + ((((o & 0x00ff00) * fd) >> 8) & 0x00ff00);
                if (rb & 0x01000000) rb |= 0x00ff0000;
                if (rb & 0x00000100) rb |= 0x000000ff;
                if (g & 0x00010000) g |= 0x0000ff00;
                d[x] = 0xff000000u | (rb & 0xff00ff) | (g & 0x00ff00);
            } else if (alpha) {
                if (!sa) continue;
                if (sa == 255) { d[x] = s; continue; }
                unsigned fs = sa + (sa >> 7), fd = 256 - fs, o = d[x];
                d[x] = 0xff000000u | ((((s & 0xff00ff) * fs + (o & 0xff00ff) * fd) >> 8) & 0xff00ff)
                                   | ((((s & 0x00ff00) * fs + (o & 0x00ff00) * fd) >> 8) & 0x00ff00);
            } else {                             /* any other blend mode */
                if (!sa && bs != 1) continue;
                uint32_t o = d[x]; int fs = factor(bs, sa, o >> 24), fd = factor(bd, sa, o >> 24), c[3];
                for (int k = 0; k < 3; k++) { c[k] = ((s >> (16 - 8*k) & 255) * fs + (o >> (16 - 8*k) & 255) * fd) >> 8; if (c[k] > 255) c[k] = 255; }
                d[x] = 0xff000000u | c[0] << 16 | c[1] << 8 | c[2];
            }
        }
    }
    return 1;
}
static void quad(Vtx a, Vtx b, Vtx c, Vtx d, Vtx e, Vtx f) {
    Vtx v[6] = {a, b, c, d, e, f};
    for (int i = 0; i < 6; i++) place_vtx(&v[i]);
    if (gl_fast && rect(v)) return;
    raster(v[0], v[1], v[2]); raster(v[3], v[4], v[5]);
}
static void segment(Vtx a, Vtx b) {          /* a line is a thin quad */
    float dx = b.x - a.x, dy = b.y - a.y, l = sqrtf(dx*dx + dy*dy), h = fmaxf(line_w, 1) / 2;
    if (l < .001f) return;
    float nx = -dy / l * h, ny = dx / l * h;
    Vtx p = a, q = a, r = b, t = b;
    p.x += nx; p.y += ny; q.x -= nx; q.y -= ny; r.x += nx; r.y += ny; t.x -= nx; t.y -= ny;
    triangle(p, q, r); triangle(q, t, r);
}
static void point(Vtx c) {
    float h = fmaxf(point_sz, 1) / 2;
    if (point_round && !point_sprite) {      /* disc */
        Vtx a = c, b = c; a.x += h;
        for (int i = 1; i <= 16; i++, a = b) { float g = i * .3926991f; b.x = c.x + h * cosf(g); b.y = c.y + h * sinf(g); triangle(c, a, b); }
        return;
    }
    Vtx v[4] = {c, c, c, c};
    for (int i = 0; i < 4; i++) {
        v[i].x += i & 1 ? h : -h; v[i].y += i & 2 ? h : -h;
        if (point_sprite) { v[i].u = i & 1; v[i].v = i >> 1; }
    }
    triangle(v[0], v[1], v[2]); triangle(v[1], v[2], v[3]);
}
/* The game's on-screen controls, recognised by texture size, quad size and place (measured from a
 * draw trace of a fight). cy is counted from the bottom edge, where the game anchors them.
 * A held button can draw something else (another texture, or a plain colour square, tw = th = 0),
 * so anything of about that size sitting exactly on a control's centre is skipped too. */
int gl_hide = 1;
static void log_near(float cx, float cy, float w, float h, int tw, int th, int hidden) {
    static uint32_t seen[60]; static int n;          /* each different quad once */
    uint32_t key = 2166136261u;
    int v[] = {(int)cx, (int)cy, (int)w, (int)h, tw, th, hidden};
    for (int i = 0; i < 7; i++) key = (key ^ (uint32_t)v[i]) * 16777619u;
    for (int i = 0; i < n; i++) if (seen[i] == key) return;
    if (n == 60) return;
    seen[n++] = key;
    printf("near control: centre %d %d size %d %d tex %dx%d %s\n", v[0], v[1], v[2], v[3], tw, th, hidden ? "hidden" : "DRAWN");
}
int gl_is_control(float x0, float x1, float y0, float y1, int tw, int th) {
    static const struct { float cx, cy, w, h; int tw, th; } c[] = {
        {46, 48, 72, 63, 128, 64}, {134, 48, 72, 63, 128, 64},          /* left, right */
        {447, 110, 62, 70, 64, 64},                                    /* red: jump */
        {283.5f, 43.5f, 77, 85, 128, 128}, {286, 47, 52, 52, 64, 64},  /* punch: ring and fist */
        {355.5f, 42, 61, 68, 64, 64}, {421, 44, 62, 70, 64, 64},       /* blue, green */
        {208.5f, 47, 17, 18, 32, 16},                                  /* pause */
        {58, 139.5f, 56, 81, 64, 128}, {58, 49.5f, 56, 81, 64, 128},   /* hanging on an edge: up, down */
        /* the two arrows above: their width limit is tight, because ground tiles (64 wide) use the same texture size */
    };
    float cx = (x0 + x1) / 2, cy = gh - (y0 + y1) / 2, w = x1 - x0, h = y1 - y0;
    int near = 0;
    for (unsigned i = 0; i < sizeof c / sizeof *c; i++) {
        float dx = fabsf(cx - c[i].cx), dy = fabsf(cy - c[i].cy);
        if (dx >= 24 || dy >= 24) continue;
        near = 1;
        int same = tw == c[i].tw && th == c[i].th && dx < 12 && dy < 12;
        int on_top = dx < 4 && dy < 4;
        float wide = i >= 8 ? 1.1f : 1.6f;   /* 8, 9: the arrows */
        if ((same || on_top) && w > c[i].w * .7f && w < c[i].w * wide && h > c[i].h * .7f && h < c[i].h * 1.6f) {
            log_near(cx, cy, w, h, tw, th, 1);
            return i + 1;
        }
    }
    if (near) log_near(cx, cy, w, h, tw, th, 0);
    return 0;
}
static void draw(int prim, int count, int first, const uint16_t *idx) {
    static unsigned seen;                    /* log each kind of drawing once */
    unsigned kind = 1u << ((prim & 7) + (tex_on && ta_on ? 8 : 0));
    if (!(seen & kind)) { seen |= kind; printf("GL draw: primitive %d, textured %d, count %d\n", prim, tex_on && ta_on, count); }
    if (!va_on || count < 1) return;
    begin_frame();
    float m[16], saved[16]; memcpy(saved, pr[prn], 64); int om = mode;
    mode = 0x1701; mul(mv[mvn]); memcpy(m, pr[prn], 64); memcpy(pr[prn], saved, 64); mode = om;
    gl_draws++;
    move_x = move_y = 0; size = 1;
#define V(i) vertex(m, idx ? idx[i] : first + (i))
    if (gl_trace > 0) {
        gl_trace--;
        Vtx a = V(0); float x0 = a.x, x1 = a.x, y0 = a.y, y1 = a.y;
        for (int i = 1; i < count && i < 96; i++) { Vtx v = V(i); x0 = fminf(x0, v.x); x1 = fmaxf(x1, v.x); y0 = fminf(y0, v.y); y1 = fmaxf(y1, v.y); }
        printf("DRAW p%d n%d x %.0f..%.0f y %.0f..%.0f tex %dx%d rgba %.2f %.2f %.2f %.2f blend %d %#x %#x sc %d\n", prim, count, x0, x1, y0, y1,
               tex_on && ta_on ? tex[bound].w : 0, tex_on && ta_on ? tex[bound].h : 0, a.c[0], a.c[1], a.c[2], a.c[3], blend_on, bs, bd, sc_on);
    }
    if (count == 4) {
        Vtx a = V(0); float x0 = a.x, x1 = a.x, y0 = a.y, y1 = a.y;
        for (int i = 1; i < 4; i++) { Vtx v = V(i); x0 = fminf(x0, v.x); x1 = fmaxf(x1, v.x); y0 = fminf(y0, v.y); y1 = fmaxf(y1, v.y); }
        int textured = tex_on && ta_on;
        int tw = textured ? tex[bound].w : 0, th = textured ? tex[bound].h : 0;
        float mx = (x0 + x1) / 2, my = (y0 + y1) / 2;            /* my: from the top */
        int bar = !textured && fabsf(x0 - 40) < 2 && fabsf(x1 - 153) < 2 && fabsf(y0 - 9) < 2;
        int arrow = tw == 128 && th == 64 && (fabsf(mx - 46) < 8 || fabsf(mx - 134) < 8) && fabsf(gh - my - 48) < 8;
        if (bar) { fight = 12; after_bar = 1; }
        /* the pause panel: a large see-through white sheet in the middle */
        if (!textured && fabsf(mx - GW / 2) < 3 && x1 - x0 > 100 && x1 - x0 < 400 && y1 - y0 > 100) {
            Vtx v = V(0);
            if (v.c[0] > .9f && v.c[1] > .9f && v.c[2] > .9f && v.c[3] > .5f && v.c[3] < .95f) menu = 1;
        }
        if (!textured && x0 <= 1 && x1 >= GW - 1 && y0 <= 1 && y1 >= gh - 1) {
            Vtx v = V(0);
            if (v.c[0] < .1f && v.c[1] < .1f && v.c[2] < .1f && v.c[3] >= .4f) dim = 1;
        }
        /* hanging on an edge: up and down arrows replace left and right */
        int hang = tw == 64 && th == 128 && x1 - x0 > 45 && x1 - x0 < 61 && fabsf(mx - 58) < 14 && (fabsf(gh - my - 139.5f) < 15 || fabsf(gh - my - 49.5f) < 15);
        if (bar || arrow || hang) past_scene = 1;
        if (gl_hide) {
            if (hang) return;
            int ctl = gl_is_control(x0, x1, y0, y1, tw, th);
            if (ctl) {          /* 4 = ring, 5 = fist: moved to the top right instead of hidden */
                if (!(textured && (ctl == 4 || ctl == 5) && fight && !dim && !(high && was_dim))) return;
                int z = gl_zoom > 100 ? gl_zoom : 100;
                float hs = hud_size(z), top = crop_y(z) + 4;
                if (jump_frames) top += (best_b - best_t) * hs + 4;     /* below the best score */
                size = icon_s = hs * ICON / 100;
                icon_x = view_x(z) + GW * 100 / z - 6 - 38.5f * size; icon_y = top + 42.5f * size;
                move_x = icon_x - 283.5f * size; move_y = icon_y - (gh - 43.5f) * size;
                icon_seen = 12;
            }
        }
        /* the shield and its "100%" text: never shown while playing */
        if (fight && fabsf(mx - 118.5f) < 24 && fabsf(gh - my - 106.5f) < 8 &&
            ((tw == 64 && th == 64 && x1 - x0 > 24 && x1 - x0 < 40) || (tw == 256 && th == 512 && x1 - x0 < 16))) return;
        /* jump mode: the best score goes into the top right corner */
        if (after_bar && fight && !dim && !(high && was_dim) && tw == 512 && th == 512 && x1 - x0 < 40 && mx > 330 && my < 100) {
            if (!jump_now) { now_r = x1; now_t = y0; now_b = y1; jump_now = 1; }
            else { now_r = fmaxf(now_r, x1); now_t = fminf(now_t, y0); now_b = fmaxf(now_b, y1); }
            int z = gl_zoom > 100 ? gl_zoom : 100;
            float hs = hud_size(z);
            if (jump_frames) {                       /* placed from last frame's measurement */
                size = hs; move_x = view_x(z) + GW * 100 / z - 6 - best_r * hs; move_y = crop_y(z) + 4 - best_t * hs;
            }
        }
        if (gl_zoom > 100 && fight && past_scene && !dim && !(high && was_dim) && x1 - x0 < 130) {
            int cx = view_x(gl_zoom), cy = crop_y(gl_zoom);
            float s = hud_size(gl_zoom);
            if (mx < 170 && my < 125) { size = s; move_x = cx; move_y = cy; }      /* health, STORE, coins */
        }
    }
    /* a point sprite has no texcoord array, but is still textured */
    if (prim == 0) { int old = ta_on; if (point_sprite) ta_on = 0; for (int i = 0; i < count; i++) { Vtx p = V(i); if (point_sprite) ta_on = 1; point(p); if (point_sprite) ta_on = 0; } ta_on = old; }
    else if (prim == 1) for (int i = 0; i + 1 < count; i += 2) segment(V(i), V(i+1));
    else if (prim == 2 || prim == 3) { for (int i = 0; i + 1 < count; i++) segment(V(i), V(i+1)); if (prim == 2 && count > 2) segment(V(count-1), V(0)); }
    else if (prim == 4) {
        int i = 0;
        for (; i + 5 < count; i += 6) quad(V(i), V(i+1), V(i+2), V(i+3), V(i+4), V(i+5));
        for (; i + 2 < count; i += 3) triangle(V(i), V(i+1), V(i+2));
    } else if (prim == 5 && count == 4) quad(V(0), V(1), V(2), V(1), V(2), V(3));
    else if (prim == 6 && count == 4) quad(V(0), V(1), V(2), V(0), V(2), V(3));
    else if (prim == 5) for (int i = 0; i + 2 < count; i++) triangle(V(i), V(i+1), V(i+2));
    else if (prim == 6) for (int i = 1; i + 1 < count; i++) triangle(V(0), V(i), V(i+1));
}
static void DrawArrays(int p, int first, int n) { draw(p, n, first, 0); }
static void DrawElements(int p, int n, int type, const void *i) {
    if (type == 0x1403) { draw(p, n, 0, i); return; }
    static uint16_t wide[4096];
    if (type == 0x1401 && n <= 4096) { for (int k = 0; k < n; k++) wide[k] = ((const uint8_t *)i)[k]; draw(p, n, 0, wide); return; }
    printf("GL: unsupported index type %#x, count %d\n", type, n);
}

/* show the frame: scale to the panel width and rotate 180 */
void gl_init(int height) { gh = vp[3] = sc[3] = height; }
/* Showing a frame runs on its own thread (second core). The picture is written to the page of the
 * framebuffer that is not on screen, then FBIOPAN_DISPLAY flips to it at the screen refresh: no tearing. */
static int fbfd = -1, W, H, bpp, line, xoff, pages, page;
static uint8_t *fb;
static struct fb_var_screeninfo original, var;
static uint32_t front[RW_MAX * RH_MAX];              /* the finished frame being shown */
static int fw = GW, fh = 320, front_high;
static pthread_t flipper;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t changed = PTHREAD_COND_INITIALIZER;
static int ready, quitting, threaded;

/* Picture filter, run on the present thread. "sharp": 0 = plain (nearest pixel), 1 = even pixels with
 * crisp edges, 2 = the same plus stronger outlines and detail. The art itself is small (480x320), so
 * this cleans up the enlargement; it cannot add detail. */
int cfg_sharp = 2;
/* mix two pixels, f = 0..32 parts of b */
static inline uint32_t mix(uint32_t a, uint32_t b, unsigned f) {
    uint32_t rb = (((a & 0xff00ff) * (32 - f) + (b & 0xff00ff) * f) >> 5) & 0xff00ff;
    uint32_t g = (((a & 0x00ff00) * (32 - f) + (b & 0x00ff00) * f) >> 5) & 0x00ff00;
    return 0xff000000u | rb | g;
}
/* source pixel and blend weight for output pixel o of n, showing "size" source pixels from "start".
 * Only the pixel where two source pixels meet is blended, the rest are copied exactly. */
static void span(int o, int n, int start, int size, int *a, int *b, unsigned *f) {
    float s = (o + .5f) * size / n - .5f;
    int i = floorf(s);
    float t = (s - i - .5f) * n / size + .5f;
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    *f = (unsigned)(t * 32 + .5f);
    *a = start + (i < 0 ? 0 : i);
    *b = start + (i + 1 >= size ? size - 1 : i + 1);
}
/* unsharp mask with the four neighbours, on the visible part only */
static void sharpen(uint32_t *out, int x0, int y0, int cw, int ch) {
    for (int y = y0; y < y0 + ch; y++) {
        const uint32_t *s = front + y * fw, *up = y > 0 ? s - fw : s, *dn = y < fh - 1 ? s + fw : s;
        uint32_t *d = out + y * fw;
        for (int x = x0; x < x0 + cw; x++) {
            uint32_t c = s[x], l = s[x > 0 ? x - 1 : x], r = s[x < fw - 1 ? x + 1 : x], u = up[x], v = dn[x];
            if (c == l && c == r && c == u && c == v) { d[x] = c; continue; }   /* flat: most of the picture */
            uint32_t o = 0xff000000u;
            for (int k = 0; k < 24; k += 8) {
                int p = c >> k & 255;
                int e = 4 * p - (int)(l >> k & 255) - (int)(r >> k & 255) - (int)(u >> k & 255) - (int)(v >> k & 255);
                p += e / 8;
                o |= (uint32_t)(p < 0 ? 0 : p > 255 ? 255 : p) << k;
            }
            d[x] = o;
        }
    }
}
static void scale_row(uint32_t *out, const uint32_t *src, const int *a, const int *b, const unsigned *f, int n) {
    for (int x = 0; x < n; x++) out[x] = !f[x] ? src[a[x]] : f[x] == 32 ? src[b[x]] : mix(src[a[x]], src[b[x]], f[x]);
}
/* fills one output row (already mirrored for the 180 degree turn) */
static void filtered_row(uint32_t *out, const uint32_t *img, int y, int h, int y0, int ch, const int *xa, const int *xb, const unsigned *xf, int n) {
    static uint32_t top[1024], bottom[1024];
    int a, b; unsigned f;
    span(y, h, y0, ch, &a, &b, &f);
    if (f == 0 || f == 32 || a == b) { scale_row(out, img + (f == 32 ? b : a) * fw, xa, xb, xf, n); return; }
    scale_row(top, img + a * fw, xa, xb, xf, n);
    scale_row(bottom, img + b * fw, xa, xb, xf, n);
    for (int x = 0; x < n; x++) out[x] = mix(top[x], bottom[x], f);
}

static void show(void) {
    static uint32_t line32[1024]; static uint16_t line16[1024], xmap[1024];
    static int mapped;
    static int xa[1024], xb[1024]; static unsigned xf[1024];
    static uint32_t sharpened[RW_MAX * RH_MAX];
    int z = front_high ? 100 : front_zoom;        /* a high frame is already zoomed */
    int cw = fw * 100 / z, ch = fh * 100 / z, x0 = front_high ? 0 : front_x, y0 = front_high ? 0 : crop_y(z);
    int h = cfg_fill ? H : W * GH / GW, top = (H - h) / 2;   /* fill: stretch 3:2 to the whole 4:3 screen */
    int next = pages > 1 ? !page : 0;
    uint8_t *base = fb + (size_t)(pages > 1 ? next * H : (int)original.yoffset) * line;
    int key = z + 1000 * front_high + 2000 * x0;
    if (mapped != key) {
        mapped = key;
        for (int x = 0; x < W; x++) { xmap[x] = x0 + (W - 1 - x) * cw / W; span(W - 1 - x, W, x0, cw, &xa[x], &xb[x], &xf[x]); }
    }
    int sharp = cfg_sharp;
    const uint32_t *img = front;
    if (sharp > 1) { sharpen(sharpened, x0, y0, cw, ch); img = sharpened; }
    for (int y = 0, last = -1; y < h && y + top < H; y++) {
        int sy = y0 + y * ch / h;
        if (sharp) {
            filtered_row(line32, img, y, h, y0, ch, xa, xb, xf, W);
            if (bpp == 2) for (int x = 0; x < W; x++) { uint32_t c = line32[x]; line16[x] = (c >> 8 & 0xf800) | (c >> 5 & 0x7e0) | (c >> 3 & 0x1f); }
        } else if (sy != last) {
            const uint32_t *src = front + sy * fw; last = sy;
            if (bpp == 4) for (int x = 0; x < W; x++) line32[x] = src[xmap[x]];
            else for (int x = 0; x < W; x++) { uint32_t c = src[xmap[x]]; line16[x] = (c >> 8 & 0xf800) | (c >> 5 & 0x7e0) | (c >> 3 & 0x1f); }
        }
        memcpy(base + (H - 1 - top - y) * line + xoff * bpp, bpp == 4 ? (void *)line32 : (void *)line16, (size_t)W * bpp);
    }
    if (pages > 1) {
        var.yoffset = next * H;
        if (ioctl(fbfd, FBIOPAN_DISPLAY, &var)) { perror("page flip failed, drawing directly"); pages = 1; original.yoffset = page * H; }
        else page = next;
    }
}
static void *flip(void *arg) {
    (void)arg;
    pthread_mutex_lock(&lock);
    for (;;) {
        while (!ready && !quitting) pthread_cond_wait(&changed, &lock);
        if (!ready) break;
        pthread_mutex_unlock(&lock);
        show();
        pthread_mutex_lock(&lock);
        ready = 0; pthread_cond_broadcast(&changed);
    }
    pthread_mutex_unlock(&lock);
    return 0;
}
static void open_screen(void) {
    struct fb_fix_screeninfo x;
    fbfd = open("/dev/fb0", O_RDWR);
    if (fbfd < 0 || ioctl(fbfd, FBIOGET_VSCREENINFO, &original) || ioctl(fbfd, FBIOGET_FSCREENINFO, &x)) { puts("no framebuffer"); return; }
    var = original;
    if (var.yres_virtual < var.yres * 2) {           /* ask for room for a second page */
        var.yres_virtual = var.yres * 2; var.yoffset = 0;
        if (ioctl(fbfd, FBIOPUT_VSCREENINFO, &var)) perror("no second page");
        if (ioctl(fbfd, FBIOGET_VSCREENINFO, &var) || ioctl(fbfd, FBIOGET_FSCREENINFO, &x)) return;
    }
    W = var.xres; H = var.yres; bpp = var.bits_per_pixel / 8; line = x.line_length; xoff = var.xoffset;
    if (W > 1024 || (bpp != 4 && bpp != 2)) return;
    void *m = mmap(0, x.smem_len, PROT_READ|PROT_WRITE, MAP_SHARED, fbfd, 0);
    if (m == MAP_FAILED) return;
    fb = m;
    pages = var.yres_virtual >= var.yres * 2 && x.smem_len >= (size_t)line * H * 2 ? 2 : 1;
    if (pages > 1) { memset(fb, 0, (size_t)line * H * 2); page = original.yoffset >= (unsigned)H; }
    else memset(fb + (size_t)original.yoffset * line, 0, (size_t)line * H);
    printf("fb %dx%d %dbpp, virtual height %u, %s\n", W, H, bpp * 8, var.yres_virtual, pages > 1 ? "page flipping" : "single page (may tear)");
    threaded = !pthread_create(&flipper, 0, flip, 0);
}
/* the pointer stays inside what is visible, and touches the game where a moved HUD piece really is */
void gl_clamp(float *x, float *y) {
    float x0 = front_x, y0 = crop_y(front_zoom), x1 = x0 + GW * 100 / front_zoom - 1, y1 = y0 + gh * 100 / front_zoom - 1;
    *x = *x < x0 ? x0 : *x > x1 ? x1 : *x; *y = *y < y0 ? y0 : *y > y1 ? y1 : *y;
}
void gl_unmove(float *x, float *y) {
    float cx = front_x, cy = crop_y(front_zoom);
    float s = hud_size(front_zoom);
    if (icon_seen && fabsf(*x - icon_x) < 38.5f * icon_s && fabsf(*y - icon_y) < 42.5f * icon_s) {   /* weapon icon */
        *x = 283.5f + (*x - icon_x) / icon_s; *y = gh - 43.5f + (*y - icon_y) / icon_s; return;
    }
    if (front_zoom == 100) return;
    if (*x - cx < 170 * s && *y - cy < 125 * s) { *x = (*x - cx) / s; *y = (*y - cy) / s; }
}
void gl_present(void) {
    static int tried;
    if (!tried) { tried = 1; open_screen(); }
    begin_frame();
    started = 0;
    int shown = high ? zoom_now : fight && !dim ? gl_zoom : 100;
    int shown_x = view_x(shown);                     /* the pan this frame was drawn with */
    follow();
    if (fight) fight--;
    if (icon_seen) icon_seen--;
    if (jump_now) { best_r = now_r; best_t = now_t; best_b = now_b; jump_frames = 30; jump_now = 0; }
    else if (jump_frames) jump_frames--;
    past_scene = 0; after_bar = 0; was_dim = dim; dim = 0; was_menu = menu; menu = 0;
    if (!fb) { front_zoom = shown; front_x = shown_x; return; }
    if (!threaded) { memcpy(front, screen, (size_t)rw * rh * 4); front_zoom = shown; front_x = shown_x; fw = rw; fh = rh; front_high = high; show(); return; }
    pthread_mutex_lock(&lock);
    while (ready) pthread_cond_wait(&changed, &lock);    /* the last frame is still going out */
    memcpy(front, screen, (size_t)rw * rh * 4);
    front_zoom = shown; front_x = shown_x; fw = rw; fh = rh; front_high = high;
    ready = 1; pthread_cond_broadcast(&changed);
    pthread_mutex_unlock(&lock);
}
/* puts the framebuffer back the way it was, so the menu shows again afterwards */
void gl_restore_screen(void) {
    if (fb) ioctl(fbfd, FBIOPUT_VSCREENINFO, &original);
}
void gl_close(void) {
    if (threaded) {
        pthread_mutex_lock(&lock); quitting = 1; pthread_cond_broadcast(&changed); pthread_mutex_unlock(&lock);
        pthread_join(flipper, 0); threaded = 0;
    }
    gl_restore_screen();
}
void gl_snapshot(int restore) {
    static uint32_t copy[RW_MAX * RH_MAX];
    begin_frame();
    if (restore) memcpy(screen, copy, sizeof screen); else memcpy(copy, screen, sizeof copy);
}
void gl_fill(int x, int y, int w, int h, uint32_t c) {   /* for the settings menu; game coordinates */
    begin_frame();
    int x1 = edge((x + w - ox) * kx, rw), y1 = edge((y + h - oy) * ky, rh);
    for (int j = edge((y - oy) * ky, rh); j < y1; j++)
        for (int i = edge((x - ox) * kx, rw); i < x1; i++) screen[j * rw + i] = c;
}
void gl_text(int x, int y, const char *s, uint32_t c) {
    for (; *s; s++, x += 10) {
        if (*s < 32 || *s > 126) continue;
        for (int j = 0; j < 18; j++) for (int i = 0; i < 10; i++)
            if (font[*s - 32][j] >> i & 1) gl_fill(x + i, y + j, 1, 1, c);
    }
}
void gl_cursor(int cx, int cy) {   /* white cross with black edge */
    for (int y = -9; y <= 9; y++) for (int x = -9; x <= 9; x++) {
        int ax = abs(x), ay = abs(y);
        if (ax > 2 && ay > 2) continue;
        gl_fill(cx + x, cy + y, 1, 1, (ax <= 1 && ay <= 8) || (ay <= 1 && ax <= 8) ? 0xffffffffu : 0xff000000u);
    }
}
void gl_dump(const char *path) {   /* 24-bit top-down BMP */
    FILE *f = fopen(path, "wb"); if (!f) return;
    uint8_t h[54] = {'B', 'M'};
    uint32_t v[] = {54 + rw * rh * 3, 0, 54, 40, rw, (uint32_t)-rh, 1 | 24 << 16};
    memcpy(h + 2, v, sizeof v);
    fwrite(h, 1, sizeof h, f);
    for (int i = 0; i < rw * rh; i++) { fputc(screen[i], f); fputc(screen[i] >> 8, f); fputc(screen[i] >> 16, f); }
    fclose(f);
}

static const char *str(unsigned n) { return n == 0x1f03 ? "" : n == 0x1f02 ? "OpenGL ES-CM 1.1" : "software"; }
static void geti(unsigned n, int *v) { *v = n == 0x0d33 ? 2048 : 0; }
static void getf(unsigned n, float *v) { if (n == 0x0ba6) memcpy(v, mv[mvn], 64); else if (n == 0x0ba7) memcpy(v, pr[prn], 64); else *v = 0; }
#define S(n, f) {"gl" n, (void *)(f)},
uintptr_t lookup_gl(const char *name) {
    static const struct { const char *n; void *f; } tab[] = {
        S("LineWidth", LineWidth) S("PointSize", PointSize) S("MatrixMode", MatrixMode) S("LoadIdentity", LoadIdentity) S("PushMatrix", PushMatrix) S("PopMatrix", PopMatrix)
        S("Translatef", Translatef) S("Scalef", Scalef) S("Rotatef", Rotatef) S("Orthof", Orthof) S("Frustumf", Frustumf)
        S("MultMatrixf", MultMatrixf) S("Viewport", Viewport) S("Scissor", Scissor) S("Enable", Enable) S("Disable", Disable)
        S("EnableClientState", EnableClient) S("DisableClientState", DisableClient) S("VertexPointer", VertexPointer)
        S("TexCoordPointer", TexPointer) S("ColorPointer", ColorPointer) S("Color4f", Color4f) S("Color4ub", Color4ub)
        S("ClearColor", ClearColor) S("Clear", Clear) S("BlendFunc", BlendFunc) S("GenTextures", GenTextures)
        S("BindTexture", BindTexture) S("DeleteTextures", DeleteTextures) S("TexParameteri", TexParameteri)
        S("TexImage2D", TexImage2D) S("CompressedTexImage2D", Compressed) S("DrawArrays", DrawArrays)
        S("DrawElements", DrawElements) S("GetString", str) S("GetIntegerv", geti) S("GetFloatv", getf)
    };
    if (strncmp(name, "gl", 2)) return 0;
    if (!mv[0][0]) { ident(mv[0]); ident(pr[0]); }
    for (unsigned i = 0; i < sizeof tab / sizeof *tab; i++) if (!strcmp(tab[i].n, name)) return (uintptr_t)tab[i].f;
    return 0;   /* the loader makes a logging stub, so missing functions show in log.txt */
}
