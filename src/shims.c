#define _GNU_SOURCE
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <errno.h>
#include "shims.h"
extern void r_abort(void) __asm__("abort");
extern void r_accept(void) __asm__("accept");
extern void r_access(void) __asm__("access");
extern void r_alarm(void) __asm__("alarm");
extern void r_atoi(void) __asm__("atoi");
extern void r_basename(void) __asm__("basename");
extern void r_bind(void) __asm__("bind");
extern void r_bsearch(void) __asm__("bsearch");
extern void r_bzero(void) __asm__("bzero");
extern void r_calloc(void) __asm__("calloc");
extern void r_chdir(void) __asm__("chdir");
extern void r_close(void) __asm__("close");
extern void r_connect(void) __asm__("connect");
extern void r_crc32(void) __asm__("crc32");
extern void r_ctime(void) __asm__("ctime");
extern void r_deflate(void) __asm__("deflate");
extern void r_deflateEnd(void) __asm__("deflateEnd");
extern void r_deflateInit2_(void) __asm__("deflateInit2_");
extern void r_deflateInit_(void) __asm__("deflateInit_");
extern void r_deflateReset(void) __asm__("deflateReset");
extern void r_dup2(void) __asm__("dup2");
extern void r_execve(void) __asm__("execve");
extern void r_exit(void) __asm__("exit");
extern void r_fcntl(void) __asm__("fcntl");
extern void r_fork(void) __asm__("fork");
extern void r_free(void) __asm__("free");
extern void r_freeaddrinfo(void) __asm__("freeaddrinfo");
extern void r_fsync(void) __asm__("fsync");
extern void r_ftruncate(void) __asm__("ftruncate");
extern void r_gai_strerror(void) __asm__("gai_strerror");
extern void r_getaddrinfo(void) __asm__("getaddrinfo");
extern void r_getcwd(void) __asm__("getcwd");
extern void r_getenv(void) __asm__("getenv");
extern void r_geteuid(void) __asm__("geteuid");
extern void r_getgrgid(void) __asm__("getgrgid");
extern void r_gethostbyaddr(void) __asm__("gethostbyaddr");
extern void r_gethostbyname(void) __asm__("gethostbyname");
extern void r_gethostname(void) __asm__("gethostname");
extern void r_getpeername(void) __asm__("getpeername");
extern void r_getpid(void) __asm__("getpid");
extern void r_getpwuid(void) __asm__("getpwuid");
extern void r_getsockname(void) __asm__("getsockname");
extern void r_getsockopt(void) __asm__("getsockopt");
extern void r_gettimeofday(void) __asm__("gettimeofday");
extern void r_getuid(void) __asm__("getuid");
extern void r_gmtime(void) __asm__("gmtime");
extern void r_gmtime_r(void) __asm__("gmtime_r");
extern void r_gzclose(void) __asm__("gzclose");
extern void r_gzopen(void) __asm__("gzopen");
extern void r_gzread(void) __asm__("gzread");
extern void r_inet_addr(void) __asm__("inet_addr");
extern void r_inet_ntoa(void) __asm__("inet_ntoa");
extern void r_inet_ntop(void) __asm__("inet_ntop");
extern void r_inet_pton(void) __asm__("inet_pton");
extern void r_inflate(void) __asm__("inflate");
extern void r_inflateEnd(void) __asm__("inflateEnd");
extern void r_inflateInit2_(void) __asm__("inflateInit2_");
extern void r_inflateInit_(void) __asm__("inflateInit_");
extern void r_inflateReset(void) __asm__("inflateReset");
extern void r_ioctl(void) __asm__("ioctl");
extern void r_isdigit(void) __asm__("isdigit");
extern void r_kill(void) __asm__("kill");
extern void r_listen(void) __asm__("listen");
extern void r_lrand48(void) __asm__("lrand48");
extern void r_lseek(void) __asm__("lseek");
extern void r_malloc(void) __asm__("malloc");
extern void r_memchr(void) __asm__("memchr");
extern void r_memcmp(void) __asm__("memcmp");
extern void r_memcpy(void) __asm__("memcpy");
extern void r_memmove(void) __asm__("memmove");
extern void r_memset(void) __asm__("memset");
extern void r_mkdir(void) __asm__("mkdir");
extern void r_mktime(void) __asm__("mktime");
extern void r_mmap(void) __asm__("mmap");
extern void r_munmap(void) __asm__("munmap");
extern void r_open(void) __asm__("open");
extern void r_perror(void) __asm__("perror");
extern void r_pipe(void) __asm__("pipe");
extern void r_poll(void) __asm__("poll");
extern void r_pthread_create(void) __asm__("pthread_create");
extern void r_pthread_getschedparam(void) __asm__("pthread_getschedparam");
extern void r_pthread_getspecific(void) __asm__("pthread_getspecific");
extern void r_pthread_key_create(void) __asm__("pthread_key_create");
extern void r_pthread_key_delete(void) __asm__("pthread_key_delete");
extern void r_pthread_once(void) __asm__("pthread_once");
extern void r_pthread_self(void) __asm__("pthread_self");
extern void r_pthread_setschedparam(void) __asm__("pthread_setschedparam");
extern void r_pthread_setspecific(void) __asm__("pthread_setspecific");
extern void r_putchar(void) __asm__("putchar");
extern void r_puts(void) __asm__("puts");
extern void r_qsort(void) __asm__("qsort");
extern void r_read(void) __asm__("read");
extern void r_readlink(void) __asm__("readlink");
extern void r_realloc(void) __asm__("realloc");
extern void r_recv(void) __asm__("recv");
extern void r_recvfrom(void) __asm__("recvfrom");
extern void r_remove(void) __asm__("remove");
extern void r_rename(void) __asm__("rename");
extern void r_rmdir(void) __asm__("rmdir");
extern void r_sched_get_priority_min(void) __asm__("sched_get_priority_min");
extern void r_select(void) __asm__("select");
extern void r_send(void) __asm__("send");
extern void r_sendto(void) __asm__("sendto");
extern void r_setlocale(void) __asm__("setlocale");
extern void r_setsockopt(void) __asm__("setsockopt");
extern void r_sleep(void) __asm__("sleep");
extern void r_snprintf(void) __asm__("snprintf");
extern void r_socket(void) __asm__("socket");
extern void r_sprintf(void) __asm__("sprintf");
extern void r_srand48(void) __asm__("srand48");
extern void r_sscanf(void) __asm__("sscanf");
extern void r_strcasecmp(void) __asm__("strcasecmp");
extern void r_strcat(void) __asm__("strcat");
extern void r_strchr(void) __asm__("strchr");
extern void r_strcmp(void) __asm__("strcmp");
extern void r_strcoll(void) __asm__("strcoll");
extern void r_strcpy(void) __asm__("strcpy");
extern void r_strdup(void) __asm__("strdup");
extern void r_strerror(void) __asm__("strerror");
extern void r_strftime(void) __asm__("strftime");
extern void r_strlen(void) __asm__("strlen");
extern void r_strncasecmp(void) __asm__("strncasecmp");
extern void r_strncat(void) __asm__("strncat");
extern void r_strncmp(void) __asm__("strncmp");
extern void r_strncpy(void) __asm__("strncpy");
extern void r_strrchr(void) __asm__("strrchr");
extern void r_strstr(void) __asm__("strstr");
extern void r_strtok(void) __asm__("strtok");
extern void r_strtok_r(void) __asm__("strtok_r");
extern void r_strtol(void) __asm__("strtol");
extern void r_strtoll(void) __asm__("strtoll");
extern void r_strtoul(void) __asm__("strtoul");
extern void r_strxfrm(void) __asm__("strxfrm");
extern void r_symlink(void) __asm__("symlink");
extern void r_time(void) __asm__("time");
extern void r_tolower(void) __asm__("tolower");
extern void r_toupper(void) __asm__("toupper");
extern void r_uncompress(void) __asm__("uncompress");
extern void r_usleep(void) __asm__("usleep");
extern void r_vprintf(void) __asm__("vprintf");
extern void r_vsprintf(void) __asm__("vsprintf");
extern void r_write(void) __asm__("write");
extern void r_writev(void) __asm__("writev");
extern void r_zError(void) __asm__("zError");
extern void r_zlibVersion(void) __asm__("zlibVersion");
extern void r_acosf(void) __asm__("acosf");
extern void r_asinf(void) __asm__("asinf");
extern void r_atan2f(void) __asm__("atan2f");
extern void r_ceil(void) __asm__("ceil");
extern void r_cos(void) __asm__("cos");
extern void r_cosf(void) __asm__("cosf");
extern void r_expf(void) __asm__("expf");
extern void r_floor(void) __asm__("floor");
extern void r_floorf(void) __asm__("floorf");
extern void r_fmaxf(void) __asm__("fmaxf");
extern void r_fmod(void) __asm__("fmod");
extern void r_fmodf(void) __asm__("fmodf");
extern void r_log(void) __asm__("log");
extern void r_logf(void) __asm__("logf");
extern void r_pow(void) __asm__("pow");
extern void r_powf(void) __asm__("powf");
extern void r_sin(void) __asm__("sin");
extern void r_sinf(void) __asm__("sinf");
extern void r_sqrt(void) __asm__("sqrt");
extern void r_sqrtf(void) __asm__("sqrtf");
extern void r_tanf(void) __asm__("tanf");
extern void r_strtod(void) __asm__("strtod");
extern void r___cxa_atexit(void) __asm__("__cxa_atexit");
extern void r___cxa_finalize(void) __asm__("__cxa_finalize");
extern void r___stack_chk_fail(void) __asm__("__stack_chk_fail");
extern void r___stack_chk_guard(void) __asm__("__stack_chk_guard");
extern void r_environ(void) __asm__("environ");
extern void r___aeabi_d2f(void) __asm__("__aeabi_d2f");
extern void r___aeabi_d2iz(void) __asm__("__aeabi_d2iz");
extern void r___aeabi_d2lz(void) __asm__("__aeabi_d2lz");
extern void r___aeabi_d2uiz(void) __asm__("__aeabi_d2uiz");
extern void r___aeabi_d2ulz(void) __asm__("__aeabi_d2ulz");
extern void r___aeabi_dadd(void) __asm__("__aeabi_dadd");
extern void r___aeabi_dcmpeq(void) __asm__("__aeabi_dcmpeq");
extern void r___aeabi_dcmpge(void) __asm__("__aeabi_dcmpge");
extern void r___aeabi_dcmpgt(void) __asm__("__aeabi_dcmpgt");
extern void r___aeabi_dcmple(void) __asm__("__aeabi_dcmple");
extern void r___aeabi_dcmplt(void) __asm__("__aeabi_dcmplt");
extern void r___aeabi_dcmpun(void) __asm__("__aeabi_dcmpun");
extern void r___aeabi_ddiv(void) __asm__("__aeabi_ddiv");
extern void r___aeabi_dmul(void) __asm__("__aeabi_dmul");
extern void r___aeabi_dsub(void) __asm__("__aeabi_dsub");
extern void r___aeabi_f2d(void) __asm__("__aeabi_f2d");
extern void r___aeabi_f2iz(void) __asm__("__aeabi_f2iz");
extern void r___aeabi_f2lz(void) __asm__("__aeabi_f2lz");
extern void r___aeabi_f2ulz(void) __asm__("__aeabi_f2ulz");
extern void r___aeabi_fadd(void) __asm__("__aeabi_fadd");
extern void r___aeabi_fcmpeq(void) __asm__("__aeabi_fcmpeq");
extern void r___aeabi_fcmpge(void) __asm__("__aeabi_fcmpge");
extern void r___aeabi_fcmpgt(void) __asm__("__aeabi_fcmpgt");
extern void r___aeabi_fcmple(void) __asm__("__aeabi_fcmple");
extern void r___aeabi_fcmplt(void) __asm__("__aeabi_fcmplt");
extern void r___aeabi_fcmpun(void) __asm__("__aeabi_fcmpun");
extern void r___aeabi_fdiv(void) __asm__("__aeabi_fdiv");
extern void r___aeabi_fmul(void) __asm__("__aeabi_fmul");
extern void r___aeabi_fsub(void) __asm__("__aeabi_fsub");
extern void r___aeabi_i2d(void) __asm__("__aeabi_i2d");
extern void r___aeabi_i2f(void) __asm__("__aeabi_i2f");
extern void r___aeabi_idiv(void) __asm__("__aeabi_idiv");
extern void r___aeabi_idivmod(void) __asm__("__aeabi_idivmod");
extern void r___aeabi_l2d(void) __asm__("__aeabi_l2d");
extern void r___aeabi_l2f(void) __asm__("__aeabi_l2f");
extern void r___aeabi_ldivmod(void) __asm__("__aeabi_ldivmod");
extern void r___aeabi_lmul(void) __asm__("__aeabi_lmul");
extern void r___aeabi_ui2d(void) __asm__("__aeabi_ui2d");
extern void r___aeabi_ui2f(void) __asm__("__aeabi_ui2f");
extern void r___aeabi_uidiv(void) __asm__("__aeabi_uidiv");
extern void r___aeabi_uidivmod(void) __asm__("__aeabi_uidivmod");
extern void r___aeabi_ul2d(void) __asm__("__aeabi_ul2d");
extern void r___aeabi_ul2f(void) __asm__("__aeabi_ul2f");
extern void r___aeabi_uldivmod(void) __asm__("__aeabi_uldivmod");
extern void r___aeabi_unwind_cpp_pr0(void) __asm__("__aeabi_unwind_cpp_pr0");
extern void r___aeabi_unwind_cpp_pr1(void) __asm__("__aeabi_unwind_cpp_pr1");

/* bionic pthread objects are one word: keep a pointer to the real one in it */
static pthread_mutex_t big = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t *mx(void **p) {
    pthread_mutex_lock(&big);
    if ((uintptr_t)*p < 0x10000) {
        pthread_mutexattr_t a; pthread_mutexattr_init(&a);
        if ((uintptr_t)*p & 0x4000) pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE);
        pthread_mutex_t *m = malloc(sizeof *m); pthread_mutex_init(m, &a); *p = m;
    }
    pthread_mutex_unlock(&big); return *p;
}
static pthread_cond_t *cv(void **p) {
    pthread_mutex_lock(&big);
    if (!*p) { pthread_cond_t *c = malloc(sizeof *c); pthread_cond_init(c, 0); *p = c; }
    pthread_mutex_unlock(&big); return *p;
}
static int m_init(void **p, const int *attr) { *p = (void *)(uintptr_t)(attr && *attr == 1 ? 0x4000 : 0); return 0; }
static int m_destroy(void **p) { *p = 0; return 0; }
static int m_lock(void **p) { return pthread_mutex_lock(mx(p)); }
static int m_try(void **p) { return pthread_mutex_trylock(mx(p)); }
static int m_unlock(void **p) { return pthread_mutex_unlock(mx(p)); }
static int c_init(void **p, const void *a) { (void)a; *p = 0; return 0; }
static int c_destroy(void **p) { *p = 0; return 0; }
static int c_broadcast(void **p) { return pthread_cond_broadcast(cv(p)); }
static int c_signal(void **p) { return pthread_cond_signal(cv(p)); }
static int c_wait(void **c, void **m) { return pthread_cond_wait(cv(c), mx(m)); }
static int c_timed(void **c, void **m, const struct timespec *t) { return pthread_cond_timedwait(cv(c), mx(m), t); }
static int logp(int prio, const char *tag, const char *fmt, ...) {
    va_list a; va_start(a, fmt); printf("[%s] ", tag); vprintf(fmt, a); putchar('\n'); va_end(a); return prio;
}
static int *err(void) { return &errno; }
static unsigned page_size = 4096;

static const struct { const char *n; void *f; } tab[] = {
  {"abort", (void *)r_abort},
  {"accept", (void *)r_accept},
  {"access", (void *)r_access},
  {"alarm", (void *)r_alarm},
  {"atoi", (void *)r_atoi},
  {"basename", (void *)r_basename},
  {"bind", (void *)r_bind},
  {"bsearch", (void *)r_bsearch},
  {"bzero", (void *)r_bzero},
  {"calloc", (void *)r_calloc},
  {"chdir", (void *)r_chdir},
  {"close", (void *)r_close},
  {"connect", (void *)r_connect},
  {"crc32", (void *)r_crc32},
  {"ctime", (void *)r_ctime},
  {"deflate", (void *)r_deflate},
  {"deflateEnd", (void *)r_deflateEnd},
  {"deflateInit2_", (void *)r_deflateInit2_},
  {"deflateInit_", (void *)r_deflateInit_},
  {"deflateReset", (void *)r_deflateReset},
  {"dup2", (void *)r_dup2},
  {"execve", (void *)r_execve},
  {"exit", (void *)r_exit},
  {"fcntl", (void *)r_fcntl},
  {"fork", (void *)r_fork},
  {"free", (void *)r_free},
  {"freeaddrinfo", (void *)r_freeaddrinfo},
  {"fsync", (void *)r_fsync},
  {"ftruncate", (void *)r_ftruncate},
  {"gai_strerror", (void *)r_gai_strerror},
  {"getaddrinfo", (void *)r_getaddrinfo},
  {"getcwd", (void *)r_getcwd},
  {"getenv", (void *)r_getenv},
  {"geteuid", (void *)r_geteuid},
  {"getgrgid", (void *)r_getgrgid},
  {"gethostbyaddr", (void *)r_gethostbyaddr},
  {"gethostbyname", (void *)r_gethostbyname},
  {"gethostname", (void *)r_gethostname},
  {"getpeername", (void *)r_getpeername},
  {"getpid", (void *)r_getpid},
  {"getpwuid", (void *)r_getpwuid},
  {"getsockname", (void *)r_getsockname},
  {"getsockopt", (void *)r_getsockopt},
  {"gettimeofday", (void *)r_gettimeofday},
  {"getuid", (void *)r_getuid},
  {"gmtime", (void *)r_gmtime},
  {"gmtime_r", (void *)r_gmtime_r},
  {"gzclose", (void *)r_gzclose},
  {"gzopen", (void *)r_gzopen},
  {"gzread", (void *)r_gzread},
  {"inet_addr", (void *)r_inet_addr},
  {"inet_ntoa", (void *)r_inet_ntoa},
  {"inet_ntop", (void *)r_inet_ntop},
  {"inet_pton", (void *)r_inet_pton},
  {"inflate", (void *)r_inflate},
  {"inflateEnd", (void *)r_inflateEnd},
  {"inflateInit2_", (void *)r_inflateInit2_},
  {"inflateInit_", (void *)r_inflateInit_},
  {"inflateReset", (void *)r_inflateReset},
  {"ioctl", (void *)r_ioctl},
  {"isdigit", (void *)r_isdigit},
  {"kill", (void *)r_kill},
  {"listen", (void *)r_listen},
  {"lrand48", (void *)r_lrand48},
  {"lseek", (void *)r_lseek},
  {"malloc", (void *)r_malloc},
  {"memchr", (void *)r_memchr},
  {"memcmp", (void *)r_memcmp},
  {"memcpy", (void *)r_memcpy},
  {"memmove", (void *)r_memmove},
  {"memset", (void *)r_memset},
  {"mkdir", (void *)r_mkdir},
  {"mktime", (void *)r_mktime},
  {"mmap", (void *)r_mmap},
  {"munmap", (void *)r_munmap},
  {"open", (void *)r_open},
  {"perror", (void *)r_perror},
  {"pipe", (void *)r_pipe},
  {"poll", (void *)r_poll},
  {"pthread_create", (void *)r_pthread_create},
  {"pthread_getschedparam", (void *)r_pthread_getschedparam},
  {"pthread_getspecific", (void *)r_pthread_getspecific},
  {"pthread_key_create", (void *)r_pthread_key_create},
  {"pthread_key_delete", (void *)r_pthread_key_delete},
  {"pthread_once", (void *)r_pthread_once},
  {"pthread_self", (void *)r_pthread_self},
  {"pthread_setschedparam", (void *)r_pthread_setschedparam},
  {"pthread_setspecific", (void *)r_pthread_setspecific},
  {"putchar", (void *)r_putchar},
  {"puts", (void *)r_puts},
  {"qsort", (void *)r_qsort},
  {"read", (void *)r_read},
  {"readlink", (void *)r_readlink},
  {"realloc", (void *)r_realloc},
  {"recv", (void *)r_recv},
  {"recvfrom", (void *)r_recvfrom},
  {"remove", (void *)r_remove},
  {"rename", (void *)r_rename},
  {"rmdir", (void *)r_rmdir},
  {"sched_get_priority_min", (void *)r_sched_get_priority_min},
  {"select", (void *)r_select},
  {"send", (void *)r_send},
  {"sendto", (void *)r_sendto},
  {"setlocale", (void *)r_setlocale},
  {"setsockopt", (void *)r_setsockopt},
  {"sleep", (void *)r_sleep},
  {"snprintf", (void *)r_snprintf},
  {"socket", (void *)r_socket},
  {"sprintf", (void *)r_sprintf},
  {"srand48", (void *)r_srand48},
  {"sscanf", (void *)r_sscanf},
  {"strcasecmp", (void *)r_strcasecmp},
  {"strcat", (void *)r_strcat},
  {"strchr", (void *)r_strchr},
  {"strcmp", (void *)r_strcmp},
  {"strcoll", (void *)r_strcoll},
  {"strcpy", (void *)r_strcpy},
  {"strdup", (void *)r_strdup},
  {"strerror", (void *)r_strerror},
  {"strftime", (void *)r_strftime},
  {"strlen", (void *)r_strlen},
  {"strncasecmp", (void *)r_strncasecmp},
  {"strncat", (void *)r_strncat},
  {"strncmp", (void *)r_strncmp},
  {"strncpy", (void *)r_strncpy},
  {"strrchr", (void *)r_strrchr},
  {"strstr", (void *)r_strstr},
  {"strtok", (void *)r_strtok},
  {"strtok_r", (void *)r_strtok_r},
  {"strtol", (void *)r_strtol},
  {"strtoll", (void *)r_strtoll},
  {"strtoul", (void *)r_strtoul},
  {"strxfrm", (void *)r_strxfrm},
  {"symlink", (void *)r_symlink},
  {"time", (void *)r_time},
  {"tolower", (void *)r_tolower},
  {"toupper", (void *)r_toupper},
  {"uncompress", (void *)r_uncompress},
  {"usleep", (void *)r_usleep},
  {"vprintf", (void *)r_vprintf},
  {"vsprintf", (void *)r_vsprintf},
  {"write", (void *)r_write},
  {"writev", (void *)r_writev},
  {"zError", (void *)r_zError},
  {"zlibVersion", (void *)r_zlibVersion},
  {"acosf", (void *)r_acosf},
  {"asinf", (void *)r_asinf},
  {"atan2f", (void *)r_atan2f},
  {"ceil", (void *)r_ceil},
  {"cos", (void *)r_cos},
  {"cosf", (void *)r_cosf},
  {"expf", (void *)r_expf},
  {"floor", (void *)r_floor},
  {"floorf", (void *)r_floorf},
  {"fmaxf", (void *)r_fmaxf},
  {"fmod", (void *)r_fmod},
  {"fmodf", (void *)r_fmodf},
  {"log", (void *)r_log},
  {"logf", (void *)r_logf},
  {"pow", (void *)r_pow},
  {"powf", (void *)r_powf},
  {"sin", (void *)r_sin},
  {"sinf", (void *)r_sinf},
  {"sqrt", (void *)r_sqrt},
  {"sqrtf", (void *)r_sqrtf},
  {"tanf", (void *)r_tanf},
  {"strtod", (void *)r_strtod},
  {"__cxa_atexit", (void *)r___cxa_atexit},
  {"__cxa_finalize", (void *)r___cxa_finalize},
  {"__stack_chk_fail", (void *)r___stack_chk_fail},
  {"__stack_chk_guard", (void *)r___stack_chk_guard},
  {"environ", (void *)r_environ},
  {"__aeabi_d2f", (void *)r___aeabi_d2f},
  {"__aeabi_d2iz", (void *)r___aeabi_d2iz},
  {"__aeabi_d2lz", (void *)r___aeabi_d2lz},
  {"__aeabi_d2uiz", (void *)r___aeabi_d2uiz},
  {"__aeabi_d2ulz", (void *)r___aeabi_d2ulz},
  {"__aeabi_dadd", (void *)r___aeabi_dadd},
  {"__aeabi_dcmpeq", (void *)r___aeabi_dcmpeq},
  {"__aeabi_dcmpge", (void *)r___aeabi_dcmpge},
  {"__aeabi_dcmpgt", (void *)r___aeabi_dcmpgt},
  {"__aeabi_dcmple", (void *)r___aeabi_dcmple},
  {"__aeabi_dcmplt", (void *)r___aeabi_dcmplt},
  {"__aeabi_dcmpun", (void *)r___aeabi_dcmpun},
  {"__aeabi_ddiv", (void *)r___aeabi_ddiv},
  {"__aeabi_dmul", (void *)r___aeabi_dmul},
  {"__aeabi_dsub", (void *)r___aeabi_dsub},
  {"__aeabi_f2d", (void *)r___aeabi_f2d},
  {"__aeabi_f2iz", (void *)r___aeabi_f2iz},
  {"__aeabi_f2lz", (void *)r___aeabi_f2lz},
  {"__aeabi_f2ulz", (void *)r___aeabi_f2ulz},
  {"__aeabi_fadd", (void *)r___aeabi_fadd},
  {"__aeabi_fcmpeq", (void *)r___aeabi_fcmpeq},
  {"__aeabi_fcmpge", (void *)r___aeabi_fcmpge},
  {"__aeabi_fcmpgt", (void *)r___aeabi_fcmpgt},
  {"__aeabi_fcmple", (void *)r___aeabi_fcmple},
  {"__aeabi_fcmplt", (void *)r___aeabi_fcmplt},
  {"__aeabi_fcmpun", (void *)r___aeabi_fcmpun},
  {"__aeabi_fdiv", (void *)r___aeabi_fdiv},
  {"__aeabi_fmul", (void *)r___aeabi_fmul},
  {"__aeabi_fsub", (void *)r___aeabi_fsub},
  {"__aeabi_i2d", (void *)r___aeabi_i2d},
  {"__aeabi_i2f", (void *)r___aeabi_i2f},
  {"__aeabi_idiv", (void *)r___aeabi_idiv},
  {"__aeabi_idivmod", (void *)r___aeabi_idivmod},
  {"__aeabi_l2d", (void *)r___aeabi_l2d},
  {"__aeabi_l2f", (void *)r___aeabi_l2f},
  {"__aeabi_ldivmod", (void *)r___aeabi_ldivmod},
  {"__aeabi_lmul", (void *)r___aeabi_lmul},
  {"__aeabi_ui2d", (void *)r___aeabi_ui2d},
  {"__aeabi_ui2f", (void *)r___aeabi_ui2f},
  {"__aeabi_uidiv", (void *)r___aeabi_uidiv},
  {"__aeabi_uidivmod", (void *)r___aeabi_uidivmod},
  {"__aeabi_ul2d", (void *)r___aeabi_ul2d},
  {"__aeabi_ul2f", (void *)r___aeabi_ul2f},
  {"__aeabi_uldivmod", (void *)r___aeabi_uldivmod},
  {"__aeabi_unwind_cpp_pr0", (void *)r___aeabi_unwind_cpp_pr0},
  {"__aeabi_unwind_cpp_pr1", (void *)r___aeabi_unwind_cpp_pr1},
  {"pthread_mutex_init", (void *)&m_init},
  {"pthread_mutex_destroy", (void *)&m_destroy},
  {"pthread_mutex_lock", (void *)&m_lock},
  {"pthread_mutex_trylock", (void *)&m_try},
  {"pthread_mutex_unlock", (void *)&m_unlock},
  {"pthread_cond_init", (void *)&c_init},
  {"pthread_cond_destroy", (void *)&c_destroy},
  {"pthread_cond_broadcast", (void *)&c_broadcast},
  {"pthread_cond_signal", (void *)&c_signal},
  {"pthread_cond_wait", (void *)&c_wait},
  {"pthread_cond_timedwait", (void *)&c_timed},
  {"__android_log_print", (void *)&logp},
  {"__errno", (void *)&err},
  {"__page_size", (void *)&page_size},
};
uintptr_t lookup_shim(const char *name) {
    for (unsigned i = 0; i < sizeof tab / sizeof *tab; i++)
        if (!strcmp(tab[i].n, name)) return (uintptr_t)tab[i].f;
    return 0;
}
