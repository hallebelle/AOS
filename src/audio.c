/* OnionOS: audioserver owns the sound chip and reads S16LE stereo 48 kHz from a FIFO. The program
 * that normally writes there (libpadsp.so) cannot be preloaded into a static binary, so write directly.
 * WAV files are read from the APK. Never stop audioserver. */
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <zlib.h>
#include "audio.h"

#define RATE 48000
#define CHUNK 480                  /* frames: 10 ms, below PIPE_BUF so a write is all or nothing */
#define QUEUED (CHUNK * 4 * 8)     /* at most 80 ms waiting in the pipe, to keep the delay short */
#define SOUNDS 128
#define VOICES 12                  /* voice 0 is the music */

typedef struct { char *name; int16_t *pcm; uint32_t frames; int channels, rate; } Sound;
typedef struct { const Sound *s; uint64_t pos, step; int left, right, loop, handle, paused; } Voice;
static Sound sound[SOUNDS]; static int sounds;
static Voice voice[VOICES]; static int handles;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_t thread;
static int fd = -1, running, paused;
static char apk_path[256];
int audio_volume = 8;

static unsigned rd16(const unsigned char *p) { return p[0] | p[1] << 8; }
static unsigned rd32(const unsigned char *p) { return rd16(p) | (unsigned)rd16(p + 2) << 16; }

/* file name without folder and extension, so "sfx/hit.caf" finds "assets/hit.wav" */
static int stem(const char *s, int len, const char **start) {
    int a = len, b = len;
    while (a > 0 && s[a - 1] != '/') a--;
    while (b > a && s[b - 1] != '.') b--;
    *start = s + a;
    return (b > a ? b - 1 : len) - a;
}

/* returns the malloc'ed content of the .wav entry that matches name */
static unsigned char *apk_wav(const char *name, size_t *size) {
    FILE *f = fopen(apk_path, "rb");
    unsigned char tail[66000], h[46], *cd = 0, *out = 0, *in = 0;
    if (!f) { perror(apk_path); return 0; }
    fseek(f, 0, SEEK_END);
    long len = ftell(f), n = len < (long)sizeof tail ? len : (long)sizeof tail, e;
    fseek(f, len - n, SEEK_SET);
    if (fread(tail, 1, n, f) != (size_t)n) goto done;
    for (e = n - 22; e >= 0 && rd32(tail + e) != 0x06054b50; e--) {}
    if (e < 0) goto done;
    unsigned count = rd16(tail + e + 10), cdsize = rd32(tail + e + 12);
    cd = malloc(cdsize); fseek(f, rd32(tail + e + 16), SEEK_SET);
    if (!cd || fread(cd, 1, cdsize, f) != cdsize) goto done;
    const char *want, *have; int wl = stem(name, strlen(name), &want);
    unsigned char *p = cd;
    for (unsigned i = 0; i < count && p + 46 <= cd + cdsize; i++, p += 46 + rd16(p + 28) + rd16(p + 30) + rd16(p + 32)) {
        int nl = rd16(p + 28); const char *en = (char *)p + 46;
        if (nl < 4 || strncasecmp(en + nl - 4, ".wav", 4)) continue;
        if (stem(en, nl, &have) != wl || strncasecmp(have, want, wl)) continue;
        unsigned method = rd16(p + 10), csize = rd32(p + 20), usize = rd32(p + 24);
        fseek(f, rd32(p + 42), SEEK_SET);
        if (fread(h, 1, 30, f) != 30) break;
        fseek(f, rd16(h + 26) + rd16(h + 28), SEEK_CUR);
        in = malloc(csize); out = malloc(usize);
        if (!in || !out || fread(in, 1, csize, f) != csize) { free(out); out = 0; break; }
        if (method == 0 && usize == csize) memcpy(out, in, usize);
        else {
            z_stream z = {0}; z.next_in = in; z.avail_in = csize; z.next_out = out; z.avail_out = usize;
            int ok = inflateInit2(&z, -MAX_WBITS) == Z_OK && inflate(&z, Z_FINISH) == Z_STREAM_END;
            inflateEnd(&z);
            if (!ok) { free(out); out = 0; break; }
        }
        *size = usize;
        break;
    }
done:
    free(in); free(cd); fclose(f);
    return out;
}

/* PCM 8 or 16 bit, mono or stereo, any rate */
static int parse_wav(const unsigned char *d, size_t n, Sound *s) {
    if (n < 12 || memcmp(d, "RIFF", 4) || memcmp(d + 8, "WAVE", 4)) return 0;
    int format = 0, bits = 0;
    for (size_t p = 12; p + 8 <= n;) {
        size_t len = rd32(d + p + 4), left = n - p - 8;
        if (len > left) len = left;
        const unsigned char *c = d + p + 8;
        if (!memcmp(d + p, "fmt ", 4) && len >= 16) {
            format = rd16(c); s->channels = rd16(c + 2); s->rate = rd32(c + 4); bits = rd16(c + 14);
        } else if (!memcmp(d + p, "data", 4)) {
            if ((format != 1 && format != 0xfffe) || (bits != 8 && bits != 16) || s->channels < 1 || s->channels > 2 || s->rate <= 0) {
                printf("audio: unsupported WAV, format %d, %d bit, %d channels\n", format, bits, s->channels);
                return 0;
            }
            size_t count = len / (bits / 8);
            s->frames = count / s->channels;
            if (!s->frames || !(s->pcm = malloc(count * 2))) return 0;
            for (size_t i = 0; i < count; i++) s->pcm[i] = bits == 16 ? (int16_t)rd16(c + i * 2) : (int16_t)((c[i] - 128) * 256);
            return 1;
        }
        p += 8 + len + (len & 1);
    }
    return 0;
}

int audio_preload(const char *name) {
    if (fd < 0 || !name) return 0;
    for (int i = 0; i < sounds; i++) if (!strcmp(sound[i].name, name)) return sound[i].pcm ? i + 1 : 0;
    if (sounds == SOUNDS) return 0;
    Sound s = {0}; size_t n = 0;
    unsigned char *d = apk_wav(name, &n);
    if (!d || !parse_wav(d, n, &s)) printf("audio: cannot load '%s'\n", name);
    else printf("audio: %d = '%s', %d Hz, %d channels, %u frames\n", sounds + 1, name, s.rate, s.channels, s.frames);
    free(d);
    s.name = strdup(name);
    pthread_mutex_lock(&lock); sound[sounds] = s; pthread_mutex_unlock(&lock);
    sounds++;
    return s.pcm ? sounds : 0;
}

static float limit(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static void start(Voice *v, const Sound *s, float pitch, float pan, int loop, float gain) {
    pitch = pitch > 0 ? limit(pitch, 0.25f, 4) : 1;
    pan = limit(pan, -1, 1); gain = limit(gain, 0, 1);
    v->s = s; v->pos = 0; v->loop = loop; v->paused = 0; v->handle = ++handles;
    v->step = (uint64_t)((double)s->rate * pitch / RATE * 4294967296.0);
    v->left = 256 * gain * (pan > 0 ? 1 - pan : 1);
    v->right = 256 * gain * (pan < 0 ? 1 + pan : 1);
}

int audio_play(int id, float pitch, float pan, int loop, float gain) {
    if (id < 1 || id > sounds || !sound[id - 1].pcm) return 0;
    pthread_mutex_lock(&lock);
    Voice *v = 0;
    for (int i = 1; i < VOICES; i++) {        /* a free voice, else the oldest one that does not loop */
        if (!voice[i].s) { v = &voice[i]; break; }
        if (!voice[i].loop && (!v || voice[i].handle < v->handle)) v = &voice[i];
    }
    int handle = 0;
    if (v) { start(v, &sound[id - 1], pitch, pan, loop, gain); handle = v->handle; }
    pthread_mutex_unlock(&lock);
    return handle;
}
void audio_stop(int handle) {
    pthread_mutex_lock(&lock);
    for (int i = 1; i < VOICES; i++) if (!handle || voice[i].handle == handle) voice[i].s = 0;
    pthread_mutex_unlock(&lock);
}
void audio_music(const char *name, int loop) {
    int id = name ? audio_preload(name) : 0;
    pthread_mutex_lock(&lock);
    if (!id) voice[0].s = 0;
    else if (voice[0].s != &sound[id - 1]) start(&voice[0], &sound[id - 1], 1, 0, loop, 0.7f);
    pthread_mutex_unlock(&lock);
}
void audio_music_pause(int on) { pthread_mutex_lock(&lock); voice[0].paused = on; pthread_mutex_unlock(&lock); }
void audio_pause(int on) { paused = on; }

static void mix(int16_t *out) {
    static int32_t acc[CHUNK * 2];
    memset(acc, 0, sizeof acc);
    pthread_mutex_lock(&lock);
    for (int i = 0; !paused && i < VOICES; i++) {
        Voice *v = &voice[i];
        if (!v->s || v->paused) continue;
        const Sound *s = v->s;
        for (int f = 0; f < CHUNK; f++) {
            uint32_t at = v->pos >> 32;
            if (at >= s->frames) {
                if (!v->loop) { v->s = 0; break; }
                v->pos %= (uint64_t)s->frames << 32; at = v->pos >> 32;
            }
            const int16_t *p = s->pcm + at * s->channels;
            acc[f * 2] += p[0] * v->left >> 8;
            acc[f * 2 + 1] += p[s->channels - 1] * v->right >> 8;
            v->pos += v->step;
        }
    }
    pthread_mutex_unlock(&lock);
    for (int i = 0; i < CHUNK * 2; i++) {
        int x = acc[i] * audio_volume / 10;
        out[i] = x > 32767 ? 32767 : x < -32768 ? -32768 : x;
    }
}

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static void *feed(void *arg) {
    (void)arg;
    int16_t buf[CHUNK * 2];
    double sent = now();                       /* the time up to which sound has been written */
    while (running) {
        int waiting = 0;
        double t = now();
        if (sent < t) sent = t;
        /* both limits: what is in the pipe, and the clock in case the server buffers on its side */
        while (running && sent - t < 0.1 && !ioctl(fd, FIONREAD, &waiting) && waiting < QUEUED) {
            mix(buf);
            ssize_t r;
            do r = write(fd, buf, sizeof buf); while (r < 0 && errno == EINTR);
            if (r != sizeof buf) break;
            sent += (double)CHUNK / RATE;
        }
        usleep(10000);
    }
    return 0;
}

void audio_init(const char *apk) {
    const char *path = getenv("AOS2_AUDIO");
    if (!path) path = "/tmp/audio_fifo_server";
    snprintf(apk_path, sizeof apk_path, "%s", apk);
    fd = open(path, O_RDWR | O_NONBLOCK);     /* without O_CREAT: no audioserver, no sound */
    if (fd < 0) { printf("audio: %s: %s (no sound)\n", path, strerror(errno)); return; }
    running = 1;
    if (pthread_create(&thread, 0, feed, 0)) { running = 0; close(fd); fd = -1; return; }
    printf("audio: writing to %s\n", path);
}
void audio_close(void) {
    if (fd < 0) return;
    running = 0; pthread_join(thread, 0); close(fd); fd = -1;
}
