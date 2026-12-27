# Anger of Stick 2 loader for Miyoo Mini V4 (OnionOS)

Status: the game boots to its title screen (tested under emulation). Buttons send touches. Sound and message boxes are new and not yet tried on the device.

## Use
1. Push this folder to a GitHub repo. Actions builds it; download the `AngerOfStick2-OnionOS` artifact.
2. Copy its `App` folder to the root of the SD card.
3. Put your own APK in `App/AngerOfStick2/` and rename it `game.apk`.
4. Run it from Apps.
5. Send back `App/AngerOfStick2/log.txt` and any `shot*.bmp`.

## Sound
Plays through OnionOS's audio server. Volume: MENU, then "Sound volume" (left/right), or the device volume buttons.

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
