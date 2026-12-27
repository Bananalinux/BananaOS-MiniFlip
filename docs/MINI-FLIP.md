# BananaOS on the Miyoo Mini Flip

BananaOS for the Miyoo Mini Flip plays Game Boy Advance games with the BananaOS menu. It runs from the microSD card on
top of the Flip's stock firmware: the firmware isn't changed, and taking the card out gives the stock system back.

This repository is BananaOS (BananaLinux, the RG DS version) at 0.8.0 with the Flip's work on top, kept apart the way
BananaOS-Thor is for the AYN Thor. The RG DS parts of the README above don't apply to the Flip.

**Status: test builds for the team.** GBA only; the Nintendo DS is not coming to the Flip.

## Install

You need a Miyoo Mini Flip on its stock firmware, a microSD card of its own formatted FAT32, and GBA games of your own.
Installing on a card with another system on it replaces that system's start-up.

1. Unzip `banana-mmflip-<version>.zip` to the top of the card: two folders, `.tmp_update` and `.banana` (some computers
   hide names that start with a dot).
2. Make `Roms/GBA` on the card and put your `.gba` files there (zipped games work too).
3. Put the card in the Flip and switch it on. The first boot plays the welcome animation and opens the setup.

To update, unzip a newer build over the card: games, saves and settings aren't in the zip. To remove BananaOS, delete
`.tmp_update` and `.banana`.

## Buttons

- Menu: d-pad and A to choose, B to go back, X on a game for its options.
- Volume keys: the volume, with a pop-up.
- Power: a short press sleeps; holding it shuts down (the game is saved first). Closing the lid sleeps.

## Where things are

| Part | Path |
|---|---|
| Card start-up (RAM root beside the stock system) | `buildroot/board/mmflip/` (`runtime.sh`, `flip-init`) |
| Card zip | `buildroot/board/mmflip/make-card.sh` |
| Power, lid, sleep, backlight, battery | `system/flipd/` |
| GBA launcher | `system/rootfs/usr/libexec/banana/run-bananafront-flip` |
| Menu on the framebuffer, one screen | `ui/src/fbdev.cpp`, `ui/src/board.h`, `themes/flip.json` |
| Port notes: hardware, toolchain, each phase | `research/miyoo-mini-flip/` |

## Build

The programs are cross-built for ARMv7 against glibc 2.28 (the stock firmware's), with the toolchain described in
`research/miyoo-mini-flip/PHASE1.md`. `make-card.sh` names each program it needs in its header: the menu
(`make FBDEV=1 ALSA=0` in `ui/`), BananaFront's Flip build (`make flip` in the BananaFront repository), flipd, dropbear
and the GBA cores.

The Wi-Fi driver (`8188fu.ko`) is Miyoo's and isn't in this repository: take it from the stock Mini Flip card Miyoo
publishes and pass it as `WIFI_KO`. Without it the card has no Wi-Fi.

## Tests

```sh
sh system/flipd/tests/flipd-test.sh         # flipd against made-up devices
sh system/tests/wifi-lock-test.sh            # Wi-Fi, with a stand-in for axp_test
sh buildroot/board/mmflip/shims-test.sh      # the busybox 1.20 shims
sh ui/tests/flip-theme.sh                    # the menu's Flip screens, rendered headless
```

## Ground rule

Nothing here comes from other custom firmware for the Miyoo devices: no code, scripts, configs or binaries. Sources are
Miyoo's own stock files (used, not copied in), SigmaStar's documents, mainline Linux and BananaOS's own code.
