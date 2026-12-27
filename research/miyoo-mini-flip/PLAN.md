# BananaOS on the Miyoo Mini Flip: a GBA-first port, technical and visual plan

This is a plan only: nothing has been built yet. Written 2026-12-17 from the BananaLinux tree (0.8.0), the product
page (lomiyoo.com) and a read-only probe of a Mini Flip running spruceOS 4.5.6 (`probe.sh`, its output in
`probe-out.txt`).

## 1. The short answer

The port is feasible, but it is not a board variant of the RG DS build. It is a **userland that runs from the SD
card on top of Miyoo's own kernel**, the same way spruceOS, Onion and MinUI do. The SigmaStar kernel (4.9.84 BSP)
and its closed display, graphics and sound modules can't be replaced, and the boot chain lives in SPI flash, not on the
card. What carries over is Banana's own code: the library, the save formats, the settings schema, the translations,
the themes' ideas, BananaFront and BananaGBA. Each one is rebuilt for 32-bit ARMv7 and given a new display back end.

The device has a lot in common with the RG DS: a clamshell with a lid sensor, a 4:3 screen, and a CPU-only menu
renderer (banana-ui doesn't use the GPU for the menu even on the RG DS). The hard limits are **memory (about 100 MB
for Linux, no swap)** and **CPU (2x Cortex-A7 at 1.2 GHz, roughly a third of the RG DS's single-core speed)**. These
decide most of the plan: the menu must leave memory while a game runs, and GBA emulation must use both cores.

The best visual fact: **3x GBA is 720x480, and the screen is 752x560.** A GBA game sits pixel-perfect at the top
with an 80 px strip under it for Banana's banana border. The UI is built around that strip (section 6). The OS is meant
to be very optimized and battery friendly (section 6b).

**Ground rule (2026-12-17).** Nothing is reused from spruceOS or any other custom firmware: no code, scripts,
configs or binaries. The spruceOS install on the test device is only a bench to measure the hardware from. Every fact
here comes from the kernel's own interfaces (`/proc`, `/sys`, input events, framebuffer, ALSA) or from the stock Miyoo
firmware.

## 2. The device, as measured

| | Mini Flip | Source |
|---|---|---|
| SoC | SigmaStar SSD202D, 2x Cortex-A7 (`0xc07`) r0p5, NEON, VFPv4, hardware divide | `/proc/cpuinfo` |
| Clocks | 400, 600, 800, 1000, 1100, 1200 MHz; governors userspace/powersave/ondemand/performance; both cores share one policy | cpufreq |
| RAM | 128 MB DDR in package: **103 MB to Linux** (`LX_MEM=0x7f00000`), 21 MB MMA heap for the MI framework, 3 MB reserved for the framebuffer. No swap | `/proc/cmdline`, meminfo |
| Free memory with the installed CFW running | ~40 MB available (Python UI 165 MB virtual, Syncthing, SFTPGo, Samba running) | meminfo, top |
| GPU | **None.** A 2D engine (SigmaStar GE via `mi_gfx`): fill, blit, stretch, rotate, alpha blend, colour key | modules, IRQ `mi_GE_ISR` |
| Screen | 2.8" IPS. Framebuffer `/dev/fb0` "MStar FB0" **752x560 ARGB8888**, stride 3008, 6 MB of fb memory (3 full buffers), no rotation. Vsync IRQ exists (`fbdev_dispVsync`) | sysfs, `mi_fb0` |
| Refresh | **59.60 Hz**, measured from vsync IRQs over 10 s (fbset's 76.9 Hz was wrong) | /proc/interrupts, [PHASE0.md](PHASE0.md) |
| Input | `event0` gpio-keys (polled every 10 ms): d-pad, A B X Y, L1 R1 L2 R2, START SELECT **MENU**, VOL+ VOL-, POWER. `event1`: **hall sensor** (lid, sends `KEY_POWER` on close). No sticks, no touch. Full map: [BUTTONS.md](BUTTONS.md) | measured |
| Sound | ALSA card "MI Alsa" (`mi_alsa`, a wrapper over `MI_AO`) plus `tinyplay`/`tinymix`. Stock `audioserver` holds the AO device, so ALSA opens block (hang) while it runs (`dmesg`: "Dev0 has been already enable"). ALSA also plays at the wrong speed: Banana uses MI AO directly ([PHASE1.md](PHASE1.md)) | asound, dmesg |
| Battery | 2500 mAh. **AXP223 PMIC**, no kernel driver (no `power_supply` class): the stock `/customer/app/axp_test` reads it over i2c and prints `{"battery":51, "voltage":3963, "charging":3}` | stock `axp_test` |
| Backlight | `pwmchip0` | sysfs |
| Wi-Fi | RTL8188FU over USB, 2.4 GHz only, `wlan0`, wpa_supplicant + udhcpc | modules, ps |
| Bluetooth | none | |
| Storage | 16 MB SPI NOR (boot, kernel, squashfs root 1.8 MB, `/config` and `/customer` squashfs, jffs2 `/appconfigs`) + **SD card, FAT32** at `/mnt/SDCARD` | mtd, mount |
| Userland | Kernel 4.9.84 (built 2025-10-01 with gcc 8.2), **glibc 2.28**, libstdc++ 6.0.25 (gcc 8), BusyBox 1.20.2, armhf | /lib |
| Entry hook | the stock firmware runs **`/mnt/SDCARD/.tmp_update/updater`** at boot. spruce, Onion and MinUI all start this way | ps |
| Stock daemons | `keymon` (keys, volume), `audioserver` | ps |

The user's card holds a full GBA set (zips), which is enough for benchmarking.

## 3. How it runs: SD card userland

```
power on → SPI flash: U-Boot → Miyoo kernel 4.9 → /linuxrc → stock runtime.sh
         → /mnt/SDCARD/.tmp_update/updater   (ours)
               → kill what we replace (stock MainUI, keymon, audioserver when we own sound)
               → start flipd (Banana's daemon for this board)
               → loop: banana-ui  ⇄  run-gba (BananaFront + core)
```

- **Why not our own kernel or image.** The MI modules (`mi_sys`, `mi_disp`, `mi_gfx`, `mi_ao`, `fbdev`) are closed
  and built for this exact 4.9 kernel. Mainline SSD202D support (the community "chenxing" work) has no display or
  sound. The boot chain lives in SPI flash, so replacing it risks a brick. Reconsider this only if Banana ever needs
  something the stock kernel can't give.
- **Card layout** (FAT32: the stock kernel has no exFAT):
  `.tmp_update/` (the hook), `.banana/` (binaries, libraries, assets: the "system", replaced as a whole on update),
  and the familiar `Roms/GBA` or `roms/gba`, `saves/gba`, `states/`, `bios/`, `banana/` (settings, logs, play stats).
  Keep Banana's own names (`saves/gba/<game>.srm`, 128 KB-style saves) so a card's saves move between an RG DS and
  the Flip unchanged.
- **Updates.** A zip from GitHub releases, downloaded over Wi-Fi into `banana/updates/`, unpacked into
  `.banana-next/`, checked (sha256), then swapped by rename at the next boot. The old `.banana/` is kept as
  `.banana-prev/` for one rollback: an A/B scheme at folder level instead of partition level.
- **Development.** Use a second SD card for Banana so the card in use now stays intact. Both install through
  `.tmp_update`, so they can't share a card. Deploy over SSH from Banana's own SSH server.

## 4. Building it

| Piece | Plan |
|---|---|
| Toolchain | crosstool-NG: **gcc 14 + glibc 2.28 sysroot**, `-march=armv7-a -mfpu=neon-vfpv4 -mfloat-abi=hard -mtune=cortex-a7`. Link `-static-libstdc++ -static-libgcc` so banana-ui's C++17 doesn't depend on the device's gcc 8 libstdc++. Copy the device's `libmi_*.so` and headers into the sysroot (from `/config/lib`, `/customer/lib`) |
| Build system | Same repo. A Buildroot defconfig `banana_mmflip_defconfig` that uses the toolchain as an external toolchain and outputs a **card zip** (the system folder), not a disk image. Packages built for ARMv7: banana-ui, bananafront, libretro-bananagba, libretro-gpsp, zlib, libpng, curl + mbedtls/openssl (for downloads and RetroAchievements) |
| Display back end | New `fbdev.cpp` beside `kms.cpp`: map the 6 MB fb, 3 buffers, flip with `FBIOPAN_DISPLAY` + `FBIO_WAITFORVSYNC`. The menu already sends damage rectangles, so only changed areas are copied. Large fills and copies go to the GE (`MI_GFX_BitBlit`, `MI_GFX_QuickFill`) so the CPU is free |
| Sound | `MI_AO` directly (measured: `mi_alsa` plays at the wrong speed). Declarations from SigmaStar's API reference, checked against the device's library |
| Input | evdev on `event0` and `event1` (lid). MENU takes the role of the RG DS's F button |
| Board identity | `board.h` and `libexec/banana/board` learn `mmflip` (from `/proc/cpuinfo` "SStar", a 752x560 framebuffer mode and the `hall wake key` input device). The `--size 752x560` headless mode lets the whole menu be developed and screenshot-tested on a PC, as today |

## 5. The parts, in detail

### 5.1 GBA emulation (the focus)

**Cores to compare (Phase 0, before any code):** gpSP (ARM dynarec, the usual choice on this chip), mGBA, and
**BananaGBA** (Banana's mGBA fork with the threaded renderer). On two cores, BananaGBA's renderer thread runs on
the second core. That is the one way to get mGBA's accuracy at a speed that gpSP reaches alone, and it is the
differentiator worth chasing. The PGO profile must be retrained on the A7 (the current one is aarch64/A55).

Test games (frame time p50/p95, CPU %, clock needed): the existing `tools/stress-roms` GBA ROM, Pokémon Emerald,
Golden Sun, Mother 3, F-Zero: Maximum Velocity (mode 7), a 3D-ish game (V-Rally 3 or Asterix & Obelix XXL), and a
game that uses flicker transparency. Baselines were taken on the device with RetroArch as a stopwatch: see [PHASE0.md](PHASE0.md).

**Default (from Phase 0):** **gpSP**. It runs the stress ROM at 5.7× real time at 1.2 GHz, so it holds 60 fps at
400 MHz, which is the battery choice. mGBA needs 1.0–1.2 GHz (56 fps at 800 MHz). BananaGBA (threaded) is the
per-game *Accurate* option, offered from the game page. Whether its second-core renderer brings it to 800 MHz is
measured in Phase 2.

**BananaFront for the Flip** (GBA only at first):

- **Picture** (measured, [PHASE1.md](PHASE1.md)). *Pixel perfect 3x* (default): a NEON scale of the core's 240x160
  RGB565 frame into the back buffer at (16, 0), then pan-flip. 0.74 ms at 1.2 GHz, 2.2 ms at 400 MHz, on the second
  core (idle under gpSP). *Full width* (752x501) and a *Soft* look: the GE, which always filters (bilinear) when it
  scales. ~2.3 ms of engine time and almost no CPU, from an MMA buffer.
- **"GBA screen" looks**, all done at 240x160 *before* the scale, which makes them nearly free:
  - **Colour:** a 32K-entry lookup for 15-bit colour → *GBA LCD* (darker, desaturated, how games were coloured
    for the original screen), *SP frontlit*, or *Vivid* (raw).
  - **Ghosting:** blend with the previous frame for games that flicker sprites for transparency.
  - **LCD grid:** with 3x, each GBA pixel is a 3x3 block. Darkening the block's right column and bottom row gives a
    real LCD-grid look with no shader (NEON pass, or a GE alpha-blended grid overlay).
- **Pacing.** The panel runs at 59.60 Hz (measured), so vsync flips plus BananaFront's existing dynamic rate control.
- **Sound.** 32768 Hz from the core, resampled to the output's rate. Through SigmaStar MI AO directly (ALSA plays at the wrong speed): stereo, `u32ChnCnt = 2`, 32 kHz. Banana stops `audioserver` and keeps the AO queue short itself (it holds 512 ms). Measured: 20–37 ms of queue with no dry-outs at 400 MHz ([PHASE1.md](PHASE1.md)).
- **Clock.** Start at 400 MHz on gpSP (1.2 GHz on the Accurate core) and use BananaFront's existing "floor" governor to step down on light games (battery).
  Two cores: core 0 runs the emulator, core 1 the renderer thread plus sound.
- **Saves and states.** Banana's existing names and formats. The RTC for Pokémon Ruby/Sapphire/Emerald comes from
  the device clock.
- **Hotkeys** (no F button): MENU tap = pause menu, MENU + R/L = save/load state, MENU + R2 = fast-forward,
  MENU + START = quit, MENU + SELECT = screenshot.
- **Lid.** Close = pause, mute, backlight off, CPU to 400 MHz, Wi-Fi down. Open = straight back into the game. The
  BSP has no suspend to RAM (`/sys/power/state` is empty), so sleep is screen off, clock down and processes paused. After a
  long sleep on battery, save the state and power off, as Banana does on the RG DS.
- **RetroAchievements.** rcheevos already lives in BananaFront: it works here (small memory, network over Wi-Fi).

### 5.2 The menu (banana-ui)

- **One screen.** Today the RG DS layout assumes two panels (the "two panels" logic is in 22 files, the lid in 46).
  Add a **single-screen layout** chosen by board, not a fork. The engine positions in CSS pixels of a 640x480 screen
  and scales; for the Flip, lay out on a **376x280 logical canvas drawn at exactly 2x** (752x560) so the pixel art
  and Pixelify Sans stay crisp. A non-integer 1.17x would blur them.
- **Memory.** Target ≤ 20 MB resident: texture budget cut to fit 752x560, **one** picture worker thread (cores − 1),
  box art pre-sized on the card when it is fetched (decode a 120 px cart label, not a 500 px cover), and CJK fonts
  loaded only when a language needs them.
- **The menu leaves while a game runs.** Banana already gives up display, input and sound at launch. Here it must
  also give up its memory: a 32 MB ROM plus the core needs most of the ~85 MB a lean system leaves. banana-ui saves
  its place, exits, and the loop restarts it after the game. Goal: back in the menu in **< 1 s** (no boot
  animation, a cached library index, the last screen redrawn first).
- **What comes along** (all of it GBA-scoped at first): library with box art and cart labels, Favourites, Recently
  played, play time, search (on-screen d-pad keyboard), per-game settings, RetroAchievements, Wi-Fi setup, time
  zone, updates, the setup slides, translations.
- **Later or never:** DS emulators, touch, Bluetooth, the Store, PortMaster, file sharing over SMB (maybe later:
  ksmbd isn't in this kernel, so a userspace server would cost memory).
- **Saves that move between handhelds.** `banana-sync` (or a simple "sync saves over Wi-Fi" to a Banana RG DS on the
  same network): play Emerald on the RG DS and continue on the Flip. This is the most "Banana" feature this device
  can have.

### 5.3 The system daemon (flipd)

A small C daemon in the spirit of `bananad`, specific to this board: lid (hall `event1`), power button
(short = sleep, long = shut down), battery from the AXP223 (`axp_test`, or its registers over `/dev/i2c-1`), volume keys →
mixer, MENU + VOL = brightness (PWM), low-battery save-and-off, and the game/menu loop. It replaces stock `keymon`.
The board's quirks (battery curve, brightness scale, lid behaviour) are measured on the hardware, never taken from
another firmware's code.

## 6. Visual direction: "Banana, GBA edition"

Keep everything that makes it Banana: the near-black background (`#17161C`), banana yellow (`#F0B429`), cream text
(`#F1EDE2`), Pixelify Sans, the pixel banana, the `BANANAOS` chip, and button-hint pills at the bottom. Change the composition so it belongs to one 4:3 screen and to the GBA.

**The frame is the idea (decided 2026-12-17).** At 3x a GBA game is 720x480. It sits at the **top** of the screen
(x 16, y 0) with 16 px of black at each side, which leaves one **80 px strip underneath**. That strip is Banana's:
the button hints in the menu, and a banana **border** during a game. There is no band above the game.

```
┌──────────────────────────────── 752 ────────────────────────────────┐
│  Game Boy Advance  412 games ─────────────────────  12:41 🍌 74%    │
│          (L) Continue  Favourites [All A–Z]  Recent (R)             │
│                                                                     │  720x480 stage:
│        [cart]   [cart]   ╔═══════════╗   [cart]   [cart]            │  exactly where the
│                          ║ label art ║  ← selected, yellow outline  │  game will appear
│                          ╚═══════════╝                              │
│   ┌ RPG  Flash 128K  Clock ─────────────────────────── 04 / 412 ┐   │
│   │ Orchard Tales · saved yesterday · 14h 20m · 12/40 · BananaGBA │  │
│   └──────────────────────────────────────────────────────────────┘  │
├─────────────────────────────────────────────────────────────────────┤
│ 🍌   (A) Play  (X) Continue  (Y) Favourite  (SELECT) Search  (START)  │  80 px strip: hints
└─────────────────────────────────────────────────────────────────────┘   in a game: the border
```

- **Borders** (the strip under a running game): *Classic* (pixel banana, wordmark, clock, banana battery; the
  default), *Peel* (a banana peel with spots), *Grove* (banana leaves at night), *Ripeness* (the battery as a row of
  bananas that brown as it drains) and *Off*. Per game or for all games. A border is drawn **once** into the three
  framebuffers when the game starts, and the emulator's picture never touches it, so it costs nothing per frame. The
  clock and the battery are rewritten once a minute (two small rectangles), or never with the border's "Still"
  option. It is called a shader in conversation, but there's no GPU: it's a static picture plus the GE's copy of the
  game.
- **The battery is a banana** everywhere: ripe yellow when full, spotted below two thirds, brown below a third,
  always with the percentage beside it.
- **Launch transition:** the selected cart's label grows into the 720x480 stage and becomes the game's first frame.
  The strip below never moves, so the menu doesn't "leave", it fills in. Quitting reverses it. It is GE stretch blits
  in about 6 steps, with no CPU drawing.
- **Home = a cartridge shelf.** GBA carts drawn as landscape cartridges with the game's label in the window (Banana
  already has carts and `cart3d`, used here flat for speed). L/R shelves: *Continue*, *Favourites*, *All A–Z*,
  *Recent*. GB/GBC come later as their own cart shapes on the same shelf.
- **Pause menu (MENU):** the live game frame at **exactly 1x (240x160)** on the left, a natural pixel-perfect
  thumbnail, with the save-state slots under it. On the right: Resume, Save state, Load state, Screen, Fast-forward,
  Achievements, Quit. The CPU drops to its lowest clock while it is open.
- **Game page:** the last save at 1x, play time, last played, save type (SRAM / Flash 64K/128K / EEPROM, detected
  from the ROM), Clock badge (RTC games), emulator (BananaGBA or gpSP), screen look, border, achievements.
- **Screen looks:** Size (Pixel perfect 3x / Full width), Colour (GBA LCD / SP / Vivid), LCD grid, Ghosting, Border,
  for this game or all GBA games. Each row says what it costs. All are free except Ghosting.
- **Themes that match the shell.** Banana (default), Gray, White, Black, Yellow, Pink (the Flip's shell colours), plus
  **Indigo** and **Glacier** from the GBA's era. Theme JSON stays Banana's format, so the theme studio keeps working.
- **Lid moments:** opening the lid wakes to the exact screen you left (game or menu) with a short wipe from the
  hinge side. Closing it fades to black first.
- **Boot:** the pixel banana and the BANANAOS wordmark settle in the stage in under 2 s, with a short chime. It is
  Banana's own animation, not an imitation of Nintendo's boot screen. Coming back from a game shows no boot
  animation, only the menu.
- **Type and spacing:** Pixelify Sans, with ligatures off (its "fi" is wrong). Button glyphs match the Flip's labels
  (A B X Y, L/R, L2/R2, MENU, START, SELECT).

Mockups: [`mockups/banana-flip/`](../../mockups/banana-flip/) (`python build.py` renders them): home, game page, in a
game, pause menu, screen looks, borders, starting a game, themes.

## 6b. Battery first

The OS should be very optimized and easy on the battery. In practice:

- **Nothing runs while nothing changes.** banana-ui already sleeps in `poll()` with no timeout when no animation
  runs. Keep it that way: no idle animations, no ticking clock redraw more than once a minute, the shelf still
  until a button is pressed.
- **The CPU's clock follows the work.** The menu runs at 600–800 MHz (to measure). In a game, BananaFront's floor
  governor picks the lowest clock that holds full speed for that game, and remembers it per game. The pause menu and
  a closed lid go to 400 MHz.
- **Draw only what moved.** Menu: damage rectangles. Game: the GE copies 720x480 per frame, the border never.
  Looks are applied at 240x160.
- **The second core earns its keep.** The threaded renderer is only on when it lets the clock go lower. If one core at
  a higher clock costs less power than two at a lower one, the numbers decide (Phase 0 measures power, not just
  fps).
- **Radios off unless needed.** Wi-Fi comes up for setup, achievements, updates and save sync, then goes down after a
  quiet minute. It's always down in a game unless achievements need it.
- **Backlight.** Defaults a step below the stock brightness, dims after 30 s idle in the menu, never in a game.
- **Measured, not guessed.** Phase 0 adds a battery-drain test: an hour of the same game at fixed brightness under
  the installed CFW, then under Banana, read from the AXP223.

## 7. Phases

| Phase | What | Done when |
|---|---|---|
| **0. Measure** (no Banana code) | On the device as it is now (the installed CFW as a bench only): panel refresh (count `fbdev_dispVsync` IRQs over 10 s), gpSP vs mGBA fps/CPU on the test set at 1.2 / 1.0 / 0.8 GHz, free memory without the installed CFW's services, whether `echo mem > /sys/power/state` works, `mi_alsa` latency with audioserver stopped | A table of numbers in this folder; core default and pacing method chosen |
| **1. Toolchain + hello** | crosstool-NG toolchain, sysroot with MI libs, a test binary from the card's `.tmp_update`: fb triple-buffer flip at vsync, a GE 3x stretch of a 240x160 test image, sound tone, all buttons and lid printed | Runs from a fresh card; tearing-free; GE stretch CPU cost measured |
| **2. BananaFront GBA** | fbdev (pan flip) + NEON/GE video, MI_AO sound (audio feeder thread), evdev, hotkeys, saves/states, colour/ghosting/grid looks; BananaGBA (threaded, PGO on A7) and gpSP built for ARMv7 | Test set at full speed with one of the two cores; saves interchangeable with the RG DS |
| **3. banana-ui single screen** | board `mmflip`, 376x280@2x layout, cart shelf, game page, pause menu, setup slides, menu ⇄ game loop with < 1 s return | Headless screenshots at 752x560 in the test suite; runs on device under 20 MB |
| **4. System** | flipd (lid, power, battery, volume, brightness, low-battery off), Wi-Fi setup, clock, update zip with rollback, first boot | A full day of use on Banana alone; update and rollback tested |
| **5. Extras** | RetroAchievements, box-art download, save sync with a Banana RG DS, GBA Pokémon companion as a pause-menu page, GB/GBC (Gambatte) | Each one on its own |

Phase 0 and the visual mockups don't depend on each other and can run side by side.

## 8. Risks and open questions

- **Refresh rate.** Settled: 59.60 Hz (Phase 0).
- **Memory.** 103 MB with no swap. A 32 MB ROM (unzipped in RAM) plus mGBA plus the frontend fits only if the menu
  is gone. Zips should be unpacked to the card once (cached), not into RAM on every start.
- **CPU.** Settled for gpSP (full speed at 400 MHz). mGBA needs 1.0–1.2 GHz on one core. Bringing the accurate
  core lower depends on the threaded renderer (Phase 2). Some games may show gpSP timing quirks: they get Accurate.
- **Closed MI libraries.** They are linked from the device's own copies. Their ABI is tied to this firmware, so a
  Miyoo firmware update could break them.
- **Sound ownership.** Stopping `audioserver` may change how the stock volume keys behave. flipd takes over volume.
- **Suspend.** The BSP may not support real suspend, so "sleep" could only mean a dim, slow, paused device, which
  drains the battery faster than the RG DS's sleep.
- **FAT32.** No files over 4 GB (no issue for GBA) and no exFAT. Saves must be written with care (write a temp file,
  fsync, rename), as Banana already does.
- **Name and scope.** "BananaOS" for the Flip, or its own name (e.g. "Banana SP")? GBA only at launch, or GBA + GB/GBC?
