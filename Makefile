CC = arm-linux-gnueabi-gcc
CFLAGS = -O3 -ffast-math -march=armv7-a -mfpu=neon -mfloat-abi=softfp -Wall -fno-builtin
aos2: src/loader.c src/shims.c src/compat.c src/gl.c src/jni.c src/boot.c src/input.c src/audio.c src/camera.c
	$(CC) $(CFLAGS) -static -pthread -o $@ $^ -lz -lm
