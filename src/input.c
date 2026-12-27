/* Two modes, SELECT switches: CURSOR (d-pad moves a pointer, A touches) and
 * GAME (each button holds a touch at a position from controls.cfg). */
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <linux/input.h>
#include "input.h"

enum { UP, DOWN, LEFT, RIGHT, A, B, X, Y, L1, R1, L2, R2, START, SELECT, MENU, NB };
static const char *name[NB] = {"up","down","left","right","a","b","x","y","l1","r1","l2","r2","start","select","menu"};
static const int code[NB] = {KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_SPACE, KEY_LEFTCTRL, KEY_LEFTSHIFT,
    KEY_LEFTALT, KEY_E, KEY_T, KEY_TAB, KEY_BACKSPACE, KEY_ENTER, KEY_RIGHTCTRL, KEY_ESC};

static int held[NB], latch[NB];               /* latch: a short tap still lasts one frame */
static struct { int set; float x, y; } map[NB];
static struct { int set; float x, y, r; } stick;
#define SRC_STICK NB
#define SRC_CURSOR (NB + 1)
#define SLOTS 5
static struct { int used, src; float x, y; } slot[SLOTS];
static int fd = -1, game, combo, shot_combo;
static float cx = 240, cy = 160, moving;
float cfg_fps;
int cfg_fill = 1, cfg_view = 320;

void input_config(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) { printf("no %s: game mode has no buttons\n", path); return; }
    char line[128], key[16]; float x, y, r;
    while (fgets(line, sizeof line, f)) {
        int n = sscanf(line, "%15s %f %f %f", key, &x, &y, &r), i;
        if (n < 1 || key[0] == '#') continue;
        if (n == 2 && !strcmp(key, "fps")) { cfg_fps = x; continue; }
        if (n == 2 && !strcmp(key, "fill")) { cfg_fill = x != 0; continue; }
        if (n == 2 && !strcmp(key, "view")) { cfg_view = x == 360 ? 360 : 320; continue; }
        if (n == 4 && !strcmp(key, "stick")) { stick.set = 1; stick.x = x; stick.y = y; stick.r = r; continue; }
        for (i = 0; i < NB && strcmp(key, name[i]); i++) {}
        if (n >= 3 && i < NB && i != SELECT) { map[i].set = 1; map[i].x = x; map[i].y = y; }
        else printf("controls: ignored line: %s", line);
    }
    fclose(f);
    /* positions in the file are for 320 rows; assumes the game keeps its buttons at the bottom edge */
    for (int i = 0; i < NB; i++) map[i].y += cfg_view - 320;
    stick.y += cfg_view - 320;
}
int input_open(const char *dev) {
    fd = open(dev, O_RDONLY | O_NONBLOCK);
    if (fd < 0) perror(dev);
    return fd < 0;
}
void input_key(int c, int value) {
    if (value == 2) return;                   /* autorepeat */
    for (int i = 0; i < NB; i++) if (code[i] == c) { held[i] = value != 0; if (value) latch[i] = 1; return; }
}
static void want(int src, int on, float x, float y, touch_fn touch) {
    int i, empty = -1;
    for (i = 0; i < SLOTS; i++) {
        if (slot[i].used && slot[i].src == src) break;
        if (!slot[i].used && empty < 0) empty = i;
    }
    if (i == SLOTS) {
        if (!on || empty < 0) return;
        slot[empty].used = 1; slot[empty].src = src; slot[empty].x = x; slot[empty].y = y;
        touch(TOUCH_BEGIN, empty, x, y);
    } else if (!on) {
        slot[i].used = 0; touch(TOUCH_END, i, slot[i].x, slot[i].y);
    } else if (slot[i].x != x || slot[i].y != y) {
        slot[i].x = x; slot[i].y = y; touch(TOUCH_MOVE, i, x, y);
    }
}
static float clampf(float v, float hi) { return v < 0 ? 0 : v > hi ? hi : v; }

int input_frame(float dt, touch_fn touch) {
    struct input_event ev;
    while (fd >= 0 && read(fd, &ev, sizeof ev) == sizeof ev)
        if (ev.type == EV_KEY) input_key(ev.code, ev.value);
    int on[NB], flags = 0;
    for (int i = 0; i < NB; i++) { on[i] = held[i] || latch[i]; latch[i] = 0; }

    if (on[START] && on[SELECT]) { input_release(touch); return IN_QUIT; }
    if (on[L2] && on[R2]) { if (!shot_combo) flags |= IN_SHOT; shot_combo = 1; }
    else if (!on[L2] && !on[R2]) shot_combo = 0;
    if (shot_combo) on[L2] = on[R2] = 0;

    /* SELECT switches mode when released, unless it was part of the quit combo */
    if (on[SELECT]) combo = 1;
    else if (combo) {
        combo = 0; game = !game; input_release(touch);
        printf("mode: %s\n", game ? "game" : "cursor");
    }

    if (!game) {
        int dx = on[RIGHT] - on[LEFT], dy = on[DOWN] - on[UP];
        if (dx || dy) {
            float step = (moving > 0.5f ? 300 : 120) * (dt > 0.1f ? 0.1f : dt);
            if (step < 2) step = 2;
            moving += dt; cx = clampf(cx + dx * step, 479); cy = clampf(cy + dy * step, cfg_view - 1);
        } else moving = 0;
        int began = 1;
        for (int i = 0; i < SLOTS; i++) if (slot[i].used && slot[i].src == SRC_CURSOR) began = 0;
        if (on[A] && began) printf("tap %d %d\n", (int)cx, (int)cy);
        want(SRC_CURSOR, on[A], (int)cx, (int)cy, touch);
    } else {
        if (stick.set) {
            int dx = on[RIGHT] - on[LEFT], dy = on[DOWN] - on[UP], active = 0;
            for (int i = 0; i < SLOTS; i++) if (slot[i].used && slot[i].src == SRC_STICK) active = 1;
            /* first frame touches the centre, later frames drag towards the direction */
            want(SRC_STICK, dx || dy, stick.x + (active ? dx * stick.r : 0), stick.y + (active ? dy * stick.r : 0), touch);
            on[UP] = on[DOWN] = on[LEFT] = on[RIGHT] = 0;
        }
        for (int i = 0; i < NB; i++) if (map[i].set) want(i, on[i], map[i].x, map[i].y, touch);
    }
    return flags;
}
void input_release(touch_fn touch) {
    for (int i = 0; i < SLOTS; i++) if (slot[i].used) { slot[i].used = 0; touch(TOUCH_END, i, slot[i].x, slot[i].y); }
}
int input_cursor(int *x, int *y) { *x = cx; *y = cy; return !game; }
