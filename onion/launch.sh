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
# Cover in the Ports list: swap the stand-in for the icon inside your own APK (a picture you put there is kept).
art="../../Imgs/Anger of Stick 2.png"
if cmp -s cover.png "$art"; then
    icon=$(unzip -l game.apk | awk '$4 ~ /^res\/drawable[^\/]*\/(icon|ic_launcher)\.png$/ {print $1, $4}' | sort -n | tail -n 1 | cut -d' ' -f2)
    [ -n "$icon" ] && unzip -p game.apk "$icon" > icon.png && [ -s icon.png ] && cp icon.png "$art"
fi
# Full CPU speed while playing (avoids dips while the clock ramps up); put back afterwards.
gov=/sys/devices/system/cpu/cpu0/cpufreq/scaling_governor
old=$(cat $gov 2>/dev/null)
[ -n "$old" ] && echo performance > $gov
./aos2 libangerofstick2.so --boot game.apk > log.txt 2>&1
echo "exit code $?" >> log.txt
[ -n "$old" ] && echo "$old" > $gov
