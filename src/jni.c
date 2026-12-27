/* Minimal fake Java VM. Every Java call the game makes is logged so it can be implemented. */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "shims.h"
#include "audio.h"
#include "box.h"
static void *env_tab[233], *vm_tab[8];
static void **env_obj = env_tab, **vm_obj = vm_tab;
void *jni_env = &env_obj, *jni_vm = &vm_obj;
float game_fps;   /* what the game asked for with setFPS, 0 = not asked */
struct Box box;

static int zero(void) { return 0; }
static void *object(void) { static int o; return &o; }
static void *same(void *e, void *o) { (void)e; return o; }
static void *method(void *e, void *cls, const char *name, const char *sig) {
    (void)e; (void)cls; static char *ids[256]; static int n;
    char *s = malloc(strlen(name) + strlen(sig) + 2); sprintf(s, "%s %s", name, sig);
    for (int i = 0; i < n; i++) if (!strcmp(ids[i], s)) { free(s); return ids[i]; }
    if (n < 256) ids[n++] = s;
    return s;
}
/* object arrays: a length followed by the items */
typedef struct { int n; void *item[]; } Array;
static void *new_array(void *e, int n, void *cls, void *init) { (void)e; (void)cls;
    Array *a = calloc(1, sizeof *a + (n > 0 ? n : 0) * sizeof(void *)); a->n = n; for (int i = 0; i < n; i++) a->item[i] = init; return a; }
static void set_item(void *e, Array *a, int i, void *v) { (void)e; if (a && i >= 0 && i < a->n) a->item[i] = v; }
static void *get_item(void *e, Array *a, int i) { (void)e; return a && i >= 0 && i < a->n ? a->item[i] : 0; }
static int array_len(void *e, Array *a) { (void)e; return a ? a->n : 0; }
/* int and float arrays use the same layout: 4-byte items after the length */
static void *elements(void *e, Array *a, unsigned char *copy) { (void)e; if (copy) *copy = 0; return a->item; }
static void region(void *e, Array *a, int start, int len, void *out) { (void)e; memcpy(out, (char *)a->item + start * 4, len * 4); }
/* Java methods. The arguments are unpacked by the signature, from a va_list or a jvalue array. */
typedef union { int i; float f; double d; long long j; void *l; } Value;
typedef struct { int n, ni, nf, ns; int i[8]; float f[8]; const char *s[4]; void *l[8]; int nl; } Args;
static void add(Args *a, char type, const Value *v, va_list *va) {
    if (type == 'F') { float x = va ? (float)va_arg(*va, double) : v->f; if (a->nf < 8) a->f[a->nf++] = x; }
    else if (type == 'D') { float x = va ? (float)va_arg(*va, double) : (float)v->d; if (a->nf < 8) a->f[a->nf++] = x; }
    else if (type == 'J') { if (va) (void)va_arg(*va, long long); }
    else if (type == 'L' || type == '[') { void *p = va ? va_arg(*va, void *) : v->l; if (a->nl < 8) a->l[a->nl++] = p; }
    else { int x = va ? va_arg(*va, int) : v->i; if (a->ni < 8) a->i[a->ni++] = x; }
}
static long long java(const char *id, va_list *va, const Value *values) {
    static const char *seen[128]; static int nseen;
    int i = 0;
    while (i < nseen && seen[i] != id) i++;
    if (i == nseen) { if (nseen < 128) seen[nseen++] = id; printf("JAVA CALL: %s\n", id); }

    Args a = {0};
    const char *p = strchr(id, '(');
    for (p = p ? p + 1 : ""; *p && *p != ')'; p++) {
        char type = *p;
        int string = !strncmp(p, "Ljava/lang/String;", 18);
        if (type == '[') { while (*p == '[') p++; }
        if (*p == 'L') { const char *end = strchr(p, ';'); if (!end) break; p = end; }
        add(&a, type, values ? &values[a.n] : 0, va); a.n++;
        if (string && a.ns < 4) a.s[a.ns++] = a.l[a.nl - 1];
    }
    int len = strcspn(id, " ");
#define IS(x) (len == (int)strlen(x) && !strncmp(id, x, len))
    if (IS("setFPS") && a.nf) {
        float r = a.f[0];
        game_fps = r > 0 && r < 1 ? 1 / r : r;               /* accept a rate or a frame interval */
        printf("setFPS %g\n", r);
    } else if (IS("preloadEffect") && a.ns) return audio_preload(a.s[0]);
    else if (IS("playEffect") && a.ni && a.nf) {
        /* (IFFIF): sound, pitch, pan, loop, gain. Pitch and pan arrive halved: 0.5 = normal and centre. */
        float pitch = a.f[0] * 2, pan = a.nf > 1 ? a.f[1] * 2 - 1 : 0, gain = a.nf > 2 ? a.f[2] : 1;
        int loop = a.ni > 1 ? a.i[1] : 0;
        static int logged;
        if (logged < 20) { logged++; printf("playEffect %d pitch %g pan %g loop %d gain %g\n", a.i[0], pitch, pan, loop, gain); }
        return audio_play(a.i[0], pitch, pan, loop != 0, gain);
    } else if (IS("stopEffect") && a.ni) audio_stop(a.i[0]);
    else if (IS("stopAllEffects")) audio_stop(0);
    else if (IS("playBackgroundMusic") && a.ns) audio_music(a.s[0], a.ni ? a.i[0] != 0 : 1);
    else if (IS("stopBackgroundMusic")) audio_music(0, 0);
    else if (IS("pauseBackgroundMusic")) audio_music_pause(1);
    else if (IS("resumeBackgroundMusic")) audio_music_pause(0);
    else if (IS("showMessageBox") && a.ni && a.ns) {
        Array *b = a.nl > 2 ? a.l[2] : 0;
        box.open = 1; box.tag = a.i[0]; box.buttons = 0;
        snprintf(box.title, sizeof box.title, "%s", a.s[0] ? a.s[0] : "");
        snprintf(box.text, sizeof box.text, "%s", a.ns > 1 && a.s[1] ? a.s[1] : "");
        for (int k = 0; b && k < b->n && k < 4; k++, box.buttons++)
            snprintf(box.button[k], sizeof box.button[k], "%s", b->item[k] ? (char *)b->item[k] : "");
        printf("MESSAGE BOX tag %d title '%s' text '%s', %d buttons\n", box.tag, box.title, box.text, box.buttons);
    }
    return 0;
}
static long long call_var(void *e, void *o, const char *id, ...) {
    (void)e; (void)o; va_list v; va_start(v, id); long long r = java(id, &v, 0); va_end(v); return r;
}
static long long call_v(void *e, void *o, const char *id, va_list v) {
    (void)e; (void)o; va_list c; va_copy(c, v); long long r = java(id, &c, 0); va_end(c); return r;
}
static long long call_a(void *e, void *o, const char *id, const Value *v) { (void)e; (void)o; return java(id, 0, v); }
static char *new_str(void *e, const char *s) { (void)e; return strdup(s ? s : ""); }
static int str_len(void *e, const char *s) { (void)e; return strlen(s); }
static const char *str_chars(void *e, const char *s, unsigned char *copy) { (void)e; if (copy) *copy = 0; return s; }
static int get_vm(void *e, void **vm) { (void)e; *vm = jni_vm; return 0; }
static int get_env(void *v, void **env) { (void)v; *env = jni_env; return 0; }
static void unknown(void) { printf("JNI: unimplemented function, caller %p\n", __builtin_return_address(0)); }

void jni_init(void) {
    for (int i = 0; i < 233; i++) env_tab[i] = unknown;
    env_tab[6] = env_tab[28] = env_tab[31] = object;            /* FindClass, NewObject, GetObjectClass */
    env_tab[15] = env_tab[17] = env_tab[228] = zero;            /* exceptions */
    env_tab[21] = env_tab[25] = same;                           /* NewGlobalRef, NewLocalRef */
    env_tab[22] = env_tab[23] = env_tab[170] = zero;            /* deletes, release */
    env_tab[33] = env_tab[113] = method;
    /* Call*Method (34..63) and CallStatic*Method (114..143): each type has a ..., a V and an A form */
    void *form[3] = { call_var, call_v, call_a };
    for (int i = 0; i < 30; i++) env_tab[34 + i] = env_tab[114 + i] = form[i % 3];
    env_tab[171] = array_len; env_tab[172] = new_array; env_tab[173] = get_item; env_tab[174] = set_item;
    env_tab[187] = env_tab[189] = elements; env_tab[195] = env_tab[197] = zero; env_tab[203] = env_tab[205] = region;
    env_tab[167] = new_str; env_tab[168] = str_len; env_tab[169] = str_chars;
    env_tab[219] = get_vm;
    for (int i = 0; i < 8; i++) vm_tab[i] = zero;
    vm_tab[4] = vm_tab[6] = vm_tab[7] = get_env;
}
