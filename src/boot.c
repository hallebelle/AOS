/* Calls the library in the same order the Android activity does. */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <ucontext.h>
#include <sys/stat.h>
#include "shims.h"
extern unsigned long gl_draws;
extern uintptr_t lib_base, lib_span;

static void crash(int sig, siginfo_t *si, void *u) {
    mcontext_t *m = &((ucontext_t *)u)->uc_mcontext;
    printf("CRASH signal %d addr %p pc %#lx lr %#lx (lib offsets pc %#lx lr %#lx)\n", sig, si->si_addr,
           m->arm_pc, m->arm_lr, m->arm_pc - lib_base, m->arm_lr - lib_base);
    printf("r0 %lx r1 %lx r2 %lx r3 %lx r4 %lx\n", m->arm_r0, m->arm_r1, m->arm_r2, m->arm_r3, m->arm_r4);
    _exit(128 + sig);
}
void crash_handler(void) {
    struct sigaction a = {0}; a.sa_sigaction = crash; a.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &a, 0); sigaction(SIGBUS, &a, 0); sigaction(SIGILL, &a, 0); sigaction(SIGABRT, &a, 0); sigaction(SIGFPE, &a, 0);
}
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static void *need(const char *n) {
    void *f = lib_symbol(n);
    if (!f) { printf("missing export %s\n", n); exit(1); }
    printf("-> %s\n", n); return f;
}
#define N(x) need("Java_com_miniclip_nativeJNI_CocoJNI_" x)
typedef void (*V)(void *, void *);
typedef void (*VI)(void *, void *, int);
typedef void (*VII)(void *, void *, int, int);
typedef void (*VP)(void *, void *, void *);
typedef void (*VPP)(void *, void *, void *, void *);
typedef void (*VF)(void *, void *, float);

void boot(const char *apk, int frames) {
    void *e = jni_env; static int thiz;
    jni_init(); mkdir("files", 0755); mkdir("cache", 0755);
    ((int (*)(void *, void *))need("JNI_OnLoad"))(jni_vm, 0);
    ((VI)N("MpreserveContext"))(e, &thiz, 1);   /* context is never lost here: skip texture backup */
    ((VP)N("MsetAPKPath"))(e, &thiz, (void *)apk);
    ((VP)N("MsetMainActivity"))(e, &thiz, &thiz);
    ((VP)N("MsetCountryCode"))(e, &thiz, "US");
    ((VP)N("MsetAppVersionNumber"))(e, &thiz, "1.1");
    ((VPP)N("MsetFilesPath"))(e, &thiz, "files", "cache");
    ((VF)N("MsetDensity"))(e, &thiz, 1.0f);
    ((VI)N("MsetIsRetina"))(e, &thiz, 0);
    ((VII)N("MrealDisplayInfo"))(e, &thiz, 480, 320);
    ((VII)N("MdisplayInfo"))(e, &thiz, 480, 320);
    ((V)N("Mrun"))(e, &thiz);
    V render = (V)N("Mrender");
    /* no input yet: run for AOS2_SECONDS (default 30), then exit */
    const char *env = getenv("AOS2_SECONDS"); double limit = env ? atof(env) : 30, t0 = now(), last = t0;
    int n = 0, total = 0;
    while (now() - t0 < limit) {
        double start = now();
        render(e, &thiz); gl_present(); n++; total++;
        if (now() - last >= 5) { printf("fps %.1f\n", n / (now() - last)); n = 0; last = now(); }
        double spare = 1.0 / 60 - (now() - start); if (spare > 0) usleep(spare * 1e6);
    }
    if (getenv("AOS2_DUMP")) gl_dump(getenv("AOS2_DUMP"));
    printf("rendered %d frames, %lu draw calls\n", total, gl_draws);
}
