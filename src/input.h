/* Buttons -> fake touches, and the settings menu. Coordinates are game pixels, 0,0 = top left. */
#include <stdint.h>
enum { TOUCH_BEGIN, TOUCH_MOVE, TOUCH_END };
typedef void (*touch_fn)(int type, int id, float x, float y);
#define IN_QUIT 1
#define IN_SHOT 2
#define IN_MENU 4                             /* the menu is open: draw it instead of the game */
#define IN_PLACE 8                            /* buttons are being placed on the frozen game screen */
void input_config(const char *path);          /* controls.cfg, then settings.cfg beside it */
int input_open(const char *dev);              /* 0 = ok */
void input_key(int code, int value);
int input_frame(float dt, touch_fn touch);    /* reads the device, returns IN_* flags */
void input_release(touch_fn touch);
int input_cursor(int *x, int *y);             /* 1 if the cursor should be drawn */
void input_menu_draw(void);
void input_place_draw(void);
void input_modal(int on);                     /* a message box is up: no touches reach the game */
int input_box_keys(void);                     /* new presses: 1 up, 2 down, 4 A */
extern float cfg_fps;   /* "fps N" in controls.cfg, 0 = follow the game */
extern int cfg_fill;    /* "fill 0/1" in controls.cfg */
extern int cfg_view;    /* "view 320/360": height of the screen given to the game */
/* gl.c */
extern int cfg_high;    /* 1 = draw at 640x480 instead of 480x360 */
extern int cfg_sharp;   /* 0 off, 1 clean, 2 sharp: the picture filter in gl.c */
extern int cfg_zoom;    /* percent the picture is enlarged in a fight */
extern int gl_hide;     /* 1 = do not draw the game's on-screen controls */
int gl_jump(void);      /* 1 while a jump mode game is on screen */
void gl_clamp(float *x, float *y);           /* keep the pointer on the visible part */
void gl_unmove(float *x, float *y);          /* shown position -> the game's position */
void gl_fill(int x, int y, int w, int h, uint32_t c);
void gl_text(int x, int y, const char *s, uint32_t c);
void gl_snapshot(int restore);                /* save or bring back the current picture */
