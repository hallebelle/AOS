# Anger of Stick 2 loader for Miyoo Mini V4 (OnionOS)

Status: the game boots to its title screen (tested under emulation). Buttons send touches. Sound and message boxes are new and not yet tried on the device.

## Use
1. Push this folder to a GitHub repo. Actions builds it; download the `AngerOfStick2-OnionOS` artifact.
2. Copy its `Roms` folder to the root of the SD card (merge with the one there).
3. Put your own APK in `Roms/PORTS/Games/AngerOfStick2/` and rename it `game.apk`.
4. Enable "Ports Collection" (Apps > Package Manager), then run `~Import ports` in Games > Ports.
5. Run it from Games > Ports > Action.
6. Send back `Roms/PORTS/Games/AngerOfStick2/log.txt` and any `shot*.bmp`.

Cover: `Roms/PORTS/Imgs/Anger of Stick 2.png`. The first launch replaces the stand-in with the APK's icon.

Moving from the Apps version: move everything in `App/AngerOfStick2/` (APK, saves, `settings.cfg`) into
`Roms/PORTS/Games/AngerOfStick2/` first, then copy the new build over it and delete the old `App` folder.

## Sound
Plays through OnionOS's audio server. Volume: MENU, then "Sound volume" (left/right), or the device volume buttons.

## Sharpness
MENU, then "Sharpness" (left/right): OFF, CLEAN (even pixels, crisp edges) or SHARP (default, also stronger outlines).
"Render": NORMAL (default) draws 480x360; HIGH draws 640x480 with smoother rotated parts, but is slower.
"Fight zoom" (100-160%) is there too; less zoom looks sharper.

## Zoom
Fights are enlarged to 140% (`ZOOM` in `src/shims.h`), in both modes; menus without a health bar show the whole picture.
The health bar, coins, badge and best score are drawn further in so they stay visible, at 120% (`HUD` in `src/gl.c`).
When the game's camera stops at an end of the map, the view slides to that edge. It returns to the middle while the pause menu is up. Score screens show the whole picture.

## Controls
| Buttons | Action |
| --- | --- |
| D-pad, A | Cursor mode (at start): move the pointer, touch |
| SELECT | Switch between cursor mode and game mode |
| MENU or SELECT+Y | Settings |
| L2 + R2 | Save a screenshot (`shot1.bmp`, ...) |
| START + SELECT | Quit |

To set the buttons: start a fight, open Settings, choose "Set buttons on screen", move the pointer
onto a control and press the button you want for it. SELECT saves. The D-pad keeps left and right.
Back up `settings.cfg` before copying a new build over the folder.

Never commit the APK or game files.

See CHANGELOG.md for progress and next steps.
