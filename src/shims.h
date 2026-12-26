#include <stdint.h>
uintptr_t lookup_shim(const char *name);
uintptr_t lookup_compat(const char *name);
uintptr_t lookup_gl(const char *name);
void *lib_symbol(const char *name);
void jni_init(void);
extern void *jni_env, *jni_vm;
void boot(const char *apk, int frames);
void crash_handler(void);
void gl_present(void);
void gl_dump(const char *path);
void gl_cursor(int x, int y);
