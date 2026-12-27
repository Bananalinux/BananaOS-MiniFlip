# Miyoo Mini Flip: buttons, lid and power, as measured

Measured 2026-12-17 on the device (stock kernel 4.9.84; the installed spruceOS was only paused during the tests). Each button was pressed one at a time, and its
key event and the GPIO pins that went low were recorded. Scripts: `probe-buttons.sh` (static facts plus a pin test),
`probe-buttons2.sh` (key codes, rollover, power, lid). Raw output: `buttons-out.txt`, `buttons2-out.txt`.

## Input devices

| Device | Name | Driver | What it sends |
|---|---|---|---|
| `/dev/input/event0` | `soc:gpio_keys` | `gpio-keys-polled`, autorepeat on | every button, POWER included |
| `/dev/input/event1` | `hall wake key` | `mh248` hall sensor | the lid: `KEY_POWER` (116) when it closes |

No analog sticks, no touch (a `gt911` answers on i2c-1 at 0x5d, but no driver is bound to it), no rumble.

## The map

| Button (printed) | Key code | Linux name | GPIO | The pin's label in the kernel |
|---|---|---|---|---|
| D-pad up | 103 | `KEY_UP` | 1 | GPIO Key Up |
| D-pad down | 108 | `KEY_DOWN` | 69 | GPIO Key Down |
| D-pad left | 105 | `KEY_LEFT` | 70 | GPIO Key Left |
| D-pad right | 106 | `KEY_RIGHT` | 5 | GPIO Key Right |
| A | 57 | `KEY_SPACE` | 7 | **GPIO Key Y** (wrong) |
| B | 29 | `KEY_LEFTCTRL` | 6 | GPIO Key B |
| X | 42 | `KEY_LEFTSHIFT` | 9 | GPIO Key X |
| Y | 56 | `KEY_LEFTALT` | 8 | **GPIO Key A** (wrong) |
| L1 | 18 | `KEY_E` | 14 | **GPIO Key L2** (wrong) |
| R1 | 20 | `KEY_T` | 47 | **GPIO Key R2** (wrong) |
| L2 | 15 | `KEY_TAB` | 13 | **GPIO Key L** (wrong) |
| R2 | 14 | `KEY_BACKSPACE` | 90 | **GPIO Key R** (wrong) |
| SELECT | 97 | `KEY_RIGHTCTRL` | 11 | GPIO Key SELECT |
| START | 28 | `KEY_ENTER` | 10 | GPIO Key START |
| MENU | 1 | `KEY_ESC` | 12 | GPIO Key MENU |
| Volume + | 115 | `KEY_VOLUMEUP` | 43 | GPIO VOLUME+ |
| Volume − | 114 | `KEY_VOLUMEDOWN` | 42 | GPIO VOLUME- |
| POWER | 116 | `KEY_POWER` | 71 | GPIO Key POWER |
| Lid (hall) | 116 on `event1` | `KEY_POWER` | 35 | hall_mh248 |

**Trust the key codes, not the pin labels.** The kernel's labels for A/Y and the four shoulder pins name a
different button than the one printed on the shell. The key codes are right, and they are the same as on every
Miyoo Mini, so the Flip needs no special case in software. Banana's code should
only ever look at key codes. When it reads pins directly (below), use this table's GPIO column, not the labels.

All pins are active low: `hi` at rest, `lo` while pressed. The state is readable at any time in
`/sys/kernel/debug/gpio`.

## Behaviour

- **Polling: every 10 ms.** The press timestamps all fall on the same 10 ms grid (offset ≈ 6.2 ms within each 10 ms,
  over 20 presses), so the driver polls on the 100 Hz tick. The device tree's `poll-interval` of 100 isn't what
  happens. This adds 0–10 ms (5 ms on average) to input latency, which is fine for GBA at 60 fps. If it ever matters,
  BananaFront could read the pins itself once per frame, just before `retro_run`.
- **Autorepeat** is on in the driver: a held key sends `value 2` repeats, the first after ~250 ms. Games and
  emulators must ignore `value 2`. The menu can use it for scrolling or do its own repeat.
- **Rollover:** pressing a second button while holding another works (A held, then B: both report and both pins go
  low). No ghosting seen. Combos (MENU + X, SELECT + START) are possible.
- **POWER** comes on `event0` with the other buttons. Under stock firmware `keymon` turns it into sleep or power off. The kernel does nothing on its own: with both
  paused, a tap only produced the key event. The command line has `powerkey=1`, so a long hold is probably a
  hardware power-off; that wasn't tested.
- **The lid** is its own input device, `event1`. Closing sends `KEY_POWER` press (116, value 1). Opening sent no
  new press (its release or a `KEY_WAKEUP` 143, which the device can also send, wasn't captured). So for the lid's
  state, don't count events:
  - `/sys/devices/soc0/soc/soc:hall-mh248/hallvalue`: `1` = open, `0` = closed
  - or GPIO 35: `hi` = open, `lo` = closed

  **Trap:** a program that reads `event1` without knowing it's the lid sees `KEY_POWER` on every close. Banana must
  read `event1` as "lid", never as "power". The driver also has a framebuffer notifier (`hall_fb_notifier_callback`
  in dmesg), so the lid can wake a blanked screen.
- **MENU** is the only button that isn't part of a game controller. It is Banana's hotkey on this device: tap = pause
  menu, hold + another button = shortcuts (in place of the RG DS's F).
- **Volume keys** are plain keys: nothing in the kernel changes the volume. Today `keymon` (stock) does that. With
  Banana, flipd will.

## Battery and charging (found on the way)

The battery isn't on `/dev/sar` as first assumed: the Flip has an **AXP223 PMIC**, and the stock `axp_test` reads it:

```
$ /customer/app/axp_test
{"battery":51, "voltage":3963, "charging":3}
```

The kernel has no driver for it (no `power_supply` class, no i2c device bound), so `axp_test` talks to it from
userspace over i2c-1. What `charging: 3` means hasn't been checked: compare plugged in and unplugged before
relying on it. flipd can either run `axp_test` once a minute (cheap) or read the AXP223's registers directly over
`/dev/i2c-1` (the address is usually 0x34, not verified here).

## What this means for Banana on the Flip

| RG DS | Mini Flip | Banana's use |
|---|---|---|
| F | MENU (`KEY_ESC`) | tap: pause menu; hold + button: hotkeys |
| L / R | L1 (`KEY_E`) / R1 (`KEY_T`) | GBA L / R, shelf switching in the menu |
| L2 / R2 | L2 (`KEY_TAB`) / R2 (`KEY_BACKSPACE`) | free in GBA games: fast-forward (R2), rewind or slot (L2) |
| L3 / R3 | none | none |
| Lid (`SW_LID` in Banana's code) | `event1` + `hallvalue` | the same lid logic, read from a different source |
| touch | none | everything by buttons |

Proposed hotkeys (MENU held):

| Combo | Action |
|---|---|
| MENU (tap) | pause menu |
| MENU + R1 / L1 | save / load state |
| MENU + R2 | fast-forward (toggle) |
| MENU + UP / DOWN | state slot |
| MENU + VOL+ / VOL− | brightness |
| MENU + SELECT | screenshot |
| MENU + START | quit (saves first) |
| R2 (alone, in a game) | hold for fast-forward (per game setting, off by default) |

A, B, X, Y, L1, R1 go to the GBA (A, B, L, R; X and Y are free for turbo A/B if wanted). SELECT and START are the
GBA's own.
