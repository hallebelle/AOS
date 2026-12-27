/* Where the game's own camera stops, read from its memory. Offsets are from the armeabi library of
 * com.miniclip.angerofstick2 1.1, function bzStateGame::Scroll: it keeps the player between x 230 and
 * 250 by moving the camera, except when the map tile 40 px left or 500 px right of the camera, on the
 * player's row, is 52 (end of the map). */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include "shims.h"
#define TILE   0x30c18                 /* int: tile size in pixels */
#define WHO    0x30c1c                 /* int: which character the camera follows */
#define CAM_X  0x30c2c                 /* float */
#define CAM_Y  0x30c30                 /* float */
#define MAN_Y  0x41444                 /* float, one record of MAN_SIZE bytes per character */
#define MAN_SIZE 1708
#define MAP    0x712bc                 /* int[column][125] */
#define END    52

static char *game;                     /* set each time the game draws a fight frame */

static int geti(int at) { int v; memcpy(&v, game + at, 4); return v; }
static float getf(int at) { float v; memcpy(&v, game + at, 4); return v; }

/* Makes bzStateGame::draw note its object first: its two opening instructions move to a small stub. */
void camera_install(void) {
    uint32_t *fn = lib_symbol("_ZN11bzStateGame4drawEv");
    if (!fn || fn[0] >> 16 != 0xe92d || fn[1] >> 16 != 0xe28d) { puts("camera: unknown game version, view stays centred"); return; }
    uint32_t *s = mmap(0, 4096, PROT_READ|PROT_WRITE|PROT_EXEC, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0);
    if (s == MAP_FAILED) return;
    s[0] = 0xe59fc00c;                 /* ldr ip, =game */
    s[1] = 0xe58c0000;                 /* str r0, [ip] */
    s[2] = fn[0];
    s[3] = fn[1];
    s[4] = 0xe59ff000;                 /* ldr pc, =fn+2 */
    s[5] = (uintptr_t)&game;
    s[6] = (uintptr_t)(fn + 2);
    fn[0] = 0xe51ff004;                /* ldr pc, =s */
    fn[1] = (uintptr_t)s;
    __builtin___clear_cache((char *)s, (char *)(s + 7));
    __builtin___clear_cache((char *)fn, (char *)(fn + 2));
    puts("camera: reading the game's map end");
}
static int is_end(float x, int row, int tile) {
    int col = (int)x / tile;
    return x >= 0 && col < 1400 && row >= 0 && row < 125 && geti(MAP + col * 500 + row * 4) == END;
}
/* -1 the camera is stopped at the left end, 1 at the right end, 0 elsewhere. It stays at an end until
 * the camera has moved 32 px away, so jumping (another row) or a small step cannot flip it. */
int camera_end(void) {
    static int side; static float at;
    if (!game) return side;            /* no fight frame drawn: no change */
    int tile = geti(TILE), who = geti(WHO), was = side;
    if (tile < 8 || tile > 256 || who < 0 || who >= 100) { game = 0; return side = 0; }
    float cam = getf(CAM_X), y = getf(MAN_Y + who * MAN_SIZE) + getf(CAM_Y);
    if (side && fabsf(cam - at) > 32) side = 0;
    if (!side) {
        int row = (int)y / tile;
        side = is_end(cam + 500, row, tile) ? 1 : is_end(cam - 40, row, tile) ? -1 : 0;
        at = cam;
    }
    if (side != was) printf("camera: end %d at %.0f\n", side, cam);
    game = 0;
    return side;
}
