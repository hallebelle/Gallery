# Changelog

Project: Miyoo Mini image gallery (Onion OS, SDL 1.2, C), built and packaged by GitHub Actions.
Dates are 2026-12-11 unless noted.

## Current state (read this first when continuing)
- Display is rotated 180 degrees in software (`ROTATE_180`, default 1, set in `Makefile`).
- Images are decoded with bundled `src/stb_image.h` (JPEG/PNG). No SDL_image dependency.
- Two modes: 3x2 thumbnail grid (start screen) and full-screen view.
  Grid: D-pad = move selection (Up/Down = row), L1/R1 = previous/next page, A (or Start) = open,
  B or Menu = exit. Full view: Left/Right = previous/next, A or B = back to grid, Menu = exit.
- Diagnostics: the app writes `gallery.log` next to the binary on the SD card.
  Dark red screen = no photos found. Dark blue screen = a photo failed to decode.
- Last reported problem: black screen on device (v0.3 is the attempted fix; v0.4 keeps the same
  drawing/flip path). It has NOT been confirmed fixed on real hardware. Next step: get `gallery.log`
  from `/mnt/SDCARD/App/Gallery/` and check which screen color / log lines appear.
- Not tested on device: ARM build, key mappings (A=Space, B=LCtrl, L1=e, R1=t, Start=Return are
  the usual Miyoo Mini SDL keys), rotation direction, thumbnail load speed.
  Desktop test with SDL dummy video driver passed (grid, paging, selection, failed-decode cell,
  full view, rotate 180) using a scripted-input shim.

## v0.5 - Photos moved to Onion's Media folder
- Photos are now read from `/mnt/SDCARD/Media/Photos` (launch.sh passes it; same default in `main.c`).
- Package layout changed: `MiyooGallery.zip` now contains `App/Gallery/` and `Media/Photos/`,
  to be unzipped at the SD card ROOT (not into App). CI stages into `dist/` (was `package/Gallery/photos`).
- Old `App/Gallery/photos/` on the SD card is no longer used and can be deleted.

## v0.4 - Thumbnail grid
- New start screen: 3x2 grid (cells 192x144, 16px gap), yellow border on the selected cell,
  page progress bar underneath.
- Thumbnails are decoded lazily for the current page only (6 at a time, box-filter downscale,
  aspect ratio kept) and freed on page change, so RAM stays small with up to 1024 images.
  Placeholders are shown first and each thumbnail appears as it finishes.
- A thumbnail that fails to decode shows as a dark blue cell (see `gallery.log`).
- Drawing now goes to an upright `canvas` surface; `present()` rotates it 180 degrees into `frame`
  (replaces the per-pixel `put()`), then blit + flip as in v0.3.
- B no longer exits from the full view; it returns to the grid.

## v0.3 - Black screen fix
- Replaced SDL_image with stb_image (removes dependency on libs that may be missing on device).
- Draw into a software frame surface, then `SDL_BlitSurface` + `SDL_Flip`
  (no direct writes to the hardware screen surface).
- Added `gallery.log` and color-coded error screens (dark red / dark blue).
- Downscales images larger than 640x480 (nearest neighbour); never upscales.
- `launch.sh` now sets `LD_LIBRARY_PATH` to
  `/mnt/SDCARD/miyoo/lib:/mnt/SDCARD/.tmp_update/lib:/customer/lib`.
- Makefile links `-lSDL -lm` only.

## v0.2 - CI toolchain fix
- Problem: `docker run ghcr.io/shauninman/union-miyoomini-toolchain:latest` failed with
  "denied". That image is not published anywhere.
- Fix: workflow now clones `shauninman/union-miyoomini-toolchain`, runs
  `docker build -t miyoomini-toolchain`, then compiles inside it with
  `source /root/setup-env.sh && make CC=${CROSS_COMPILE}gcc`.
- First CI run is slow (toolchain download and image build).
- Unverified: whether that toolchain's sysroot provides everything needed (SDL 1.2 headers/libs).

## v0.1 - Initial version
- SDL 1.2 C app that scans `./photos` for .jpg/.jpeg/.png and shows them one at a time.
- GitHub workflow: resizes photos with ImageMagick to fit 640x480, cross-compiles,
  zips `Gallery/` as `MiyooGallery.zip`, uploads as artifact, attaches to release on `v*` tags.
- 180 degree screen rotation added on request (software, per-pixel copy).

## Project layout
```
.github/workflows/build.yml   CI: resize photos, build toolchain, compile, zip
src/main.c                    the app
src/stb_image.h               vendored image decoder (public domain)
Makefile                      CC defaults to arm-linux-gnueabihf-gcc
package/Gallery/              launch.sh, config.json (copied to SD card App/Gallery)
dist/                         CI staging: App/Gallery + Media/Photos, zipped
photos/                       put source images here (resized by CI)
```

## Install on device
Unzip `MiyooGallery.zip` at the SD card root: `/mnt/SDCARD/App/Gallery/` (`gallery`, `launch.sh`,
`config.json`) and `/mnt/SDCARD/Media/Photos/` (images). Launch from Apps.

## Ideas / TODO
- Confirm black screen is fixed; adjust `ROTATE_180` if image is upside down.
- Zoom/pan, slideshow auto-advance, on-disk thumbnail cache (faster page loads), filename label.
- Browse folders on the SD card (directory picker) instead of only `./photos`.
- Cache the toolchain Docker image in CI to speed up builds.
