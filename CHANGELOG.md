# Anger of Stick 2 → Miyoo Mini V4 (OnionOS): changelog and handoff

## To continue with a new AI chat
Upload this project zip, your own APK, and the latest `log.txt`, then say:
"Read CHANGELOG.md and continue from Next steps."

## Goal
Run the Android game natively on the device with a custom so-loader (no Android, no source code).
Screen output must be rotated 180°. Build through GitHub Actions. Personal use: never commit or share the APK or game assets.

## Device (from the owner and the device log)
- Miyoo Mini V4, OnionOS. SigmaStar SSD202D, dual Cortex-A7, 128 MB RAM, no 3D GPU.
- Framebuffer reports **640x480 32bpp**, yoffset 0. The V4 panel is listed as 750x560, so earlier 750x500 scaling plans are replaced: render 480x320, scale to 640x427, bars about 26 px top and bottom.
- BusyBox 1.20.2 `unzip` has no `-j`.

## APK analysis (com.miniclip.angerofstick2 1.1, armeabi only)
- All logic is in `lib/armeabi/libangerofstick2.so` (6 MB, soft-float, stripped, dynamic symbols present).
- Objective-C cocos2d v1.0.0 (iPhone code wrapped by Miniclip). Needs libc, libm, libz, libstdc++, libdl, liblog, GLESv1_CM.
- Assets: 939 PNG (max about 480x320, about 25 MB as RGBA), 49 WAV, `assets/config.ini`.
- Java bridge: `Java_com_miniclip_nativeJNI_CocoJNI_*` exports plus `JNI_OnLoad`; Java class path `com/miniclip/nativeJNI/cocojava`. Relevant: MsetAPKPath, MsetFilesPath, MdisplayInfo, MnativeInitBitmap, Mrun, Mrender, MtouchesBegin/Move/End, Mpause/Mresume.
- GL calls: fixed-function 2D (vertex/color/texcoord arrays, DrawArrays/DrawElements, matrix stack, blending, scissor, compressed textures).

## History
### 1. Feasibility
Analysed the APK; chose so-loader plus software GLES1 renderer.
### 2. Milestone 1
- `src/loader.c`: loads ELF, applies relocations, logs unresolved imports with stubs (their return value is not meaningful), runs constructors with `--init`.
- `src/shims.c`: pass-through libc/libm/zlib/EABI table, wrappers for bionic one-word pthread mutex/cond, `__android_log_print`, `__errno`, `__page_size`. (Generated once by a script; now edit directly.)
- `src/screen.c`: 180° rotated framebuffer test (`--screen`).
- Static armel (softfp) build, so ABI matches the game and device glibc version does not matter much. Static-link warnings for getaddrinfo/getpwuid etc. are expected.
- `.github/workflows/build.yml` (builds zlib 1.3.1, packages `App/AngerOfStick2`), `Makefile`, `onion/`.
- qemu-arm test: all 467 constructors ran, 101 unresolved relocations.
### 3. First device run
- Screen test correct: red top left, blue bottom right. **180° rotation confirmed.**
- Library extraction failed (`unzip -j` unsupported), so the loader did not load the game on the device.
- Fixed in `onion/launch.sh` with `unzip -p`. **Not yet retested on the device.**

## Unresolved imports
- bionic data/functions: `__sF _ctype_ _tolower_tab_ __fpclassifyd __signbit __wait4 bsd_signal`
- stdio/files: `fopen fclose fdopen fread fwrite fseek ftell fflush fgets fputc fputs fscanf getc putc ungetc rewind setvbuf vfprintf stat fstat lstat opendir readdir closedir strerror_r`
- jumps/signals: `setjmp longjmp sigsetjmp siglongjmp sigaction` (bionic buffer sizes differ from glibc; do not pass through)
- unwinding: `_Unwind_* __gnu_unwind_frame`
- dl: `dlopen dlsym dlclose dlerror`
- all `gl*` functions

## Next steps
1. Retest on device: expect `constructors finished OK` in `log.txt`.
2. bionic shims: stdio/`__sF`, ctype tables, stat layout, setjmp, exceptions/unwind (the loader must expose the library's unwind tables).
3. Fake JavaVM/JNIEnv, call `JNI_OnLoad`, follow the Java startup order (read it from `classes.dex`), then `Mrun`/`Mrender`.
4. GLES1 software renderer, 180° flip on present, try MI_GFX for scaling.
5. Input: buttons to multi-touch events (check on-screen control positions first).
6. Audio, saves, then speed and memory tuning.
