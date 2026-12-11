#!/bin/sh
cd "$(dirname "$0")"
export LD_LIBRARY_PATH="/mnt/SDCARD/miyoo/lib:/mnt/SDCARD/.tmp_update/lib:/customer/lib:$LD_LIBRARY_PATH"
./gallery /mnt/SDCARD/Media/Photos
