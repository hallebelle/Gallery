CC ?= arm-linux-gnueabihf-gcc
CFLAGS += -O2 -std=gnu99 -DROTATE_180=1 $(shell sdl-config --cflags 2>/dev/null)
LDFLAGS += -lSDL -lSDL_image

gallery: src/main.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

clean:
	rm -f gallery
