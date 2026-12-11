/* Miyoo Mini image gallery (SDL 1.2 + stb_image).
 * - No SDL_image dependency: images are decoded with stb_image (bundled).
 * - Screen is rotated 180 degrees in software (-DROTATE_180=0 to disable).
 * - Diagnostics: gallery.log is written next to the binary.
 *   Dark red screen  = no photos found.
 *   Dark blue screen = a photo failed to decode.
 */
#include <SDL/SDL.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#include "stb_image.h"

#ifndef ROTATE_180
#define ROTATE_180 1
#endif

#define SCR_W 640
#define SCR_H 480
#define MAX_IMG 1024

static char *files[MAX_IMG];
static int count = 0;
static SDL_Surface *frame = NULL; /* software frame buffer, already in final orientation */
static FILE *logf = NULL;

#define LOG(...) do { if (logf) { fprintf(logf, __VA_ARGS__); fputc('\n', logf); fflush(logf); } } while (0)

static int cmp(const void *a, const void *b) {
    return strcmp(*(char **)a, *(char **)b);
}

static void scan(const char *dir) {
    DIR *d = opendir(dir);
    struct dirent *e;
    if (!d) { LOG("cannot open dir %s", dir); return; }
    while ((e = readdir(d)) && count < MAX_IMG) {
        const char *x = strrchr(e->d_name, '.');
        if (x && (!strcasecmp(x, ".jpg") || !strcasecmp(x, ".jpeg") || !strcasecmp(x, ".png"))) {
            char path[512];
            snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
            files[count++] = strdup(path);
        }
    }
    closedir(d);
    qsort(files, count, sizeof(char *), cmp);
    LOG("found %d images in %s", count, dir);
}

static void present(SDL_Surface *screen) {
    SDL_BlitSurface(frame, NULL, screen, NULL);
    SDL_Flip(screen);
}

static inline void put(int x, int y, Uint32 c) {
#if ROTATE_180
    x = SCR_W - 1 - x;
    y = SCR_H - 1 - y;
#endif
    ((Uint32 *)((Uint8 *)frame->pixels + y * frame->pitch))[x] = c;
}

static void show(SDL_Surface *screen, int i) {
    int w, h, n;
    unsigned char *px = stbi_load(files[i], &w, &h, &n, 4);
    if (!px) {
        LOG("decode failed: %s (%s)", files[i], stbi_failure_reason());
        SDL_FillRect(frame, NULL, 0x000060);
        present(screen);
        return;
    }
    SDL_FillRect(frame, NULL, 0);

    /* downscale to fit if larger than the screen; never upscale */
    int dw = w, dh = h;
    if (w > SCR_W || h > SCR_H) {
        if ((long)w * SCR_H > (long)h * SCR_W) { dw = SCR_W; dh = (int)((long)h * SCR_W / w); }
        else { dh = SCR_H; dw = (int)((long)w * SCR_H / h); }
    }
    if (dw < 1) dw = 1;
    if (dh < 1) dh = 1;
    int ox = (SCR_W - dw) / 2, oy = (SCR_H - dh) / 2;

    for (int dy = 0; dy < dh; dy++) {
        int sy = (int)((long)dy * h / dh);
        for (int dx = 0; dx < dw; dx++) {
            int sx = (int)((long)dx * w / dw);
            const unsigned char *p = px + ((long)sy * w + sx) * 4;
            put(ox + dx, oy + dy, ((Uint32)p[0] << 16) | ((Uint32)p[1] << 8) | p[2]);
        }
    }
    stbi_image_free(px);
    LOG("showing %d/%d %s (%dx%d)", i + 1, count, files[i], w, h);
    present(screen);
}

int main(int argc, char **argv) {
    logf = fopen("gallery.log", "w");
    scan(argc > 1 ? argv[1] : "./photos");

    if (SDL_Init(SDL_INIT_VIDEO) < 0) { LOG("SDL_Init failed: %s", SDL_GetError()); return 1; }
    SDL_ShowCursor(0);
    SDL_Surface *screen = SDL_SetVideoMode(SCR_W, SCR_H, 32, SDL_HWSURFACE);
    if (!screen) { LOG("SetVideoMode failed: %s", SDL_GetError()); return 1; }
    LOG("screen %dx%d %dbpp", screen->w, screen->h, screen->format->BitsPerPixel);

    frame = SDL_CreateRGBSurface(SDL_SWSURFACE, SCR_W, SCR_H, 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0);
    if (!frame) { LOG("CreateRGBSurface failed: %s", SDL_GetError()); return 1; }

    int cur = 0, run = 1;
    if (count) show(screen, cur);
    else { SDL_FillRect(frame, NULL, 0x400000); present(screen); }

    while (run) {
        SDL_Event ev;
        if (!SDL_WaitEvent(&ev)) break;
        if (ev.type == SDL_QUIT) run = 0;
        if (ev.type == SDL_KEYDOWN) {
            LOG("key %d", ev.key.keysym.sym);
            switch (ev.key.keysym.sym) {
                case SDLK_RIGHT: if (count) cur = (cur + 1) % count; break;
                case SDLK_LEFT:  if (count) cur = (cur + count - 1) % count; break;
                case SDLK_LCTRL:  /* B */
                case SDLK_ESCAPE: /* Menu */ run = 0; break;
                default: continue;
            }
            if (run && count) show(screen, cur);
        }
    }
    SDL_FreeSurface(frame);
    SDL_Quit();
    if (logf) fclose(logf);
    return 0;
}
