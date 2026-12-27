# Phase 2: BananaFront on the Flip

BananaFront (Banana's own libretro frontend) with gpSP, built with Banana's toolchain, running a real game on the
device. Nothing comes from the installed CFW: it is only paused while the tests run ([bf-run.sh](bf-run.sh)).

## What was built

| Part | Where | What |
|---|---|---|
| gpSP | libretro/gpsp at `5819380` (the commit BananaLinux's image pins) | `CPU_ARCH=arm HAVE_DYNAREC=1 MMAP_JIT_CACHE=1`, `-O3`, Cortex-A7 NEON flags through `CC`. Stripped: 766 KB |
| BananaFront | `Banana/BananaFront`, branch `flip` on `1e087ab` (not pushed) | `make flip` → `build/flip/bananafront` (563 KB), static zlib 1.3.1 (the device has none) |
| Video | `src/fbdev.c` (new) | fb0 with 3 pages; the drawing and `FBIOPAN_DISPLAY` on a thread pinned to the second core, an eventfd as the flip event; NEON 3x for 240x160, whole multiples in C otherwise; the menu's canvas copied into a page. **Everything drawn turned 180°: the panel is mounted upside down** |
| Border, pop-ups | `src/fbdev.c` | No second plane on fb0, so BananaFront's overlay (the border PNG, the state-saved and volume pop-ups) is blended into the page in software, after the scale. The game sits in the border's hole (`--border-rect 16,0,720,480`). The area around the game is redrawn only when the overlay changes or a page hasn't had it yet (3 pages, so 3 times); each frame blends only the overlay's visible pixels inside the game (a per-row span, none for a plain border) |
| Load boost | `src/cpugov.c`, `src/main.c`, `src/core.c` | The game's load at the top clock (scaling_min_freq raised, put back after). The log times the unzip, the copy for the core and the core's own load |
| Tests | `tests/test_fbdev.c`, `make flip-test-host` | fbdev.c's drawing on a RAM page, read back the way the player sees it: GBA 3× through the NEON path, 2× and XRGB through C, the canvas, the border (hole clear, not redrawn), a pop-up blended and removed. Writes PNGs to look at. Runs on the PC (NEON through SIMDe's portable headers, `SIMDE=`), with ASan and UBSan: WSL 1 can't run qemu-arm. The ARM build (`build/flip/test_fbdev`) runs on the device as is |
| Sound | `src/audio_miao.c` (new) | MI AO through the stock `/config/lib` libraries (dlopen), 32 kHz stereo, `u32ChnCnt` 2, the queue's fill kept at the target by `MI_AO_QueryChnStat`, BananaFront's DRC on that fill |
| Input | `src/input.c` (`BF_FLIP`) | the Flip's key codes (BUTTONS.md), MENU as the hotkey; Volume +/− alone set the volume (repeat while held, a step at most every 120 ms) |
| Menu | `src/menu_host.c`, `src/menu.c` (`BF_FLIP`) | the menu's own key map with the Flip's codes (its ENTER is START, its BACKSPACE R2); the Volume row reads and sets BananaFront's level |
| Volume | `src/audio_miao.c` | 0–100 as on BananaOS's other devices, kept in `<data>/volume`; 100 = −8 dB, 1 = −40 dB, 0 = −60 dB; 75 (−16 dB) to start. (The speaker distorted at 0 dB and still at −4 dB, heard by hand; the log had only 2 underruns, so it was the level. −8 dB confirmed by hand: keep it). Only the program that opened MI AO can set its level, so it is BananaFront's job here, not a system service's |
| Shared | `src/audio.h`, `Makefile` | `BF_AUDIO_RATE` settable at build time (32000 for the Flip); the `flip`, `flip-test` and `flip-test-host` targets |
| BananaGBA | `Bananalinux/BananaGBA` at `d6c1aac` + BananaLinux's 128 KB save patch | The accurate core, built for the Flip (CMake, `-DLIBMGBA_ONLY=ON -DBUILD_LIBRETRO=ON`, Release, the Cortex-A7 flags, `-DBANANA_THREADED_VIDEO_DEFAULT=2`, LTO; no PGO: the profile is the RG DS's). 1.6 MB stripped, needs glibc 2.27 (the Flip has 2.28). Runs Golden Sun at full speed (below). The patch has CRLF endings in the Windows checkout: `patch -p1` takes it, `git apply` doesn't |
| Scripts | [deploy.sh](deploy.sh), [bf-run.sh](bf-run.sh), [powerfloor.sh](powerfloor.sh) | `deploy.sh` builds everything and copies it to the card's `banana-flip` folder (it survives a reboot, `/tmp` doesn't). `bf-run.sh` takes `BORDER=classic\|peel\|grove\|none` and `CORE=gpsp\|bananagba`, and saves audioserver's environment itself. `powerfloor.sh` measures where the power goes (below). `hello/keypress` presses keys over SSH by writing to the event node |
| Brightness | `src/flipsys.c` (new), `src/main.c`, `src/menu.c`, `src/input.c` | MENU + Volume ±5 %, and the menu's Brightness row: 5–100 % on PWM duty 4–80, a square curve (measured: duty past 80 changes nothing; duty 2 or less is black, seen by hand, so the floor is 4). Kept in `<data>/brightness`, set at start. BananaFront also writes the bar's file (`/tmp/bananafront-osd` while on spruce, which has no `/run`) for Volume and brightness, bananad's job on the other devices. `bf-run.sh` puts spruce's level back at exit |

Checks: `make flip` with no warnings; `make host`, `test_unit`, `test_cpugov`, `test_input` (the PC build, without
`BF_FLIP`), `make flip-test-host` and `test_input_flip` (the Flip's buttons: MENU tap, MENU + Volume, Volume alone)
pass. On the device: `test_fbdev` passes on the real NEON (1.8 s).
The menu's fonts (Pixelify Sans, BananaLinux `ui/assets/rnds/fonts`) are on the card in `banana-flip/fonts` and named
by `BANANAFRONT_MENU_FONT[_REG]` until there is a system folder.

## Results: Golden Sun

| | Floor governor (from 600 MHz) | Fixed 1200 MHz |
|---|---|---|
| Speed | 59.95 fps on a 59.655 Hz panel, 0 repeats, 0 late | 59.86 fps, 0 repeats, 0 late |
| Core frame | 6.9 ms (avg), 7.6 ms (p99) | 3.7 ms, 4.1 ms |
| CPU (both cores) | 50 % | 28 % |
| Drawing + flip (second core) | 1.53 ms a frame | 0.78 ms |
| Sound | 0 underruns, fill 0.51 (at the 32 ms target), DRC ratio within 0.02 % | the same |
| **Power** (25 s average, Wi-Fi on) | **1.54 W** (421 mA, 3.66 V) | **1.52 W** (416 mA, 3.66 V) |

- **The CPU's clock makes no difference to the power.** 600 MHz and 1200 MHz draw the same, within the noise. The
  SoC likely runs one voltage at every clock, so a lower clock saves nothing. The ~1.5 W is spent elsewhere: backlight,
  panel, Wi-Fi, the amplifier, the SoC's fixed share. Measuring that floor piece by piece is the next battery work.
  The floor governor and the 400 MHz default stay (no cost, less heat), but they are not where the battery is won.
- The floor governor ends at 400 or 600 MHz depending on the scene (Golden Sun's intro: 400; later scenes: 600), never
  with a late frame.
- **The panel is 59.65 Hz** by the flips themselves (BananaFront's vblank stat over minutes); PHASE0's interrupt count
  gave 59.60. `fbdev.c` uses 59.65.
- **The panel is mounted upside down**: the first build showed the game turned 180°. Every picture is now drawn turned.
  Checked by eye on the device (the game, the menu).
- **Loading: the card, not the CPU.** The load runs at the top clock now (inflating the 8 MB ROM: 2.05 s at 400 MHz,
  0.61 s at 1200). But a cold start still took 4–5.6 s in `unzip`, and that is the SD card: Golden Sun's 7.2 MB zip
  reads cold in 6 s where it lies, **0.41 s as a fresh copy** on the same card. The ROMs on this card are fragmented
  (FAT32, 16 KB clusters; read-ahead 128 KB to 4 MB changes nothing; the raw card reads 6–9 MB/s, a fresh file
  10–17 MB/s). Unfragmented, Golden Sun would start in about 1 s (with the ROM in RAM: 1.09 s). For Banana: ROMs
  copied whole, one at a time (a defragmented card), and a note to users who copy with tools that write in parallel.
- **The border and pop-ups work on the device**: the game in the border's hole, the band below, the volume bar over
  the game ([shots/device-border-classic.png](shots/device-border-classic.png),
  [shots/device-volume-bar.png](shots/device-volume-bar.png): grabbed from fb0, turned for the eye). Drawing with the
  border: 0.93–1.69 ms a flip.
- With sound the floor governor settles at 800 MHz (without: 400); BananaFront's sound costs 0.46 ms a frame.
- Played by hand: the buttons, the MENU tap, the menu (open, move, select, quit with the save written) and the volume
  keys all work.

## BananaGBA on the Flip (Golden Sun, 2400 frames, border on)

59.6–59.9 fps, 0 repeats, 0 late after the first second; sound 0 underruns, fill 0.51. The floor governor settles at
**1000 MHz** (gpSP: 800); core frame 7.65 ms there. **1.45 W** (gpSP 1.42 W, same conditions): with the clock not
costing power, the accurate core is nearly free on the battery. The first second had 16 late frames and 7 underruns:
the floor starts at 600 MHz and needs a second to climb. To fix: start BananaGBA's floor at 1000.

## The power floor (powerfloor.sh, unplugged, 400 MHz, CFW paused, 8 s averages)

| | Power |
|---|---|
| Base: backlight duty 10 (spruce's), Wi-Fi up | 1.39 W |
| Backlight duty 0 / 2 / 5 / 10 / 20 / 40 | 1.26 / 1.26 / 1.31 / 1.45* / 1.39 / 1.46 W |
| Backlight duty 80 / 160 / 320 / 400 / 800 | 1.65 / 1.67 / 1.66 / 1.67 / 1.70 W |
| Backlight PWM disabled | 1.25 W |
| fb0 blanked (backlight on) | 1.34 W |
| 1200 MHz, idle | 1.42 W |
| MI AO open, playing (−60 dB) / closed again | 1.38 / 1.33 W |
| Wi-Fi interface down | 1.28 W |
| **Everything off we can reach**: Wi-Fi down, backlight 0, blanked | **1.15 W** |

(* a noisy reading: its max was 432 mA.) More duty, more current: duty is brightness, and it tops out at 80 (the
driver or the LED's current limit), costing up to 0.44 W. But **1.15 W stays with everything off**: that floor is
most of a game's 1.4 W. No cpuidle driver (`current_driver none`) and no CPU hotplug (cpu1 has no `online`) in the
stock kernel, so an idle core only waits in WFI at any clock: that is why the clock never mattered. The busiest
interrupts are the display (`mdisp_interisr`, the GE) and USB (`ehci_hcd:usb2`: the Wi-Fi chip, RTL8188FU, is on
USB). The 1.15 W is for Banana's own kernel to work on: cpuidle, the USB Wi-Fi powered off (`RMMOD=1` in
powerfloor.sh measures the driver unloaded), the display pipeline. A USB-C meter would check the AXP's readings.

## Testing notes

- The button device is a **polled** GPIO driver that reports every button's real state on each poll: an injected
  press (`keypress`) is let go by the next poll. Taps work; holds (MENU + a button) can't be faked on the device, so
  the hotkeys are tested on the PC (`test_input_flip`).
- spruce restarts its exclusive reader (`getevent -exclusive`) when its watchdogs resume: `bf-run.sh` kills it each run.
- After a reboot spruce starts audioserver as plain `audioserver`, from `/mnt/SDCARD/spruce/scripts`: `bf-run.sh`
  finds it by `pidof` and starts it again from its saved folder, program and environment.

## Not done yet

- Checked by hand: MENU + Volume brightness, the bar, the volume keys. The top volume (−8 dB) is confirmed. Still to
  see: the new floor (duty 4), a saved state's pop-up.
- One stall of about 2 s in the hand test (8 late frames, 129 caught up, the second before the menu opened; no state
  was saved). Cause not found. The volume / brightness files are written on the main thread (0–20 ms each on this
  card, `dirsync`): worth moving off it, but too short for this.
- BananaGBA's floor to start at 1000 MHz.
- The 2D engine for the Full width and Soft looks.
- Committing the `flip` branch (it is local, uncommitted).
- spruce's exclusive hold on the button device (`getevent -exclusive`) is killed for each run and only comes back
  with a reboot.

## Next on the device

1. By hand: the dimmest brightness (5 %: duty 4) still shows the picture. A saved
   state (MENU + R): the pop-up.
2. `RMMOD=1` power-floor run: the Wi-Fi chip's share (may need a reboot after).
