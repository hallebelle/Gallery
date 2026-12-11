[Uploading README.md…]()
# Miyoo Mini Gallery

SDL 1.2 image gallery for Miyoo Mini (Onion OS). Display is rotated 180 degrees in software
(set `-DROTATE_180=0` in the Makefile to disable).

1. Put images in `photos/` and push to `main`.
2. GitHub Actions resizes them, builds the ARM binary and uploads `MiyooGallery.zip`.
3. Unzip at the SD card root (it contains `App/Gallery/` and `Media/Photos/`, merging with existing folders).
   Photos live in `/mnt/SDCARD/Media/Photos/`, so you can add or remove images there without rebuilding.
4. Controls:
   - Grid (3x2 thumbnails): D-pad = move, L1/R1 = page, A = open, B or Menu = exit.
   - Full view: Left/Right = previous/next, A or B = back to grid, Menu = exit.

The workflow builds the toolchain Docker image from shauninman/union-miyoomini-toolchain (no prebuilt image is published), so the first step takes a few minutes.

## Troubleshooting
The app writes `gallery.log` in `App/Gallery/` on the SD card.
- Dark red screen: no images found. Check that `Media/Photos/` on the SD card contains .jpg/.png files.
- Dark blue screen: an image failed to decode (see the log).
- Black screen and no log file: the binary did not start (missing library or wrong architecture).
