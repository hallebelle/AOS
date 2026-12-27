/* Buttons -> fake touches. Coordinates are game pixels: 480x320, 0,0 = top left. */
enum { TOUCH_BEGIN, TOUCH_MOVE, TOUCH_END };
typedef void (*touch_fn)(int type, int id, float x, float y);
#define IN_QUIT 1
#define IN_SHOT 2
void input_config(const char *path);
int input_open(const char *dev);              /* 0 = ok */
void input_key(int code, int value);
int input_frame(float dt, touch_fn touch);    /* reads the device, returns IN_* flags */
void input_release(touch_fn touch);
int input_cursor(int *x, int *y);             /* 1 if the cursor should be drawn */
extern float cfg_fps;   /* "fps N" in controls.cfg, 0 = follow the game */
extern int cfg_fill;    /* "fill 0/1" in controls.cfg */
extern int cfg_view;    /* "view 320/360": height of the screen given to the game */
