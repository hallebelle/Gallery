/* Miyoo Mini image gallery (SDL 1.2 + stb_image).
 * - No SDL_image dependency: images are decoded with stb_image (bundled).
 * - Screen is rotated 180 degrees in software (-DROTATE_180=0 to disable).
 * - Photos are read from /mnt/SDCARD/Media/Photos (or the directory given as argv[1]).
 * - Grid view: 3x2 thumbnails per page, full-screen view on A.
 * - Diagnostics: gallery.log is written next to the binary.
 *   Dark red screen  = no photos found.
 *   Dark blue screen = a photo failed to decode (full view) / blue cell (grid).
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

/* grid layout: 3 columns x 2 rows */
#define COLS 3
#define ROWS 2
#define PER_PAGE (COLS * ROWS)
#define CELL_W 192
#define CELL_H 144
#define GAP 16
#define GRID_W (COLS * CELL_W + (COLS - 1) * GAP)
#define GRID_H (ROWS * CELL_H + (ROWS - 1) * GAP)
#define GRID_X ((SCR_W - GRID_W) / 2)
#define GRID_Y ((SCR_H - GRID_H) / 2 - 16)
#define SEL_BORDER 4

#define COL_BG      0x101010
#define COL_CELL    0x303030
#define COL_SEL     0xFFD000
#define COL_FAIL    0x000060
#define COL_BAR_BG  0x303030
#define COL_BAR     0xFFD000

enum { ST_PENDING = 0, ST_OK, ST_FAIL };
enum { MODE_GRID = 0, MODE_VIEW };

typedef struct {
    Uint32 *px;   /* thumbnail pixels (0x00RRGGBB), upright */
    int w, h;
    int state;
} Thumb;

static char *files[MAX_IMG];
static int count = 0;
static SDL_Surface *canvas = NULL; /* upright drawing surface */
static SDL_Surface *frame = NULL;  /* canvas rotated for the panel */
static FILE *logf = NULL;
static Thumb thumbs[PER_PAGE];
static int thumb_page = -1;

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

/* Copy the upright canvas to the frame (rotating 180 if enabled), then flip. */
static void present(SDL_Surface *screen) {
    for (int y = 0; y < SCR_H; y++) {
        const Uint32 *s = (const Uint32 *)((const Uint8 *)canvas->pixels + y * canvas->pitch);
        int ty = ROTATE_180 ? SCR_H - 1 - y : y;
        Uint32 *d = (Uint32 *)((Uint8 *)frame->pixels + ty * frame->pitch);
#if ROTATE_180
        for (int x = 0; x < SCR_W; x++) d[SCR_W - 1 - x] = s[x];
#else
        memcpy(d, s, SCR_W * sizeof(Uint32));
#endif
    }
    SDL_BlitSurface(frame, NULL, screen, NULL);
    SDL_Flip(screen);
}

static void rect(int x, int y, int w, int h, Uint32 c) {
    SDL_Rect r = { (Sint16)x, (Sint16)y, (Uint16)w, (Uint16)h };
    SDL_FillRect(canvas, &r, c);
}

static inline Uint32 *canvas_row(int y) {
    return (Uint32 *)((Uint8 *)canvas->pixels + y * canvas->pitch);
}

/* Fit (w,h) inside (bw,bh) keeping aspect ratio. Upscales too. */
static void fit(int w, int h, int bw, int bh, int *dw, int *dh) {
    if ((long)w * bh > (long)h * bw) { *dw = bw; *dh = (int)((long)h * bw / w); }
    else { *dh = bh; *dw = (int)((long)w * bh / h); }
    if (*dw < 1) *dw = 1;
    if (*dh < 1) *dh = 1;
}

/* Box-filter downscale (area average). For upscaling it degrades to nearest. */
static Uint32 *box_scale(const unsigned char *src, int w, int h, int dw, int dh) {
    Uint32 *out = malloc((size_t)dw * dh * sizeof(Uint32));
    if (!out) return NULL;
    for (int dy = 0; dy < dh; dy++) {
        int y0 = (int)((long)dy * h / dh), y1 = (int)((long)(dy + 1) * h / dh);
        if (y1 <= y0) y1 = y0 + 1;
        for (int dx = 0; dx < dw; dx++) {
            int x0 = (int)((long)dx * w / dw), x1 = (int)((long)(dx + 1) * w / dw);
            if (x1 <= x0) x1 = x0 + 1;
            unsigned r = 0, g = 0, b = 0, n = 0;
            for (int y = y0; y < y1; y++) {
                const unsigned char *p = src + ((long)y * w + x0) * 4;
                for (int x = x0; x < x1; x++, p += 4) { r += p[0]; g += p[1]; b += p[2]; n++; }
            }
            out[dy * dw + dx] = ((r / n) << 16) | ((g / n) << 8) | (b / n);
        }
    }
    return out;
}

static void free_thumbs(void) {
    for (int i = 0; i < PER_PAGE; i++) {
        free(thumbs[i].px);
        thumbs[i].px = NULL;
        thumbs[i].w = thumbs[i].h = 0;
        thumbs[i].state = ST_PENDING;
    }
}

static void load_thumb(int idx, Thumb *t) {
    int w, h, n;
    unsigned char *px = stbi_load(files[idx], &w, &h, &n, 4);
    if (!px) {
        LOG("thumb decode failed: %s (%s)", files[idx], stbi_failure_reason());
        t->state = ST_FAIL;
        return;
    }
    int dw, dh;
    fit(w, h, CELL_W, CELL_H, &dw, &dh);
    t->px = box_scale(px, w, h, dw, dh);
    stbi_image_free(px);
    if (!t->px) { t->state = ST_FAIL; return; }
    t->w = dw; t->h = dh; t->state = ST_OK;
}

static void draw_grid(int cur) {
    rect(0, 0, SCR_W, SCR_H, COL_BG);
    int page = cur / PER_PAGE;
    for (int slot = 0; slot < PER_PAGE; slot++) {
        int idx = page * PER_PAGE + slot;
        if (idx >= count) break;
        int cx = GRID_X + (slot % COLS) * (CELL_W + GAP);
        int cy = GRID_Y + (slot / COLS) * (CELL_H + GAP);
        if (idx == cur)
            rect(cx - SEL_BORDER, cy - SEL_BORDER, CELL_W + 2 * SEL_BORDER, CELL_H + 2 * SEL_BORDER, COL_SEL);
        const Thumb *t = &thumbs[slot];
        rect(cx, cy, CELL_W, CELL_H, t->state == ST_FAIL ? COL_FAIL : COL_CELL);
        if (t->state == ST_OK) {
            int ox = cx + (CELL_W - t->w) / 2, oy = cy + (CELL_H - t->h) / 2;
            for (int y = 0; y < t->h; y++)
                memcpy(canvas_row(oy + y) + ox, t->px + y * t->w, t->w * sizeof(Uint32));
        }
    }
    /* page progress bar */
    int pages = (count + PER_PAGE - 1) / PER_PAGE;
    int bar_y = GRID_Y + GRID_H + 28, bar_w = GRID_W;
    rect(GRID_X, bar_y, bar_w, 4, COL_BAR_BG);
    if (pages > 0) {
        int seg = bar_w / pages;
        if (seg < 8) seg = 8;
        rect(GRID_X + (bar_w - seg) * page / (pages > 1 ? pages - 1 : 1), bar_y, seg, 4, COL_BAR);
    }
}

/* Make sure thumbnails for cur's page are loaded. Draws progressively. */
static void show_grid(SDL_Surface *screen, int cur) {
    int page = cur / PER_PAGE;
    if (page != thumb_page) {
        free_thumbs();
        thumb_page = page;
        draw_grid(cur);
        present(screen); /* placeholders first so the UI feels responsive */
        for (int slot = 0; slot < PER_PAGE; slot++) {
            int idx = page * PER_PAGE + slot;
            if (idx >= count) break;
            load_thumb(idx, &thumbs[slot]);
            draw_grid(cur);
            present(screen);
        }
        LOG("grid page %d/%d loaded", page + 1, (count + PER_PAGE - 1) / PER_PAGE);
        return;
    }
    draw_grid(cur);
    present(screen);
}

static void show_image(SDL_Surface *screen, int i) {
    int w, h, n;
    unsigned char *px = stbi_load(files[i], &w, &h, &n, 4);
    if (!px) {
        LOG("decode failed: %s (%s)", files[i], stbi_failure_reason());
        rect(0, 0, SCR_W, SCR_H, COL_FAIL);
        present(screen);
        return;
    }
    rect(0, 0, SCR_W, SCR_H, 0);

    /* downscale to fit if larger than the screen; never upscale */
    int dw = w, dh = h;
    if (w > SCR_W || h > SCR_H) fit(w, h, SCR_W, SCR_H, &dw, &dh);
    int ox = (SCR_W - dw) / 2, oy = (SCR_H - dh) / 2;

    for (int dy = 0; dy < dh; dy++) {
        int sy = (int)((long)dy * h / dh);
        Uint32 *row = canvas_row(oy + dy) + ox;
        for (int dx = 0; dx < dw; dx++) {
            int sx = (int)((long)dx * w / dw);
            const unsigned char *p = px + ((long)sy * w + sx) * 4;
            row[dx] = ((Uint32)p[0] << 16) | ((Uint32)p[1] << 8) | p[2];
        }
    }
    stbi_image_free(px);
    LOG("showing %d/%d %s (%dx%d)", i + 1, count, files[i], w, h);
    present(screen);
}

int main(int argc, char **argv) {
    logf = fopen("gallery.log", "w");
    scan(argc > 1 ? argv[1] : "/mnt/SDCARD/Media/Photos");

    if (SDL_Init(SDL_INIT_VIDEO) < 0) { LOG("SDL_Init failed: %s", SDL_GetError()); return 1; }
    SDL_ShowCursor(0);
    SDL_Surface *screen = SDL_SetVideoMode(SCR_W, SCR_H, 32, SDL_HWSURFACE);
    if (!screen) { LOG("SetVideoMode failed: %s", SDL_GetError()); return 1; }
    LOG("screen %dx%d %dbpp", screen->w, screen->h, screen->format->BitsPerPixel);

    canvas = SDL_CreateRGBSurface(SDL_SWSURFACE, SCR_W, SCR_H, 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0);
    frame  = SDL_CreateRGBSurface(SDL_SWSURFACE, SCR_W, SCR_H, 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0);
    if (!canvas || !frame) { LOG("CreateRGBSurface failed: %s", SDL_GetError()); return 1; }

    int cur = 0, run = 1, mode = MODE_GRID;
    if (count) show_grid(screen, cur);
    else { rect(0, 0, SCR_W, SCR_H, 0x400000); present(screen); }

    while (run) {
        SDL_Event ev;
        if (!SDL_WaitEvent(&ev)) break;
        if (ev.type == SDL_QUIT) run = 0;
        if (ev.type != SDL_KEYDOWN) continue;
        SDLKey k = ev.key.keysym.sym;
        LOG("key %d", k);
        if (k == SDLK_ESCAPE) { run = 0; break; } /* Menu: exit from anywhere */
        if (!count) { if (k == SDLK_LCTRL) run = 0; continue; }

        if (mode == MODE_GRID) {
            int page = cur / PER_PAGE, next;
            switch (k) {
                case SDLK_RIGHT: cur = (cur + 1) % count; break;
                case SDLK_LEFT:  cur = (cur + count - 1) % count; break;
                case SDLK_DOWN:
                    next = cur + COLS;
                    if (next >= count) next = (cur / COLS < (count - 1) / COLS) ? count - 1 : cur;
                    cur = next;
                    break;
                case SDLK_UP:    if (cur - COLS >= 0) cur -= COLS; break;
                case SDLK_t:     /* R1: next page */
                    if ((page + 1) * PER_PAGE < count) {
                        cur = (page + 1) * PER_PAGE + cur % PER_PAGE;
                        if (cur >= count) cur = count - 1;
                    }
                    break;
                case SDLK_e:     /* L1: previous page */
                    if (page > 0) cur = (page - 1) * PER_PAGE + cur % PER_PAGE;
                    break;
                case SDLK_SPACE: /* A */
                case SDLK_RETURN: /* Start */
                    mode = MODE_VIEW; show_image(screen, cur); continue;
                case SDLK_LCTRL: /* B: exit */ run = 0; continue;
                default: continue;
            }
            show_grid(screen, cur);
        } else {
            switch (k) {
                case SDLK_RIGHT: cur = (cur + 1) % count; break;
                case SDLK_LEFT:  cur = (cur + count - 1) % count; break;
                case SDLK_LCTRL: /* B: back to grid */
                case SDLK_SPACE: /* A */
                    mode = MODE_GRID; show_grid(screen, cur); continue;
                default: continue;
            }
            show_image(screen, cur);
        }
    }
    free_thumbs();
    SDL_FreeSurface(canvas);
    SDL_FreeSurface(frame);
    SDL_Quit();
    if (logf) fclose(logf);
    return 0;
}
