# Red Onion, studied for the Flip (2026-12-28)

Red Onion ([Amiga500/Onion](https://github.com/Amiga500/Onion), commit `b74f2f4`, GPL-3.0) is Onion with fixes, for
the Miyoo Mini family and the Mini Flip. It was read as a reference only, like spruce: **nothing of theirs goes into
Banana**. What is below are ideas and facts about the hardware, each to be built our own way from Banana's code,
upstream cores, SigmaStar's documents or the stock firmware. The card in `Documents/Banana/research miyoo mini flip`
is its installer (no sources); the sources were read from a clone in WSL (`~/onion-src`).

## 1. GBA not at full speed: what it most likely is

**How Red Onion plays GBA:** RetroArch with the gpSP core (dynarec on, frameskip off, colour correction off). The game
is paced by the **sound** (vsync off, `audio_sync` on, 64 ms of audio buffer). The CPU clock stays at the stock
1200 MHz, or a number per emulator in a `cpuclock.txt` (their tool sets the CPU's PLL directly, up to 1500-1700 MHz;
the Flip, model 285, is one of the models it allows).

**How Banana plays it:** BananaFront with gpSP (`CPU_ARCH=arm HAVE_DYNAREC=1`, so the dynarec is there too). It is
paced by the **panel's vsync** (59.65 Hz) with a 32 ms sound target, and **the clock is chosen by the floor governor**
(`BananaFront/src/cpugov.c`, `bf_cpugov_start_floor`, the default). That governor:

- starts a game at 600 MHz (the second-lowest step);
- ignores late frames for the first ~3 s;
- climbs **one step per late frame**, at most one step every 300 ms (600 → 1200 is three steps);
- steps down again after 10 s with no late frame.

A game that turns heavy (a battle, a new area, a Mode 7 scene) after a calm stretch at 400-600 MHz therefore misses
refreshes for about a second until the clock catches up. Under vsync pacing each miss is a frame shown twice and can
be a gap in the sound. The pattern repeats every time the clock has stepped down. To a player that is "not full
speed".

**And it buys nothing:** PHASE2 measured Golden Sun at 1.54 W with the floor (600 MHz) and 1.52 W at a fixed
1200 MHz. On this SoC the clock doesn't change the power.

**BananaGBA (mGBA) is heavier:** Golden Sun already needs 1000 MHz. Heavy games go past 1200, so if the tester picked
BananaGBA in Settings › Games, that alone explains it. PHASE2's "start BananaGBA's floor at 1000" was never done
either.

### What to do, in order

1. **Ask the tester for `banana/logs/bananafront.log`** and the game's name. BananaFront's stats line has the speed,
   `late`, the underruns and `mhz avg/min`. One log tells us whether it is the clock, the core or the game.
2. **A fixed 1200 MHz while a game runs on the Flip** (the floor governor off for this board; the clock put back when
   the game ends). Measured cost: none. This is the smallest fix and probably the one that matters.
3. **More slack for a slow frame:** the sound target from 32 ms to 48 ms, or the small audio thread PHASE1 planned
   (it tops up MI AO in 128-point chunks), so one late frame doesn't empty the sound.
4. **gpSP's own frameskip as a per-game choice** (the core's `gpsp_frameskip` options: off, auto, threshold), shown
   on the Games page for the few games that still can't keep up.
5. **Overclocking, last and opt-in per game:** 1300-1500 MHz by the CPU PLL, like the Miyoo community's tool. It must
   be written from SigmaStar's register documentation or the GPL vendor kernel, not from their file. Risks: hangs
   past ~1600-1700 MHz depending on the unit, and more heat. Only if 1200 MHz isn't enough for a game people care
   about.

## 2. Cores: what the Flip could run, and in what order

The Flip is a dual Cortex-A7 at 1.2 GHz with ~100 MB of usable memory, the same chip Red Onion runs. Its list shows
what is playable here. Banana's RG DS list (`system/rootfs/etc/banana/systems.conf`) already has most of these cores;
for the Flip they are rebuilt for ARMv7 with NEON.

**A finding that changes the order:** BananaFront on the Flip draws games at an exact 3x only. Several handhelds fit
752 x 560 at 3x **with no scaler at all**:

| System | Picture | At 3x | Core (Banana's RG DS one, else upstream) |
|---|---|---|---|
| Game Boy / Color | 160 x 144 | 480 x 432 | gambatte |
| Game Gear | 160 x 144 | 480 x 432 | picodrive |
| Neo Geo Pocket (Color) | 160 x 152 | 480 x 456 | race |
| WonderSwan (Color) | 224 x 144 | 672 x 432 | mednafen_wswan |
| Atari Lynx | 160 x 102 | 480 x 306 | handy |
| Pokémon Mini | 96 x 64 | 288 x 192 (or larger) | pokemini |

**Step 1, handhelds (no scaler):** GB and GBC first (light, the same launcher as GBA, borders like GBA's), then Game
Gear, NGP/NGPC, WonderSwan, Lynx, Pokémon Mini. Each is a block in the Flip's `systems.conf`, a border and a row on
the Games page.

**Step 2, a scaler:** the SSD202D's 2D engine (SigmaStar's MI GFX, through the stock libraries, the same way we drive
MI AO) scaling straight into the framebuffer. PHASE1 already lists the "GE blit" test as still to do. A NEON
fractional scaler is the fallback. With it come the home consoles:

| System | Picture | Core | Note |
|---|---|---|---|
| NES, FDS | 256 x 240 | banananes / fceumm | light |
| Master System, Mega Drive, Sega CD, 32X | 256-320 x 224 | picodrive | ARM32 assembly, made for this class of CPU |
| PC Engine (CD) | 256 x 240 | mednafen_pce_fast | |
| SNES | 256 x 224 | **not** full snes9x: snes9x2005-plus or Beetle Supafaust | full snes9x is too heavy for an A7; Supafaust uses the second core |
| Atari 2600 | 160 x 210 | stella2014 | the full Stella is heavier |

**Step 3, heavier:** PlayStation with pcsx_rearmed (ARMv7 dynarec and the NEON GPU; check the ~100 MB memory first),
arcade with fbalpha2012 / mame2003-plus (lighter than fbneo on this CPU), PICO-8.

**Not for the Flip:** Nintendo DS (decided), N64, PSP, Dreamcast, 3DS.

## 3. Other ideas worth our own version

- **Wi-Fi power saving, automatic:** the radio's power save on while connected, off while SFTP is in use (it slows
  transfers). Red Onion measured on a Mini Plus, idle on Wi-Fi: 0.62 %/min instead of 0.75 %/min (about 17 % less
  drain). Banana never turns it on today.
- **Display colours:** brightness, contrast, hue and saturation through the SigmaStar display's colour settings (the
  stock firmware has them; Red Onion restores them at start).
- **A card check:** fragmented ROMs made Golden Sun take 6 s to read instead of 0.41 s (PHASE2). A Settings page that
  reads the card's speed and flags fragmented games, or a note in the README to copy games one at a time.
- **Game switcher:** Banana has one on the RG DS (`game-switcher` work); it fits the Flip's one screen.
- **Save-state pictures** in the game page, and **updates over Wi-Fi** (Banana already has both on the RG DS).

## 4. Our code next to theirs: possible bugs

| # | What | Where | Likelihood | Effect |
|---|---|---|---|---|
| 1 | The floor governor climbs slowly and steps down after 10 s, so heavy scenes come in late again and again (section 1) | BananaFront `cpugov.c` floor mode, used on the Flip | **high** | stutter, "not full speed"; no power saved |
| 2 | BananaGBA's first second: the floor starts at 600 MHz (16 late frames, 7 underruns in PHASE2); "start at 1000" never done | `cpugov.c`, `run-bananafront-flip` | known | a stutter and crackle at every start with BananaGBA |
| 3 | Asleep during a game, flipd sets `scaling_max_freq` to the lowest clock while BananaFront has raised `scaling_min_freq`: the kernel refuses a max below the min, so the clock isn't lowered | `flipd.c` `clock_low`, `cpugov.c` | likely (to check on the device) | no measured power cost (clock ≠ power here), but sleep doesn't do what the code says |
| 4 | Wi-Fi power save never on | `usr/libexec/banana/wifi` | certain | ~17 % more idle drain on Wi-Fi (measured on a Mini Plus) |
| 5 | Fragmented ROMs on FAT start slowly | the card, not code | certain | 4-6 s game starts instead of ~1 s |
| 6 | Changing the framebuffer's resolution moves its page boundaries: a page can show pixels written at the old stride (sheared "dizzy lines"), unless memory is cleared before the switch | `ui/src/fbdev.cpp`, BananaFront `fbdev.c` | not now (both stay at 752 x 560, only the page count changes) | matters as soon as a scaler or mode change switches to 640 x 480 |

Checked and fine, against problems Red Onion fixed on the Flip:

- **The lid while charging:** flipd wakes on the lid whether or not it is charging.
- **The lid closed during power-off:** flipd's power-off runs to the end before the loop could look at the lid, so
  closing it can't stop a shutdown.
- **The screen:** BananaFront uses three pages and one vsync wait per flip (the pan), with drawing on the second core,
  the way it should be on this driver.
- **The panel at 59.65 Hz vs the GBA's 59.73 Hz:** the game runs 0.13 % slow, and the sound's rate control hides it.
  Not a bug.
- **Colour correction** defaults to the core's own setting (off in gpSP), so it costs nothing unless turned on.
