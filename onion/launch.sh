#!/bin/sh
cd "$(dirname "$0")"
[ -s libangerofstick2.so ] || unzip -p game.apk lib/armeabi/libangerofstick2.so > libangerofstick2.so 2> unzip.txt
./aos2 libangerofstick2.so --screen --init > log.txt 2>&1
echo "exit code $?" >> log.txt
