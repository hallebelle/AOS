/* Small software GLES1: only what the game imports. Renders 480x320, presents rotated 180. */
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
#define GW 480
#define GH 320
unsigned long gl_draws;
static uint32_t screen[GW * GH];                 /* 0xAARRGGBB, row 0 = top */
typedef struct { uint32_t *p; int w, h, repeat; } Tex;
static Tex tex[4096]; static unsigned bound, next_tex = 1;
static float mv[32][16], pr[8][16]; static int mvn, prn, mode = 0x1700;
static int vp[4] = {0, 0, GW, GH}, sc[4] = {0, 0, GW, GH};
static int blend_on, sc_on, tex_on, va_on, ta_on, ca_on, bs = 1, bd = 0;
static float col[4] = {1, 1, 1, 1}, clr[4];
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
static void cap(int c, int v) { if (c == 0x0be2) blend_on = v; else if (c == 0x0c11) sc_on = v; else if (c == 0x0de1) tex_on = v; }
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
static void Clear(int mask) {
    if (!(mask & 0x4000)) return;
    uint32_t c = 0xff000000u | (int)(clr[0]*255) << 16 | (int)(clr[1]*255) << 8 | (int)(clr[2]*255);
    for (int i = 0; i < GW * GH; i++) screen[i] = c;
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
static Vtx vertex(const float *m, int i) {
    float x = attr(&va, i, 0), y = attr(&va, i, 1), z = va.size > 2 ? attr(&va, i, 2) : 0;
    float cx = m[0]*x+m[4]*y+m[8]*z+m[12], cy = m[1]*x+m[5]*y+m[9]*z+m[13], w = m[3]*x+m[7]*y+m[11]*z+m[15];
    if (!w) w = 1;
    Vtx o = {0};
    o.x = vp[0] + (cx/w + 1) * vp[2] / 2; o.y = GH - (vp[1] + (cy/w + 1) * vp[3] / 2);
    if (ta_on) { o.u = attr(&ta, i, 0); o.v = attr(&ta, i, 1); }
    for (int k = 0; k < 4; k++) o.c[k] = ca_on ? attr(&ca, i, k) / (ca.type == 0x1401 ? 255.f : 1) : col[k];
    return o;
}
static inline int factor(int f, int sa, int da) {   /* 0..256 */
    switch (f) { case 0: return 0; case 0x302: return sa + (sa >> 7); case 0x303: return 256 - sa - (sa >> 7);
    case 0x304: return da + (da >> 7); case 0x305: return 256 - da - (da >> 7); default: return 256; }
}
static void triangle(Vtx a, Vtx b, Vtx c) {
    float area = (b.x-a.x)*(c.y-a.y) - (b.y-a.y)*(c.x-a.x);
    if (area == 0) return;
    if (area < 0) { Vtx t = b; b = c; c = t; area = -area; }
    int x0 = floorf(fminf(a.x, fminf(b.x, c.x))), x1 = ceilf(fmaxf(a.x, fmaxf(b.x, c.x)));
    int y0 = floorf(fminf(a.y, fminf(b.y, c.y))), y1 = ceilf(fmaxf(a.y, fmaxf(b.y, c.y)));
    int cl = 0, ct = 0, cr = GW, cb = GH;
    if (sc_on) { cl = sc[0] > 0 ? sc[0] : 0; cr = sc[0]+sc[2] < GW ? sc[0]+sc[2] : GW; ct = GH-sc[1]-sc[3] > 0 ? GH-sc[1]-sc[3] : 0; cb = GH-sc[1] < GH ? GH-sc[1] : GH; }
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
            uint32_t *d = &screen[y*GW + x];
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
static void draw(int prim, int count, int first, const uint16_t *idx) {
    if (!va_on || count < 3) return;
    float m[16], saved[16]; memcpy(saved, pr[prn], 64); int om = mode;
    mode = 0x1701; mul(mv[mvn]); memcpy(m, pr[prn], 64); memcpy(pr[prn], saved, 64); mode = om;
    gl_draws++;
#define V(i) vertex(m, idx ? idx[i] : first + (i))
    if (prim == 4) for (int i = 0; i + 2 < count; i += 3) triangle(V(i), V(i+1), V(i+2));
    else if (prim == 5) for (int i = 0; i + 2 < count; i++) triangle(V(i), V(i+1), V(i+2));
    else if (prim == 6) for (int i = 1; i + 1 < count; i++) triangle(V(0), V(i), V(i+1));
}
static void DrawArrays(int p, int first, int n) { draw(p, n, first, 0); }
static void DrawElements(int p, int n, int type, const void *i) { if (type == 0x1403) draw(p, n, 0, i); }

/* show the frame: scale to the panel width and rotate 180 */
void gl_present(void) {
    static int W, H, bpp, line, yoff, xoff, tried; static uint8_t *fb;
    if (!tried) {
        tried = 1;
        int fd = open("/dev/fb0", O_RDWR); struct fb_var_screeninfo v; struct fb_fix_screeninfo x;
        if (fd < 0 || ioctl(fd, FBIOGET_VSCREENINFO, &v) || ioctl(fd, FBIOGET_FSCREENINFO, &x)) { puts("no framebuffer"); return; }
        void *m = mmap(0, x.smem_len, PROT_READ|PROT_WRITE, MAP_SHARED, fd, 0);
        if (m == MAP_FAILED) return;
        fb = m; W = v.xres; H = v.yres; bpp = v.bits_per_pixel / 8; line = x.line_length; yoff = v.yoffset; xoff = v.xoffset;
        printf("fb %dx%d %dbpp\n", W, H, bpp * 8); memset(fb + yoff * line, 0, (size_t)H * line);
    }
    if (!fb || (bpp != 4 && bpp != 2)) return;
    int h = W * GH / GW, top = (H - h) / 2;
    for (int y = 0; y < h && y + top < H; y++) {
        const uint32_t *src = screen + (y * GH / h) * GW;
        uint8_t *row = fb + (yoff + H - 1 - top - y) * line + xoff * bpp;
        for (int x = 0; x < W; x++) {
            uint32_t c = src[(W - 1 - x) * GW / W];
            if (bpp == 4) ((uint32_t *)row)[x] = c;
            else ((uint16_t *)row)[x] = (c >> 8 & 0xf800) | (c >> 5 & 0x7e0) | (c >> 3 & 0x1f);
        }
    }
}
void gl_cursor(int cx, int cy) {   /* white cross with black edge */
    for (int y = -9; y <= 9; y++) for (int x = -9; x <= 9; x++) {
        int ax = abs(x), ay = abs(y), px = cx + x, py = cy + y;
        if ((ax > 2 && ay > 2) || px < 0 || py < 0 || px >= GW || py >= GH) continue;
        screen[py * GW + px] = (ax <= 1 && ay <= 8) || (ay <= 1 && ax <= 8) ? 0xffffffffu : 0xff000000u;
    }
}
void gl_dump(const char *path) {   /* 24-bit top-down BMP */
    FILE *f = fopen(path, "wb"); if (!f) return;
    uint8_t h[54] = {'B', 'M'};
    uint32_t v[] = {54 + GW * GH * 3, 0, 54, 40, GW, (uint32_t)-GH, 1 | 24 << 16};
    memcpy(h + 2, v, sizeof v);
    fwrite(h, 1, sizeof h, f);
    for (int i = 0; i < GW * GH; i++) { fputc(screen[i], f); fputc(screen[i] >> 8, f); fputc(screen[i] >> 16, f); }
    fclose(f);
}

static int zero(void) { return 0; }
static const char *str(unsigned n) { return n == 0x1f03 ? "" : n == 0x1f02 ? "OpenGL ES-CM 1.1" : "software"; }
static void geti(unsigned n, int *v) { *v = n == 0x0d33 ? 2048 : 0; }
static void getf(unsigned n, float *v) { if (n == 0x0ba6) memcpy(v, mv[mvn], 64); else if (n == 0x0ba7) memcpy(v, pr[prn], 64); else *v = 0; }
#define S(n, f) {"gl" n, (void *)(f)},
uintptr_t lookup_gl(const char *name) {
    static const struct { const char *n; void *f; } tab[] = {
        S("MatrixMode", MatrixMode) S("LoadIdentity", LoadIdentity) S("PushMatrix", PushMatrix) S("PopMatrix", PopMatrix)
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
    return (uintptr_t)zero;
}
