/* Miyoo Mini image gallery (SDL 1.2). Screen is rotated 180 degrees in software. */
#include <SDL/SDL.h>
#include <SDL/SDL_image.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#ifndef ROTATE_180
#define ROTATE_180 1
#endif

#define SCR_W 640
#define SCR_H 480
#define MAX_IMG 1024

static char *files[MAX_IMG];
static int count = 0;
static SDL_Surface *back = NULL; /* we draw upright here, then flip into the screen */

static int cmp(const void *a, const void *b) {
    return strcmp(*(char **)a, *(char **)b);
}

static void scan(const char *dir) {
    DIR *d = opendir(dir);
    struct dirent *e;
    if (!d) return;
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
}

/* Copy back buffer to the screen, rotated 180 degrees. */
static void present(SDL_Surface *screen) {
#if ROTATE_180
    int w = back->w, h = back->h;
    if (SDL_MUSTLOCK(screen)) SDL_LockSurface(screen);
    for (int y = 0; y < h; y++) {
        Uint32 *s = (Uint32 *)((Uint8 *)back->pixels + y * back->pitch);
        Uint32 *d = (Uint32 *)((Uint8 *)screen->pixels + (h - 1 - y) * screen->pitch);
        for (int x = 0; x < w; x++) d[w - 1 - x] = s[x];
    }
    if (SDL_MUSTLOCK(screen)) SDL_UnlockSurface(screen);
#else
    SDL_BlitSurface(back, NULL, screen, NULL);
#endif
    SDL_Flip(screen);
}

static void show(SDL_Surface *screen, int i) {
    SDL_FillRect(back, NULL, 0);
    SDL_Surface *img = IMG_Load(files[i]);
    if (img) {
        SDL_Rect r = { (Sint16)((back->w - img->w) / 2), (Sint16)((back->h - img->h) / 2), 0, 0 };
        SDL_BlitSurface(img, NULL, back, &r);
        SDL_FreeSurface(img);
    }
    present(screen);
}

int main(int argc, char **argv) {
    scan(argc > 1 ? argv[1] : "./photos");
    if (SDL_Init(SDL_INIT_VIDEO) < 0) return 1;
    SDL_ShowCursor(0);
    SDL_Surface *screen = SDL_SetVideoMode(SCR_W, SCR_H, 32, SDL_HWSURFACE);
    if (!screen) return 1;
    IMG_Init(IMG_INIT_JPG | IMG_INIT_PNG);

    back = SDL_CreateRGBSurface(SDL_SWSURFACE, SCR_W, SCR_H, 32,
                                screen->format->Rmask, screen->format->Gmask,
                                screen->format->Bmask, screen->format->Amask);
    if (!back) return 1;

    int cur = 0, run = 1;
    if (count) show(screen, cur);
    else { SDL_FillRect(back, NULL, 0); present(screen); }

    while (run) {
        SDL_Event ev;
        if (!SDL_WaitEvent(&ev)) break;
        if (ev.type == SDL_QUIT) run = 0;
        if (ev.type == SDL_KEYDOWN) {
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
    SDL_FreeSurface(back);
    IMG_Quit();
    SDL_Quit();
    return 0;
}
