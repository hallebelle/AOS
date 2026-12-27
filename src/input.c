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
#include "shims.h"
#include "audio.h"

enum { UP, DOWN, LEFT, RIGHT, A, B, X, Y, L1, R1, L2, R2, START, SELECT, MENU, NB };
static const char *name[NB] = {"up","down","left","right","a","b","x","y","l1","r1","l2","r2","start","select","menu"};
static const int code[NB] = {KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_SPACE, KEY_LEFTCTRL, KEY_LEFTSHIFT,
    KEY_LEFTALT, KEY_E, KEY_T, KEY_TAB, KEY_BACKSPACE, KEY_ENTER, KEY_RIGHTCTRL, KEY_ESC};

static int held[NB], latch[NB], pressed[NB];  /* latch: a short tap still lasts one frame */
static int blocked[NB];                       /* used by the menu: ignored until released */

/* Where each button touches, in the 320-row layout. Changed by placing buttons on the game screen. */
static const struct { int key; float x, y; } def[] = {
    {LEFT, 46, 270}, {RIGHT, 133, 270}, {X, 287, 272}, {Y, 352, 272}, {A, 417, 272},
    {B, 447, 207}, {START, 208, 278}, {L1, 27, 22}, {R1, 22, 204},
};
/* One layout per game mode. "pos" lines in settings.cfg are the fight's, "jpos" lines jump mode's. */
enum { FIGHT, JUMP, MODES };
static const char *mode_name[MODES] = {"FIGHT", "JUMP"}, *mode_tag[MODES] = {"pos", "jpos"};
static struct bind { int on; float x, y; } layout[MODES][NB], *bind = layout[FIGHT];
static int own_jump;                          /* jump mode has its own saved layout */
static void defaults(void) {
    memset(layout, 0, sizeof layout);
    bind = layout[FIGHT];
    for (unsigned i = 0; i < sizeof def / sizeof *def; i++) {
        bind[def[i].key].on = 1; bind[def[i].key].x = def[i].x; bind[def[i].key].y = def[i].y;
    }
    memcpy(layout[JUMP], layout[FIGHT], sizeof layout[0]);
}
/* the d-pad moves the pointer while placing, SELECT and MENU finish */
static int placeable(int k) { return k >= A && k <= START; }
#define SRC_CURSOR NB
#define SLOTS 5
static struct { int used, src; float x, y; } slot[SLOTS];
static int fd = -1, game, combo, shot_combo;
static int menu, row, box_keys, modal, placing;
enum { ROW_PLACE, ROW_HIDE, ROW_RENDER, ROW_SHARP, ROW_ZOOM, ROW_SOUND, ROW_RESET, ROW_CLOSE, ROWS };
static char settings[256] = "settings.cfg";
static float cx = 240, cy = 160, moving;
float cfg_fps;
int cfg_fill = 1, cfg_view = 320, cfg_zoom = ZOOM;

static int find_key(const char *k) { for (int i = 0; i < NB; i++) if (!strcmp(k, name[i])) return i; return -1; }

static void read_file(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[128], key[16], arg[16]; float x, px, py;
    while (fgets(line, sizeof line, f)) {
        int n = sscanf(line, "%15s %15s %f %f", key, arg, &px, &py), i;
        if (n < 2 || key[0] == '#') continue;
        x = atof(arg);
        if (!strcmp(key, "fps")) cfg_fps = x;
        else if (!strcmp(key, "fill")) cfg_fill = x != 0;
        else if (!strcmp(key, "view")) cfg_view = x == 360 ? 360 : 320;
        else if (!strcmp(key, "hide")) gl_hide = x != 0;
        else if (!strcmp(key, "render")) cfg_high = x != 0;
        else if (!strcmp(key, "sharp")) cfg_sharp = x < 0 ? 0 : x > 2 ? 2 : (int)x;
        else if (!strcmp(key, "zoom")) cfg_zoom = x < 100 ? 100 : x > 160 ? 160 : (int)x;
        else if (!strcmp(key, "volume")) audio_volume = x < 0 ? 0 : x > 10 ? 10 : (int)x;
        else if ((!strcmp(key, "pos") || !strcmp(key, "jpos")) && (i = find_key(arg)) >= 0) {
            struct bind *b = &layout[key[0] == 'j' ? JUMP : FIGHT][i];
            if (key[0] == 'j') own_jump = 1;
            if (n == 4) { b->on = 1; b->x = px; b->y = py; } else b->on = 0;
        }
        else printf("%s: ignored line: %s", path, line);
    }
    fclose(f);
}
void input_config(const char *path) {
    const char *slash = strrchr(path, '/');
    snprintf(settings, sizeof settings, "%.*ssettings.cfg", slash ? (int)(slash - path + 1) : 0, path);
    defaults();
    read_file(path);
    read_file(settings);          /* what was chosen in the menu wins, and survives a new build */
    if (!own_jump) memcpy(layout[JUMP], layout[FIGHT], sizeof layout[0]);   /* until it gets its own */
}
static void save(void) {
    if (!own_jump) memcpy(layout[JUMP], layout[FIGHT], sizeof layout[0]);
    FILE *f = fopen(settings, "w");
    if (!f) { perror(settings); return; }
    fprintf(f, "# written by the in-game menu; delete to restore the defaults\nhide %d\nvolume %d\nsharp %d\nzoom %d\nrender %d\n", gl_hide, audio_volume, cfg_sharp, cfg_zoom, cfg_high);
    for (int m = 0; m < (own_jump ? MODES : 1); m++) for (int i = 0; i < NB; i++) {
        const struct bind *b = &layout[m][i];
        if (b->on) fprintf(f, "%s %s %g %g\n", mode_tag[m], name[i], b->x, b->y);
        else if (placeable(i)) fprintf(f, "%s %s off\n", mode_tag[m], name[i]);
    }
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

static void block_held(void) { for (int i = 0; i < NB; i++) { blocked[i] = held[i]; latch[i] = 0; } }
static void menu_close(void) {
    save(); menu = combo = 0; block_held();
    puts("menu: saved");
}
static void place(int key) {                  /* one control has one button */
    float x = (int)cx, y = (int)cy - (cfg_view - 320);
    for (int i = 0; i < NB; i++)
        if (placeable(i) && bind[i].on && (bind[i].x - x) * (bind[i].x - x) + (bind[i].y - y) * (bind[i].y - y) < 24 * 24) bind[i].on = 0;
    bind[key].on = 1; bind[key].x = x; bind[key].y = y;
    printf("assign %s %s %g %g\n", mode_name[bind == layout[JUMP]], name[key], x, y);
}
static void move_cursor(const int *on, float dt) {
    int dx = on[RIGHT] - on[LEFT], dy = on[DOWN] - on[UP];
    if (dx || dy) {
        float step = (moving > 0.5f ? 300 : 120) * (dt > 0.1f ? 0.1f : dt);
        if (step < 2) step = 2;
        moving += dt; cx = clampf(cx + dx * step, 479); cy = clampf(cy + dy * step, cfg_view - 1);
    } else moving = 0;
}
static void menu_keys(void) {
    if (pressed[UP]) row = (row + ROWS - 1) % ROWS;
    if (pressed[DOWN]) row = (row + 1) % ROWS;
    if (row == ROW_HIDE && (pressed[LEFT] || pressed[RIGHT])) gl_hide = !gl_hide;
    if (row == ROW_RENDER && (pressed[LEFT] || pressed[RIGHT])) cfg_high = !cfg_high;
    if (row == ROW_SHARP) {
        if (pressed[LEFT] && cfg_sharp > 0) cfg_sharp--;
        if (pressed[RIGHT] && cfg_sharp < 2) cfg_sharp++;
    }
    if (row == ROW_ZOOM) {
        if (pressed[LEFT] && cfg_zoom > 100) cfg_zoom = cfg_zoom > 110 ? cfg_zoom - 10 : 100;
        if (pressed[RIGHT] && cfg_zoom < 160) cfg_zoom = cfg_zoom < 150 ? cfg_zoom + 10 : 160;
    }
    if (row == ROW_SOUND) {
        if (pressed[LEFT] && audio_volume > 0) audio_volume--;
        if (pressed[RIGHT] && audio_volume < 10) audio_volume++;
    }
    if (pressed[A] && row != ROW_SOUND && row != ROW_SHARP && row != ROW_ZOOM) {
        if (row == ROW_PLACE) { menu = 0; placing = 1; cx = 240; cy = cfg_view / 2; puts("menu: placing buttons"); }
        else if (row == ROW_HIDE) gl_hide = !gl_hide;
        else if (row == ROW_RENDER) cfg_high = !cfg_high;
        else if (row == ROW_RESET) { defaults(); own_jump = 0; gl_hide = 1; cfg_sharp = 2; cfg_zoom = ZOOM; cfg_high = 0; }
        else menu_close();
    } else if (pressed[B] || pressed[MENU]) menu_close();
}
void input_place_draw(void) {
    for (int i = 0; i < NB; i++) if (bind[i].on && i != LEFT && i != RIGHT) {
        char s[8]; int j = 0;
        for (; name[i][j] && j < 7; j++) s[j] = toupper((unsigned char)name[i][j]);
        s[j] = 0;
        int w = j * 12 + 4, x = bind[i].x - w / 2, y = bind[i].y + cfg_view - 320 - 9;
        x = x < 0 ? 0 : x + w > 480 ? 480 - w : x;
        gl_fill(x, y, w, 18, 0xff000000u);
        gl_text(x + 2, y + 1, s, 0xffffff40u);
    }
    gl_fill(8, 4, 464, 40, 0xff000000u);
    char title[48];
    snprintf(title, sizeof title, "%s: point, then press a button", mode_name[bind == layout[JUMP]]);
    gl_text(14, 6, title, 0xffffffffu);
    gl_text(14, 24, "D-pad: move   SELECT: save", 0xff80ff80u);
}
void input_menu_draw(void) {
    static const char *label[ROWS] = {"Set buttons on screen", "On-screen buttons", "Render", "Sharpness", "Fight zoom", "Sound volume", "Reset to defaults", "Save and close"};
    int top = (cfg_view - 320) / 2;
    gl_fill(0, 0, 480, cfg_view, 0xff101828u);
    gl_text(20, top + 20, "SETTINGS", 0xffffd040u);
    for (int i = 0; i < ROWS; i++) {
        int y = top + 56 + i * 25;
        if (i == row) gl_fill(12, y - 2, 456, 22, 0xff2c4a80u);
        gl_text(20, y, label[i], 0xffffffffu);
        char value[16] = "";
        if (i == ROW_PLACE) strcpy(value, mode_name[bind == layout[JUMP]]);
        else if (i == ROW_HIDE) strcpy(value, gl_hide ? "HIDDEN" : "SHOWN");
        else if (i == ROW_RENDER) strcpy(value, cfg_high ? "HIGH" : "NORMAL");
        else if (i == ROW_SHARP) strcpy(value, cfg_sharp == 0 ? "OFF" : cfg_sharp == 1 ? "CLEAN" : "SHARP");
        else if (i == ROW_ZOOM) snprintf(value, sizeof value, "%d%%", cfg_zoom);
        else if (i == ROW_SOUND) snprintf(value, sizeof value, "%d", audio_volume);
        gl_text(330, y, value, 0xff80ff80u);
    }
    gl_text(20, top + 260, "To set buttons, open this in that mode", 0xffa0a8b8u);
    gl_text(20, top + 290, "A: choose   B: save and close", 0xffa0a8b8u);
}

int input_frame(float dt, touch_fn touch) {
    struct input_event ev;
    while (fd >= 0 && read(fd, &ev, sizeof ev) == sizeof ev)
        if (ev.type == EV_KEY) input_key(ev.code, ev.value);
    int on[NB], flags = 0;
    for (int i = 0; i < NB; i++) { on[i] = (held[i] || latch[i]) && !blocked[i]; latch[i] = 0; }

    if (on[START] && on[SELECT]) { input_release(touch); return IN_QUIT; }
    if (!menu && !placing) bind = layout[gl_jump() ? JUMP : FIGHT];   /* kept while the menu is open */
    if (placing) {
        move_cursor(on, dt);
        for (int i = 0; i < NB; i++) if (pressed[i] && placeable(i)) place(i);
        if (pressed[SELECT] || pressed[MENU]) { if (bind == layout[JUMP]) own_jump = 1; placing = 0; game = 1; menu_close(); puts("mode: game"); }
    } else if (menu) menu_keys();
    else if (pressed[MENU] || (on[SELECT] && pressed[Y])) { input_release(touch); menu = 1; row = combo = 0; puts("menu: open"); }
    box_keys = pressed[UP] | pressed[DOWN] << 1 | pressed[A] << 2;
    memset(pressed, 0, sizeof pressed);
    if (placing) return IN_PLACE;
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
        move_cursor(on, dt);
        int began = 1;
        for (int i = 0; i < SLOTS; i++) if (slot[i].used && slot[i].src == SRC_CURSOR) began = 0;
        if (on[A] && began) printf("tap %d %d\n", (int)cx, (int)cy);
        gl_clamp(&cx, &cy);
        float tx = (int)cx, ty = (int)cy;
        gl_unmove(&tx, &ty);
        want(SRC_CURSOR, on[A], tx, ty, touch);
    } else {
        /* the game keeps its controls at the bottom edge, so positions move down with a taller view */
        for (int i = 0; i < NB; i++)
            want(i, bind[i].on && on[i], bind[i].x, bind[i].y + cfg_view - 320, touch);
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
int input_cursor(int *x, int *y) { *x = cx; *y = cy; return placing || !game; }
