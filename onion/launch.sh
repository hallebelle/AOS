#!/bin/sh
cd "$(dirname "$0")"
[ -f libangerofstick2.so ] || unzip -o -j game.apk lib/armeabi/libangerofstick2.so > unzip.txt 2>&1
./aos2 libangerofstick2.so --screen --init > log.txt 2>&1
echo "exit code $?" >> log.txt
