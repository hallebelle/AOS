/* bionic <-> glibc differences */
#define _GNU_SOURCE
#include <dirent.h>
#include <math.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include "shims.h"
extern int __xpg_strerror_r(int, char *, size_t);

/* bionic stdin/out/err are entries of __sF, 84 bytes each */
static char sF[3 * 84];
static FILE *F(void *p) {
    long o = (char *)p - sF;
    if (o >= 0 && o < (long)sizeof sF) return o / 84 == 0 ? stdin : o / 84 == 1 ? stdout : stderr;
    return p;
}
static FILE *c_fopen(const char *p, const char *m) { FILE *f = fopen(p, m); printf("fopen %s %s -> %s\n", p, m, f ? "ok" : "FAIL"); return f; }
static int c_fclose(void *f) { return fclose(F(f)); }
static size_t c_fread(void *p, size_t s, size_t n, void *f) { return fread(p, s, n, F(f)); }
static size_t c_fwrite(const void *p, size_t s, size_t n, void *f) { return fwrite(p, s, n, F(f)); }
static int c_fseek(void *f, long o, int w) { return fseek(F(f), o, w); }
static long c_ftell(void *f) { return ftell(F(f)); }
static int c_fflush(void *f) { return fflush(f ? F(f) : 0); }
static char *c_fgets(char *s, int n, void *f) { return fgets(s, n, F(f)); }
static int c_fputc(int c, void *f) { return fputc(c, F(f)); }
static int c_fputs(const char *s, void *f) { return fputs(s, F(f)); }
static int c_getc(void *f) { return getc(F(f)); }
static int c_ungetc(int c, void *f) { return ungetc(c, F(f)); }
static void c_rewind(void *f) { rewind(F(f)); }
static int c_setvbuf(void *f, char *b, int m, size_t n) { return setvbuf(F(f), b, m, n); }
static int c_vfprintf(void *f, const char *fmt, va_list a) { return vfprintf(F(f), fmt, a); }
static int c_fscanf(void *f, const char *fmt, ...) { va_list a; va_start(a, fmt); int r = vfscanf(F(f), fmt, a); va_end(a); return r; }

/* bionic struct stat and dirent match the kernel's 64-bit layouts */
static int c_stat(const char *p, void *b) { return syscall(SYS_stat64, p, b); }
static int c_lstat(const char *p, void *b) { return syscall(SYS_lstat64, p, b); }
static int c_fstat(int fd, void *b) { return syscall(SYS_fstat64, fd, b); }
static void *c_readdir(DIR *d) { return readdir64(d); }

static char ctype_tab[257];
static short lower_tab[257];
static const char *p_ctype = ctype_tab;
static const short *p_lower = lower_tab;

static int fpclass(double d) {
    switch (__builtin_fpclassify(FP_NAN, FP_INFINITE, FP_NORMAL, FP_SUBNORMAL, FP_ZERO, d)) {
    case FP_INFINITE: return 1; case FP_NAN: return 2; case FP_NORMAL: return 4; case FP_SUBNORMAL: return 8; default: return 16; }
}
static int signbit_(double d) { return __builtin_signbit(d) != 0; }
static void *c_signal(int s, void *h) { return (void *)signal(s, h); }
static int zero(void) { return 0; }

/* our own setjmp: fits easily in bionic's 256-byte jmp_buf */
__asm__(".text\n.arm\n.fpu neon\n"
 "c_setjmp:\n stmia r0!, {r4-r11, sp, lr}\n vstmia r0, {d8-d15}\n mov r0, #0\n bx lr\n"
 "c_longjmp:\n ldmia r0!, {r4-r11, sp, lr}\n vldmia r0, {d8-d15}\n movs r0, r1\n moveq r0, #1\n bx lr\n");
extern void c_setjmp(void), c_longjmp(void);

/* C++ exceptions: tell the unwinder where the game library's tables are */
uintptr_t lib_base, lib_span, lib_exidx; int lib_nexidx;
extern const char __exidx_start[], __exidx_end[];
uintptr_t __gnu_Unwind_Find_exidx(uintptr_t pc, int *n) {
    if (pc - lib_base < lib_span) { *n = lib_nexidx; return lib_exidx; }
    *n = (__exidx_end - __exidx_start) / 8; return (uintptr_t)__exidx_start;
}
#define U(n) extern void n(void);
#define UNWIND U(_Unwind_Complete) U(_Unwind_DeleteException) U(_Unwind_GetDataRelBase) U(_Unwind_GetLanguageSpecificData) \
 U(_Unwind_GetRegionStart) U(_Unwind_GetTextRelBase) U(_Unwind_RaiseException) U(_Unwind_Resume) U(_Unwind_Resume_or_Rethrow) \
 U(_Unwind_VRS_Get) U(_Unwind_VRS_Set) U(__gnu_unwind_frame)
UNWIND
#undef U

#define S(n, f) {n, (void *)(f)},
static const struct { const char *n; void *f; } tab[] = {
    S("fopen", c_fopen) S("fclose", c_fclose) S("fread", c_fread) S("fwrite", c_fwrite) S("fseek", c_fseek)
    S("ftell", c_ftell) S("fflush", c_fflush) S("fgets", c_fgets) S("fputc", c_fputc) S("putc", c_fputc)
    S("fputs", c_fputs) S("getc", c_getc) S("ungetc", c_ungetc) S("rewind", c_rewind) S("setvbuf", c_setvbuf)
    S("vfprintf", c_vfprintf) S("fscanf", c_fscanf) S("fdopen", fdopen) S("__sF", sF)
    S("stat", c_stat) S("lstat", c_lstat) S("fstat", c_fstat) S("opendir", opendir) S("readdir", c_readdir)
    S("closedir", closedir) S("strerror_r", __xpg_strerror_r)
    S("_ctype_", &p_ctype) S("_tolower_tab_", &p_lower) S("__fpclassifyd", fpclass) S("__signbit", signbit_)
    S("__wait4", wait4) S("bsd_signal", c_signal) S("sigaction", zero)
    S("setjmp", c_setjmp) S("sigsetjmp", c_setjmp) S("longjmp", c_longjmp) S("siglongjmp", c_longjmp)
    S("dlopen", zero) S("dlsym", zero) S("dlclose", zero) S("dlerror", zero)
#define U(n) S(#n, n)
    UNWIND
};
uintptr_t lookup_compat(const char *name) {
    static int ready;
    if (!ready++) for (int c = 0; c < 256; c++) {
        int f = 0, a = c < 128;
        if (a && c >= 'A' && c <= 'Z') f |= 1;
        if (a && c >= 'a' && c <= 'z') f |= 2;
        if (c >= '0' && c <= '9') f |= 4;
        if (c == ' ' || (c >= 9 && c <= 13)) f |= 8;
        if (c > 32 && c < 127 && !(f & 7)) f |= 0x10;
        if (c < 32 || c == 127) f |= 0x20;
        if ((c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f')) f |= 0x40;
        if (c == ' ') f |= 0x80;
        ctype_tab[c + 1] = f; lower_tab[c + 1] = (f & 1) ? c + 32 : c;
    }
    lower_tab[0] = -1;
    for (unsigned i = 0; i < sizeof tab / sizeof *tab; i++) if (!strcmp(tab[i].n, name)) return (uintptr_t)tab[i].f;
    return 0;
}
