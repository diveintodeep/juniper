#!/bin/sh
# Runs juniper as an xscreensaver program.
#
# xscreensaver gives every program a window to draw in ($XSCREENSAVER_WINDOW).
# juniper draws text, so this puts a terminal inside that window, makes it
# fill the window, and runs juniper in it. The terminal is alacritty, which
# draws on the graphics card: a frame of 548x144 characters costs it and the X
# server about 2 ms, where it costs xterm and the X server 23 ms.
set -eu

window=${XSCREENSAVER_WINDOW:?run this from xscreensaver}
here=$(dirname "$(readlink -f "$0")")

geometry=$(xwininfo -id "$window" | awk '
    /Absolute upper-left X:/ {x = $4} /Absolute upper-left Y:/ {y = $4}
    /Width:/ {w = $2} /Height:/ {h = $2} END {print w, h, "+" x "+" y}')
set -- $geometry
width=$1 height=$2 position=$3

# xscreensaver starts one program per monitor. Draw on one monitor only and
# leave the others black: an external monitor if one is in use (the primary
# one if several are), otherwise the laptop's built-in panel (eDP, LVDS or
# DSI). This gives that monitor's position on the desktop, like "+2560+0",
# and its width in millimeters, 0 if it does not say.
monitor=$(xrandr --query | awk '
    / connected/ {
        place = ""; mm = 0
        for (i = 3; i <= NF; i++) {
            if ($i ~ /^[0-9]+x[0-9]+\+/) { place = $i; sub(/^[0-9]+x[0-9]+/, "", place) }
            if ($i ~ /^[0-9]+mm$/ && !mm) mm = $i + 0
        }
        if (place == "") next                       # connected but switched off
        if ($1 ~ /^(eDP|LVDS|DSI)/) panel = place " " mm
        else if ($3 == "primary" || external == "") external = place " " mm
    }
    END { print external != "" ? external : panel }')
set -- $monitor
target=${1:-} millimeters=${2:-0}
if [ -n "$target" ] && [ "$position" != "$target" ]; then
    exec sleep infinity
fi

# Characters 1.4 mm wide, so a larger monitor shows more of them: about 250
# across a 14-inch laptop panel, 530 across a 32-inch monitor. A character is
# 0.6 times as wide as the font's pixel size, so that size is 1.4 / 0.6 = 7/3
# pixels for every millimeter-th of the width. Where the monitor does not say
# how large it is, 190 characters across whatever its resolution.
if [ "$millimeters" -gt 0 ]; then
    pixelsize=$((width * 7 / (3 * millimeters)))
else
    pixelsize=$((width / 115))
fi

# A screensaver runs for hours with nobody at the machine, so it runs on 2
# threads at 24 frames a second. On a monitor of 3840x2160 that took 0.8 of
# a processor core, terminal included, where the usual 8 threads at 30 frames
# took 1.3.
#
# The terminal starts at a size of its own; the first thing run inside it
# makes it fill the window, so no cell size has to be known here. The font
# size is in points of 1/72 inch at 96 pixels an inch, 0.75 of the size in
# pixels. The font configuration turns off subpixel antialiasing, which tints
# dim colored text.
exec env WINIT_X11_SCALE_FACTOR=1 FONTCONFIG_FILE="$here/grayscale_fonts.conf" \
    alacritty --embed "$window" \
    -o 'font.normal.family="DejaVu Sans Mono"' \
    -o "font.size=$(awk "BEGIN {print $pixelsize * 0.75}")" \
    -o 'colors.primary.background="#000000"' \
    -e sh -c '"$1" "$2" "$3" "$4"; sleep 0.3; shift 4; exec "$@"' \
    sh "$here/fill_window.py" "$window" "$width" "$height" \
    "$here/juniper" --tour --scene random --scene-seconds 45 --weather random --autonomy --compact-title \
    --threads 2 --fps 24
