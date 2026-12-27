# Phase 0: measurements on the Miyoo Mini Flip

Measured 2026-12-17 over SSH, with the device on its charger. The installed spruceOS was only a bench: its UI and
background services were paused (SIGSTOP) during the runs and resumed after. Nothing of it is reused (see the ground
rule in [PLAN.md](PLAN.md)). Scripts: `bench.sh` and `bench400.sh` in this folder (the core benchmarks). The sound check was run by hand
(below).

## Summary

| Question | Answer | What it changes |
|---|---|---|
| Screen refresh | **59.60 Hz** (vsync IRQs over 10 s). fbset's "77 Hz" was wrong | Normal vsync pacing works. GBA is 59.73 Hz, and BananaFront's dynamic rate control covers the 0.2 % |
| GBA speed, gpSP | **344 fps at 1.2 GHz** (5.7× real time), worst scene 263 fps. Scales linearly with the clock: 232 fps at 800 MHz, **113 fps at 400 MHz** | Full speed at the **lowest clock (400 MHz)**: the worst scene runs at 86 fps there (1.44× real time) |
| GBA speed, mGBA | **85 fps at 1.2 GHz** (1.42×), worst scene 76 fps. 71 fps at 1.0 GHz, **56 fps at 800 MHz (too slow)** | Accurate but costly: needs ≥ 1.0–1.2 GHz on one core |
| Correctness | Both cores give the stress ROM's expected checksum in every scene | Both are usable. The ROM sees different timing on gpSP (61 late frames in the shooter scene against 2 on mGBA) |
| Suspend to RAM | **Not supported**: `/sys/power/state` is empty | "Sleep" = backlight off, CPU at 400 MHz, emulator paused (SIGSTOP), Wi-Fi down |
| Sound | ALSA (`MI Alsa`) opens once the stock `audioserver` is stopped (48 and 32 kHz), but Phase 1 found it plays at the wrong speed | Use SigmaStar MI AO directly: see [PHASE1.md](PHASE1.md) |
| Memory | 103 MB total, 45 MB available with the installed CFW running. Its own processes hold roughly 30 MB more | **About 75 MB** for Banana (estimate, to measure on a clean card in Phase 1) |
| Battery chip | AXP223 via the stock `axp_test`: `{"battery":62, "voltage":4018, "charging":3}` **while charging** | `charging: 3` = on the charger, `0` = on battery (read unplugged later, see [PHASE1.md](PHASE1.md)) |
| Thermal | No thermal zones in sysfs | No temperature readings. Not a concern at these clocks |
| Battery drain baseline | Done later, unplugged: **1.45 W in game** (382 mA, 1200 MHz), 1.41 W in the menu, see [PHASE1.md](PHASE1.md) | The `axp_test` % fell twice as fast as the current says. The full run-down settles it |

## GBA cores in detail

Method: RetroArch 1.22.2 (32-bit, gcc 8.3) with null video, null audio and no frame limit, as a stopwatch around
upstream cores. ROM: Banana's own `gbastress-realistic.gba` (`BananaLinux/tools/test-roms`), whose six 30-second
scenes model heavy real games. CPU clock fixed with the userspace governor. Times include RetroArch's start-up (about
0.3 s a run), so the fps here is slightly pessimistic.

All six scenes (10,800 frames):

| Core | 1.2 GHz | 1.0 GHz | 0.8 GHz | 0.4 GHz |
|---|---|---|---|---|
| gpSP | 343.8 fps | 288.5 fps | 231.7 fps | 113.5 fps |
| mGBA | 85.4 fps | 70.7 fps | 56.0 fps | (not run) |

Per scene (from runs of 1800, 3600 ... 10,800 frames, by difference; the first scene includes RetroArch's start-up):

| Scene | Models | gpSP 1.2 GHz | mGBA 1.2 GHz | gpSP 0.4 GHz |
|---|---|---|---|---|
| racer | Mode 7 racers (Mario Kart, F-Zero) | 382 fps | 79 fps | 122 fps |
| shooter | sprite-heavy shooters | 430 fps | 96 fps | 146 fps |
| town | RPG towns (Golden Sun, Pokémon) | 398 fps | 95 fps | 135 fps |
| raster | per-line effects (Sonic water, Castlevania) | 263 fps | 76 fps | **86 fps** |
| loader | decompression and overlays | 383 fps | 97 fps | 127 fps |
| tactics | CPU never idle (Advance Wars) | 279 fps | 76 fps | 92 fps |

Checksums (both cores, scenes 0–4): f17a0186 a49c17ea 03479952 20767c25 66469542, the README's expected values.

Each run used one core (RetroArch's top: ~52 % of the two-core CPU), so the second core sat idle.

## What to decide from this

1. **Default GBA core: gpSP**, at whatever clock holds 60 fps per game, 400 MHz for nearly everything. This is the
   battery-first choice: a third of the clock means less power. The drain test showed the clock is the smaller part: 1200 MHz in game
   drew only ~20 mA more than the 400 MHz menu, out of ~380 mA.
2. **mGBA / BananaGBA as the "Accurate" choice per game**, for the games where gpSP's timing shows (it needs 1.0–1.2
   GHz). BananaGBA's threaded renderer puts the second core to work. Whether it brings mGBA down to 800 MHz is the
   first thing to measure once it is built for ARMv7 (Phase 2), along with retraining its PGO profile on the A7.
3. **No suspend.** flipd's sleep is "everything stopped, screen off, 400 MHz". Measure its drain against an
   unplugged idle device.
4. **Sound:** own the ALSA device (stop `audioserver` at boot), 32 kHz output so the GBA's 32,768 Hz needs only a
   tiny resample.

## Still to measure

- ~~The battery drain baseline~~: done, 1.45 W in game ([PHASE1.md](PHASE1.md)).
- The ALSA latency with smaller buffers, and the memory of a clean system: both in Phase 1, on Banana's own test
  binary and its own card.
