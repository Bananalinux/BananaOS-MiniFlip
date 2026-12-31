#!/bin/sh
# The Miyoo Mini Flip's theme (themes/flip.json) headless at the Flip's 752 x 560: its canvas (376 x 280) drawn at
# exactly 2x, the home -> shelf -> launch path with its own buttons, no complaint about the theme, real pictures.
# The single screen is the top one; the bottom one is left black.
#   OUT=<dir> sh tests/flip-theme.sh      (run.sh runs it)
# Settings as the Flip draws it too (the board named: BANANA_BOARD=mmflip, set here for that run)
HERE=$(cd "$(dirname "$0")/.." && pwd)
OUT=${OUT:-$HERE/tests/out}
FF=$OUT/flipfx
fail=0
sh "$HERE/tests/flip-fixture.sh" "$FF" > /dev/null || { echo "FAIL flip: the fixture"; exit 1; }
log=$OUT/flip.log
"$HERE/banana-ui" --headless "$OUT/flip-" --size 752x560 --assets "$HERE/assets/rnds" --banana "$HERE/assets/banana" \
    --systems "$FF/systems.conf" --roms "$FF/roms" --data "$FF/data" \
    --theme "$HERE/../system/rootfs/usr/share/banana/themes/flip.json" \
    --script "home gba; wait 1000; shot home; press a; wait 1000; shot lib; press right; wait 1000; press left; wait 1000; \
        shot lib2; press a; wait 300; shot launch; wait 1000; wait 1" 2> "$log" || { echo "FAIL flip: banana-ui exited $?"; fail=1; }
grep -q "theme:" "$log" && { echo "FAIL flip: the theme: $(grep 'theme:' "$log" | head -3)"; fail=1; }
grep -q "press right: used, view 1 sys [0-9]* game 5" "$log" || { echo "FAIL flip: right didn't move along the shelf: $(grep 'press right' "$log")"; fail=1; }
grep -q "launch 4: .*Orchard Tales.gba" "$log" || { echo "FAIL flip: the launch: $(grep launch "$log")"; fail=1; }
for s in home lib lib2 launch; do
    f=$OUT/flip-$s-top.png
    [ -s "$f" ] || { echo "FAIL flip: no $f"; fail=1; continue; }
    [ "$(identify -format '%wx%h' "$f")" = 752x560 ] || { echo "FAIL flip: $f isn't 752x560"; fail=1; }
    [ "$(convert "$f" -format '%[fx:standard_deviation>0.01]' info:)" = 1 ] || { echo "FAIL flip: $f is blank"; fail=1; }
done
# exactly 2x: the strip's 1-unit top line (#34323c at y 240) is device rows 480 and 481, the strip (#0f0e13) under it
# and the background (#17161c) over it. At the 640 x 480 default's 1.17x it would be one row at 560 - 40 * 1.17
px() { convert "$OUT/flip-lib-top.png" -format "%[hex:p{$1,$2}]" info: | cut -c1-6; }
[ "$(px 376 479)" = 17161C ] && [ "$(px 376 480)" = 34323C ] && [ "$(px 376 481)" = 34323C ] && [ "$(px 376 482)" = 0F0E13 ] ||
    { echo "FAIL flip: the strip's line isn't 2 px at 480: $(px 376 479) $(px 376 480) $(px 376 481) $(px 376 482)"; fail=1; }
# the shelf's move eased once: by the scroll (behavior.scrollEase), the covers' places following it as it is. A "smooth" on
# them as well restarted their move every frame the scroll changed, and the shelf stood still for 0.5-0.7 s after
# each press on the device (the headless pictures don't show it: they don't step the time)
T=$(dirname "$0")/../../system/rootfs/usr/share/banana/themes/flip.json
grep -q '"scrollEase": "bounce"' "$T" || { echo "FAIL flip: the shelf's scroll isn't eased (behavior.scrollEase)"; fail=1; }
grep -q '"smooth"' "$T" && { echo "FAIL flip: a smooth value in the theme (the shelf eases by its scroll only)"; fail=1; }
# Settings on the one screen (BANANA_BOARD=mmflip, research/miyoo-mini-flip mockups 9 and 10, layout A): START opens
# the groups, a 3 x 2 grid of 224 x 192 tiles with the first one picked (yellow under its icon, at 40,240; the second
# tile's same place not); A opens its page, the card on the left (its light edge at x 24-27, its inside the
# background's colour) and eight rows on the right with the first one picked (yellow at x 500, y 83); the B / A chips
# in the strip (the A chip at 700,520 not the strip's colour). On the bottom screen (not shown on the Flip) what the
# RG DS's top one says
BANANA_BOARD=mmflip "$HERE/banana-ui" --headless "$OUT/flipset-" --size 752x560 --assets "$HERE/assets/rnds" --banana "$HERE/assets/banana" \
    --systems "$FF/systems.conf" --roms "$FF/roms" --data "$FF/data" \
    --theme "$HERE/../system/rootfs/usr/share/banana/themes/flip.json" \
    --script "home gba; wait 1000; press start; wait 1000; shot groups; press a; wait 1000; shot page" 2> "$OUT/flipset.log" ||
    { echo "FAIL flip settings: banana-ui exited $?"; fail=1; }
yellow() { convert "$OUT/flipset-$1-top.png" -format "%[fx:p{$2,$3}.r>0.75 && p{$2,$3}.g>0.55 && p{$2,$3}.b<0.4]" info:; }
[ "$(yellow groups 40 240)" = 1 ] || { echo "FAIL flip settings: the first group's tile isn't the picked one at 40,240"; fail=1; }
[ "$(yellow groups 280 240)" = 0 ] || { echo "FAIL flip settings: the second group's tile is yellow too"; fail=1; }
# a page's rows across the whole screen, no card beside them (the user: "make the options on the whole screen"): the
# first row picked from its left end (30) to its right (715), nothing drawn at the card's place under the rows
[ "$(yellow page 30 83)" = 1 ] && [ "$(yellow page 715 83)" = 1 ] ||
    { echo "FAIL flip settings: the first row isn't picked across the screen (30,83 and 715,83)"; fail=1; }
# and tall, read at arm's length (the user: "this options should be bigger"): the picked row reaches 118, 74 px rows
# with 30 px labels where they were 46 px with 21 px; the second row starts at 142
[ "$(yellow page 30 118)" = 1 ] || { echo "FAIL flip settings: the first row isn't 74 px tall (not picked at 30,118)"; fail=1; }
[ "$(yellow page 500 170)" = 0 ] || { echo "FAIL flip settings: the second row is yellow too"; fail=1; }
[ "$(convert "$OUT/flipset-page-top.png" -format "%[fx:p{25,300}==p{10,300}]" info:)" = 1 ] ||
    { echo "FAIL flip settings: something at 25,300 under the rows (the card's edge?)"; fail=1; }
[ "$(convert "$OUT/flipset-page-top.png" -format "%[fx:p{700,520}==p{700,490}]" info:)" = 0 ] ||
    { echo "FAIL flip settings: no chip in the strip at 700,520"; fail=1; }
# the Flip's own rows (Settings::boardRows): six groups about the handheld, Games with a row for the card's systems
# (the fixture's GBA) and that system's page, and Box art: box art fetched for the systems picked (before, only a game
# at a time from its page; named for the box, not "artworks", the user, 2026-12-31); nothing of the RG DS's (the DS, RetroArch, the second screen, Bluetooth,
# its hotkeys and updates, its two screens' cover rows). "We will not support Nintendo DS on it" (2026-12-17)
BANANA_BOARD=mmflip "$HERE/banana-ui" --headless "$OUT/flipset-" --size 752x560 --assets "$HERE/assets/rnds" --banana "$HERE/assets/banana" \
    --systems "$FF/systems.conf" --roms "$FF/roms" --data "$FF/data" \
    --theme "$HERE/../system/rootfs/usr/share/banana/themes/flip.json" --script "home gba; helpcheck" 2> "$OUT/flipset-rows.log" ||
    { echo "FAIL flip settings rows: banana-ui exited $?"; fail=1; }
rows=$(sed -n 's/.*helpcheck \(.*\): \(fits\|OVERFLOW\).*/\1/p' "$OUT/flipset-rows.log" | grep -v "^Game page\|(with a hint)\| > .* > ")
tiles=$(echo "$rows" | sed 's/ > .*//' | uniq | head -6 | tr '\n' '|')
[ "$tiles" = "Games|Look & sound|Network|Sleep & power|System|About|" ] || { echo "FAIL flip settings rows: the groups are $tiles"; fail=1; }
for want in "Games > Game Boy Advance" "Game Boy Advance > Screen border" "Look & sound > Brightness" "Look & sound > Volume" \
    "Network > Wi-Fi" "Sleep & power > Closing the lid" "System > Language" "About > About" "Power > Shut down" \
    "Games > Box art" "Box art > Fetch box art" "Box art > Systems" "Box art systems > Game Boy Advance"; do
    echo "$rows" | grep -qx "$want" || { echo "FAIL flip settings rows: no $want"; fail=1; }
done
# only the systems with games: the fixture's Game Boy has none (every system in systems.conf was a row, 2026-12-31)
echo "$rows" | grep -qx "Games > Game Boy" && { echo "FAIL flip settings rows: Games lists the Game Boy, which has no games"; fail=1; }
# and the GBA page's Emulator with the card's two cores (BANANA_LIBRETRO: made-up ones), gpSP first: it was left out on
# the Flip, and gpSP or BananaGBA couldn't be picked (a tester, 2026-12-30). With no cores, no row (above)
LR="$OUT/flip-libretro"; mkdir -p "$LR"; : > "$LR/gpsp_libretro.so"; : > "$LR/bananagba_libretro.so"
BANANA_BOARD=mmflip BANANA_LIBRETRO="$LR" "$HERE/banana-ui" --headless "$OUT/flipcore-" --size 752x560 --assets "$HERE/assets/rnds" \
    --banana "$HERE/assets/banana" --systems "$FF/systems.conf" --roms "$FF/roms" --data "$FF/data" \
    --theme "$HERE/../system/rootfs/usr/share/banana/themes/flip.json" --script "home gba; texts" 2> "$OUT/flipcore.log" ||
    { echo "FAIL flip emulator row: banana-ui exited $?"; fail=1; }
row=$(sed -n 's/.*texts row Game Boy Advance > Emulator: //p' "$OUT/flipcore.log")
[ "$row" = "gpSP | BananaGBA" ] || { echo "FAIL flip emulator row: its choices are '$row'"; fail=1; }
bad=$(echo "$rows" | grep -E "Nintendo DS|SuperDrastic|BananaDS|RetroArch|Second screen|Bluetooth|Hotkeys|Updates|Other systems|Top brightness|Bottom brightness|Top screen|Bottom screen|artworks" | head -3)
[ -z "$bad" ] || { echo "FAIL flip settings rows: the RG DS's rows: $bad"; fail=1; }
# the board picks the Flip theme by itself (no --theme, as the handheld starts the menu): the same picture as with it
TH="$HERE/../system/rootfs/usr/share/banana/themes"
BANANA_BOARD=mmflip BANANA_THEMES="$TH" "$HERE/banana-ui" --headless "$OUT/flipboard-" --size 752x560 \
    --assets "$HERE/assets/rnds" --banana "$HERE/assets/banana" --systems "$FF/systems.conf" --roms "$FF/roms" \
    --data "$FF/data" --script "home gba; wait 1000; shot home" 2> "$OUT/flipboard.log" || { echo "FAIL flip board theme: banana-ui exited $?"; fail=1; }
BANANA_BOARD=mmflip "$HERE/banana-ui" --headless "$OUT/flipthemed-" --size 752x560 --assets "$HERE/assets/rnds" \
    --banana "$HERE/assets/banana" --systems "$FF/systems.conf" --roms "$FF/roms" --data "$FF/data" --theme "$TH/flip.json" \
    --script "home gba; wait 1000; shot home" 2> "$OUT/flipthemed.log" || { echo "FAIL flip board theme: banana-ui exited $?"; fail=1; }
# (a few hundred pixels at most: the clock's minute may turn between the two)
d=$(compare -metric AE "$OUT/flipboard-home-top.png" "$OUT/flipthemed-home-top.png" null: 2>&1 | cut -d' ' -f1)
[ "${d%%.*}" -lt 500 ] 2>/dev/null ||
    { echo "FAIL flip board theme: the Flip without --theme isn't drawn as with the Flip theme ($d pixels differ)"; fail=1; }

# the levels the Flip's Volume and Brightness rows show and set: BananaFront's files (BANANAFRONT_DATA), flipd setting
# the backlight from its own. 40 and 60 shown; a step right writes 45 (the volume keys' step) and 70; Power's Sleep asks flipd for its
# sleep as bananad's is asked (BANANA_SLEEP_REQUEST). The Game Boy Advance's Screen border, not set: On (the Flip's
# look, as the launcher reads it), a step left writes off
BF=$OUT/flip-bfdata; rm -rf "$BF"; mkdir -p "$BF"; echo 40 > "$BF/volume"; echo 60 > "$BF/brightness"; rm -f "$OUT/flip-sleep-now"
sed -i '/^ra_border\.gba/d' "$FF/data/settings.conf" 2>/dev/null
BANANA_BOARD=mmflip BANANAFRONT_DATA="$BF" BANANA_SLEEP_REQUEST="$OUT/flip-sleep-now" "$HERE/banana-ui" --headless "$OUT/fliplv-" \
    --size 752x560 --assets "$HERE/assets/rnds" --banana "$HERE/assets/banana" \
    --systems "$FF/systems.conf" --roms "$FF/roms" --data "$FF/data" \
    --theme "$HERE/../system/rootfs/usr/share/banana/themes/flip.json" \
    --script "home gba; press start; row Look & sound top; press up; shot levels; press right; press down; press right; \
        row Game Boy Advance ra_border.gba; press left; row Power sleep; press a; press a" 2> "$OUT/fliplv.log" || { echo "FAIL flip levels: banana-ui exited $?"; fail=1; }
[ "$(cat "$BF/volume")" = 45 ] || { echo "FAIL flip levels: Volume from 40, a step right: $(cat "$BF/volume") in BananaFront's file, not 45 (the keys' 5)"; fail=1; }
[ "$(cat "$BF/brightness")" = 70 ] || { echo "FAIL flip levels: Brightness from 60, a step right: $(cat "$BF/brightness"), not 70"; fail=1; }
grep -q "^ra_border\.gba *= *off" "$FF/data/settings.conf" ||
    { echo "FAIL flip levels: Screen border not set, a step left didn't write off (it wasn't shown as On)"; fail=1; }
[ "$(cat "$OUT/flip-sleep-now" 2>/dev/null)" = menu ] || { echo "FAIL flip levels: Power > Sleep didn't ask for sleep"; fail=1; }
# the volume keys' level card at the top, centred on the Flip's screen (the user: "centered at the top of the screen"),
# over the home screen (drawn at 752 / 640) and over Settings (whose pages draw at 1: there it sat 45 px left of the
# middle). Where the picture with the card differs from the one without, the box's middle is at x 376 (+-3), and at the
# top (its bottom above y 60), and the same size on both (about 310 px wide: it was 364 over the home screen)
for v in home settings; do
    s=""; [ $v = settings ] && s="press start; wait 500; "
    BANANA_BOARD=mmflip "$HERE/banana-ui" --headless "$OUT/fliposd-$v-" --size 752x560 --assets "$HERE/assets/rnds" \
        --banana "$HERE/assets/banana" --systems "$FF/systems.conf" --roms "$FF/roms" --data "$FF/data" \
        --theme "$HERE/../system/rootfs/usr/share/banana/themes/flip.json" \
        --script "home gba; wait 500; ${s}shot plain; level Volume 55; wait 300; shot card" 2> "$OUT/fliposd-$v.log" ||
        { echo "FAIL flip level card: banana-ui exited $?"; fail=1; }
    g=$(convert "$OUT/fliposd-$v-plain-top.png" "$OUT/fliposd-$v-card-top.png" -compose difference -composite \
        -colorspace gray -threshold 5% -trim -format "%w %h %X %Y" info: 2>/dev/null)
    set -- $g
    [ -n "$1" ] && [ $(( ($3 + $1 / 2) > 373 && ($3 + $1 / 2) < 379 )) = 1 ] && [ $(( $4 + $2 < 60 )) = 1 ] &&
        [ $(( $1 >= 300 && $1 <= 320 )) = 1 ] ||
        { echo "FAIL flip level card over the $v screen: not centred at the top ($g: width height x y)"; fail=1; }
done
# one screen: nothing the Flip shows speaks of a second one. Every Settings tile and row it reaches (subpages followed),
# and a game's page (X on a game: it had "Box art, top screen" and "Box art, bottom screen", the user, 2026-12-21)
for w in settings game; do
    case $w in settings) sc="home gba; texts" ;; game) sc="home gba; press a; press x; texts" ;; esac
    BANANA_BOARD=mmflip "$HERE/banana-ui" --headless "$OUT/fliptexts-$w-" --size 752x560 --assets "$HERE/assets/rnds" \
        --banana "$HERE/assets/banana" --systems "$FF/systems.conf" --roms "$FF/roms" --data "$FF/data" \
        --theme "$HERE/../system/rootfs/usr/share/banana/themes/flip.json" --script "$sc" 2> "$OUT/fliptexts-$w.log" ||
        { echo "FAIL flip one screen ($w): banana-ui exited $?"; fail=1; }
    grep -q "texts: [1-9]" "$OUT/fliptexts-$w.log" || { echo "FAIL flip one screen ($w): nothing listed"; fail=1; }
    bad=$(grep "texts \(group\|row\|game\)" "$OUT/fliptexts-$w.log" | grep -i -E "top screen|bottom screen|both screens|second screen|other screen|touch|F \+ |\btop\b|\bbottom\b" | head -3)
    [ -z "$bad" ] || { echo "FAIL flip one screen ($w): $bad"; fail=1; }
done
grep -q "texts game > Box art$" "$OUT/fliptexts-game.log" || { echo "FAIL flip one screen: no Box art row on a game's page"; fail=1; }
# the games where a Miyoo card has them, Roms/GBA, with the Flip's own systems.conf and the root flip-init gives
# (BANANA_ROMS: the card's Roms). The card's FAT is mounted case-sensitive (iocharset=utf8), as this machine's disk is:
# with the menu's /data/roms/gba the Flip showed no games (the user, 2026-12-21). Two games: the GBA shelf, 2 games
# (in a folder of its own under /tmp: the suite's own may be on a disk that ignores case, Windows' under WSL)
R=$(mktemp -d); mkdir -p "$R/Roms/GBA" "$R/data"
: > "$R/Roms/GBA/Orchard Tales.gba"; : > "$R/Roms/GBA/Peel Racer.zip"
BANANA_BOARD=mmflip BANANA_ROMS="$R/Roms" "$HERE/banana-ui" --headless "$OUT/flipcardroms-" --size 752x560 \
    --assets "$HERE/assets/rnds" --banana "$HERE/assets/banana" --data "$R/data" \
    --systems "$HERE/../buildroot/board/mmflip/rootfs/etc/banana/systems.conf" \
    --theme "$HERE/../system/rootfs/usr/share/banana/themes/flip.json" \
    --script "home gba; games gba" 2> "$OUT/flipcardroms.log" || { echo "FAIL flip card roms: banana-ui exited $?"; fail=1; }
grep -q "\[Orchard Tales.gba\].*\[Peel Racer.zip\]\|\[Peel Racer.zip\].*\[Orchard Tales.gba\]" "$OUT/flipcardroms.log" ||
    { echo "FAIL flip card roms: Roms/GBA's two games not on the GBA shelf: $(grep -i "games" "$OUT/flipcardroms.log" | head -2)"; fail=1; }
rm -rf "$R"
# the memory while scrolling a thousand games (the user: "after scroll a lot of games on the menu, it frozes"): each
# title kept as a picture, the theme's text cache had only a count (800), 40 MB of them at the Flip's size, and the Flip
# (about 100 MB, no swap) thrashed until it stood still. 400 games scrolled, a frame each: under 10 MB more (it was
# 22 MB more; 43 MB over 900)
R=$(mktemp -d); mkdir -p "$R/Roms/GBA" "$R/data"
i=0; while [ $i -lt 450 ]; do : > "$R/Roms/GBA/Game Number $i - The Long Adventure of Something (USA, Europe) (En,Fr,De).zip"; i=$((i + 1)); done
P=""; i=0; while [ $i -lt 400 ]; do P="$P press right; frame;"; i=$((i + 1)); done
BANANA_BOARD=mmflip BANANA_ROMS="$R/Roms" "$HERE/banana-ui" --headless "$OUT/flipmem-" --size 752x560 \
    --assets "$HERE/assets/rnds" --banana "$HERE/assets/banana" --data "$R/data" \
    --systems "$HERE/../buildroot/board/mmflip/rootfs/etc/banana/systems.conf" \
    --theme "$HERE/../system/rootfs/usr/share/banana/themes/flip.json" \
    --script "home gba; press a; wait 1000; frame; mem; $P mem" 2> "$OUT/flipmem.log" || { echo "FAIL flip memory: banana-ui exited $?"; fail=1; }
set -- $(sed -n 's/.*mem: RSS[^0-9]*\([0-9]*\) kB.*/\1/p' "$OUT/flipmem.log")
[ $# = 2 ] && [ $(( $2 - $1 < 10240 )) = 1 ] ||
    { echo "FAIL flip memory: 400 games scrolled took the menu from $1 kB to $2 kB (10 MB more at most)"; fail=1; }
rm -rf "$R"
# five rows in view; a page with more scrolls (the user: "make like 5 rows. if more, the user should scroll"): Look &
# sound's sixth row, five steps down, is picked in the bottom place (388-462) and the first row has gone up out of view
BANANA_BOARD=mmflip BANANAFRONT_DATA="$BF" "$HERE/banana-ui" --headless "$OUT/flipscroll-" --size 752x560 \
    --assets "$HERE/assets/rnds" --banana "$HERE/assets/banana" --systems "$FF/systems.conf" --roms "$FF/roms" --data "$FF/data" \
    --theme "$HERE/../system/rootfs/usr/share/banana/themes/flip.json" \
    --script "home gba; press start; row Look & sound top; press up; press down; press down; press down; press down; press down; wait 800; shot down" \
    2> "$OUT/flipscroll.log" || { echo "FAIL flip scroll: banana-ui exited $?"; fail=1; }
picked() { convert "$OUT/flipscroll-down-top.png" -format "%[fx:p{$1,$2}.r>0.75 && p{$1,$2}.g>0.55 && p{$1,$2}.b<0.4]" info:; }
[ "$(picked 30 420)" = 1 ] || { echo "FAIL flip scroll: the sixth row isn't picked in the bottom place (30,420)"; fail=1; }
[ "$(picked 30 83)" = 0 ] || { echo "FAIL flip scroll: the top place is still picked (the list didn't scroll)"; fail=1; }
# the same on a card where BananaFront's folder isn't there yet (no game run on it): the levels went nowhere
BF2=$OUT/flip-bfdata-new; rm -rf "$BF2"
BANANA_BOARD=mmflip BANANAFRONT_DATA="$BF2" "$HERE/banana-ui" --headless "$OUT/fliplv2-" --size 752x560 --assets "$HERE/assets/rnds" \
    --banana "$HERE/assets/banana" --systems "$FF/systems.conf" --roms "$FF/roms" --data "$FF/data" \
    --theme "$HERE/../system/rootfs/usr/share/banana/themes/flip.json" \
    --script "home gba; press start; row Look & sound top; press up; press right; press down; press right" 2> "$OUT/fliplv2.log" ||
    { echo "FAIL flip levels (new card): banana-ui exited $?"; fail=1; }
grep -qx '[0-9]*' "$BF2/volume" 2>/dev/null && grep -qx '[0-9]*' "$BF2/brightness" 2>/dev/null ||
    { echo "FAIL flip levels (new card): no level files in a folder that wasn't there ($(ls "$BF2" 2>&1 | tr '\n' ' '))"; fail=1; }
# the boot animation on one screen (the RG DS's two-panel pictures don't fit 752 x 560), a clamshell: at its end the lid
# open, the power light green (#3ce07a at 512,332, on the base's right edge, as the Flip's, 2026-12-21), the bunch and BANANAOS on the lid's screen, the second
# panel black; closed at the start (the light off, the lid's back over the base: no screen); still loading, the dots
# under the word; the shutdown ends black
BANANA_BOARD=mmflip "$HERE/banana-ui" --headless "$OUT/flipboot-" --size 752x560 --assets "$HERE/assets/rnds" \
    --banana "$HERE/assets/banana" --splash "$HERE/assets/splash" --systems "$FF/systems.conf" --roms "$FF/roms" --data "$FF/data" \
    --script "splash start 400 1; splash end 2000 1; splash wait 2600 0; outro off 1800" 2> "$OUT/flipboot.log" ||
    { echo "FAIL flip boot: banana-ui exited $? ($(tail -1 "$OUT/flipboot.log"))"; fail=1; }
bpx() { convert "$OUT/flipboot-$1-top.png" -format "%[hex:p{$2,$3}]" info: | cut -c1-6; }
yellows_in() { convert "$OUT/$1-top.png" -crop "$2" +repage -fx "r>0.75 && g>0.55 && b<0.4" -format "%[fx:mean>0.02]" info:; }
yellows() { convert "$OUT/flipboot-$1-top.png" -crop "$2" +repage -fx "r>0.75 && g>0.55 && b<0.4" -format "%[fx:mean>0.02]" info:; }
[ "$(bpx end 512 332)" = 3CE07A ] || { echo "FAIL flip boot: the power light isn't green at the end ($(bpx end 512 332))"; fail=1; }
[ "$(yellows end 216x96+268+56)" = 1 ] || { echo "FAIL flip boot: no bunch on the lid's screen"; fail=1; }
[ "$(yellows end 216x16+268+158)" = 1 ] || { echo "FAIL flip boot: no BANANAOS on the lid's screen"; fail=1; }
[ "$(convert "$OUT/flipboot-end-bot.png" -format '%[fx:maxima]' info:)" = 0 ] || { echo "FAIL flip boot: the second panel isn't black"; fail=1; }
[ "$(yellows start 752x560+0+0)" = 0 ] && ! convert "$OUT/flipboot-start-top.png" -format '%c' histogram:info: | grep -qi 3CE07A ||
    { echo "FAIL flip boot: the console isn't closed and off at 400 ms (a screen or the light showing)"; fail=1; }
[ "$(convert "$OUT/flipboot-wait-top.png" -crop 40x8+354+176 +repage -format '%[fx:standard_deviation>0.01]' info:)" = 1 ] ||
    { echo "FAIL flip boot: no loading dots on the screen while the menu isn't ready"; fail=1; }
[ "$(convert "$OUT/flipboot-off-top.png" -format '%[fx:maxima]' info:)" = 0 ] || { echo "FAIL flip boot: the shutdown doesn't end black"; fail=1; }
# the first boot's arrival on one screen (it was the two panels' alone, and the Flip's first boot went straight to the
# setup, the user, 2026-12-21): the drawn console's screen zoomed into, the lead banana flying in the middle of the
# screen, and the card with "Welcome to" over BANANAOS (its caption was drawn on the part of Settings the Flip hides)
BANANA_BOARD=mmflip "$HERE/banana-ui" --headless "$OUT/fliparr-" --size 752x560 --assets "$HERE/assets/rnds" --banana "$HERE/assets/banana" \
    --splash "$HERE/assets/splash" --systems "$FF/systems.conf" --roms "$FF/roms" --data "$FF/data" \
    --script "arrival zoom 800; arrival fly 2600; arrival card 6200" 2> "$OUT/fliparr.log" || { echo "FAIL flip arrival: banana-ui exited $?"; fail=1; }
grep -q "arrival card at 6200 ms (one screen)" "$OUT/fliparr.log" || { echo "FAIL flip arrival: not the one-screen one"; fail=1; }
[ "$(yellows_in fliparr-zoom 400x300+176+40)" = 1 ] || { echo "FAIL flip arrival: no bunch filling the screen at the zoom"; fail=1; }
[ "$(yellows_in fliparr-fly 200x160+276+120)" = 1 ] || { echo "FAIL flip arrival: no lead banana in the middle of the flight"; fail=1; }
[ "$(convert "$OUT/fliparr-card-top.png" -crop 752x40+0+185 +repage -fx "r>0.85 && g>0.85 && b>0.8" -format "%[fx:mean>0.003]" info:)" = 1 ] ||
    { echo "FAIL flip arrival: no \"Welcome to\" over BANANAOS on the card"; fail=1; }
# the first-time setup on the Flip: no DS name slide (it plays no DS games): A on the time zone goes on to
# RetroAchievements; the RG DS's goes to the name
rm -rf "$OUT/flipsetup-data"; cp -r "$FF/data" "$OUT/flipsetup-data"
BANANA_BOARD=mmflip "$HERE/banana-ui" --headless "$OUT/flipsetup-" --size 752x560 --assets "$HERE/assets/rnds" --banana "$HERE/assets/banana" \
    --systems "$FF/systems.conf" --roms "$FF/roms" --data "$OUT/flipsetup-data" \
    --script "home gba; setupat timezone; setupstate; press a; setupstate" 2> "$OUT/flipsetup.log" ||
    { echo "FAIL flip setup: banana-ui exited $?"; fail=1; }
grep "setupstate:" "$OUT/flipsetup.log" | tail -n 1 | grep -q "slide=retroachievements" ||
    { echo "FAIL flip setup: after the time zone: $(grep 'setupstate:' "$OUT/flipsetup.log" | tail -n 1)"; fail=1; }
# the battery on the Flip: flipd's files in power_supply's layout (no driver for the AXP223 in the stock kernel),
# where BANANA_POWER_SUPPLY says; banana-ui read only /sys/class/power_supply and showed no battery
PS="$OUT/flip-power"; rm -rf "$PS"; mkdir -p "$PS/battery" "$PS/usb"
echo Battery > "$PS/battery/type"; echo 42 > "$PS/battery/capacity"; echo Charging > "$PS/battery/status"
echo USB > "$PS/usb/type"; echo 1 > "$PS/usb/online"
BANANA_BOARD=mmflip BANANA_POWER_SUPPLY="$PS" "$HERE/banana-ui" --headless "$OUT/flippower-" --size 752x560 --assets "$HERE/assets/rnds" \
    --banana "$HERE/assets/banana" --systems "$FF/systems.conf" --roms "$FF/roms" --data "$FF/data" \
    --script "home gba; powerstate" 2> "$OUT/flippower.log" || { echo "FAIL flip battery: banana-ui exited $?"; fail=1; }
grep -q "powerstate: percent=42 charging=1" "$OUT/flippower.log" ||
    { echo "FAIL flip battery: $(grep 'powerstate:' "$OUT/flippower.log" || echo 'no powerstate line')"; fail=1; }
# and the banana on the status line: green while charging, as the Flip theme draws it (it had no sign of the charger).
# On a card as the Flip starts it the first time (no theme picked, no banana/themes yet): the examples copied to the
# card, but not flip.json (nor its colours, flip-*.json), which would win over the image's from then on and keep the card
# on its first version
for c in charging on; do
    D="$OUT/flipcharge-$c-data"; rm -rf "$D"; cp -r "$FF/data" "$D"; rm -rf "$D/themes"
    BANANA_BOARD=mmflip BANANA_THEMES="$D/themes" BANANA_IMAGE_THEMES="$TH" "$HERE/banana-ui" --headless "$OUT/flipcharge-$c-" \
        --size 752x560 --assets "$HERE/assets/rnds" --banana "$HERE/assets/banana" --systems "$FF/systems.conf" --roms "$FF/roms" \
        --data "$D" --script "home gba; battery 50 $c; wait 500; shot home" 2> "$OUT/flipcharge-$c.log" || { echo "FAIL flip charging: banana-ui exited $?"; fail=1; }
done
[ -f "$OUT/flipcharge-on-data/themes/glass-dark.json" ] && [ ! -e "$OUT/flipcharge-on-data/themes/flip.json" ] &&
    [ ! -e "$OUT/flipcharge-on-data/themes/flip-gray.json" ] ||
    { echo "FAIL flip themes on the card: $(ls "$OUT/flipcharge-on-data/themes" 2>&1 | tr '\n' ' ')"; fail=1; }
# (the banana's corner of the status line: green pixels in it)
green() { convert "$OUT/flipcharge-$1-home-top.png" -crop 80x32+600+0 +repage -fx "g - r > 0.2" -format '%[fx:mean > 0.01]' info:; }
[ "$(green charging)" = 1 ] && [ "$(green on)" = 0 ] ||
    { echo "FAIL flip charging: the banana isn't green while charging, or is on the battery ($(green charging) $(green on))"; fail=1; }
# box art whole, whatever its shape: a tall cover (NES, Mega Drive) with a red band at its top and a blue one at its
# bottom, picked on the shelf (72 x 54 at 1.42x around 188,93: the tall cover's box 165-211 x 54-131, device 2x), both
# bands seen; and halfway through the launch growing it (both bands in its middle column). A GBA cart's wide window filled with the cover
# cut its top and bottom off, the title with them (a tester, 2026-12-30)
TC="$OUT/fliptall"; rm -rf "$TC"; mkdir -p "$TC/roms/gba/media/box" "$TC/data"
head -c 4096 /dev/zero > "$TC/roms/gba/Tall Tale.gba"
convert -size 150x250 xc:'#808080' -fill '#ff0000' -draw 'rectangle 0,0 150,30' -fill '#0000ff' -draw 'rectangle 0,220 150,250' \
    "$TC/roms/gba/media/box/Tall Tale.png"
"$HERE/banana-ui" --headless "$OUT/fliptall-" --size 752x560 --assets "$HERE/assets/rnds" --banana "$HERE/assets/banana" \
    --systems "$FF/systems.conf" --roms "$TC/roms" --data "$TC/data" --theme "$HERE/../system/rootfs/usr/share/banana/themes/flip.json" \
    --script "home gba; wait 800; press a; wait 1500; shot lib; press a; wait 330; shot launch; wait 1" 2> "$OUT/fliptall.log" ||
    { echo "FAIL flip box art: banana-ui exited $?"; fail=1; }
tpx() { convert "$OUT/fliptall-$1-top.png" -format "%[hex:p{$2,$3}]" info: | cut -c1-6; }
[ "$(tpx lib 376 114)" = FF0000 ] && [ "$(tpx lib 376 256)" = 0000FF ] && [ "$(tpx lib 376 185)" = 808080 ] ||
    { echo "FAIL flip box art: a tall cover isn't whole on the shelf (top $(tpx lib 376 114), middle $(tpx lib 376 185), bottom $(tpx lib 376 256))"; fail=1; }
band() { convert "$OUT/fliptall-launch-top.png" -crop 1x480+376+0 +repage -fx "$1" -format '%[fx:mean > 0.01]' info:; }
[ "$(band 'r > 0.9 && g < 0.1 && b < 0.1')" = 1 ] && [ "$(band 'b > 0.9 && r < 0.1 && g < 0.1')" = 1 ] ||
    { echo "FAIL flip box art: the launch's cover isn't whole (red $(band 'r > 0.9 && g < 0.1 && b < 0.1'), blue $(band 'b > 0.9 && r < 0.1 && g < 0.1'))"; fail=1; }
# Wi-Fi joined: its mark before the clock on the status line (canvas 236-250 x 7-21, device 472-500 x 14-42); not
# joined, nothing there. Nothing on the screen said Wi-Fi worked (a tester, 2026-12-30)
for w in up down; do
    mkdir -p "$OUT/flip-wlan-$w"; echo "$w" > "$OUT/flip-wlan-$w/operstate"
    BANANA_BOARD=mmflip BANANA_WLAN="$OUT/flip-wlan-$w" "$HERE/banana-ui" --headless "$OUT/flipwifi-$w-" --size 752x560 \
        --assets "$HERE/assets/rnds" --banana "$HERE/assets/banana" --systems "$FF/systems.conf" --roms "$FF/roms" \
        --data "$FF/data" --theme "$HERE/../system/rootfs/usr/share/banana/themes/flip.json" \
        --script "home gba; wait 500; shot home" 2> "$OUT/flipwifi-$w.log" || { echo "FAIL flip wifi: banana-ui exited $?"; fail=1; }
done
lit() { convert "$OUT/flipwifi-$1-home-top.png" -crop 28x28+472+14 +repage -format '%[fx:maxima > 0.8]' info:; }
[ "$(lit up)" = 1 ] && [ "$(lit down)" = 0 ] ||
    { echo "FAIL flip wifi: the mark isn't there joined, or is there not joined ($(lit up) $(lit down))"; fail=1; }
# nothing said twice on the small screen (the user, 2026-12-18): the shelf's status line without the system's name and
# its games (the tab says it), the card without "12 / 1071"; Settings without "6 groups" and a page's "01 / 05" (the
# Settings ones over the page's texture: text is 0.2 and more, the texture 0.03)
range() { convert "$OUT/$1-top.png" -crop "$2" +repage -format '%[fx:maxima - minima < 0.1]' info:; }
quiet() { convert "$OUT/$1-top.png" -crop "$2" +repage -format '%[fx:standard_deviation < 0.08]' info:; }
[ "$(range flip-lib 400x50+0+0)" = 1 ] || { echo "FAIL flip shelf: something on the status line's left (the system's name?)"; fail=1; }
[ "$(range flip-lib 140x24+560+282)" = 1 ] || { echo "FAIL flip shelf: something at the card's top right (the count?)"; fail=1; }
[ "$(quiet flipset-groups 250x30+150+14)" = 1 ] || { echo "FAIL flip settings: something beside Settings (the groups' count?)"; fail=1; }
[ "$(quiet flipset-groups 200x26+516+402)" = 1 ] || { echo "FAIL flip settings: a line under About on its tile (\"about\" again?)"; fail=1; }
[ "$(quiet flipset-page 130x34+590+14)" = 1 ] || { echo "FAIL flip settings: something at the page's top right (the rows' count?)"; fail=1; }
# each group tile's icon ends above its name (the user: "system is on top of the icon"): the band between them, 93-103 px
# down each tile, is empty on all six. Drawn three times its size, the moon, the gear, the picture and the phone reached
# into their names
for t in 0 1 2 3 4 5; do
    [ "$(quiet flipset-groups 180x10+$((46 + t % 3 * 240))+$((64 + t / 3 * 204 + 93)))" = 1 ] ||
        { echo "FAIL flip settings: tile $t's icon runs into its name (something 93-103 px down the tile)"; fail=1; }
done
# a change in Theme options (the accent colour) reloads the theme: still the Flip's, not the RG DS's dark one the card's
# settings name (it drew that, its top screen alone, and the Flip ran out of memory; the device, 2026-12-18). The RG DS's
# puts its icons and BANANAOS at the status line's left, the Flip's leaves it empty
D="$OUT/flipaccent-data"; rm -rf "$D"; cp -r "$FF/data" "$D"; rm -rf "$D/themes"
sed -i '/^theme *=/d; /^accent *=/d' "$D/settings.conf"; printf 'theme = dark\naccent = yellow\n' >> "$D/settings.conf"
BANANA_BOARD=mmflip BANANA_THEMES="$D/themes" BANANA_IMAGE_THEMES="$TH" "$HERE/banana-ui" --headless "$OUT/flipaccent-" --size 752x560 \
    --assets "$HERE/assets/rnds" --banana "$HERE/assets/banana" --systems "$FF/systems.conf" --roms "$FF/roms" --data "$D" \
    --script "home gba; wait 500; shot before; press start; row Theme options accent; press right; wait 300; shot picked; press b; press b; press b; press b; wait 800; shot after" \
    2> "$OUT/flipaccent.log" || { echo "FAIL flip accent: banana-ui exited $?"; fail=1; }
grep -q "^accent *= *orange" "$D/settings.conf" ||
    { echo "FAIL flip accent: yellow and a step right isn't orange ($(grep '^accent *=' "$D/settings.conf"))"; fail=1; }
# and it's the Flip theme's: its selection orange now (it had a yellow of its own, and the row changed nothing on it)
[ "$(convert "$OUT/flipaccent-after-top.png" -crop 240x240+256+100 +repage -fx "r > 0.85 && g > 0.4 && g < 0.62 && b < 0.3" -format '%[fx:mean > 0.003]' info:)" = 1 ] ||
    { echo "FAIL flip accent: no orange on the home screen after picking it"; fail=1; }
[ "$(range flipaccent-before 400x50+0+0)" = 1 ] && [ "$(range flipaccent-after 400x50+0+0)" = 1 ] ||
    { echo "FAIL flip accent: not the Flip's theme after changing the accent colour (the RG DS's status line?)"; fail=1; }
# the Flip's colour themes (flip-gray.json ...): flip.json's layout ("layout") in colours of their own. White, a light
# one: drawn with no complaint about the theme, its background, the strip's line and the strip in White's colours at
# the places flip.json's are (the lines the 2x check above reads), its hint keys dark on light
BANANA_BOARD=mmflip "$HERE/banana-ui" --headless "$OUT/flipwhite-" --size 752x560 --assets "$HERE/assets/rnds" \
    --banana "$HERE/assets/banana" --systems "$FF/systems.conf" --roms "$FF/roms" --data "$FF/data" --theme "$TH/flip-white.json" \
    --script "home gba; press a; wait 1000; shot lib" 2> "$OUT/flipwhite.log" || { echo "FAIL flip colours: banana-ui exited $?"; fail=1; }
grep -q "theme:" "$OUT/flipwhite.log" && { echo "FAIL flip colours: the theme: $(grep 'theme:' "$OUT/flipwhite.log" | head -2)"; fail=1; }
wpx() { convert "$OUT/flipwhite-lib-top.png" -format "%[hex:p{$1,$2}]" info: | cut -c1-6; }
[ "$(wpx 376 479)" = ECEBE6 ] && [ "$(wpx 376 480)" = CFCCC3 ] && [ "$(wpx 376 482)" = DEDBD3 ] ||
    { echo "FAIL flip colours: White's background, strip line and strip aren't its own: $(wpx 376 479) $(wpx 376 480) $(wpx 376 482)"; fail=1; }
# the Theme row on the Flip (Look & sound): Banana, its default, first, then the seven colours; none of the RG DS's
# themes (laid out for two screens: on the Flip they ran out of memory). And on the RG DS none of the Flip's
D="$OUT/flipthemes-data"; rm -rf "$D"; cp -r "$FF/data" "$D"; rm -rf "$D/themes"; mkdir -p "$D/themes"
sed -i '/^theme *=/d; /^accent *=/d' "$D/settings.conf"
for b in mmflip rgds; do
    sz=752x560; [ $b = rgds ] && sz=640x480
    BANANA_BOARD=$b BANANA_THEMES="$D/themes" BANANA_IMAGE_THEMES="$TH" "$HERE/banana-ui" --headless "$OUT/flipthemes-$b-" --size $sz \
        --assets "$HERE/assets/rnds" --banana "$HERE/assets/banana" --systems "$FF/systems.conf" --roms "$FF/roms" --data "$D" \
        --script "home gba; texts" 2> "$OUT/flipthemes-$b.log" || { echo "FAIL flip theme row ($b): banana-ui exited $?"; fail=1; }
done
row=$(sed -n 's/.*texts row Look & sound > Theme: //p' "$OUT/flipthemes-mmflip.log")
[ "$row" = "Banana | Black | Glacier | Gray | Indigo | Pink | White | Yellow" ] || { echo "FAIL flip theme row: the Flip's choices are: $row"; fail=1; }
row=$(sed -n 's/.*texts row Look & sound > Theme: //p' "$OUT/flipthemes-rgds.log")
case "$row" in "Dark | Light | Carts | "*) ;; *) echo "FAIL flip theme row: the RG DS's choices are: $row"; fail=1 ;; esac
echo "$row" | grep -q -E "Banana|Glacier|Indigo|Yellow" && { echo "FAIL flip theme row: the Flip's themes on the RG DS: $row"; fail=1; }
# picked there: a step right from Banana is Black, saved as the card's theme. The menu started again on that card, as
# the Flip starts it (no --theme; a headless run keeps its first menu through a change, the handheld makes it again):
# Black's background (#0a0a0c) and Black's accent on the picked tile (#f4f4f4), the Flip's layout (its status line's
# left empty)
BANANA_BOARD=mmflip BANANA_THEMES="$D/themes" BANANA_IMAGE_THEMES="$TH" "$HERE/banana-ui" --headless "$OUT/flippick-" --size 752x560 \
    --assets "$HERE/assets/rnds" --banana "$HERE/assets/banana" --systems "$FF/systems.conf" --roms "$FF/roms" --data "$D" \
    --script "home gba; press start; row Look & sound theme; press right" 2> "$OUT/flippick.log" || { echo "FAIL flip theme pick: banana-ui exited $?"; fail=1; }
grep -q "^theme *= *user:flip-black" "$D/settings.conf" || { echo "FAIL flip theme pick: $(grep '^theme' "$D/settings.conf" || echo 'no theme saved')"; fail=1; }
BANANA_BOARD=mmflip BANANA_THEMES="$D/themes" BANANA_IMAGE_THEMES="$TH" "$HERE/banana-ui" --headless "$OUT/flippick-" --size 752x560 \
    --assets "$HERE/assets/rnds" --banana "$HERE/assets/banana" --systems "$FF/systems.conf" --roms "$FF/roms" --data "$D" \
    --script "home gba; wait 1000; shot after" 2> "$OUT/flippick2.log" || { echo "FAIL flip theme pick: banana-ui exited $?"; fail=1; }
kpx() { convert "$OUT/flippick-after-top.png" -format "%[hex:p{$1,$2}]" info: | cut -c1-6; }
[ "$(kpx 376 470)" = 0A0A0C ] && [ "$(kpx 376 113)" = F4F4F4 ] && [ "$(range flippick-after 400x50+0+0)" = 1 ] ||
    { echo "FAIL flip theme pick: the home screen isn't Black's Flip layout (background $(kpx 376 470), the picked tile's frame $(kpx 376 113))"; fail=1; }

# the charging screen, after a start by the charger (banana-ui --charging, while flipd says "charging"): the bunch and a
# battery of five bars, one each 20 %, the next one blinking (lit here). At 47 %: three lit (two and the blinking one),
# two dark; full: all five. Plugging the charger in started the whole system, and it stayed on (the user, 2026-12-31)
"$HERE/banana-ui" --headless "$OUT/flipcharge-" --size 752x560 --assets "$HERE/assets/rnds" --banana "$HERE/assets/banana" \
    --systems "$FF/systems.conf" --roms "$FF/roms" --data "$FF/data" --script "charging half 47; charging full 100" 2> "$OUT/flipcharge.log" ||
    { echo "FAIL flip charging screen: banana-ui exited $?"; fail=1; }
cpx() { convert "$OUT/flipcharge-$1-top.png" -format "%[hex:p{$2,$3}]" info: | cut -c1-6; }
bars() { for x in 316 344 372 400 428; do [ "$(cpx "$1" $x 388)" = 7AE07A ] && printf 1 || printf 0; done; }
[ "$(bars half)" = 11100 ] && [ "$(bars full)" = 11111 ] && [ "$(cpx half 375 300)" != 000000 ] ||
    { echo "FAIL flip charging screen: bars $(bars half) at 47 %, $(bars full) full, the bunch $(cpx half 375 300)"; fail=1; }

[ $fail = 0 ] && echo "flip theme: all checks passed"
exit $fail
