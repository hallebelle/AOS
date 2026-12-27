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
#include "input.h"
#include "audio.h"
#include "box.h"
extern unsigned long gl_draws;
extern float game_fps;
extern void gl_init(int height);
extern uintptr_t lib_base, lib_span;

static void crash(int sig, siginfo_t *si, void *u) {
    mcontext_t *m = &((ucontext_t *)u)->uc_mcontext;
    printf("CRASH signal %d addr %p pc %#lx lr %#lx (lib offsets pc %#lx lr %#lx)\n", sig, si->si_addr,
           m->arm_pc, m->arm_lr, m->arm_pc - lib_base, m->arm_lr - lib_base);
    printf("r0 %lx r1 %lx r2 %lx r3 %lx r4 %lx\n", m->arm_r0, m->arm_r1, m->arm_r2, m->arm_r3, m->arm_r4);
    gl_restore_screen();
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
typedef void (*VT)(void *, void *, int, float, float, int);   /* last: tap count */
typedef void (*VA)(void *, void *, void *, void *, void *);   /* Move takes arrays of every finger */
static VT touch_begin, touch_end; static VA touch_move; static int touch_thiz;
#define FINGERS 5
static struct { int down; float x, y; } finger[FINGERS];
static void touch(int type, int id, float x, float y) {
    finger[id].down = type != TOUCH_END; finger[id].x = x; finger[id].y = y;
    if (type == TOUCH_BEGIN) touch_begin(jni_env, &touch_thiz, id, x, y, 1);
    else if (type == TOUCH_END) touch_end(jni_env, &touch_thiz, id, x, y, 1);
}
/* Android keeps reporting fingers that are held still, and the game needs that to walk */
static void touch_held(void) {
    static struct { int n; int v[FINGERS]; } ids; static struct { int n; float v[FINGERS]; } xs, ys;
    int n = 0;
    for (int i = 0; i < FINGERS; i++) if (finger[i].down) { ids.v[n] = i; xs.v[n] = finger[i].x; ys.v[n] = finger[i].y; n++; }
    ids.n = xs.n = ys.n = n;
    if (n) touch_move(jni_env, &touch_thiz, &ids, &xs, &ys);
}

/* The game moves a fixed step per frame, so the frame rate is the game speed. Deadlines are absolute,
 * and the last part is a busy wait, because usleep on the device rounds up to 10 ms. */
static void frame_wait(void) {
    static double next;
    float fps = cfg_fps > 0 ? cfg_fps : game_fps > 0 ? game_fps : 30;
    double period = 1.0 / fps, t = now();
    next += period;
    if (next < t - period || next > t + period) next = t;   /* first frame, a long stall or a new rate */
    if (next - t > 0.011) usleep((next - t - 0.011) * 1e6);
    while (now() < next) {}
}

/* Drawn over the frozen game. Returns the chosen button, or -1 while still open. */
static int box_frame(int pressed) {
    static int choice;
    int n = box.buttons ? box.buttons : 1;
    if (pressed & 1) choice = (choice + n - 1) % n;
    if (pressed & 2) choice = (choice + 1) % n;
    if (pressed & 4) { int c = choice; choice = 0; return c; }
    int top = cfg_view / 2 - 110;
    gl_fill(40, top, 400, 220, 0xff101828u);
    gl_text(56, top + 12, box.title, 0xffffd040u);
    int y = top + 44, len = strlen(box.text);
    for (int i = 0; i < len && y < top + 110; y += 18) {   /* wrap at spaces, 30 characters a line */
        int w = len - i > 30 ? 30 : len - i;
        if (i + w < len) for (int k = w; k > 0; k--) if (box.text[i + k] == ' ') { w = k; break; }
        char line[31]; memcpy(line, box.text + i, w); line[w] = 0;
        gl_text(56, y, line, 0xffffffffu);
        for (i += w; box.text[i] == ' '; i++) {}
    }
    for (int i = 0; i < n; i++) {
        int by = top + 124 + i * 20;
        if (i == choice) gl_fill(52, by - 1, 376, 20, 0xff2c4a80u);
        gl_text(56, by, box.buttons ? box.button[i] : "OK", 0xff80ff80u);
    }
    return -1;
}

void boot(const char *apk, int frames) {
    void *e = jni_env; static int thiz;
    lib_list("Java_");
    jni_init(); mkdir("files", 0755); mkdir("cache", 0755);
    ((int (*)(void *, void *))need("JNI_OnLoad"))(jni_vm, 0);
    camera_install();
    ((VI)N("MpreserveContext"))(e, &thiz, 1);   /* context is never lost here: skip texture backup */
    ((VP)N("MsetAPKPath"))(e, &thiz, (void *)apk);
    ((VP)N("MsetMainActivity"))(e, &thiz, &thiz);
    ((VP)N("MsetCountryCode"))(e, &thiz, "US");
    ((VP)N("MsetAppVersionNumber"))(e, &thiz, "1.1");
    ((VPP)N("MsetFilesPath"))(e, &thiz, "files", "cache");
    ((VF)N("MsetDensity"))(e, &thiz, 1.0f);
    ((VI)N("MsetIsRetina"))(e, &thiz, 0);
    input_config("controls.cfg");
    gl_init(cfg_view);
    audio_init(apk);               /* before Mrun, which may preload sounds */
    printf("display 480x%d\n", cfg_view);
    ((VII)N("MrealDisplayInfo"))(e, &thiz, 480, cfg_view);
    ((VII)N("MdisplayInfo"))(e, &thiz, 480, cfg_view);
    ((V)N("Mrun"))(e, &thiz);
    V render = (V)N("Mrender");
    touch_begin = (VT)N("MtouchesBegin");
    touch_move = (VA)N("MtouchesMove");
    touch_end = (VT)N("MtouchesEnd");
    V pause = (V)N("Mpause");
    VII answer = (VII)lib_symbol("Java_com_miniclip_nativeJNI_CocoJNI_MonMessageBoxButtonPressed");
    const char *dev = getenv("AOS2_INPUT");
    int no_input = input_open(dev ? dev : "/dev/input/event0");
    /* runs until START+SELECT; without input, stops after 30 s so the device is never stuck */
    const char *env = getenv("AOS2_SECONDS"); double limit = env ? atof(env) : no_input ? 30 : 0;
    double t0 = now(), last = t0, prev = t0, t_game = 0, t_show = 0, worst = 0;
    int n = 0, total = 0, shots = 0, cx, cy;
    while (!limit || now() - t0 < limit) {
        double start = now();
        input_modal(box.open);
        int flags = input_frame(start - prev, touch); prev = start;
        if (flags & IN_QUIT) { puts("quit"); break; }
        audio_pause(flags & (IN_MENU | IN_PLACE));
        gl_zoom = 100;                        /* menus, placing and the pointer need the whole picture */
        static int frozen;
        if (flags & IN_PLACE) {
            if (!frozen) {                    /* one frame with the game's controls showing, kept as the backdrop */
                int hide = gl_hide; gl_hide = 0;
                render(e, &thiz);
                gl_hide = hide; frozen = 1;
                gl_snapshot(0); gl_dump("controls.bmp");
            }
            gl_snapshot(1); input_place_draw();
            input_cursor(&cx, &cy); gl_cursor(cx, cy);
            gl_present(); frame_wait();
            continue;
        }
        frozen = 0;
        if (flags & IN_MENU) {                /* the game is frozen while the menu is up */
            input_menu_draw(); gl_present(); frame_wait();
            continue;
        }
        if (box.open) {                       /* frozen too, until a button is chosen */
            input_release(touch);
            int c = box_frame(input_box_keys());
            if (c >= 0) {
                box.open = 0;
                printf("message box: tag %d button %d\n", box.tag, c);
                if (answer) answer(e, &thiz, box.tag, c);     /* assumed order: tag, button */
            }
            gl_present(); frame_wait();
            continue;
        }
        touch_held();
        gl_trace = (flags & IN_SHOT) ? 1500 : 0;   /* describe the draws of a screenshot frame */
        gl_zoom = cfg_zoom;                   /* applies only while a fight is on screen */
        render(e, &thiz);
        gl_trace = 0;
        double drawn = now();
        if (flags & IN_SHOT) {
            char path[32]; snprintf(path, sizeof path, "shot%d.bmp", ++shots);
            gl_dump(path); printf("saved %s\n", path);
        }
        if (input_cursor(&cx, &cy)) gl_cursor(cx, cy);
        gl_present(); n++; total++;
        double end = now(); t_game += drawn - start; t_show += end - drawn;
        if (end - start > worst) worst = end - start;
        if (end - last >= 5) {
            printf("fps %.1f render %.0f ms present %.0f ms worst %.0f ms\n", n / (end - last), t_game * 1000 / n, t_show * 1000 / n, worst * 1000);
            n = 0; last = end; t_game = t_show = worst = 0;
        }
        frame_wait();
    }
    input_release(touch);
    pause(e, &thiz);   /* lets the game save, as when Android backgrounds it */
    audio_close();
    gl_close();
    if (getenv("AOS2_DUMP")) gl_dump(getenv("AOS2_DUMP"));
    printf("rendered %d frames, %lu draw calls\n", total, gl_draws);
}
