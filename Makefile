CC = arm-linux-gnueabi-gcc
CFLAGS = -O2 -march=armv7-a -mfpu=neon -mfloat-abi=softfp -Wall -fno-builtin
aos2: src/loader.c src/shims.c src/screen.c
	$(CC) $(CFLAGS) -static -pthread -o $@ $^ -lz -lm
