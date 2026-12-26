# Anger of Stick 2 loader for Miyoo Mini V4 (OnionOS)

Status: the game boots to its title screen (tested under emulation). Buttons now send touches (positions not yet calibrated). No sound yet.

## Use
1. Push this folder to a GitHub repo. Actions builds it; download the `AngerOfStick2-OnionOS` artifact.
2. Copy its `App` folder to the root of the SD card.
3. Put your own APK in `App/AngerOfStick2/` and rename it `game.apk`.
4. Run it from Apps.
5. Send back `App/AngerOfStick2/log.txt` and any `shot*.bmp`.

## Controls
| Buttons | Action |
| --- | --- |
| D-pad, A | Cursor mode (at start): move the pointer, touch |
| SELECT | Switch between cursor mode and game mode |
| L2 + R2 | Save a screenshot (`shot1.bmp`, ...) |
| START + SELECT | Quit |

Game mode positions are in `controls.cfg` (guesses until calibrated). Back it up before copying a new build over it.

Never commit the APK or game files.

See CHANGELOG.md for progress and next steps.
