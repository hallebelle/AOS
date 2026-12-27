/* Sound: a small mixer that feeds OnionOS's audioserver through its FIFO. */
extern int audio_volume;                 /* 0..10, set in the menu */
void audio_init(const char *apk);
void audio_pause(int on);
void audio_close(void);
int audio_preload(const char *name);     /* returns a sound id, 0 = not available */
int audio_play(int sound, float pitch, float pan, int loop, float gain);   /* returns a handle for stop */
void audio_stop(int handle);             /* 0 = all effects */
void audio_music(const char *name, int loop);   /* 0 = stop */
void audio_music_pause(int on);
