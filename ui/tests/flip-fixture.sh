#!/bin/sh
# A small GBA library for the Flip theme's headless pictures: made-up games with made-up label art (no game art is
# shipped), play stats for some, a favourite.
#   tests/flip-fixture.sh <dir>     then: banana-ui --roms <dir>/roms --data <dir>/data --systems <dir>/systems.conf ...
set -e
D=${1:?usage: flip-fixture.sh <dir>}
rm -rf "$D"; mkdir -p "$D/roms/gba/media/box" "$D/data"
FONT=$(cd "$(dirname "$0")/.." && pwd)/assets/banana/fonts/Inter-Bold.ttf
label() {   # label <file> <colour> <colour 2> <text>
    convert -size 240x160 "gradient:$2-$3" -gravity center -fill white -font "$FONT" -pointsize 22 -annotate 0 "$4" "$1"
}
n=0
for g in "Orchard Tales:#3f8f3a:#1d3d1a" "Starfall Raiders:#202060:#05051a" "Peel Racer:#5a7fd0:#2a3a20" \
         "Tidal Golem:#a05a70:#20101a" "Banana Blocks:#c07020:#301808" "Moonlit Keep:#304060:#0a0a18" \
         "Fruit Fighters:#b03030:#200808" "Grove Quest:#408060:#102018"; do
    name=${g%%:*}; rest=${g#*:}; c1=${rest%%:*}; c2=${rest#*:}
    head -c 4096 /dev/zero > "$D/roms/gba/$name.gba"
    label "$D/roms/gba/media/box/$name.png" "$c1" "$c2" "$name"
    n=$((n + 1))
done
# the Game Boy Advance's games, and a system with none (the Game Boy: no row of its own in Settings > Games)
cat > "$D/systems.conf" <<'CONF'
[gba]
name = Game Boy Advance
maker = Nintendo
ext = gba zip 7z
run = /usr/libexec/banana/run-gba %ROM%

[gb]
name = Game Boy
maker = Nintendo
ext = gb zip 7z
run = /usr/libexec/banana/run-gba %ROM%
CONF
# play stats for two games (plays, seconds, last played), a favourite: library.cpp's files
now=$(date +%s)
printf 'gba/Orchard Tales.gba\t14\t51600\t%s\ngba/Peel Racer.gba\t3\t5400\t%s\n' $((now - 3600)) $((now - 90000)) \
    > "$D/data/playstats.tsv"
echo "gba/Orchard Tales.gba" > "$D/data/favorites.txt"
echo "flip fixture in $D: $n games"
