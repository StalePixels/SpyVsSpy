#!/bin/sh
# original.sh LIST LOG TURNS: one run of the original in MAME's 48K Spectrum.
# PINESY is the emulator, SPY_ROMS the folder of its ROM sets.
: "${PINESY:=/Applications/Pinesy.app/Contents/MacOS/Pinesy}"
: "${SPY_ROMS:?the folder that has the spectrum ROM set of MAME}"
here=$(cd "$(dirname "$0")" && pwd); mkdir -p "$here/../../build/test"
w=$(mktemp -d "$here/../../build/test/run.XXXXXX")
SPY_LIST=$1 SPY_LOG=$2 SPY_TURNS=$3 SPY_TAP="$here/../../original/SPYVSPY1.TAP" SDL_VIDEODRIVER=dummy \
timeout -k 5 "${SPY_TIME:-100}" "$PINESY" -- spectrum -rompath "$SPY_ROMS" -video none -sound none -nothrottle \
 -skip_gameinfo -noplugins -autoboot_script "$here/original.lua" -autoboot_delay 0 -cfg_directory "$w" -nvram_directory "$w" \
 -snapshot_directory "${SPY_SNAPS:-$w}" > "$w/out" 2>&1
grep -v '^Average\|^Warning' "$w/out"; rm -r "$w"
