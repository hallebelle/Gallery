CC ?= arm-linux-gnueabihf-gcc
CFLAGS += -O2 -std=gnu99 -DROTATE_180=1 $(shell sdl-config --cflags 2>/dev/null)
LDFLAGS += -lSDL -lm

gallery: src/main.c src/stb_image.h
	$(CC) $(CFLAGS) -o $@ src/main.c $(LDFLAGS)

clean:
	rm -f gallery
