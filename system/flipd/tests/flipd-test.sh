#!/bin/sh
# flipd (the Miyoo Mini Flip's system service) against made-up devices: the buttons and the lid as FIFOs of input
# events, the backlight's duty, the clock's limits and the hall sensor as files, fakegame for BananaFront, a second
# for a minute, and the AXP223 as a file of its registers. Checks the backlight level, the dim, the power button's tap
# and hold, the lid (sleeping, or only dark), Settings' Sleep, sleep when idle, the power-off after sleeping with the
# game's state asked for and the game named for the next start (resume-boot), Wi-Fi down asleep and up awake, and the
# battery: its files, the charger, the shutdown when it's empty, its log; and a start by the charger (the charging
# screen, then off).
#   sh system/flipd/tests/flipd-test.sh       (no root needed)
HERE=$(cd "$(dirname "$0")/.." && pwd)
T=$(mktemp -d)
fail=0
make -s -C "$HERE" flipd > /dev/null || { echo "FAIL flipd: the build"; exit 1; }
${CC:-cc} -O2 -o "$T/fakegame" "$HERE/tests/fakegame.c" || { echo "FAIL flipd: fakegame's build"; exit 1; }
mkdir -p "$T/run" "$T/bf" "$T/pwm" "$T/cpu" "$T/data/logs" "$T/wlan0"
# the wifi script: its word (up, down) logged
printf '#!/bin/sh\necho "$1" >> "%s/wifi.log"\n' "$T" > "$T/fakewifi"; chmod +x "$T/fakewifi"
mkfifo "$T/buttons" "$T/lid"
exec 7<>"$T/buttons" 8<>"$T/lid"	# (held open: flipd's ends never see a writer leave)
echo 10 > "$T/pwm/duty_cycle"
echo 1200000 > "$T/cpu/scaling_max_freq"; echo 400000 > "$T/cpu/cpuinfo_min_freq"
# (the min at the top too: run-bananafront-flip holds it there while a game runs)
echo 1200000 > "$T/cpu/scaling_min_freq"
echo 1 > "$T/hall"
# axp <reg 0x00> <reg 0x01> <reg 0xB9> <mV>: the AXP223's registers that flipd reads, rewritten in place (flipd keeps
# the file open). 0x00: 0x30 USB power; 0x01: 0x40 charging; 0xB9: 0x80 | the level
axp() {
    python3 -c 'import sys, os
p, r0, r1, lv, mv = sys.argv[1], *(int(a, 0) for a in sys.argv[2:])
b = bytearray(open(p, "rb").read() if os.path.exists(p) else bytes(256))
raw = mv * 10 // 11
b[0x00], b[0x01], b[0xB9], b[0x78], b[0x79] = r0, r1, lv, raw >> 4, raw & 0x0F
with open(p, "r+b" if os.path.exists(p) else "wb") as f: f.write(b)' "$T/axp" "$@"
}
axp 0x00 0x30 0xD8 3984	# (88 %, on the battery: the Flip's own reading, 2026-12-18)
export FLIPD_AXP="$T/axp" FLIPD_CONF="$T/bananad.conf" FLIPD_RUN="$T/run" FLIPD_BFDATA="$T/bf" FLIPD_PWM="$T/pwm" FLIPD_CPUFREQ="$T/cpu" \
    FLIPD_BUTTONS="$T/buttons" FLIPD_LID="$T/lid" FLIPD_HALL="$T/hall" FLIPD_STOP="fakegame" FLIPD_GAME=fakegame \
    FLIPD_POWEROFF="touch $T/poweroff" FLIPD_MINUTE=1 FAKEGAME_OUT="$T/game" FLIPD_CONF_DEFAULTS="$T/no-defaults" \
    FLIPD_DATA="$T/data" FLIPD_WIFI="$T/fakewifi" FLIPD_NET="$T/wlan0"

# ev <fifo> <code> <value>: a key event and its sync
ev() {
    python3 -c 'import struct, sys
f = open(sys.argv[1], "wb")
f.write(struct.pack("@llHHi", 0, 0, 1, int(sys.argv[2]), int(sys.argv[3])) + struct.pack("@llHHi", 0, 0, 0, 0, 0))' "$@"
}
tap() { ev "$T/buttons" "$1" 1; ev "$T/buttons" "$1" 0; }
POWER=116 KEY_A=30
duty() { cat "$T/pwm/duty_cycle"; }
gstate() { awk '{ print $3 }' /proc/"$G"/stat 2>/dev/null; }
# until <seconds> <test...>: true once the test is, false after the seconds
until_() {
    s=$1; shift; i=0
    while [ $i -lt $((s * 10)) ]; do "$@" && return 0; sleep 0.1; i=$((i + 1)); done
    return 1
}
is() { [ "$($1)" = "$2" ]; }
ok() { "$@" || { echo "FAIL flipd: $WHAT (duty $(duty), game $(gstate), state $(cat "$T/run/flipd-state" 2>/dev/null))"; fail=1; }; }
start() { "$HERE/flipd" 2>> "$T/flipd.log" & F=$!; until_ 3 test -f "$T/run/flipd.pid"; }
stop() { kill "$F" 2>/dev/null; wait "$F" 2>/dev/null; rm -f "$T/run/flipd.pid"; }

"$T/fakegame" --border x "/roms/gba/Orchard Tales.gba" & G=$!

# the level BananaFront keeps, at start (60 %: duty 4 + 76 x 0.36 = 31), and again on SIGHUP (100 %: 80)
printf 'autosleep_minutes = 0\ndim_minutes = 0\n' > "$T/bananad.conf"
echo 60 > "$T/bf/brightness"
start
WHAT="the level at start"; ok until_ 2 is duty 31
echo 100 > "$T/bf/brightness"; kill -HUP $F
WHAT="Settings > Brightness (SIGHUP)"; ok until_ 2 is duty 80

# the power button: a tap sleeps (dark, the game stopped, the clock held low); its press wakes, before the release (a
# tap's release never woke the Flip, 2026-12-31); with the lid open any button wakes it too
tap $POWER
WHAT="a power tap sleeps"; ok until_ 2 is duty 0
WHAT="asleep: the game stopped"; ok until_ 2 is gstate T
WHAT="asleep: the clock at its lowest"; ok is "cat $T/cpu/scaling_max_freq" 400000
# (the min as well: the kernel refuses a max under the min, so the max alone left a game's clock at the top asleep)
WHAT="asleep: the min at its lowest too"; ok is "cat $T/cpu/scaling_min_freq" 400000
# (Wi-Fi up when it slept: down, its chip off; up again on waking, below)
WHAT="asleep: Wi-Fi down"; ok until_ 2 grep -qsx down "$T/wifi.log"
ev "$T/buttons" $POWER 1
WHAT="a power press wakes, before its release"; ok until_ 2 is duty 80
ev "$T/buttons" $POWER 0; sleep 0.5
WHAT="the waking press's release: still awake"; ok is duty 80
WHAT="the power key in the log"; ok grep -q "power down" "$T/flipd.log"
tap $POWER; until_ 2 is duty 0
tap $KEY_A
WHAT="asleep, the lid open: a button wakes it"; ok until_ 2 is duty 80
tap $POWER; until_ 2 is duty 0; tap $POWER
WHAT="awake: the game going on"; ok until_ 2 sh -c "[ \"\$(awk '{ print \$3 }' /proc/$G/stat)\" != T ]"
WHAT="awake: the clock back"; ok is "cat $T/cpu/scaling_max_freq" 1200000
WHAT="awake: the game's min back"; ok is "cat $T/cpu/scaling_min_freq" 1200000
WHAT="awake: Wi-Fi up again"; ok until_ 2 sh -c "tail -n 1 $T/wifi.log | grep -qx up"
# Wi-Fi off when it slept: nothing done to it either way
rm -rf "$T/wlan0" "$T/wifi.log"; tap $POWER; until_ 2 is duty 0; tap $POWER; until_ 2 is duty 80
WHAT="Wi-Fi off: left alone asleep and awake"; ok test ! -f "$T/wifi.log"
mkdir -p "$T/wlan0"

# the lid sends KEY_POWER too, on its own device: never the power button
ev "$T/lid" $POWER 1; ev "$T/lid" $POWER 0; sleep 0.5
WHAT="the lid's KEY_POWER with the lid open is no power tap"; ok is duty 80
# closed: asleep; opened (no event, as on the Flip: its file only): awake
echo 0 > "$T/hall"; ev "$T/lid" $POWER 1
WHAT="the lid closed sleeps"; ok until_ 2 is duty 0
WHAT="the lid closed: the game stopped"; ok until_ 2 is gstate T
tap $KEY_A; sleep 0.5
WHAT="asleep, the lid closed: a button doesn't wake it"; ok is duty 0
echo 1 > "$T/hall"
WHAT="the lid opened wakes"; ok until_ 3 is duty 80

# Settings > Sleep: sleep-now and SIGHUP
touch "$T/run/sleep-now"; kill -HUP $F
WHAT="Settings > Sleep"; ok until_ 2 is duty 0
WHAT="Settings > Sleep: its request taken"; ok until_ 2 test ! -f "$T/run/sleep-now"
tap $POWER; until_ 2 is duty 80
stop

# Closing the lid: Does nothing: only dark, the game going on
printf 'autosleep_minutes = 0\ndim_minutes = 0\nlid_sleep = no\n' > "$T/bananad.conf"
start
echo 0 > "$T/hall"; ev "$T/lid" $POWER 1
WHAT="the lid closed (Does nothing): dark"; ok until_ 2 is duty 0
sleep 0.3
WHAT="the lid closed (Does nothing): the game not stopped"; ok sh -c "[ \"\$(awk '{ print \$3 }' /proc/$G/stat)\" != T ]"
echo 1 > "$T/hall"
WHAT="the lid opened (Does nothing): lit"; ok until_ 3 is duty 80
stop

# left alone: dimmed after a "minute" (30 % of 100: duty 4 + 76 x 0.09 = 10), a button undims; asleep after three
printf 'autosleep_minutes = 3\ndim_minutes = 1\ndim_percent = 30\n' > "$T/bananad.conf"
start
WHAT="dim when idle"; ok until_ 3 is duty 10
tap $KEY_A
WHAT="a button undims"; ok until_ 2 is duty 80
WHAT="sleep when idle"; ok until_ 5 is gstate T
tap $POWER; until_ 2 is duty 80
stop

# asleep a "minute" with Power off after sleeping: the game asked for its state (SIGUSR1), its ROM named on the card
# for the next start (banana/resume-boot, which the menu reads at its start: /run is emptied by the power-off), then
# the command
printf 'autosleep_minutes = 0\ndim_minutes = 0\npoweroff_after_sleep_minutes = 1\n' > "$T/bananad.conf"
start
tap $POWER
WHAT="Power off after sleeping: the game's state"; ok until_ 4 test -f "$T/game.usr1"
WHAT="Power off after sleeping: the command"; ok until_ 3 test -f "$T/poweroff"
WHAT="Power off after sleeping: resume-boot"; ok is "cat $T/data/resume-boot" "rom=/roms/gba/Orchard Tales.gba
emulator=bananafront"
wait "$F" 2>/dev/null
rm -f "$T/poweroff" "$T/run/flipd.pid" "$T/data/resume-boot"

# the power button held: the game saves its state and quits (SIGUSR1: the state and its save file; with SIGTERM only
# the save file, and a game powered off never came back, a tester), named for the next start, the menu is ended
# (SIGTERM: its shutdown animation, which the first card never showed, 2026-12-21) and waited for, and the handheld is
# off. fakemenu: a copy of sleep that a SIGTERM ends
cp "$(command -v sleep)" "$T/fakemenu"
"$T/fakegame" "/roms/gba/b.gba" & G=$!
"$T/fakemenu" 60 & M=$!
printf 'autosleep_minutes = 0\ndim_minutes = 0\npower_long_ms = 500\n' > "$T/bananad.conf"
FLIPD_MENU=fakemenu start
ev "$T/buttons" $POWER 1
WHAT="power held: the game's state"; ok until_ 3 test -f "$T/game.usr1"
WHAT="power held: resume-boot"; ok until_ 3 grep -qsx "rom=/roms/gba/b.gba" "$T/data/resume-boot"
WHAT="power held: the command"; ok until_ 3 test -f "$T/poweroff"
WHAT="power held: the menu ended for its animation"; ok sh -c "! kill -0 $M 2>/dev/null"
WHAT="power held: flipd-state says powering-off (flip-init starts no menu again)"; ok grep -q '^powering-off' "$T/run/flipd-state"
ev "$T/buttons" $POWER 0
wait "$F" 2>/dev/null; wait "$M" 2>/dev/null
rm -f "$T/poweroff" "$T/run/flipd.pid" "$T/game.usr1" "$T/game.term" "$T/data/resume-boot"

# Settings' Shut down on the Flip: /run/banana/poweroff-now and SIGHUP, the same way off (the menu's animation first)
"$T/fakemenu" 60 & M=$!
FLIPD_MENU=fakemenu start
echo menu > "$T/run/poweroff-now"; kill -HUP "$F"
WHAT="Settings' Shut down: the command"; ok until_ 3 test -f "$T/poweroff"
WHAT="Settings' Shut down: the menu ended for its animation"; ok sh -c "! kill -0 $M 2>/dev/null"
WHAT="Settings' Shut down: the request taken"; ok test ! -f "$T/run/poweroff-now"
wait "$F" 2>/dev/null; wait "$M" 2>/dev/null
rm -f "$T/poweroff" "$T/run/flipd.pid"

# the battery: its level and the charger where banana-ui looks (power_supply's layout), on the battery and charging
B="$T/run/power_supply"
"$T/fakegame" "/roms/gba/c.gba" & G=$!
printf 'autosleep_minutes = 0\ndim_minutes = 0\npoweroff_after_sleep_minutes = 1\n' > "$T/bananad.conf"
axp 0x00 0x30 0xD8 3984
start
WHAT="the battery's level"; ok until_ 2 is "cat $B/battery/capacity" 88
WHAT="the battery's state, on the battery"; ok is "cat $B/battery/status" Discharging
WHAT="the battery's type"; ok is "cat $B/battery/type" Battery
# its log: a line a minute (a second here), the level, the voltage and the current (0x7C/0x7D: none set, 0 mA)
WHAT="the battery's log"; ok until_ 3 grep -q "awake game 88% 398[0-9] mV 0 mA$" "$T/data/logs/battery.log"
WHAT="no charger"; ok is "cat $B/usb/online" 0
axp 0x30 0x70 0xD9 4100
WHAT="the charger plugged in"; ok until_ 2 is "cat $B/usb/online" 1
WHAT="charging"; ok is "cat $B/battery/status" Charging
WHAT="the level as it charges"; ok is "cat $B/battery/capacity" 89
# asleep on the charger: no power-off after sleeping (Settings: "not while charging"), one once it's out
tap $POWER; until_ 2 is duty 0; sleep 2.5
WHAT="Power off after sleeping: not while charging"; ok test ! -f "$T/poweroff"
axp 0x00 0x30 0xD9 4000
WHAT="Power off after sleeping: once the charger is out"; ok until_ 4 test -f "$T/poweroff"
wait "$F" 2>/dev/null
rm -f "$T/poweroff" "$T/run/flipd.pid" "$T/game.usr1"

# empty (the level at battery_shutdown_percent) on the battery for a "minute": the game's state, then off. On the
# charger at 0 %: nothing
"$T/fakegame" "/roms/gba/d.gba" & G=$!
printf 'autosleep_minutes = 0\ndim_minutes = 0\nbattery_shutdown_percent = 0\n' > "$T/bananad.conf"
axp 0x30 0x70 0x80 3500
start
sleep 2
WHAT="empty but on the charger: still on"; ok test ! -f "$T/poweroff"
axp 0x00 0x30 0x80 3400
WHAT="empty: the game's state"; ok until_ 4 test -f "$T/game.usr1"
WHAT="empty: off"; ok until_ 3 test -f "$T/poweroff"
WHAT="empty: resume-boot"; ok grep -qsx "rom=/roms/gba/d.gba" "$T/data/resume-boot"
wait "$F" 2>/dev/null
rm -f "$T/poweroff" "$T/run/flipd.pid" "$T/game.usr1"

# a level of 1 % with the shutdown at 0: on
"$T/fakegame" "/roms/gba/e.gba" & G=$!
axp 0x00 0x30 0x81 3450
start
sleep 2.5
WHAT="1 % with the shutdown at 0 %: still on"; ok test ! -f "$T/poweroff"
stop

# started by the charger (0x00 bit 0, the start from ACIN/VBUS): the charging screen, then off, as Onion's does. It
# started the whole system and stayed on ("the device should not stay on while charging", the user, 2026-12-31). A
# "minute" of 8 s here: the screen's 15 s are 2 s, the power hold 0.3 s
kill "$G" 2>/dev/null
printf 'autosleep_minutes = 0\ndim_minutes = 0\npower_long_ms = 300\n' > "$T/bananad.conf"
# charge_start <reg 0x00>: a first start of flipd with the charger in
charge_start() { stop; rm -f "$T/poweroff" "$T/run/flipd-started" "$T/run/flipd-state"; axp "$1" 0x70 0xD9 4100; FLIPD_MINUTE=8 start; }
charge_start 0x31
WHAT="a start by the charger: the charging screen"; ok until_ 2 grep -qsx charging "$T/run/flipd-state"
WHAT="the charging screen: lit"; ok is duty 80
sleep 1
WHAT="the charging screen: up a while"; ok test ! -f "$T/poweroff"
WHAT="the charging screen left alone: off"; ok until_ 3 test -f "$T/poweroff"
WHAT="the charging screen left alone: powering-off for flip-init"; ok grep -qsx powering-off "$T/run/flipd-state"
wait "$F" 2>/dev/null
charge_start 0x31; until_ 2 grep -qsx charging "$T/run/flipd-state"
tap $KEY_A; sleep 1.2; tap $KEY_A; sleep 1.2
WHAT="the charging screen: a button keeps it up"; ok test ! -f "$T/poweroff"
ev "$T/buttons" $POWER 1
WHAT="power held on the charging screen: the system starts"; ok until_ 2 grep -qsx awake "$T/run/flipd-state"
ev "$T/buttons" $POWER 0; sleep 3
WHAT="started from the charging screen: stays on"; ok test ! -f "$T/poweroff"
WHAT="started from the charging screen: the release no sleep"; ok is duty 80
charge_start 0x31; until_ 2 grep -qsx charging "$T/run/flipd-state"
tap $POWER
WHAT="a power tap on the charging screen: off"; ok until_ 2 test -f "$T/poweroff"
wait "$F" 2>/dev/null
charge_start 0x31; until_ 2 grep -qsx charging "$T/run/flipd-state"
axp 0x00 0x30 0xD9 4000
WHAT="the charger out on the charging screen: off"; ok until_ 2 test -f "$T/poweroff"
wait "$F" 2>/dev/null
charge_start 0x31; until_ 2 grep -qsx charging "$T/run/flipd-state"
echo 0 > "$T/hall"; ev "$T/lid" $POWER 1
WHAT="the lid closed on the charging screen: off"; ok until_ 2 test -f "$T/poweroff"
wait "$F" 2>/dev/null; echo 1 > "$T/hall"
# the power key's start with the charger in, and flipd started again (flip-init, after it ended): no charging screen
charge_start 0x30
WHAT="a start by the power key, on the charger: no charging screen"; ok until_ 2 grep -qsx awake "$T/run/flipd-state"
stop; axp 0x31 0x70 0xD9 4100; FLIPD_MINUTE=8 start; sleep 0.5
WHAT="flipd started again: no charging screen"; ok grep -qsx awake "$T/run/flipd-state"
sleep 2
WHAT="flipd started again: stays on"; ok test ! -f "$T/poweroff"
stop
"$T/fakegame" "/roms/gba/e.gba" & G=$!

# the volume keys: in a game they're BananaFront's own (the level untouched); in the menu (no game) 5 up or down from
# BananaFront's level (75 until one is set), clamped at 100, /run/banana/osd written and the menu (fakemenu, a copy of
# sleep: SIGUSR2 ends it) told. The keys did nothing in the Flip's menu (the user, 2026-12-18)
VUP=115 VDOWN=114
rm -f "$T/bf/volume"
start
tap $VUP; sleep 0.5
WHAT="a volume key in a game: BananaFront's, the level left alone"; ok test ! -f "$T/bf/volume"
kill "$G" 2>/dev/null; wait "$G" 2>/dev/null
"$T/fakemenu" 60 & M=$!
stop; FLIPD_MENU=fakemenu start
tap $VUP
WHAT="volume up in the menu: 75 + 5"; ok until_ 2 is "cat $T/bf/volume" 80
WHAT="volume up: the level card's file"; ok is "cat $T/run/osd" "volume 80"
WHAT="volume up: the menu told (SIGUSR2)"; ok until_ 2 sh -c "! kill -0 $M 2>/dev/null"
tap $VDOWN; tap $VDOWN
WHAT="volume down twice: 70"; ok until_ 2 is "cat $T/bf/volume" 70
echo 98 > "$T/bf/volume"; tap $VUP
WHAT="volume up at 98: 100, no more"; ok until_ 2 is "cat $T/bf/volume" 100
ev "$T/buttons" $VDOWN 1; ev "$T/buttons" $VDOWN 2; ev "$T/buttons" $VDOWN 2; ev "$T/buttons" $VDOWN 0
WHAT="volume down held (the driver's repeats): a step each"; ok until_ 2 is "cat $T/bf/volume" 85
stop

# the buttons' device gone (its fd reports an error): flipd ends, for flip-init to start it again with it opened anew.
# Before, it closed it and kept going, the power button dead until a reboot (2026-12-27). A FIFO's writer leaving is
# that error here
mkfifo "$T/buttons2"
FLIPD_BUTTONS="$T/buttons2" start
exec 6> "$T/buttons2"; sleep 0.3; exec 6>&-
WHAT="buttons lost: flipd ends"; ok until_ 3 sh -c "! kill -0 $F 2>/dev/null"
WHAT="buttons lost: said in its log"; ok grep -q "buttons lost" "$T/flipd.log"
stop

kill "$G" 2>/dev/null
[ $fail = 0 ] || sed 's/^/    /' "$T/flipd.log"
rm -rf "$T"
[ $fail = 0 ] && echo "flipd-test: all passed"
exit $fail
