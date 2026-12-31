# More systems on the Miyoo Mini Flip: the plan (2026-12-31)

Today the Flip build plays GBA only. This plan brings the other systems the Flip can run, with:

- **the same Banana UI as GBA:** the shelf, box art, Settings › Games, BananaFront's in-game menu, sleep, resume after
  power-off, the battery;
- **screen effects ("shaders") that work;**
- **every speed and battery idea Red Onion uses**, rebuilt our own way.

Red Onion ([Amiga500/Onion](https://github.com/Amiga500/Onion), commit `b74f2f4`) was read as a reference only, like
in [REDONION-STUDY.md](REDONION-STUDY.md). **Nothing of theirs goes into Banana:** no files, no configs, no code. What
is below are facts about the hardware and ideas, each to be built from Banana's code, upstream emulators, SigmaStar's
documents or the stock firmware.

## 1. What Red Onion does, and where Banana stands

| Area | Red Onion | Banana today | What we do |
|---|---|---|---|
| **The emulator host** | RetroArch, with its own menu (RGUI) | BananaFront, Banana's own libretro host, with Banana's in-game menu | **BananaFront for every system.** That is what gives every system the GBA's menu, saves, resume and sleep. No RetroArch on the Flip |
| **Scaling** | RetroArch's SDL video, most likely through the chip's 2D engine (its SDL port), to 640x480 or 752x560, aspect kept | NEON 3x for the GBA only; any other size a whole multiple in plain C, nearest | **A scaler stage in BananaFront** (section 3): exact multiples where they fit, aspect-correct fractional scaling where not, NEON, on the flip thread |
| **"Shaders"** | **The SSD202D has no GPU.** Red Onion's "shaders" are RetroArch's **CPU video filters**: LCD grids (2x, 3x), Game Boy dot matrix and palettes, scanlines, the NTSC look, plain 2x/3x, EPX, Scale2x, 2xSaI. Plus picture overlays per system, some drawing a grid or scanlines | GPU shaders on the RG DS (GLSL); **none on the Flip** ("No shader", fbdev.c) | **Screen effects on the CPU, folded into the scale pass** (section 3), so an effect costs one pass, not two. Chosen from the in-game menu like the RG DS's shader row, and per system or per game in Settings |
| **Borders** | Overlays per system (GB, GBC, GBA, GG, Lynx, NGP, WS, SNES, 4:3, 8:7, vertical arcade) | One GBA border (`ra_border`), blended only where it changed (free per frame) | A Banana border per system shape, our own art, same blending |
| **Pacing** | The sound paces the game: `audio_sync` on, vsync off, 64 ms of audio, rate control | The panel's vsync paces (59.65 Hz), 32 ms audio target, rate control | Keep vsync pacing (smoother scrolling). **A larger audio target per system** for the heavy ones (SNES, PS1: 48-64 ms), so one late frame doesn't crackle |
| **CPU clock** | ondemand; a fixed clock per emulator (`cpuclock.txt`), with overclocking through the CPU PLL (1500-1700 MHz, the Flip allowed) | BananaFront's floor governor (starts at 600 MHz) | **Per system:** light systems keep the floor; heavy ones (SNES, PS1, arcade) start at 1200 MHz (on this chip the clock barely changes power: 1.54 W vs 1.52 W, PHASE2). Overclocking: last, opt-in per game, written from SigmaStar's documents |
| **Both CPU cores** | Beetle Supafaust's renderer on a thread, the emulator pinned to core 2 and the picture to core 1 | The flip thread on core 2 | The emulator thread options set per core (Supafaust, PCSX-ReARMed's GPU thread), pinned like the flip thread |
| **Emulator options** | Frameskip off by default; NES at "2x postrender"; PS1 with the dynarec, no SPU interpolation or reverb; per core and per game | gpSP's defaults; per-game settings exist | Banana's own defaults per core, **measured on the Flip**, in Banana's settings (the core.\<system\> and per-game pages) |
| **Memory** | A 128 MB swap file on the card, made in the background | No swap | Only if a core needs it (PS1, arcade); measured first. Swap on a card wears it and is slow |
| **Saves** | Auto state on exit, loaded at start | Resume state at power-off, saves in `saves/<system>` | The same for every system (already generic in BananaFront) |

## 2. The same UI for every system

None of this is new work per system. The GBA path is generic already:

- **The shelf:** a system tile per system with games (flip.json lists systems), box art shown whole (fix A).
- **Box art:** Settings › Games › Box art already knows libretro's collection for every system (`artsystems.h`).
- **Settings › Games:** a row per system on the card, opening its page with its emulator, border, screen effect, Swap
  A/B and X/Y.
- **The in-game menu (MENU):** BananaFront's, the same pages for every system, the battery included.
- **Sleep, power-off resume, the battery:** flipd and BananaFront, for any system BananaFront runs.

Per system, the new work is:

- a block in the Flip's `systems.conf`;
- the launcher knowing its cores (`run-bananafront-flip <core> <rom>`, generic already);
- its icon (Banana's RG DS icons);
- its border;
- its defaults.

## 3. The two pieces of real work

### The scaler

The Flip's screen is 752x560. Every frame is drawn on the flip thread (core 2), turned 180 degrees, in one pass. Each
size gets the best fit that is still sharp:

| Picture | Fit on 752x560 | How |
|---|---|---|
| 160x144 (GB, GBC, GG) | 3x = 480x432 | exact, NEON |
| 160x152 (NGP) | 3x = 480x456 | exact |
| 224x144 (WonderSwan) | 3x = 672x432 | exact |
| 240x160 (GBA) | 3x = 720x480 | exact (today's) |
| 256x224 / 256x240 (SNES, NES, SMS, PCE) | 2x = 512x448, or 4:3 at 640x480 / 747x560 | exact 2x (sharp), or aspect-correct fractional with sharp-bilinear edges (a Settings choice: "Sharp" or "Full") |
| 320x224 (Mega Drive) | 2x = 640x448, or 4:3 full height | the same choice |
| 320x240, 640x480, 512x240 and more (PS1, which changes mode mid-game) | fractional to full height, 4:3 | NEON fractional; the mode change handled per frame |

**First, a measurement:** SigmaStar's 2D engine (MI GFX, through the stock libraries, as we drive MI AO) scaling
straight into the framebuffer. If it scales a 320x240 frame to 747x560 in under a millisecond with no CPU, it does the
fractional cases and the CPU is left for effects. If not, NEON does it (the GBA's 3x costs 0.7 ms at 1.2 GHz).

### Screen effects (the "shaders")

The effects are CPU filters applied **in the same pass as the scale**, while each output pixel is written, so an
effect costs close to nothing beyond the scale itself:

| Effect | What it looks like | For |
|---|---|---|
| Sharp | plain pixels (today's) | everything |
| Smooth | bilinear | 3D (PS1) |
| LCD grid | a thin dark line between the game's pixels | GB, GBC, GBA, GG, NGP, WS |
| Dot matrix | the original Game Boy's green dots and palettes | GB |
| Scanlines | every other line darker | NES, SNES, MD, PCE, PS1, arcade |
| CRT colour | a soft mask, slightly warm colours | home consoles |
| Colour correction | the handheld screen's real colours (the cores' own, where they have it) | GBA, GBC |

All of them are our own code. Each is measured (ms per frame at 1200 MHz, and battery per hour) before it ships. Each
is chosen in the in-game menu's picture row (as on the RG DS), and as a default per system in Settings › Games.

## 4. The systems, in order

The emulators are the ones Banana already uses on the RG DS where they suit the Flip's CPU, else upstream ones. Each
is built for ARMv7 with NEON, with its dynarec where it has one.

**Stage 1, the foundations (no new system yet)**

1. Commit what is uncommitted today: this repo's Flip work, and BananaFront's whole Flip support (screen, sound, power,
   input).
2. The scaler and the effects in BananaFront, with host tests (SIMDe, as `test_fbdev` does now), measured on the Flip.
3. Per-system settings in the launcher: the audio target, the clock policy, the core's defaults, the border.
4. The GBA moved onto all of it, and checked unchanged: same speed, same battery.

**Stage 2, handhelds (exact 3x)**

| System | Emulator | Note |
|---|---|---|
| Game Boy, Game Boy Color | Gambatte | palettes, dot matrix, GBC colour correction |
| Game Gear | PicoDrive | |
| Neo Geo Pocket (Color) | Beetle NeoPop (RACE as the lighter one) | |
| WonderSwan (Color) | Beetle Cygne | vertical games rotated |
| Atari Lynx | Handy | |
| Pokémon Mini | PokeMini | |

**Stage 3, home 8 and 16 bit (the scaler's Sharp/Full choice)**

| System | Emulator | Note |
|---|---|---|
| NES, Famicom Disk System | FCEUmm | FDS needs its BIOS, from the user |
| Master System, SG-1000 | PicoDrive / Gearsystem | |
| Mega Drive, Sega CD, 32X | PicoDrive | Sega CD needs its BIOS; 32X is heavy, checked game by game |
| SNES | Snes9x 2005 Plus by default, Beetle Supafaust (both cores) as the other choice | full Snes9x is too heavy for this CPU |
| PC Engine, PC Engine CD | Beetle PCE Fast | CD needs its BIOS |
| Atari 2600, 7800, ColecoVision | Stella 2014, ProSystem, blueMSX | light |

**Stage 4, the heavy ones**

| System | Emulator | Note |
|---|---|---|
| PlayStation | PCSX-ReARMed (dynarec, NEON GPU, its GPU thread) | the BIOS from the user; .chd, .pbp, .cue, .m3u for multi-disc games; memory cards in `saves/psx`; the Flip has no analog sticks, so games that need them won't play well |
| Arcade | FB Alpha 2012 (CPS1/2/3, Neo Geo), MAME 2003-Plus | lighter than FBNeo on this CPU; vertical games rotated |
| Neo Geo CD | NeoCD | its BIOS |

**Later, maybe:** PICO-8 (Fake-08), TIC-80, DOS (DOSBox Pure), Virtual Boy.

**Not on the Flip:** Nintendo DS (decided), N64, PSP, Dreamcast, Saturn, 3DS: too heavy for this chip.

## 5. How each system is checked before it ships

- **Speed:** BananaFront's stats line (speed, late frames, underruns, MHz) on three demanding games, at the system's
  clock.
- **Battery:** an hour's play logged in `battery.log` (mA). It must stay near the GBA's 344 mA.
- **The UI:** shelf, box art, Settings page, in-game menu, save states, resume after power-off, sleep and wake.
- **Effects:** each one's cost per frame, and a picture of each for the README.
- **Host tests:** the scaler's every size and effect, the launcher's system blocks, the Flip theme test.

## 6. Decisions for you

1. **The first release with more systems:** Stage 2 alone (quick, all handhelds), or Stages 2 and 3 together?
2. **Overclocking** (1300-1500 MHz, opt-in per game, risk of hangs on some units): wanted at all?
3. **BIOS files** (PS1, FDS, Sega CD, PCE CD, Neo Geo): Banana can't ship them. A `bios` folder on the card, and Settings
   saying which are missing?

## 7. Risks

- **The 2D engine may not scale the way we need.** Then NEON does it: about 2-3 ms a frame for 4:3 full height at
  1.2 GHz, fine for everything but maybe PS1 in heavy scenes.
- **PS1 memory:** ~100 MB is tight with a large disc. PCSX-ReARMed streams discs, but it has to be measured.
- **SNES heavy chips** (Super FX, SA-1): slow on Snes9x 2005; Supafaust with both cores, or a per-game frameskip.
- **The card:** big PS1 and arcade files fragment on FAT and start slowly (PHASE2); the README says to copy them one at
  a time.
