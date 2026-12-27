#include <stdint.h>
uintptr_t lookup_shim(const char *name);
uintptr_t lookup_compat(const char *name);
uintptr_t lookup_gl(const char *name);
void *lib_symbol(const char *name);
void lib_list(const char *prefix);
extern int gl_trace;
void jni_init(void);
extern void *jni_env, *jni_vm;
void boot(const char *apk, int frames);
void crash_handler(void);
void gl_present(void);
#define ZOOM 140                   /* in a fight: percent the picture is enlarged */
extern int gl_walk;                /* direction held: -1 left, 1 right */
extern int gl_zoom;                /* ZOOM, or 100 while our own menus are drawn */
void gl_close(void);
void gl_restore_screen(void);
void gl_dump(const char *path);
void gl_cursor(int x, int y);
