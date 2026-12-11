# Miyoo Mini Gallery

SDL 1.2 image gallery for Miyoo Mini (Onion OS). Display is rotated 180 degrees in software
(set `-DROTATE_180=0` in the Makefile to disable).

1. Put images in `photos/` and push to `main`.
2. GitHub Actions resizes them, builds the ARM binary and uploads `MiyooGallery.zip`.
3. Unzip so you have `/mnt/SDCARD/App/Gallery/` on the SD card.
4. Left/Right = browse, B or Menu = exit.

The workflow builds the toolchain Docker image from shauninman/union-miyoomini-toolchain (no prebuilt image is published), so the first step takes a few minutes.
