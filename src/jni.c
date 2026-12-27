/* Minimal fake Java VM. Every Java call the game makes is logged so it can be implemented. */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "shims.h"
static void *env_tab[233], *vm_tab[8];
static void **env_obj = env_tab, **vm_obj = vm_tab;
void *jni_env = &env_obj, *jni_vm = &vm_obj;
float game_fps;   /* what the game asked for with setFPS, 0 = not asked */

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
static long long call(void *e, void *obj, const char *id) { (void)e; (void)obj; static const char *seen[128]; static int n;
    for (int i = 0; i < n; i++) if (seen[i] == id) return 0;
    if (n < 128) seen[n++] = id;
    printf("JAVA CALL: %s\n", id); return 0; }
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
/* void methods that need their arguments: setFPS, and the message box (printed, not shown yet) */
static void message(const char *id, va_list v) {
    call(0, 0, id);
    if (!strncmp(id, "setFPS ", 7)) {
        double a = va_arg(v, double);                        /* a float is passed as double here */
        game_fps = a > 0 && a < 1 ? 1 / a : a;               /* accept a rate or a frame interval */
        printf("setFPS %g\n", a);
        return;
    }
    if (strncmp(id, "showMessageBox ", 15)) return;
    int tag = va_arg(v, int); const char *title = va_arg(v, const char *), *text = va_arg(v, const char *);
    Array *b = va_arg(v, Array *);
    printf("MESSAGE BOX tag %d title '%s' text '%s'\n", tag, title ? title : "", text ? text : "");
    for (int i = 0; b && i < b->n; i++) printf("  button %d '%s'\n", i, b->item[i] ? (char *)b->item[i] : "");
}
static void void_v(void *e, void *o, const char *id, va_list v) { (void)e; (void)o; message(id, v); }
static void void_var(void *e, void *o, const char *id, ...) { (void)e; (void)o; va_list v; va_start(v, id); message(id, v); va_end(v); }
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
    for (int i = 34; i <= 63; i++) env_tab[i] = call;           /* Call*Method */
    for (int i = 114; i <= 143; i++) env_tab[i] = call;         /* CallStatic*Method */
    env_tab[61] = env_tab[141] = void_var; env_tab[62] = env_tab[142] = void_v;
    env_tab[171] = array_len; env_tab[172] = new_array; env_tab[173] = get_item; env_tab[174] = set_item;
    env_tab[187] = env_tab[189] = elements; env_tab[195] = env_tab[197] = zero; env_tab[203] = env_tab[205] = region;
    env_tab[167] = new_str; env_tab[168] = str_len; env_tab[169] = str_chars;
    env_tab[219] = get_vm;
    for (int i = 0; i < 8; i++) vm_tab[i] = zero;
    vm_tab[4] = vm_tab[6] = vm_tab[7] = get_env;
}
