# Phase 3: banana-ui on one screen

The goal (PLAN.md): board `mmflip`, the 376x280@2x layout, cart shelf, game page, pause menu, setup slides, menu ⇄
game loop with a return under 1 s. Exit: headless screenshots at 752x560 in the test suite; runs on the device under
20 MB.

## How banana-ui draws, and where the Flip fits

- The menu is either the imported ROCKNIXDS Pixel engine (`ui/rnds`, never edited) or a **layout theme**
  (`ui/src/layout.cpp`, Banana's own): a theme JSON that draws every screen from elements, expressions and data hooks
  (docs/THEMES.md). Both draw through the software Backend (`soft.cpp`), which only redraws what changed.
- Everything assumes **two screens**: the engine, the layout themes' `top` / `bottom`, Settings (`settings.cpp`,
  39 `beginScreen` calls), the keyboard, the notices, the setup slides, the boot animation. The display is KMS
  (`kms.cpp`, two panels, DRM page flips).
- The Flip's home is the mockup's cart shelf, which is a layout theme's `library` view. So the first step is a
  **layout theme on one screen**, not a fork of the menu: `themes/flip.json`.

## Done

| What | Where | How it was checked |
|---|---|---|
| A layout theme's canvas size: `"canvas": { "w": 376, "h": 280 }`. The scale is the panel's height over the canvas's, so the Flip's 560 px draw 280 units at exactly 2x (the 640x480 default would be 1.17x, blurring Pixelify Sans and the pixel art). The time-left pill's default place follows the canvas | `ui/src/layout.cpp` | The Flip check below. Every other shipped layout theme (15) rendered by banana-ui without and with the change at 640x480 and 1024x768 (home, a move, the library, a move): **240 pictures, 0 pixels different** |
| The Flip theme: the status line (system, games, clock, the battery as a banana going brown), the shelf tabs (L / R: Recently played, Favorites, Game Boy Advance: the collections library.cpp already makes), the cart shelf (the label window with the game's art, the selected cart 1.42x with the yellow outline, the neighbours sliding past), the card (genre or shelf, favourite, n / count, the title, last played, play time, plays, achievements), the 80 px strip (banana chip, the button pills, A's in yellow). Starting a game grows the cart's picture from its window into the 360 x 240 box where the game will appear (720 x 480 at 16, 0) while the shelf goes black and the strip stays | `system/rootfs/usr/share/banana/themes/flip.json`, `themes/flip/banana.png` | Headless at 752x560: [phase3-shots](phase3-shots) |
| A GBA test library: 8 made-up games with made-up label art, play stats, a favourite, a GBA-only systems list | `ui/tests/flip-fixture.sh` | |
| The suite's Flip check: no theme errors, the shelf's buttons, a launch, four real 752x560 pictures, and the 2x itself (the strip's 1-unit line is device rows 480 and 481 exactly) | `ui/tests/flip-theme.sh`, called from `ui/tests/run.sh` | Passes |
| **The framebuffer display** (`FBDEV=1`): the same `Display` as `kms.cpp`, built in its place, with no libdrm. fb0 set to two pages of 32 bits; what changed is copied into the hidden page, turned 180°, and `FBIOPAN_DISPLAY` shows it (the SigmaStar pan waits for the vblank, so frames are paced as KMS flips are, and nothing is left pending: `pollFd()` is -1). The hidden page also gets the change it missed last frame. Only screen 0 is shown. The screen colours are corrected while copied, and kept over a close and open for a game. The mode is put back as it was at close | `ui/src/fbdev.cpp`, `kms.h` (`pollFd` -1 when there's nothing to wait for), `ui/Makefile` (`FBDEV=1`) | `ui/tests/fbdev-test.cpp` (in `run.sh`): a file stands in for fb0 (`BANANA_FB`, `BANANA_FB_SIZE`); both pages turned and the right way up, the catch-up, the cut damage, the colours, the reopen. And the whole banana-ui with `FBDEV=1` on that file: [fbdev-page0.png](phase3-shots/fbdev-page0.png) is its framebuffer turned back, the Flip theme's home |
| **Settings on one screen, layout A** (2026-12-17): on the board `mmflip`, `Settings::oneScreen`. The groups (mockup 9: a 3 x 2 grid of 224 x 192 tiles, B Close and A Open in the strip, Y Power on the left) and a group's page (mockup 10: the card at 24, 60, 252 x 408 with the row's icon at 64 px, its group, its name, its value in yellow, its description and the choice's hint; eight rows of 46 px at x 292-712, the scroll at 721; the page's name and n / count on top; B Back and A's action in the strip), drawn in the panel's own pixels. Every other page (networks, keyboard, notices, pickers) is drawn as the RG DS's bottom screen, which fills the one screen at 1.17x: usable until each is moved over. The row values' if-chain is `rowValue()` now, shared by both lists; the list's window (`listRows()`, 8 on the Flip, 5 otherwise) used in its 11 places; the chips' y is `faceY` | `ui/src/settings.cpp`, `settings.h`, `main.cpp` (set from the board in both the menu and the headless mode) | `ui/tests/flip-theme.sh` (with `BANANA_BOARD=mmflip`): the first tile picked and not the second, the card's edge, the first row picked and not the second, a chip in the strip. The RG DS's Settings at 640x480 and 1024x768 without and with the change (the groups, moves, three groups' pages, scrolling, a value changed): **32 pictures, 0 pixels different**. `settings-test` passes. On the device: [device-settings-groups.png](shots/device-settings-groups.png), [device-settings-page.png](shots/device-settings-page.png) |
| **The Flip's own Settings rows** (2026-12-17, the user: "we will not support nintendo ds on it... the settings must be more generic, to control the device itself"; later perhaps lighter systems, PS1, SNES). `Settings::boardRows()` keeps, on the board `mmflip`, six groups: **Games** (a row for each system on the card, opening that system's page: Screen border, Picture size, Colour correction, Swap A and B, Swap X and Y, without "Same as all"), **Look & sound** (Volume, Brightness, Menu sounds, Theme options, Clock, Date, Battery, Boot animation), **Network** (Wi-Fi, Network, File sharing), **Sleep & power** (Sleep when idle, Closing the lid, Dim when idle, Power off after sleeping), **System** (Language, Time zone, First-time setup, Parental controls, Reset system settings, Developer options), **About** (About, Credits); Y Power as before. Gone: Nintendo DS, Other systems and RetroArch, the second screen, Bluetooth, the home server, Scrape artworks, the RG DS's hotkeys, updates, the second SD card, the game switcher, RetroAchievements, the other brightness and the speaker EQ. A system added to the Flip later is one more row in Games. The board is read in the `Settings` constructor (before the rows are made) | `ui/src/settings.cpp`, `settings.h` | `ui/tests/flip-theme.sh`: the six groups in order, nine rows that must be there, none of the RG DS's. The RG DS's whole row list (`helpcheck`, 2213 lines) the same before and after; its Settings pictures the same (32, 0 different). On the device: [device-settings-games.png](shots/device-settings-games.png), peak 19.8 MB |
| **The rows made to work** (2026-12-18, asked for: "Make the rows work"). **flipd**, the Flip's system service (Phase 4's, brought forward), what bananad is on the RG DS, reading bananad's own settings and requests so Settings' rows work unchanged: the power button (a tap sleeps or wakes; held `power_long_ms`, the game quits with its save written, then off), the lid (event1 never taken for the power button; its state from the hall sensor's file, looked at every second while closed, as opening sends nothing: Sleeps, or Does nothing = only dark), Dim when idle (to `dim_percent`), Sleep when idle, Settings' Sleep (`sleep-now` + SIGHUP), Power off after sleeping (BananaFront's automatic state by SIGUSR1, its ROM kept in `resume-once`, then off). Asleep = backlight 0, the game and the menu SIGSTOPped, the clock held at its lowest (no suspend on this SoC). It alone sets the backlight, from BananaFront's level file. **banana-ui** on the Flip: Brightness and Volume read and write BananaFront's level files (`BANANAFRONT_DATA`), and its signals go to flipd, not bananad. **The launcher** `run-bananafront-flip` (the Flip's systems.conf runs it; `run-bananafront` stays the RG DS's): the Games page's Screen border (the Flip's border, the game in 16,0 720x480), Colour correction (`ra-coreopts`, gpSP's and BananaGBA's option), the swaps (BananaFront reads them), the core the page picked, `gba-seed` (the first tests' saves in `saves/gpSP` copied into the one `saves/gba`), `resume-once`. Picture size taken off the Flip's page (every game is drawn at 3x until the scaler does more). `ra-coreopts` and BananaFront take `BANANA_ROOT` (the data partition elsewhere) as the other launchers do | `system/flipd/` (new: `flipd.c`, `Makefile`, `tests/`), `.github/workflows/ci.yml`, `.gitignore`, `system/rootfs/usr/libexec/banana/run-bananafront-flip` (new), `ra-coreopts`, `usr/share/banana/borders/752x560/flip/gba.png` (new, the classic border), `ui/src/settings.cpp`, `settings.h`; BananaFront `src/main.c` | `system/flipd/tests/flipd-test.sh` (in CI): made-up devices, a second for a minute, 22 checks (the level, the dim, the tap, the lid's KEY_POWER, the lid closing and opening, Does nothing, Settings' Sleep, sleep when idle, power-off after sleeping, the hold); passed 4 times in a row. `system/tests/launchers-test.sh`: 12 new checks for the launcher, all ok (its 11 other failures are this PC's: an untouched clone fails the same 11). `ui/tests/flip-theme.sh`: the levels shown (40 %, 60 %) and a step right writing 50 and 70, Settings' Sleep asking for it. The RG DS: its rows (2213) and Settings pictures the same (one picture taken mid-slide differs run to run, the old build's too). BananaFront's own tests pass. On the device: below the table |

**On the device** (2026-12-18, the menu and Golden Sun through `ui-run.sh` / `bf-run.sh` with flipd): the dim (duty 13 to
4 after the idle time) and a press undoing it; sleep when idle (backlight 0, the menu stopped, the clock capped at
400 MHz); a power tap waking it, in a game too (flipd answers in under 0.25 s with BananaGBA running at full speed);
Settings' Sleep (flipd: "asleep (Settings)"); the Brightness row changing the backlight as it is pressed (50 %: duty
23); the menu's memory peak 22.5 MB with sleeps in the run. Found and fixed there:
- Presses made while asleep reached the menu all at once on waking (it is only stopped): Settings changed the
  brightness as it woke. flipd now holds the buttons (EVIOCGRAB) while asleep, and lets them go on waking.
- The Flip's Screen border was off until set (the launcher read unset as off; the first game there had no border).
  On unless turned off now, the launcher and Settings alike (a check each: `launchers-test.sh`, `flip-theme.sh`, the
  latter failing on the build before).
- The bench: `ui-run.sh` stopped a menu flipd had put to sleep, which held the signal and never ended (flipd stopped
  first now); five screen dumps of mine in `/tmp` (RAM: 30 MB) left BananaFront without memory for its flip thread
  (dumps go to the card now). The installed CFW's button readers keep reading while its scripts are paused: the
  test's power presses put it to sleep when it went on (`bench-env.sh` says so; a tap wakes it).
Tried by hand in Golden Sun (the user, 2026-12-18): the power tap's sleep and wake, the lid closing (sleep) and opening
(wake), and no sound while asleep (the game stopped while MI AO plays): all as they should be. Not tried on the
device yet: the power hold (the game saved, then off) and Power off after sleeping.

Not committed (BananaLinux has the changes as local edits). When committing: `run-bananafront-flip` needs its executable bit in git (`git add --chmod=+x`), as this Windows checkout doesn't keep it.

**The test bench's new layout** (2026-12-18, `bench-env.sh`, sourced by `ui-run.sh` and `bf-run.sh`): the card's `banana-flip` folder as the installed data partition (`BANANA_ROOT`): `banana/` (banana-ui's settings, `bananad.conf`), `bananafront/` (the levels), `saves/gba`, `retroarch/config`, `libexec/` (the launcher, `ra-coreopts`, `gba-seed`, `save-put.sh`), `borders/752x560/flip/`; `/run`'s place `/tmp/banana-run`. The old `ui/data` and `data` are copied over once and left as they were. Both scripts run flipd for the test. `bf-run.sh` starts games through the launcher now (its frames argument is gone). `deploy-system.sh` copies flipd, BananaFront, banana-ui, the scripts and the border (`deploy.sh` still builds and copies the Phase 2 kit, but wipes `.deploy-stage`).

The full suite (`ui/tests/run.sh`) can't finish on this PC: WSL 1 refuses its 1 TB sparse test file (`truncate: No
space left on device`), and `fileops-test`'s card-removal cases need root (they fail here with or without this change:
the test builds only `fileops.cpp`). Everything it ran before that passed (after a `magick` wrapper for ImageMagick 6
in WSL). CI or a WSL 2 / Linux machine runs the rest, the Flip check included.

## Pictures (headless, 752x560)

- [flip-lib-top.png](phase3-shots/flip-lib-top.png): the shelf, Game Boy Advance
- [flip-fav-top.png](phase3-shots/flip-fav-top.png): L to Favorites
- [flip-home-top.png](phase3-shots/flip-home-top.png): the systems (home)
- [flip-launch-mid-top.png](phase3-shots/flip-launch-mid-top.png): a game starting
- `now-*.png`: banana-ui's own look at 752x560 before any of this (two screens, 1.17x), for comparison

## Bigger text (2026-12-17, asked for: the screen is small)

The Flip theme's text went from 5.5-14 units (11-28 px) to 8-16 (16-32 px): status line 11 / 9 / 10, the shelf tabs
9, the strip's buttons 9 and 10, the card's tags 8.5, title 15, last played 9, stats 12 with their names 8, home's
system 16 and its games 10. The cart's own label is 7 (the selected cart draws it 1.42x: 20 px). To make room: the
card is wider (16 to 360) and taller (97), the status line 30 high, its rule gone, the L / R chips at the edges.
`flip-theme.sh` still passes. Pictures: [flip-home-top.png](phase3-shots/flip-home-top.png),
[flip-lib-top.png](phase3-shots/flip-lib-top.png).

## The shelf's delay (2026-12-17, reported: "I press left and right and there's clearly a delay")

The press itself was quick (button to the first changed frame 21-36 ms: `BANANA_FRAME_STATS` now times it on the
framebuffer too, where no flip event comes). The carts were late: the card changed at once, then the shelf stood still
for 0.5-0.7 s and only then slid. The Flip theme eased the move twice. The scroll eased (and slowly: the theme said
`"ease"`, which the engine doesn't read, so `scrollMs` 110 was a time constant, about 0.7 s to arrive), and each cart's
x, scale and opacity had a 110 ms `smooth` "bounce" towards a place computed from that easing scroll: a bounce
restarts whenever its target changes, so the carts barely moved until the scroll had settled. Also `settleMs` 400 kept
redrawing unchanged frames after every move, for `progress(moved)` animations the theme hasn't got.

Now: `"scrollEase": "bounce"`, `scrollMs` 130 (one timed move, past the place a little and back), no `smooth` on the
carts or the home tiles, `settleMs` 0. On the device: the slide starts on the next frame and is done in about 8 frames.
`flip-theme.sh` checks the theme keeps it that way. Tried by hand on the device: "pretty snappy now".

And the CPU: banana-ui's press boost (ClockBoost: the lowest clock raised to the highest from a press while frames
change, back 300 ms after) only worked under schedutil, which the Flip's stock kernel hasn't got (userspace, powersave,
ondemand, performance). On the Flip it now works under ondemand too (not on the RG DS, where ondemand can be a game's
profile). Measured: idle at 400 MHz; 1200 MHz while moving (each frame drawn in 9-12 ms, 60 fps: at 600 MHz they took
15-30 ms, 30 fps); 400 again after. `ui-run.sh` runs on ondemand by default and puts the lowest clock back at the end.

## On the device (2026-12-17)

`ui-run.sh [seconds] [MHz]` runs the Flip build from the card (`/mnt/SDCARD/banana-flip/ui`: banana-ui, its assets,
the Flip theme, a `systems.conf` whose GBA folder is the card's `Roms/GBA`), with the CFW paused as `bf-run.sh` does.
At the end it writes banana-ui's peak memory and CPU time to `ui/run.txt` and the framebuffer to `ui/fb.raw`.

| What | Result |
|---|---|
| Start | The menu up 1.5 s after banana-ui starts; the 1071 games of `Roms/GBA` read in 215-351 ms |
| Memory | Peak (VmHWM) 17.8-18.0 MB, now 11.5-15.3 MB, 4 threads: under the 20 MB target as it is, with the shelf moved through |
| Memory with Settings | Opening Settings: 17.8 -> 19.6 MB, then no more through a group's page and its rows (most of the 1.8 MB is the dithered background's 752x560 picture, 1.7 MB, kept in the cache). The keyboard, still drawn the RG DS way (both screens at 1.17x), took the peak to **24.4 MB**: over the 20 MB target until it is moved to one screen (mockup 12) |
| The picture | Right way up, exact: [device-ui-home.png](shots/device-ui-home.png), [device-ui-lib-p0.png](shots/device-ui-lib-p0.png) (fb0 read back and turned) |
| The pan | `hello/pantest.c`: `FBIOPAN_DISPLAY` waits for the next vblank (16.76 ms back to back); with up to 12 ms of work between pans every frame is one refresh; 18 ms of work makes it two. So a frame has about 12 ms for drawing and copying |
| A move on the shelf | About 5 frames, each copying a 688x192 band in 1.4-2.2 ms and panning on the next vblank. Drawing a frame: 7.7 ms at 600 MHz, 4.3 ms at 1200 |
| The copy | Turned in cached memory, then copied forwards into fb0 (writing fb0 backwards, as the first version did, was slow) |

Found:
- **Redrawing nothing after a move.** For about 700 ms after each move (the layout menu's settle time) banana-ui
  draws a frame every ~30 ms that changes no pixel: 8 ms of CPU each at 600 MHz, about a quarter of the CPU, for
  nothing on screen (`BANANA_FB_TRACE=1` shows them as "nothing"). `BANANA_FRAME_STATS` counted them as frames (its
  "37 frames a second"). The RG DS does the same. A battery cost on every press: the layout menu should know when
  nothing it draws has changed and not draw.
- (Fixed since, below: the Flip's buttons.) The first runs were driven with injected `KEY_ENTER`, A in the RG DS map.
- ~~The battery hook is empty on the Flip~~: done (2026-12-18), below.

## Still to do, in order

1. ~~One screen in the display~~ (done, and run on the device: above). The bottom screen is still drawn
   into memory and thrown away: skipping its drawing saves the CPU time.
2. ~~Board `mmflip`~~ (done 2026-12-17). `ui/src/board.h` and `system/rootfs/usr/libexec/banana/board` name it
   from `/etc/banana/board`, `banana.board=mmflip` on the command line, or the stock kernel's model (`INFINITY2M`,
   the SoC's, every SSD202D handheld's) together with the lid's input device `"hall wake key"` (only the Flip has a
   lid). Checked: `ui/tests/input-test.cpp` (four cases from made-up files) and `system/tests/launchers-test.sh`
   (the helper: with and without the lid, named). On the device it was told with nothing set. Still to do: the board
   choosing the Flip theme by itself (now `--theme`), and Settings' and Bshare's "RG DS" names.
3. ~~The Flip's buttons~~ (done 2026-12-17). `input.cpp` has the Flip's map beside the RG DS's, picked by the board
   (the same codes mean other buttons on the two: START is `KEY_ENTER`, A on the RG DS; MENU `KEY_ESC` and R2
   `KEY_BACKSPACE`, B there; L2 `KEY_TAB`, SELECT there). A, B, X, Y, L1/L2 as L, R1/R2 as R, START, SELECT, MENU;
   volume and POWER aren't the menu's. Checked: `input-test` (every printed button, and the RG DS's map unchanged);
   on the device, injected Flip A opened the shelf, the d-pad moved it, Flip B went back. The volume keys in the
   menu: flipd's job (BananaFront does them in a game).
4. **Settings, the keyboard, the notices on one screen.** The largest part. Design done (2026-12-17); the user chose
   layout A (the card beside the list) for a group's page: mockups 9-13 in `mockups/banana-flip` (`settings.py`, the same style and renderer as `build.py`; text
   16 px and up, as the Flip theme after "the screen is small"):
   - [9-settings.png](../../mockups/banana-flip/9-settings.png): the groups, a 3 x 2 grid as on the RG DS, each tile
     with what's in it (Game Boy Advance in the Nintendo DS place; Look & sound, Network, Sleep & power, System,
     About).
   - [10-settings-page.png](../../mockups/banana-flip/10-settings-page.png): a group's page. The RG DS's top screen
     becomes a card on the left (icon, group, title, value now, a short description); eight rows on the right. A
     long text (Language's translators) opens with X on a page of its own.
     [10b-settings-page-ab.png](../../mockups/banana-flip/10b-settings-page-ab.png) compares it with B, rows the
     whole width and the description under them (long values fit; six rows, two lines of description).
   - [11-settings-choice.png](../../mockups/banana-flip/11-settings-choice.png): a choice from a long list (time
     zone, language): the same card and list, L / R a page, SELECT searches.
   - [12-keyboard.png](../../mockups/banana-flip/12-keyboard.png): the text on top, the keys (65 x 52 px) under it;
     Y shift, X space, B delete, START done; a password shows as typed, SELECT hides it.
   - [13-notice.png](../../mockups/banana-flip/13-notice.png): a question over the dimmed page, its two answers.
   - A "Text size" row (Normal / Large) in Look & sound is proposed, after "the screen is small".
   In the code: `settings.cpp` draws the top screen's part and the bottom's with 39 `beginScreen` calls. The Flip
   build draws both on screen 0: the top's into the card's rectangle, the bottom's list into the right column, the
   strip as the bottom's hints. The Flip shows only its groups (no DS, Bluetooth, game panel, Bshare pages yet).
   **Done (2026-12-17):** the groups and a group's page, and the Flip's own rows (the Done table; on the device).
   Mockup 9's "Game Boy Advance" tile is "Games" now (generic: a row a system). The rows work (2026-12-18: flipd,
   the launcher, the Done table), to be tried on the device. Still not acting: Network (no Wi-Fi script for the
   Flip yet), Time zone (the clock's), the battery (the AXP223 over I2C, for flipd to read and the status line to
   show; "not while charging" for Power off after sleeping waits on it too), Restart and Shut down (they signal
   init, as on the RG DS: right on the installed system; on the test bench they would signal the installed CFW's
   init, not checked). Left
   besides: X for a long text's own page; the keyboard (mockup 12, and the 24.4 MB peak), the notices (13), the long
   choices (11), then the other special pages; the "Text size" row.
5. **The game page and the pause menu** (mockups 2 and 4): the game page as a layout view or Banana's own page; the
   pause menu is BananaFront's (`menu.c`), at 752x560.
6. **Cross build and memory.** The build works (2026-12-17): `make FBDEV=1 ALSA=0 CXX=arm-banana-linux-gnueabihf-g++`
   with FreeType 2.13.3 built static (zlib only, no PNG, HarfBuzz, bzip2 or Brotli; in `~/flip-tc/freetype`), a
   `pkg-config --static` wrapper over it and zlib, `-static-libstdc++ -static-libgcc`, `-march=armv7-a
   -mtune=cortex-a7 -mfpu=neon-vfpv4`. 5.2 MB stripped; it needs libc, libm, libdl, libpthread (GLIBC_2.28 at most).
   Two changes in banana-ui for it: `-ldl` (glibc 2.28 has dlopen there) and `input_event_sec` defined for kernel
   headers before 4.16. Runs on the device (above), at 18 MB peak without box art. To watch once art is in: the texture budget (now 32 screens' worth: 54 MB at 752x560) cut, one
   picture worker, box art fitted small.
7. **The menu ⇄ game loop.** banana-ui saves its place and exits for a game (memory), the loop starts BananaFront
   (bf-run.sh's job, then flipd's) and starts banana-ui again after: back in the menu in under 1 s (the cached
   library, no boot animation, the last screen drawn first).
8. **Setup slides and boot** on one screen.

## The menu ⇄ game loop on the device (2026-12-18)

banana-ui's own `runGame` does it, as on the RG DS: it lets go of the screen and buttons, runs the system's launcher
from `systems.conf` (the card's GBA line is `run-bananafront-flip gpsp %ROM%` now; the Phase 3 one kept as
`systems.conf.phase3`), waits, and comes back. On the device: A in the shelf started 007 with its border and sound,
the game quit, and the menu came back in 0.6-1.6 s with the play counted ("Last played today, 1 time"). banana-ui
stays loaded while the game runs: 11 MB, the game 15-17 MB; 13 MB left free on the bench, where the installed CFW's
paused programs keep about 29 MB that the installed Banana won't have (about 40 MB free there). So no "exit for the
game" is needed for GBA. Found: the bench left the installed CFW's audioserver holding MI AO under `ui-run.sh` (no sound
in a game from the menu): `bench-env.sh` stops it for both scripts now.

Held power with Golden Sun running (the user): flipd logged "powering off (power held)", BananaFront quit cleanly
("quit after 4872 frames") and the handheld went off. No save was written, rightly: the game had never saved (the
name screen), and BananaFront writes the save only when the game changed it. As on the RG DS, a power hold quits the
game (SIGTERM, its save written); only Power off after sleeping keeps an automatic state.

## The first version on a card: what is left

How the stock firmware starts a card (read on the device, `/customer/main`): once the card is mounted it runs
`/mnt/SDCARD/.tmp_update/runtime.sh` in a loop, before it starts audioserver, keymon or MainUI. (A `.tmp_update`
without `runtime.sh` is taken as an update and deleted after: Banana's card must have one.) Power-off is BusyBox
init's (`kill -USR2 1`, rcK), as on the RG DS. The stock root is a read-only squashfs with no `/run`; the kernel has no
loop devices (no system image on the card), but has `chroot`, `switch_root` and bind mounts, and its glibc is 2.28,
what Banana's toolchain builds for.

So Banana's `runtime.sh` builds a root of its own in RAM (a tmpfs) and starts Banana in it with `chroot`: the stock
`/lib`, `/bin`, `/sbin`, `/config`, `/customer` (the MI libraries) bound in; `/usr/libexec/banana`,
`/usr/share/banana`, `/etc/banana` and Banana's binaries bound from the card's `.banana` folder; `/data` the card
itself (`banana/`, `saves/`, `states/`, `Roms/` at its top, as PLAN.md §3 has it); `/run` a tmpfs. Every path
BananaLinux uses (`/data`, `/run/banana`, the 73 in `main.cpp` alone) then holds unchanged, nothing set by hand, and
the bench's environment variables go away.

Left, in order:
1. **The boot**: `.tmp_update/runtime.sh` (the RAM root, then flipd and the menu's loop; a menu that fails falls
   back to a shell over the serial port, never a loop of crashes), and an `rcS`-like start for the Flip (the clock
   from the card, the CPU's governor, the board file).
2. **The card's files**: a script (`make mmflip-card`, later a Buildroot defconfig as PLAN.md §4) that puts
   banana-ui, BananaFront, flipd, the cores, the scripts, themes, fonts and assets into `.banana` and makes the zip.
   The Flip theme chosen by the board (now `--theme`).
3. **The battery**: flipd reading the AXP223 (the I2C reader of Phase 1, `axpread`): the status line's level, a
   shutdown before it runs out (FAT on the card: a power cut mid-write loses files), "not while charging".
4. **First boot**: the setup slides on one screen (or skipped: language and Wi-Fi later), the card's `Roms/GBA` read.
5. **On a second card**: a fresh card with only Banana on it, a day's use.
Not needed for the first version: Wi-Fi, the clock's time zone, updates over the network, the keyboard (no text to
type yet), the pause menu's new look.

## The boot (2026-12-18, asked for: "start the boot"; with Wi-Fi and SSH, to go on debugging on the installed card)

Written (BananaLinux, `buildroot/board/mmflip/`, not committed):
- `runtime.sh`, the card's `.tmp_update/runtime.sh`: the RAM root (a tmpfs of links and bind mounts: the stock
  `/bin`, `/sbin`, `/lib`, `/config`, `/customer`; `.banana`'s `usr` merged over the stock one; `/data` the card;
  `/run` a tmpfs; `/etc` the stock files copied, root's passwd for key-only SSH), then `chroot` into `flip-init`. Its
  words in the card's `banana/logs/boot.txt`.
- `flip-init`, the Flip's rcS and respawn: the clock from the RTC, ondemand, flipd, the Wi-Fi driver
  (`.banana/lib/modules/8188fu.ko`), `wifi up` with a `banana/wifi.conf`, `ssh up` with `ssh = on`, then
  `banana-ui-session` in a loop (five quick ends in a row: held, SSH and Wi-Fi left up for a look).
- `rootfs/`: the Flip's `etc/banana/systems.conf` (GBA by `run-bananafront-flip`), `board`, udhcpc's
  `default.script`, and a `flock` that does `-o` (the stock BusyBox 1.20 has none; the ssh and share scripts use it).
- `make-card.sh <out>`: the card's `.tmp_update` and `.banana` (31 MB) from the built programs, and a zip of them
  (12 MB); `DEV_KEY`/`DEV_WIFI` for a card to develop on (SSH on with that key, that network).
- banana-ui: the Flip theme picked by the board (`user:flip` in place of a built-in theme); `flip-theme.sh` checks it
  (fails on the build before).
- Dropbear 2024.86 built for the Flip from its official source (checksum matched; the RG DS image's SSH server):
  one program for dropbear, dropbearkey and scp, glibc's `libutil.so.1` beside it (the stock glibc 2.28 leaves it
  out), password logins in it as the RG DS's has (`-s` turns them off; File sharing's SFTP uses them).

Run by hand on the bench (`boot-run.sh`, the installed CFW paused, its `.tmp_update` untouched): the root made in
2.4 s, flipd and the menu in it, the menu's panels open 3.5 s after the hand-over, the Flip theme by itself. Found:
`flock -o` (the shim above), dropbear's libutil and `-s` (above). Not yet seen working: Banana's SSH login (the bench
runs it on 2222, the installed CFW having 22), Wi-Fi (the installed CFW holds wlan0 on the bench). The bench's
takedown left the root mounted after the first run, and after the second the Flip stopped answering SSH commands
(its server greeted, nothing ran): restarted by hand. To look at before the next run.

Still needed for the first card: the Wi-Fi driver `8188fu.ko` for the stock kernel. The stock firmware loads it from
the card's top (`insmod /mnt/SDCARD/8188fu.ko`), so Miyoo's own card files have it; the one loaded now is the
installed CFW's copy, not used. To get from Miyoo's stock card files (or the user's backup of them).

Small things noticed:
- The tab row still lists Apps (its `visible` test on `item.app` didn't hide it).
- Headless `wait` doesn't step `smooth` positions: a shot right after a move can show the shelf mid-slide.
- The theme studio's WebAssembly engine is built from `layout.cpp`: it doesn't know `canvas` until it is rebuilt
  (Emscripten 6.0.13, `tools/theme-studio/wasm/build.sh`); CI warns that the engine's sources changed.
- This Windows checkout has `core.autocrlf=true`: its scripts have CRLF and WSL's `sh` refuses them, so the suite
  runs from a clone inside WSL (`~/bl-test`, the changed files copied in with CRs taken out).

## The boot animation on one screen (2026-12-18, kept by the user: "keep it. i love it")

The RG DS's boot animation needs its two-panel pictures; at 752x560 there are none, so the Flip played nothing. Now,
when they don't fit, `ui/src/splash.cpp` draws a one-screen version in code, a clamshell of the GBA SP's kind (the Flip
folds the same way), Banana's own drawing with nothing of Nintendo's boot:

- Boot (2 s): the closed console rises (the banana pressed into the lid's back), the lid swings open and clicks (the
  menu's "insert" sound), the power light turns green, the screen comes on dim, the bunch drops in, the light's button
  is pressed and the screen lights up in three steps, BANANAOS types itself in, the shine. Still loading: three dots
  under the word.
- Shutdown (1.8 s): the word and the bunch go, the light's button dims the screen, the screen shrinks to a line, the
  power light goes out, the lid swings shut and clicks ("back"), the closed console fades out in four steps.
- No first boot's arrival on the Flip (it is the two panels' story): the last frame goes through the iris instead.
- Checks: `ui/tests/flip-theme.sh` (the boot section); the RG DS's frames are identical to the old build's at 640x480
  and 1024x768. Preview: `flip-boot.gif`, `flip-boot-last.png`. Not yet seen on the device.

## The Wi-Fi driver from Miyoo (2026-12-18)

`stock-wifi/8188fu.ko`: Miyoo's own, from the top of the stock "Mini Flip (No Game)" card in Miyoo's SugarSync share
(the link the user gave), dated 6-26-25, 1868620 bytes, sha256 `f8561a61db97c375a92e4f86d6fa665734c919e59311e2a9955a890d93eae628`.
`vermagic=4.9.84 SMP preempt mod_unload ARMv7 thumb2`: the Flip's kernel. No firmware file beside it (the RTL8188FU's
is inside the module). The card build takes it as `WIFI_KO`, and flip-init loads it from `.banana/lib/modules`;
`banana-mmflip-0.8.0.zip` now has it. Not yet loaded on the device (the Flip was off the network).

## Wi-Fi, SSH and the stock tools on the device (2026-12-18)

- **The hang explained.** spruce's SSH killed boot-run.sh with the session that started it (no trap runs on that), and
  bench-env.sh's R (/run's place) had replaced boot-run's root path, so even a takedown looked in the wrong place.
  Banana stayed up unseen, the next run started on top of it: two menus, two flipd, out of memory. boot-run.sh now
  runs in its own session (setsid), keeps what it changed in boot-run.state, has `stop` (also for a run whose script
  is gone), refuses to start over an earlier run, and never unmounts lazily. Two runs since: taken down clean.
- **SSH:** Banana's dropbear (2024.86, our build) logs root in with the key (tried on port 2222 beside spruce's 22).
- **Wi-Fi works with Banana's own tools:** `boot-run.sh 0 wifi` stops spruce's wpa_supplicant and udhcpc (and starts
  them again at the end); the user joined the network in Banana's setup; wpa_supplicant, wpa_cli's action script and
  udhcpc all ran in Banana's root; same address as on the stock system, the router's DNS, the clock set over the network.
  `wifi test`: link ok, internet ok, time ok. spruce's 8188fu.ko is byte for byte Miyoo's (the module loaded).
- **The stock tools' gaps, and what covers them** (each in `buildroot/board/mmflip/shims-test.sh`, 18 checks):
  - wpa_supplicant and wpa_cli are in /customer/app, off the PATH: runtime.sh links them into the root's usr/bin.
  - no curl: `wifi test` asks the stock wget (no TLS: its "not an http or ftp url" for the redirect is an answer);
    a case in system/tests/wifi-lock-test.sh.
  - busybox 1.20's `timeout` wants `-t N`: a timeout shim (the clock check's `timeout 12 ntpd` failed).
  - busybox 1.20's `grep -x` only matches with -F ("echo abc | grep -x abc" fails): a grep shim anchoring the
    pattern; `wifi test` read the joined network as "link fail" before it. Six scripts use grep -x.
  - no ksmbd (kernel 4.9): File sharing is SFTP alone there (the user's choice): `share up` without ksmbd.mountd
    gives the share's name and password to `ssh sftp-on`, as the RG DS does beside SMB; a guest login gets nothing
    (SFTP wants a password), said. It ran on to ksmbd.adduser, "not found", before. Brought for it:
    - gesftpserver: sftpserver 2 from greenend.org.uk (Buildroot's checksum), built as Buildroot builds it for the
      RG DS (--enable-daemon for --chroot and --user) with Banana's UTF-8 patch; 59 KB, in .banana/usr/libexec.
    - unshare: the stock busybox has none; buildroot/board/mmflip/unshare.c does `unshare -m` alone (5 KB).
    - nobody in the root's passwd (runtime.sh): what the sessions become.
    Tried on the device: an SFTP session through sftp-session listed the card as /banana, saw wifi.conf empty and
    banana/ssh empty, wrote and removed a file; no mount left outside the session. Not tried: a login with the share's
    password (dropbear couldn't take port 22 while spruce's holds it; on Banana's own boot it's free).
  - banana-perf isn't shipped: a do-nothing one (ondemand runs the menu and the games; flipd caps it asleep).
- **Setup:** no DS name slide on the Flip (the user: not needed); check in ui/tests/flip-theme.sh.

## The battery (2026-12-18, "Start the battery work")

The stock kernel has no driver for the AXP223, so there is no `/sys/class/power_supply`, and banana-ui showed no
battery. Now:
- **flipd reads the chip** over i2c-1 (0x34, read only): 0x00 the charger (bit 7 mains, bit 5 USB power), 0x01 bit 6
  charging, 0x78/0x79 the voltage, 0xB9 the level (bit 7 valid, bits 0-6 percent: the chip's own estimate from its
  voltage table at 0xC0-0xDF, what `axp_test` shows). Every 5 s awake, every minute asleep. It writes the level and
  the charger in power_supply's layout to `/run/banana/power_supply` (battery/capacity, status, voltage_now; usb/online),
  only when they change.
- **banana-ui reads that folder** when `BANANA_POWER_SUPPLY` names it (flip-init sets it; `banana::powerSupplyDir()` in
  board.h, used by the status line and About). The RG DS: unchanged, /sys/class/power_supply.
- **Empty: off.** At `battery_shutdown_percent` (bananad.conf, 0 as on the RG DS) or under, on the battery, for a
  minute (not a load spike): the game's automatic state saved, its ROM in resume-once, off, as Power off after
  sleeping does. The chip's 0 % is about 3.41-3.48 V at rest (its table's first non-zero points), a reserve kept.
  With no valid level, under 3.3 V counts as empty.
- **Power off after sleeping counts time on the battery alone** (Settings says "not while charging").
- The register dump of the day: REG00 00, REG01 30 (battery present), B9 d8 (88 %), 3984 mV, 384 mA: on the battery.

Checks: `system/flipd/tests/flipd-test.sh` with a register file for the chip, 12 new checks (the files on the battery
and charging, the level, Power off after sleeping not while charging and after the charger is out, empty: the state,
off and resume-once, on the charger at 0 %: on, 1 % with the shutdown at 0: on); all pass. `ui/tests/flip-theme.sh`:
banana-ui reads 42 % and charging from such a folder (`powerstate`, a new headless command). On the device: flipd
"battery 85%, 3960 mV, charger out", the files written, the status line showing 85 % (axp_test: 85).
The charger on the device: flipd "charger in (battery 85%, 4143 mV)", status Charging, usb/online 1 (axp_test:
charging 3).
- **The Flip theme had no sign of the charger**: the banana is green while it charges now (`=charging ?` in its tint).
- **The card's copy of flip.json won over the image's**: banana-ui copies the image's themes to banana/themes once, as
  examples, and a card theme of the same name is the one used, so the Flip (whose default is user:flip) kept the theme
  of its first start through every update. The copy leaves flip.json out now; the device's untouched copy was moved to
  banana/themes/flip.json.old. `BANANA_IMAGE_THEMES` names the image's folder for the tests.
- Checks: `ui/tests/flip-theme.sh` starts as a fresh card would (no banana/themes): the examples copied but not flip.json,
  the banana green when charging and not on the battery. On the device: the green banana at 90 % on the charger.
The empty-battery shutdown on the device (2026-12-18, the menu open, no game): flipd given battery_shutdown_percent 95
for that run alone (bananad.conf written, SIGHUP, deleted), on the battery at 89 %: "battery low (89%, 3994 mV): off
in a minute if it stays", then "powering off (battery empty)", and the Flip off. Its log on the card had both lines
after the restart (the sync before the power-off). Not checked on the device: a game's state saved on the way (the
PC's test covers it).

## Saying things once, and what the user found in Settings (2026-12-18)

- **The screen is too small to say a thing twice** (the user, with the shelf and the Game Boy Advance page circled):
  the shelf's status line has the clock and the battery alone (not the system's name and its games: the tab says
  it); the carts have no title band (the card's title is under them); the card's tag is the genre only, no
  "12 / 1071". Settings: no "6 groups", no "01 / 05"; a page's card has one text (what the value picked does, else
  what the row is for), not the row's picture, group, name, value and two texts; a group's tile doesn't repeat its
  name ("About / about", "Network / wi-fi, network"). Checks in `ui/tests/flip-theme.sh` (the cleared places empty;
  the shelf's fail with the theme before).
- **A change of the accent colour broke the theme and froze the Flip.** The menu read its settings again without the
  Flip's swap of the theme: it drew the RG DS's dark theme (`theme = dark` on the card), its top screen alone, at
  35-41 MB, and with spruce's programs still in memory on the bench, 2 MB were left: banana-ui stuck in the kernel
  (D). Now every reading goes through one function (main.cpp `readOwn`), and Settings asks the same
  (`themeSetting()`). The Flip theme has no accent of its own any more (it was the default yellow's #f0b429), so the
  Accent colour row changes it. Check: a card with theme dark, yellow, a step right: orange saved, the Flip theme
  after, orange on its home screen.
- **Brightness and Volume did nothing**: they write BananaFront's level files in /data/bananafront, which a card that
  never ran a game hasn't got (the bench had made it). Settings and flipd make the folder; flip-init makes it and
  names it (BANANAFRONT_DATA). Check: the levels written into a folder that wasn't there.
- On the device after the fixes: the folder made with the level, banana-ui 24 MB.
- **Memory on the bench is the tight part**: spruce's paused programs (MainUI 13 MB, syncthing 9 MB, sftpgo 7 MB) stay
  in memory while Banana runs on top; the installed Banana has them not.

## The menu's sounds, and Settings' rows across the screen (2026-12-18)

- The menu was silent: banana-ui was built for the Flip with `ALSA=0`, which has no sound output at all (ALSA there
  plays at 2/3 speed, PHASE1). `sound.cpp` now has a third output, `BANANA_MIAO` (`MIAO=1`, the default with
  `FBDEV=1`): MI AO through the device's own libraries in /config/lib, opened at run time as BananaFront's
  `audio_miao.c` does. Each clip is converted once to 32 kHz stereo. MI AO is opened on a sound and closed 5 s after
  the last one, or at once when a game starts, so BananaFront can take it and nothing runs while the menu is quiet.
  The queue is kept at 30 ms or less, so a held direction's scroll sound cuts in. The level is BananaFront's
  (`<BANANAFRONT_DATA>/volume`, its dB scale), read again when the file has changed.
- Checked: `ui/tests/sound-miao-test` against stand-ins for the libraries (`tests/fake-miao.c`): 10 checks (opened at
  32 kHz stereo, -24 dB at 50, the clip sent whole, a new level at the next sound, closed for a game and after 5 s).
  On the Flip, the log shows MI AO opening at the menu's start sound; audioserver stays stopped on the bench.
- Settings' pages: the card on the left (the description) is gone. The rows span the screen (x 24..720), the labels
  are 21 px and the values 20 px, where they were 19 and 18. `flip-theme.sh` checks that the first row is picked
  from 30 to 715, and that nothing is drawn under the rows where the card was.
- Bigger still, on the device: five rows in view, 74 px tall (82 apart), labels 30 px, values 27, the page's name 28.
  A page with more rows scrolls. Checked: the first row picked at 30,118; Look & sound five steps down has its sixth
  row picked in the bottom place, with the first row scrolled out of view.
- The group tiles' icons ran into their names: drawn three times their 32 px box (96 px) from 26 px down, the taller
  ones (the moon, the gear, the picture, the phone) reached 18 px into the name. Now they're twice (64 px, still a whole
  scale), the name at 106 and the hint at 142. Checked: the band 93-103 px down each of the six tiles is empty; the
  check fails with the 3x icons.
- The volume keys did nothing in the menu (BananaFront takes them in a game, and nothing did outside one). flipd now
  steps BananaFront's level (`<its data>/volume`) 5 up or down on a press, and on each of the driver's repeats while a
  key is held. It does nothing while asleep or while a game runs. It writes `/run/banana/osd` and sends banana-ui
  SIGUSR2, as bananad does on the RG DS. banana-ui shows its level card, re-reads Settings' Volume row, and plays the
  scroll sound at the new level (its MI AO output reads the level at each sound). Checked: flipd-test (in a game left
  alone, 75 → 80, the card's file, the menu signalled, down twice, capped at 100, held repeats). On the Flip, presses
  sent into event0 went 100 → 95 → 100 and the card showed.
- The Flip "stuck" after volume presses (the user): banana-ui kept drawing, and ignored the buttons and even SIGTERM.
  A ptrace sampler (pc, lr and the stack's return addresses, looked up in the unstripped build) put it in
  `main` → `Display::present` → `pan`, again and again, with the vsync interrupt still firing. After a present, the
  main loop went straight back to drawing (`continue`). On KMS the flip is pending then, so the next pass reaches
  poll(). The framebuffer's pan returns at the vblank and leaves nothing pending, so while something kept animating (a
  marquee on a picked line), the loop drew and flipped for ever and never read a button or a signal. Now it goes on to
  poll() after the flip when the display has no flip events (`pollFd() < 0`). On the Flip afterwards the menu answered
  presses and was idle (0 CPU ticks in 2 s). A never-ending animation couldn't be recreated on demand to show the
  fix under one.
- The volume keys' level card is in the middle of the Flip's screen (it sat at the top over the clock). Checked: the
  bar's yellow in the middle band of the picture and none at the top.
- The level card back at the top, centred: placed for the RG DS's 640 px, it was centred over the home screen (drawn
  at 752 / 640) but 45 px left of the middle over Settings, whose pages draw at 1. On the Flip it's now drawn at 1
  everywhere, centred on 752. Checked over both screens: the box's middle at x 376, its bottom above y 60, about 310 px
  wide. The check fails with the old placement over Settings (x 165-475).
- No games on the Flip (the user): the menu looked in /data/roms/gba, the card has Roms/GBA, and the card's FAT is
  mounted with iocharset=utf8, which makes its names case-sensitive in Linux. The earlier bench runs passed `--roms
  /mnt/SDCARD/Roms` themselves; the real start (flip-init) never did. flip-init now exports BANANA_ROMS=/data/Roms (and
  makes Roms/GBA on a card without it), and the Flip's systems.conf names the GBA folder `folder = GBA`. Checked:
  flip-theme.sh runs the menu with the Flip's own systems.conf on a card in /tmp (case-sensitive, as the Flip's) with
  Roms/GBA: both games on the GBA shelf, and none without the folder line. On the Flip: 1071 games, read in 241 ms.
- The menu froze after scrolling through many games (the user). On the Flip: banana-ui at 40 MB, 1.8 MB free, load
  7, the menu in D state, ssh refused: out of memory, thrashing (no swap). The theme screen's caches (layout.cpp) had
  only counts: 800 titles, 160 pictures; each title is a picture, and on the PC 900 games scrolled took the menu from
  19 MB to 62 MB, no art at all. Now every cache has a byte budget in screens' worth, and a small-memory handheld
  (board.h smallMemory: mmflip or under 256 MB) keeps a few: texts 1, pictures 2, shapes 2, decoded covers 4 MB,
  Settings 3 MB. The same 900: 19 to 25 MB. Check: flip-theme.sh scrolls 400 games, under 10 MB more (22 MB before).
  Not yet run on the Flip: it stopped answering ssh, it needs restarting first.
  On the Flip afterwards: 600 games held to the right, the menu at 33-35 MB and level (it climbed to 40 MB and froze
  before), the load at 5, the menu awake after. Also there: malloc_trim when the menu goes still (a small-memory
  handheld). The bench still runs spruce's Syncthing and SFTPGo (18 MB), which a Banana card won't have.
  With spruce's Syncthing and SFTPGo stopped (the user's go): 600 games scrolled, the menu at 34-36 MB, 20 MB free
  throughout, load 3. Found on the way (a test press launched a game): the menu stays at ~35 MB while a game runs, and
  BananaFront unzips the ROM to /tmp, which is RAM (8 MB for Monster House): the kernel killed the menu for memory, and
  the game's launcher with it. To do: the menu lets its caches go when a game starts; the ROM unzipped on the card.
- A game's start leaves room (the menu killed mid-game, above): the menu lets its pictures go too when a game starts on
  a small-memory handheld (LayoutMenu::trim) and hands what its caches held back (malloc_trim); BananaFront unpacks a
  zipped game for a core that opens it itself (gpSP) into BANANAFRONT_ROM_CACHE when it's set, and run-bananafront-flip
  sets it to the card's bananafront/rom-cache (what a crashed game left there removed first). Checks: BananaFront's
  core-test (a zipped game with a core that wants a path: unpacked there, gone after), launchers-test (the launcher's
  folder, the leftover removed). Not yet on the Flip: it stopped answering (battery at 14%).
  On the Flip (Syncthing and SFTPGo stopped again after a reboot): 200 games scrolled, then Crash Bandicoot 2's zip
  started: the ROM in the card's rom-cache (8 MB, copied in 518 ms), nothing in /tmp, no kills; the menu 37 -> 33 MB,
  the game 16 MB, 6.4 MB free. Closed: rom-cache empty, the menu back. Left: the menu's own ~24 MB at the home screen
  before any scrolling, which the caches aren't (heap 12 MB, a 7 MB anonymous mapping and others, not yet known).
- The menu's 26 MB at the home screen (massif on the PC, the Flip's smaps): 7.2 MB was the CJK font (Fusion Pixel,
  rnds::Font reads the file whole; rnds is imported code, not changed), read at boot in English only for the Language
  list's names. A small-memory handheld now reads it when Settings opens and lets it go when a game starts (the first-
  time setup still reads it first: its first slide is Language). The rest: the two screens 3.4 MB, the shelves and
  Settings' rows ~1.5 MB, the binary and libraries. On the Flip: home 26.5 -> 19.6 MB; Settings open 29 MB; during a
  game the menu 33 -> 23 MB, 9.7 MB free (was 6.4); 简体中文 and 繁體中文 drawn in the Language list after a game.
  Not in the suite: headless always reads the font (its pictures need it); checked on the Flip.
- The smaller fixes, done without the Flip (2026-12-21):
  - Settings > Volume on the Flip in steps of 5 (0-100%, 21), as flipd's volume keys: in tens a level of 55 showed as
    60. flip-theme.sh: a step right from 40 writes 45.
  - The CJK font on a small-memory handheld also read when a game's title has CJK in it (noteCjkTitles after each scan),
    not only when Settings opens. Not in the suite (headless always reads the font).
  - malloc on a small-memory handheld: one arena, a fixed mmap threshold (128 KB) and trim threshold (256 KB): the Flip
    grew ~10 MB scrolling where the PC (bench 4200 7 right, every frame drawn) grows 4.7 and levels off. To measure on
    the Flip.
  - Not done: the MI AO kernel lines (empty / start pcm out at each block). Whether its queue runs dry or the busy
    count isn't what sound.cpp reads needs the Flip; changed blind it could break the menu sounds that work.
  - Checks: flip-theme.sh all passed; run.sh on an LF copy (this checkout has CRLF in fixture.sh) passed but for
    fileops-test's card-gone checks (fileops.cpp, untouched; the WSL disk 96% full, "No space left on device").
- The boot and shutdown animations redrawn as the Mini Flip itself, from the user's photos (2026-12-21; preview approved
  before it went in, research/miyoo-mini-flip/preview): the black shell, the lid wider than tall round a 4:3 screen under
  glass with its two bumpers, the hinge's barrel in three, MENU at the top of the base (pressed where the old light's
  button was), the d-pad and X/Y/A/B in round dishes with white letters, the speaker's dots, SELECT and START with their
  names printed, the red (off) and green (power) lights on the right edge; the halves the same height, so the closed
  console is the lid's back alone, the bunch pressed into it. The motion and timings as before. flip-theme.sh's boot
  checks moved to the new places (the light at 512,332; the screen's word at 158, the dots at 176). On the Flip: the lid
  swinging open and the bunch dropping in, grabbed from the screen.
- One screen everywhere (2026-12-21, the user's photo of a game's page: "Box art, top screen" and "Box art, bottom
  screen"): on a one-screen board a game's page has one Box art row (the cover the menu shows; the bottom screen's
  row gone) and "Find box art" for the name search. Checked over everything the Flip shows with a new headless op,
  `texts`: every Settings tile and row reachable from them (subpages followed) and a game's page; nothing else spoke
  of a second screen, touch or F + keys (those rows are already built for the RG DS only). flip-theme.sh runs it and
  fails on top/bottom/both/second screen, touch or "F +". Built and staged; the Flip stopped answering SSH (ping yes,
  port 22 no) before the install.

## The first Banana-only card (2026-12-21)

A spare 32 GB card (FAT32, empty) given `~/flip-card/card` (639 files, 28 MB, checked against the build; SSH on for
this PC's key, no Wi-Fi network written; an empty `Roms/GBA`). The user booted the Flip on it: Banana started from
the stock firmware alone. Three things they found, for the next day (2026-12-22):
1. The first boot didn't show the first-boot animation that leads into setup.
2. Wi-Fi doesn't work (on Banana's own boot; on the bench it did, with spruce's driver already loaded: look at
   `banana/logs/boot.txt` and flip-init's `insmod` of `.banana/lib/modules/8188fu.ko` first).
3. The power button turns it off with no shutdown animation (held power: flipd powers off without the outro).

## The three first-card bugs, fixed (2026-12-24)

1. **First-boot animation**: the arrival was skipped on one screen. Now `Arrival::setStartOne`/`drawOne` play the
   two-panel story through a window: the camera dives into the drawn Flip's screen, which fades into space as the
   bananas burst, and the view rises with the lead banana. `Settings::renderCard` drew "Welcome to" on the part of
   Settings the Flip hides: drawn on the shown part. Seen on the Flip ("arrival: played", 270 frames, 7.3 ms each).
2. **Power-off animation**: flipd's `power_off` now sends the menu SIGTERM and waits up to 4 s for its outro before
   the poweroff command; Settings' Shut down on the Flip asks flipd (`/run/banana/poweroff-now` + SIGHUP), and
   flip-init stops its loop on flipd-state `powering-off`. Seen on the Flip ("shutdown animation").
3. **Wi-Fi**: the driver loaded but the RTL8188FU never showed on USB: the chip is unpowered until the stock
   `/customer/app/axp_test wifion` (Miyoo's own MainUI runs it, then waits 2 s, then `ifconfig wlan0 up`;
   `wifioff` to cut it). Read from Miyoo's stock card files in their share (`stock-app/MainUI`, `keymon`, searched
   only, never run). The `wifi` script powers the chip in `up` and cuts it in `down`. Confirmed by the user: Wi-Fi
   works on Banana's own boot. gpio86 was tried and is not the switch.
   Note: the Flip's busybox `tr` has no `[:print:]`; use `grep -a -o '[ -~]...'` to read words from binaries.
