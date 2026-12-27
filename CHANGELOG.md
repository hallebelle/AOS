# Anger of Stick 2 → Miyoo Mini V4 (OnionOS): changelog and handoff

## Rule for every update
- Put the build number in the zip name: `aos2-miyoo-hires-build<N>.zip`.
- `<N>` is the number of the newest entry in this file. Every delivered change gets a new entry, so the number goes up by one each time.
- Current build: **29**.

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
- Fixed in `onion/launch.sh` with `unzip -p`. Retested below.
### 4. Second device run: milestone 1 complete
- `unzip.txt` empty, library extracted, 101 unresolved relocations, all 467 constructors ran on the device, exit code 0.
- `[printf] current path: fail` and a stubbed `fflush` call appear, same as under qemu; not fatal.
### 5. Milestone 2: game boots and draws (qemu only, not yet run on device)
- 0 unresolved imports. `src/compat.c`: bionic stdio/`__sF`, ctype tables, stat/dirent via syscalls, own setjmp/longjmp, `__gnu_Unwind_Find_exidx` for library exceptions.
- `src/jni.c`: fake JavaVM/JNIEnv, logs each distinct Java method once.
- `src/boot.c`: startup order taken from classes.dex; crash handler prints library offsets.
- `MpreserveContext(1)` turns off the game's texture backup layer (with 0 it crashed in `TglRestoreBuffer`).
- `src/gl.c`: software GLES1 at 480x320, nearest scaling to screen width, rotated 180. `src/screen.c` removed.
- The library reads the APK and decodes PNGs itself; no Java bitmap loading needed so far.
- Under qemu: title screen renders correctly, about 16-17 fps (says nothing about device speed).
- Harmless-looking log noise: "Uncaught exception ... selector not recognized", failed fopen before falling back to the APK.

### 6. Milestone 3: input (not yet run with the game)
- Device: the owner reports the game runs and shows the main screen.
- `src/input.c`: `/dev/input/event0`; SELECT toggles cursor mode and game mode (`onion/controls.cfg`), up to 5 touches, optional `stick` line. START+SELECT quits (calls Mpause), L2+R2 saves `shotN.bmp`.
- Without an input device it still exits after 30 s.
- Log now has render and present times. Java method IDs are interned (each call logged once).
- Assumed, to verify: touch coordinates are 480x320 with top-left origin. `controls.cfg` positions are guesses.

### 7. Calibration and renderer speed
- Device test of input: taps register, level save `lev4.bz` and NSUserDefaults written. About 15-22 fps (render 33-55 ms, present 12 ms).
- `controls.cfg` set from an in-game (tutorial) screenshot: Y punch/turn, B blue, A green, X red, L1/R1 small orange arrows.
- `src/gl.c`: fast path for upright quads (`gl_fast`), present builds each row in RAM first. Compared with the old rasterizer on x86 with random sprites: about 2.9x faster, pixels match within 4 levels except about 0.0006%. Not yet measured on device.

## Java calls seen (all return 0 for now)
isFullVersion, preloadEffect(String), playEffect(IFFIF), setFPS(F), hideAds, showChartboostAd, startFlurrySession, NF_setSandBox, NF_setShowBadge

### 8. Missing character (open)
- Owner sees no character in a fight. The log shows only background, HUD and weapon images loaded.
- Unproven guess: the figure is drawn with lines/points, which `gl.c` dropped. Added lines, points, ubyte indices.
- Log now has `GL draw:` lines (each primitive type once) and `unresolved: gl...` for missing GL functions.

### 9. Title menu, character and movement fixed (tested under qemu with the APK)
- Cause of empty menu/text and missing character: `assets/unpack/` (bitmap fonts, objdata, imgdata) was never extracted. `launch.sh` now unpacks it to `files/Contents/Resources/`.
- `MtouchesMove` is `([I[F[F)V`, not `(IFF)`. Now sends arrays of all held fingers every frame; JNI int/float arrays added. Begin/End pass tap count 1.
- The arrow hit area is lower than the art: left 46,270 right 133,270. Red jumps, pause is 208,278.
- Seen working under qemu: title menu, New Game, guide (19 pages), weapon store, round 1, walking, jump, pause.
- Device before this build: about 50 fps.
- The message box is now logged but still not shown or answered (seen: "Ranking / Coming Soon").

### 10. Game speed (not yet run on device)
- Owner: the character moves too fast. The device ran at 50 fps (usleep rounds to 10 ms, so the 60 fps limit gave 50).
- Assumed: movement is a fixed step per frame. New `frame_wait` in `boot.c` paces the loop; `fps 30` in `controls.cfg` sets the rate (0 = follow the game's `setFPS`). The log now prints the `setFPS` value.

### 11. Speed confirmed, 4:3 picture (4:3 not yet run on device)
- Device: the owner says 24 fps feels right. The game asks for `setFPS 22`. Default is now `fps 24`.
- Owner asked for 4:3. `gl_present` stretches 480x320 to the full 640x480 (`fill 1` in `controls.cfg`; `fill 0` restores the bars).

### 12. True 4:3 view (experiment, not yet run)
- Owner wants more scene instead of stretching. `view 360` gives the game 480x360; `view 320` is the old behaviour.
- Unknown whether the game lays out 480x360 correctly. Button positions are shifted down 40 (assumes bottom anchoring).

### 13. 4:3 confirmed; hidden buttons and settings menu (menu and hiding not yet run on device)
- Device: `view 360` lays out correctly in a fight (screenshot). About 23 fps with `fps 24`.
- `gl.c` `gl_is_control`: skips the 8 on-screen control quads (texture size + quad size + place from the bottom edge). Checked on x86 against the draw trace: exactly 8 of 230 draws match. On by default.
- MENU or SELECT+Y: settings menu (`input.c`, `font.h`), assigns physical buttons and shows/hides the controls. Saved to `settings.cfg` next to `controls.cfg`. Tested on x86.
- `controls.cfg` now holds only fps/view/fill. Button positions are defaults in `input.c`. The unused `stick` option was removed.

### 14. Sound and message box (mixer tested under qemu with generated WAVs; not run with the game or on device)
- `src/audio.c`: writes S16 stereo 48 kHz to `/tmp/audio_fifo_server` (OnionOS audioserver; protocol from community notes). Reads WAVs from the APK (PCM 8/16), matched by file name without folder or extension. 12 voices, one kept for music.
- `src/jni.c`: all Call*Method forms now pass arguments, decoded from the signature. preload/play/stopEffect handled; background music methods handled by their usual cocos2d names (not seen in a log yet).
- playEffect(IFFIF) order assumed: sound, pitch, pan, loop, gain. The first 20 calls are logged.
- Message box is drawn and answered with `MonMessageBoxButtonPressed(II)`; order assumed: tag, button.
- Settings menu: "Sound volume", saved in settings.cfg.

### 15. Buttons placed on screen; sound pitch and pan
- Device: sound works. Owner: assigning buttons did not work and the defaults did not match.
- The action list was replaced by placing: point at a control on the frozen game screen and press a button. Saved as `pos <button> x y`; older assignment lines are ignored. `controls.bmp` (controls showing) is written on entering.
- Device log: every playEffect had pitch 0.5, pan 0.5, so 0.5 is taken as normal/centre.

### 16. Page flipping, present thread, CPU governor (not yet run on device)
- Device: button placing works. Owner asked for better performance and no tearing. Log: 24 fps nearly always, render up to 28 ms average.
- `gl.c`: frames go to the hidden framebuffer page on a second thread, then FBIOPAN_DISPLAY. Framebuffer settings restored on quit and on crash.
- `launch.sh`: `performance` CPU governor while the game runs.
- Default button positions are now the owner's placement.
- Log fps line now has the worst frame time.

### 17. Blue square while attacking/jumping (not yet run)
- Owner: a blue square shows where a hidden button was, during jump and attack.
- Unproven guess: the held button draws another texture or a plain colour quad. `gl_is_control` now also skips any quad of about button size centred within 4 px of a control, textured or not.
- Log has `near control:` lines (`hidden` or `DRAWN`) for each different quad near a control.

### 18. Moved from Apps to Ports (not yet run on device)
- Package is now `Roms/PORTS/` (Games, Shortcuts/Action, Imgs). `onion/port.sh` is the shortcut; `config.json` removed.
- `onion/cover.png` is an original stand-in; `launch.sh` replaces it with the APK's launcher icon (path pattern assumed).

### Zoom (not yet run on device)
- Scene-only zoom (draw-order detection) flickered when walking and hit the main menu; cause not confirmed.
- Owner asked for a permanent 140%: whole picture cropped in `show()` in game mode. HUD pieces moved inward, badge top right.

- Owner: zoom dropped on SELECT and was missing at fight start. Zoom now follows the health bar, not the mode; pointer kept in view.

### 19. Sharpness filter and zoom setting (not yet run on device)
- Owner asked for a sharper character and background. `gl.c` `show()` has a filter on the present thread (`sharp 0/1/2`, default 2).
- Zoom is now a menu setting (`zoom`, default 140). Tested only with a synthetic picture on x86; ARM build links.

### 20. High render mode (not yet run on device)
- `render 1` / menu "Render: HIGH": `gl.c` draws 640x480 with the zoom applied while drawing; the game is still told 480x360. Default is NORMAL.
- x86 test with synthetic sprites: rotated edges visibly smoother, drawing about 1.7x slower. Fight start/end zoom lags one frame in HIGH.

### 21. Camera at map ends, score screen (tested with synthetic frames on x86 only)
- Owner: the 140% crop hid the right end of the map; the score screen text was broken apart.
- `gl.c` `follow()`: if the ground tiles stand still while left/right is held (game mode), the zoomed view pans that way; it eases back when the ground scrolls again. Assumes the ground is the first 40-200 px wide picture touching the bottom edge (measured on one stage).
- A black full-screen quad (score screen) turns the zoom and the HUD moving off.

### 22. Camera wobbled (tested with synthetic frames on x86 only)
- Owner: the view moved left and right while walking and fighting. `follow()` now moves only after 24 still frames with a direction held, and returns only after 40 px of scrolling back.
- This is still a guess from the ground. For an exact map end, read the camera/map values from the game itself (needs the owner's APK).

### 23. Camera reads the game's map end (tested under qemu with the APK, not on device)
- `src/camera.c` patches the start of `bzStateGame::draw` to get the game object, then applies the test `bzStateGame::Scroll` uses (map tile 52). The ground-scrolling guess (21, 22) is removed.
- Seen in round 1: no view change while walking and fighting mid-map; slides at the left end; right end checked by a temporary camera jump to 60 px short of it.

### 24. Build number in the zip name
- Owner asked for it; see "Rule for every update". No code change.

### 25. Pause menu off-centre at map ends, jump mode best score cut off (replayed on x86, not on device)
- Device (screenshots and draw trace): both confirmed. `gl.c` centres the view while the pause panel (white, alpha 0.8, untextured) is drawn, and draws the top-right "best" text (512x512 font, after the health bar) inside the zoomed view.
- The pause panel is noticed one frame late. The Options screen was not traced.

### 26. HUD at 120% (replayed on x86, not on device)
- Owner asked for a smaller HUD. `HUD` in `gl.c` is 120; the fight stays at the zoom setting (140). The pause menu is unchanged.

### 27. Controls grew back while hanging on an edge (checked against the draw trace on x86, not on device)
- Owner: the button layout came back big when the character hangs on an edge (screenshot, log).
- Trace: left/right are replaced by up and down arrows (texture 64x128). `gl.c` did not know them, so they were drawn, and the HUD pieces drawn before the health bar (100% badge) were not moved. Both arrows are now in `gl_is_control` and count as the start of the HUD.

### 28. Shield hidden, weapon icon top right (replayed from the draw trace on x86, not on device)
- Owner: hide the up arrow in jump mode, hide the 100% shield in all modes, show the weapon cycle icon in all modes at the top right where the shield was.
- Shield and its text are skipped while the health bar is up, whatever the "On-screen buttons" setting.
- The small 64x128 picture at (26, 252) is taken to be the weapon cycle icon (not confirmed). It was off the zoomed view; it is now drawn top right, and the cursor can press it there.
- Up arrow: already hidden since 27; the match now allows more variation in size and place.

### 29. Blue square, weapon cycle icon, layout per mode (cross-compiled, replayed on x86, not on device)
- Blue square: a sidewalk tile (64x128 texture at x 32..96) matched the hanging "up arrow" rule of 27/28 and was skipped. The arrow rules now have a tight width limit.
- Correction to 28: the weapon cycle icon is the fist in the ring of arrows (owner), not the small 64x128 faded arrow. The fist is now shown top right; the faded arrow stays where the game draws it.
- Jump mode: best score in the top right corner, cycle icon below it. Jump mode = best score text seen.
- Button layouts for FIGHT and JUMP (`pos` / `jpos` in settings.cfg). Jump copies fight's until it is set. Other modes use FIGHT: how to recognise them is unknown.

## Next steps
- Device: walk a whole stage, hang on an edge; no blue square, arrows stay hidden.
- Device: cycle icon top right (does it change with the weapon and stay visible? can the pointer press it?).
- Device: jump mode: best score in the corner, icon below; MENU shows "JUMP"; set buttons there and check the fight layout is unchanged.
- Other modes: L2+R2 in each, send log.txt and shots, to give them their own layouts.
- Device: jump mode and fight: no up arrow, no shield or "100%", weapon icon top right (correct picture? does R1 still cycle? can the pointer press it?).
- Device: hang on an edge; no arrows, badge stays top right. Check that climbing up and dropping still work.
- Device: check HUD size and that STORE still responds to the pointer.
- Device: pause at both map ends (menu centred, buttons respond, view returns after Resume); check Options; check "best" and its number in jump mode.
- Device: walk to both map ends and fight there; check the score screen. If the view does not pan, take L2+R2 at the end of the map and send log.txt.
- Device: compare Render NORMAL/HIGH in the same fight; check `fps` lines. Check HUD, menu, placing screen and pointer in both.
- Device: compare Sharpness OFF/CLEAN/SHARP in a fight; check `fps` lines in log.txt for slowdown.
- Device: port appears after `~Import ports`, MENU opens settings, sound works, cover shows.
0. Device test: hold jump and attack; no blue square, and no enemy or effect flickering near the bottom. If the square remains, send log.txt and a screenshot.
1. Device test: tearing gone, no black screen in Onion after quitting, menu and placing screens draw correctly. Send log.txt (`fb` and `fps` lines).
2. Music: no music call seen in the log so far.
