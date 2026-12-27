#!/bin/sh
cd "$(dirname "$0")"
[ -s libangerofstick2.so ] || unzip -p game.apk lib/armeabi/libangerofstick2.so > libangerofstick2.so 2> unzip.txt
# Fonts and level data: Android copies assets/unpack/ out of the APK, and the game reads them as plain files.
data=files/Contents/Resources
if [ ! -f $data/.unpacked ]; then
    mkdir -p $data tmp
    unzip -o -q game.apk 'assets/unpack/*' -d tmp 2>> unzip.txt && mv tmp/assets/unpack/* $data/ && touch $data/.unpacked
    rm -rf tmp
fi
./aos2 libangerofstick2.so --boot game.apk > log.txt 2>&1
echo "exit code $?" >> log.txt
