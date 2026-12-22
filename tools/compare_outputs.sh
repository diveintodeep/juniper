#!/bin/sh
# Checks that a change leaves the picture as it was: last frames, of every
# place in every weather from the chase view and on tour, are summed and
# compared with sums recorded earlier.
#
#   tools/compare_outputs.sh record [sums-file]   before the change
#   tools/compare_outputs.sh [sums-file]          after it: lists what differs
#
# It runs the ./juniper of the folder it is called from, 14 at a time.
set -e
mode=compare
[ "$1" = record ] && { mode=record; shift; }
sums=${1:-/tmp/juniper-outputs.sums}
dir=$(mktemp -d)
n=100
# The scenes are those that the settings file, as the program writes it, has
# a "stars.SCENE" line for.
XDG_CONFIG_HOME=$dir ./juniper --frames 1 --size 20x5 > /dev/null
scenes=$(sed -n 's/^# stars\.\(.*\) = .*/\1/p' "$dir/juniper/juniper.conf")
rm -r "$dir/juniper"
# No settings file: the outputs must not depend on whose machine this is.
run() { n=$((n + 1)); echo "./juniper --config /dev/null $* | md5sum | cut -c1-12 > $dir/$n; echo \"\$(cat $dir/$n)  $*\" > $dir/$n"; }
{
    for scene in $scenes; do
        for weather in clear rain snow; do
            run --seed 5 --scene $scene --weather $weather --frames 400 --size 160x50
            run --seed 9 --scene $scene --weather $weather --tour --autonomy --compact-title \
                --frames 900 --size 250x70
        done
    done
    run --seed 3 --scene random --weather random --autonomy --frames 4000 --size 120x40
    run --seed 4 --tour --frames 2500 --size 548x144
} | xargs -P 14 -I{} sh -c '{}'
cat "$dir"/* > "$dir.sums"
rm -r "$dir"
if [ $mode = record ]; then
    mv "$dir.sums" "$sums"
    echo "recorded $(wc -l < "$sums") outputs in $sums"
elif diff "$sums" "$dir.sums"; then
    rm "$dir.sums"
    echo "all $(wc -l < "$sums") outputs are as recorded"
else
    rm "$dir.sums"
    echo "outputs differ from $sums" >&2
    exit 1
fi
