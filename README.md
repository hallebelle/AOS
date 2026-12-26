# Anger of Stick 2 loader for Miyoo Mini V4 (OnionOS)

Status: milestone 1. Loads the game library, runs its constructors and draws a
180°-rotated test screen. **The game is not playable yet.**

## Use
1. Push this folder to a GitHub repo. Actions builds it; download the `AngerOfStick2-OnionOS` artifact.
2. Copy its `App` folder to the root of the SD card.
3. Put your own APK in `App/AngerOfStick2/` and rename it `game.apk`.
4. Run it from Apps. Red square should be top left, blue bottom right.
5. Send back `App/AngerOfStick2/log.txt`.

Never commit the APK or game files.

## Next
Fake JNI, bionic stdio/ctype shims, GLES1 software renderer (with the same 180° flip), input, audio.
