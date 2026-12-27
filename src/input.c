/* Two modes, SELECT switches: CURSOR (d-pad moves a pointer, A touches) and
 * GAME (each button holds a touch on the game control it is assigned to).
 * MENU (or SELECT+Y) opens the settings menu, which saves to settings.cfg. */
#include <fcntl.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <linux/input.h>
#include "input.h"
#include "audio.h"

enum { UP, DOWN, LEFT, RIGHT, A, B, X, Y, L1, R1, L2, R2, START, SELECT, MENU, NB };
static const char *name[NB] = {"up","down","left","right","a","b","x","y","l1","r1","l2","r2","start","select","menu"};
static const int code[NB] = {KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_SPACE, KEY_LEFTCTRL, KEY_LEFTSHIFT,
    KEY_LEFTALT, KEY_E, KEY_T, KEY_TAB, KEY_BACKSPACE, KEY_ENTER, KEY_RIGHTCTRL, KEY_ESC};

static int held[NB], latch[NB], pressed[NB];  /* latch: a short tap still lasts one frame */
static int blocked[NB];                       /* used by the menu: ignored until released */

/* What can be assigned. Positions are in the 320-row layout. */
#define NA 9
static struct { const char *id, *label; int def, key; float x, y; } act[NA] = {
    {"left",  "Move left",      LEFT,  LEFT,   46, 270},
    {"right", "Move right",     RIGHT, RIGHT, 133, 270},
    {"punch", "Punch / turn",   Y,     Y,     287, 238},
    {"blue",  "Blue button",    B,     B,     355, 241},
    {"green", "Green button",   A,     A,     421, 241},
    {"jump",  "Jump (red)",     X,     X,     448, 181},
    {"pause", "Pause",          START, START, 208, 278},
    {"prev",  "Guide previous", L1,    L1,     18, 299},
    {"next",  "Guide next",     R1,    R1,    464, 299},
};
#define SRC_CURSOR NA
#define SLOTS 5
static struct { int used, src; float x, y; } slot[SLOTS];
static int fd = -1, game, combo, shot_combo;
static int menu, row, waiting, box_keys, modal;
#define ROW_HIDE NA
#define ROW_SOUND (NA + 1)
#define ROW_RESET (NA + 2)
#define ROW_CLOSE (NA + 3)
#define ROWS (NA + 4)
static char settings[256] = "settings.cfg";
static float cx = 240, cy = 160, moving;
float cfg_fps;
int cfg_fill = 1, cfg_view = 320;

static int find_act(const char *id) { for (int i = 0; i < NA; i++) if (!strcmp(id, act[i].id)) return i; return -1; }
static int find_key(const char *k) { for (int i = 0; i < NB; i++) if (!strcmp(k, name[i])) return i; return -1; }

static void read_file(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[128], key[16], arg[16]; float x, y;
    while (fgets(line, sizeof line, f)) {
        int n = sscanf(line, "%15s %15s %f", key, arg, &y), i;
        if (n < 2 || key[0] == '#') continue;
        x = atof(arg);
        if (!strcmp(key, "fps")) cfg_fps = x;
        else if (!strcmp(key, "fill")) cfg_fill = x != 0;
        else if (!strcmp(key, "view")) cfg_view = x == 360 ? 360 : 320;
        else if (!strcmp(key, "hide")) gl_hide = x != 0;
        else if (!strcmp(key, "volume")) audio_volume = x < 0 ? 0 : x > 10 ? 10 : (int)x;
        else if ((i = find_act(key)) >= 0 && find_key(arg) >= 0) act[i].key = find_key(arg);
        else printf("%s: ignored line: %s", path, line);
    }
    fclose(f);
}
void input_config(const char *path) {
    const char *slash = strrchr(path, '/');
    snprintf(settings, sizeof settings, "%.*ssettings.cfg", slash ? (int)(slash - path + 1) : 0, path);
    read_file(path);
    read_file(settings);          /* what was chosen in the menu wins, and survives a new build */
}
static void save(void) {
    FILE *f = fopen(settings, "w");
    if (!f) { perror(settings); return; }
    fprintf(f, "# written by the in-game menu; delete to restore the defaults\nhide %d\nvolume %d\n", gl_hide, audio_volume);
    for (int i = 0; i < NA; i++) fprintf(f, "%s %s\n", act[i].id, act[i].key < 0 ? "none" : name[act[i].key]);
    fclose(f);
}
int input_open(const char *dev) {
    fd = open(dev, O_RDONLY | O_NONBLOCK);
    if (fd < 0) perror(dev);
    return fd < 0;
}
void input_key(int c, int value) {
    if (value == 2) return;                   /* autorepeat */
    for (int i = 0; i < NB; i++) if (code[i] == c) {
        held[i] = value != 0;
        if (value) latch[i] = pressed[i] = 1; else blocked[i] = 0;
        return;
    }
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

static void menu_close(void) {
    save(); menu = waiting = combo = 0;
    for (int i = 0; i < NB; i++) { blocked[i] = held[i]; latch[i] = 0; }
}
static void assign(int a, int key) {          /* a button does one thing: the two swap */
    for (int i = 0; i < NA; i++) if (i != a && act[i].key == key) act[i].key = act[a].key;
    act[a].key = key;
}
static void menu_keys(void) {
    if (waiting) {
        if (pressed[MENU]) { waiting = 0; return; }
        for (int i = 0; i < NB; i++) if (pressed[i] && i != SELECT) { assign(row, i); waiting = 0; return; }
        return;
    }
    if (pressed[UP]) row = (row + ROWS - 1) % ROWS;
    if (pressed[DOWN]) row = (row + 1) % ROWS;
    if (row == ROW_HIDE && (pressed[LEFT] || pressed[RIGHT])) gl_hide = !gl_hide;
    if (row == ROW_SOUND) {
        if (pressed[LEFT] && audio_volume > 0) audio_volume--;
        if (pressed[RIGHT] && audio_volume < 10) audio_volume++;
    }
    if (pressed[A] && row != ROW_SOUND) {
        if (row < NA) waiting = 1;
        else if (row == ROW_HIDE) gl_hide = !gl_hide;
        else if (row == ROW_RESET) { for (int i = 0; i < NA; i++) act[i].key = act[i].def; gl_hide = 1; }
        else menu_close();
    } else if (pressed[B] || pressed[MENU]) menu_close();
}
void input_menu_draw(void) {
    int top = (cfg_view - 320) / 2;
    gl_fill(0, 0, 480, cfg_view, 0xff101828u);
    gl_text(20, top + 10, "BUTTON SETTINGS", 0xffffd040u);
    for (int i = 0; i < ROWS; i++) {
        int y = top + 34 + i * 19;
        if (i == row) gl_fill(12, y - 1, 456, 19, 0xff2c4a80u);
        const char *label = i < NA ? act[i].label : i == ROW_HIDE ? "On-screen buttons" : i == ROW_SOUND ? "Sound volume" : i == ROW_RESET ? "Reset to defaults" : "Save and close";
        gl_text(20, y, label, 0xffffffffu);
        char value[16] = "";
        if (i == row && waiting) strcpy(value, "PRESS...");
        else if (i < NA) { const char *k = act[i].key < 0 ? "none" : name[act[i].key]; int j = 0; for (; k[j]; j++) value[j] = toupper((unsigned char)k[j]); value[j] = 0; }
        else if (i == ROW_HIDE) strcpy(value, gl_hide ? "HIDDEN" : "SHOWN");
        else if (i == ROW_SOUND) snprintf(value, sizeof value, "%d", audio_volume);
        gl_text(330, y, value, 0xff80ff80u);
    }
    gl_text(20, top + 296, waiting ? "Press the new button. MENU cancels." : "A: change   B: save and close", 0xffa0a8b8u);
}

int input_frame(float dt, touch_fn touch) {
    struct input_event ev;
    while (fd >= 0 && read(fd, &ev, sizeof ev) == sizeof ev)
        if (ev.type == EV_KEY) input_key(ev.code, ev.value);
    int on[NB], flags = 0;
    for (int i = 0; i < NB; i++) { on[i] = (held[i] || latch[i]) && !blocked[i]; latch[i] = 0; }

    if (on[START] && on[SELECT]) { input_release(touch); return IN_QUIT; }
    if (menu) menu_keys();
    else if (pressed[MENU] || (on[SELECT] && pressed[Y])) { input_release(touch); menu = 1; row = waiting = combo = 0; }
    box_keys = pressed[UP] | pressed[DOWN] << 1 | pressed[A] << 2;
    memset(pressed, 0, sizeof pressed);
    if (menu) return IN_MENU;
    for (int i = 0; i < NB; i++) if (blocked[i]) on[i] = 0;   /* the press that closed the menu */

    if (modal) { input_release(touch); return flags; }

    if (on[L2] && on[R2]) { if (!shot_combo) flags |= IN_SHOT; shot_combo = 1; }
    else if (!on[L2] && !on[R2]) shot_combo = 0;
    if (shot_combo) on[L2] = on[R2] = 0;

    /* SELECT switches mode when released, unless it was part of a combination */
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
        /* the game keeps its controls at the bottom edge, so positions move down with a taller view */
        for (int i = 0; i < NA; i++)
            want(i, act[i].key >= 0 && on[act[i].key], act[i].x, act[i].y + cfg_view - 320, touch);
    }
    return flags;
}
int input_box_keys(void) { return box_keys; }
void input_modal(int on) {
    if (modal && !on) for (int i = 0; i < NB; i++) { blocked[i] = held[i]; latch[i] = 0; }   /* the press that answered */
    modal = on;
}
void input_release(touch_fn touch) {
    for (int i = 0; i < SLOTS; i++) if (slot[i].used) { slot[i].used = 0; touch(TOUCH_END, i, slot[i].x, slot[i].y); }
}
int input_cursor(int *x, int *y) { *x = cx; *y = cy; return !game; }
