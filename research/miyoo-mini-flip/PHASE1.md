# Phase 1: toolchain and first binary

2026-12-17. Banana's own code only.

## Toolchain

| | |
|---|---|
| Built with | crosstool-NG 1.29.0 in WSL (Ubuntu 24.04), 49 minutes on 12 threads: [toolchain/build-toolchain.sh](toolchain/build-toolchain.sh) + [flip.defconfig](toolchain/flip.defconfig) |
| Installed at | `~/flip-tc/x-tools/arm-banana-linux-gnueabihf` (in WSL) |
| Target | `arm-banana-linux-gnueabihf`: Cortex-A7, NEON-VFPv4, hard float |
| Versions | gcc 14.4.0, binutils 2.47, glibc **2.28** (the device's), Linux 4.9.335 headers |
| Catch | glibc's minimum kernel is pinned to **4.9.0**. Left alone it would be 4.9.335, and every binary would stop on the device's 4.9.84 with "FATAL: kernel too old" |
| Link | `-static-libstdc++ -static-libgcc`: binaries need only the device's libc, libm, libpthread. The test binary's newest glibc symbol is 2.25 |
| Build tip | `wsl -- bash -c '...'` expands `$VARS` in an outer shell first: run a script file. For root in WSL without the sudo password: `wsl -d Ubuntu-24.04 -u root -- ...` |

## First binary: [hello/hello.cpp](hello/hello.cpp)

Run on the device with the installed UI paused.

| Check | Result |
|---|---|
| Starts | yes: kernel 4.9.84 armv7l, glibc 2.28 |
| Hard float, C++ runtime | correct results. `std::thread` uses both cores |
| Framebuffer as found | 752x560, virtual 752x560: **one buffer**, even though the 6 MB of fb memory holds three |
| Three buffers | `FBIOPUT_VSCREENINFO` with `yres_virtual = 1680` is accepted |
| `FBIOPAN_DISPLAY` alone | **waits for vsync itself**: 59.65 fps, every interval 16.72–16.86 ms, 0 late in 239 |
| Pan + `FBIO_WAITFORVSYNC` | 29.83 fps: two vsyncs a frame. **Never wait twice** |
| Full-screen redraw (NEON fill, 752x560 ARGB) | 0.69 ms a frame |

What it means for BananaFront and banana-ui on the Flip:

- **Presenting:** draw into a back buffer, then `FBIOPAN_DISPLAY`. That one call is the vsync wait, and it is blocking,
  so put it on its own thread or at the end of the frame. Three buffers let the core render the next frame while
  one waits for the scan-out.
- **Pacing** is exact (59.65 Hz against the GBA's 59.73 Hz): BananaFront's dynamic rate control only has to absorb
  0.13 %.
- **Drawing cost** is small: even a full CPU redraw is 4 % of a frame at 1.2 GHz. See the scale test below.

## The GBA 3× scale: NEON against the 2D engine

The scale takes 240x160 RGB565, as a GBA core hands it over, and outputs 720x480 ARGB8888 at (16, 0) of the 752x560
framebuffer. [hello/scale.cpp](hello/scale.cpp) and [hello/gfx.cpp](hello/gfx.cpp) both use
[hello/scalers.h](hello/scalers.h).

| Method | 1.2 GHz | 400 MHz | CPU | Look |
|---|---|---|---|---|
| Plain C, into the fb | 1.27 ms | 3.18 ms (max 4.85) | all of it | sharp |
| **NEON, into the fb** | **0.74 ms** | **2.19 ms** (max 2.70) | all of it | sharp. Identical to plain C, pixel for pixel |
| NEON, into malloc'd RAM | 2.06 ms | 2.48 ms | | slower than the fb (write-allocate reads) |
| **GE (`MI_GFX_BitBlit`)**, MMA → MMA | **2.28 ms** | **2.34 ms** | **0.04–0.08 ms** to submit | **always bilinear**: a GBA pixel edge becomes a 3-step ramp. No nearest option in the API |

The GE worked on the first call: `MI_SYS_Init`, `MI_GFX_Open`, `MI_SYS_MMA_Alloc` ×2, `MI_SYS_Mmap` (cached),
`MI_GFX_BitBlit` RGB565 → ARGB8888 with 3× scale, `MI_GFX_WaitAllDone`, all returning 0. It wrote nothing outside
the target rectangle. MMA addresses come back as memory-controller addresses (0x7834000...).

The declarations are in [hello/mi_gfx_min.h](hello/mi_gfx_min.h). They're written from SigmaStar's own API references
(MI GFX API v2.05, MI SYS API v2.16) and load the stock `/config/lib` libraries with `dlopen`, so nothing links at
build time.

What it means:

- **Pixel perfect (the default) = NEON**, on the second core: gpSP uses one core, so the scale costs the game
  nothing. At 400 MHz, 2.2 ms of a 16.7 ms frame.
- **Full width / Soft = the GE**: free for the CPU, and asynchronous (submit, then wait before the flip).
- Still to test: a GE blit **straight into the framebuffer**. That needs the fb's memory-controller address. The CPU
  physical `smem_start` may differ by the DRAM base, so it has to be checked first: a wrong address would make the
  engine write over system memory.

## Sound: ALSA is unusable, MI AO directly works

Tests: [hello/alsatest.cpp](hello/alsatest.cpp) (raw kernel ALSA ioctls, no alsa-lib) and
[hello/aotest.cpp](hello/aotest.cpp) (SigmaStar MI AO through the stock `/config/lib/libmi_ao.so`, declarations in
[hello/mi_ao_min.h](hello/mi_ao_min.h)). Both ran with the stock `audioserver` stopped, and restarted it afterwards.
No microphone, so these are software-side numbers. The DAC's own small buffer and the speaker are not included.

**ALSA (`mi_alsa`, hw:0,0):**
- Accepts 8–48 kHz, periods of 16–16384 frames, buffers up to 16384.
- But it **plays at the wrong speed**. 4 s of 32 kHz audio takes 7.1–7.2 s to get through, and every period lasts
  1.5× its nominal time at every size, at 400 MHz and at 1.2 GHz. The AO layer below it received ~22,000 frames/s.
- With 2 periods it underruns constantly.
- **Not usable for Banana.**

**MI AO directly:**
- Sequence: `MI_SYS_Init`, `MI_AO_SetPubAttr`, `MI_AO_Enable`, `MI_AO_EnableChn`, `MI_AO_SetVolume`,
  `MI_AO_SendFrame` ..., `MI_AO_DisableChn`, `MI_AO_Disable`.
- `libmi_ao.so` uses `CamOs*` from `libcam_os_wrapper.so` without declaring it: dlopen that first, `RTLD_GLOBAL`.
- **The device's library is newer than SigmaStar's 2020 reference.** `MI_AUDIO_Frame_t` has `apVirAddr[16]`, not
  `[2]`. Found from the disassembly of `MI_AO_SendFrame`, which reads `u32Len` at offset 84. With the 2020 layout it
  reads random memory as the length. Every MI struct now gets zero padding after it.
- **Stereo needs `u32ChnCnt = 2`.** With 1, stereo data plays at half speed, an octave low. Then: 3.00 s of audio in
  3.004 s (31,958 Hz). Mono with `u32ChnCnt = 1` is also correct.
- `MI_AO_QueryChnStat` reports the queue in bytes: **64 KB = 512 ms of stereo at 32 kHz**. `SendFrame` only blocks
  when that is full, so a frontend that just sends has half a second of delay. Banana must keep the queue short
  itself.

Emulator-like loop at 400 MHz: 11 ms of CPU per 1/59.73 s frame (gpSP's worst scene), then wait until the queue is
at most the target, then send that frame's 536 samples. 360 frames each:

| Queue target | Queue just before / after a send | Ran dry |
|---|---|---|
| 32 ms (256 pts/frame) | 20 / 37 ms | **0** |
| 24 ms | 14 / 30 ms | 1 |
| 16 ms | 9 / 26 ms | 3–4 |
| 12 ms | 8 / 24 ms | 4 |
| 8 ms | 4 / 21 ms | 21–30, and the loop falls behind |

With a 14 ms load it's the same (target 24: 1 dry-out). 128 and 256 points per frame behave alike.

What it means for BananaFront on the Flip:

- **Sound goes through MI AO**: stereo, `u32ChnCnt = 2`, 32 kHz, so the GBA's 32,768 Hz needs only a 2.3 %
  resample. Banana stops `audioserver` at boot (it holds `/dev/mi_ao`).
- **Fed once per video frame**, the queue needs ~32 ms to never run dry: **about 20–37 ms of software delay**,
  two frames.
- **Lower is likely with a small audio thread.** It would keep the AO queue topped up in 128-point chunks from a ring
  buffer, every few ms, independent of the video frame. That removes the once-a-frame sawtooth (most of the 16 ms
  swing). To test when BananaFront's Flip back end exists.
- Pacing stays on video (59.65 Hz panel), with the existing dynamic rate control nudging the resample ratio to hold
  the queue level.

## Battery chip, unplugged

`axp_test` off the charger: `{"battery":98, "voltage":4062, "charging":0}`. On the charger it read `charging: 3`.
So 0 = on battery, 3 = charging. Whether other values mean "full" is still to see.

## Battery drain baseline: the installed system, one GBA game

Banana's own reader, [hello/axpread.cpp](hello/axpread.cpp), reads the AXP223 directly. It is read-only, with
register meanings from the mainline kernel's axp20x drivers. It logged every 30 s, each line the average of 20
readings. A second loop logged `axp_test`'s percentage every 60 s. Conditions: unplugged, lid open, backlight PWM
duty 10/800, Wi-Fi left on (SSH dropped while the game ran, so the installed system may turn the radio down in game).
The game ran in the installed system's RetroArch (`ra32.mini`), which set the CPU to **1200 MHz**.

| Phase | Time | Current | Voltage | Power | Charge (ADC) | `axp_test` % |
|---|---|---|---|---|---|---|
| Menu, 400 MHz | 21 min | 361 mA | 3.90 V | **1.41 W** | 124 mAh | 80 → 72 |
| **In game, 1200 MHz** | 62 min | 382 mA | 3.79 V | **1.45 W** | 397 mAh | 71 → 40 |

- **The in-game baseline to beat is 1.45 W.** Running the game at 1200 MHz cost only about 20 mA more than the idle
  menu at 400 MHz. Most of the power is a floor under the CPU: panel, backlight, SoC, RAM and maybe Wi-Fi. Banana's
  savings will come as much from that floor (radio off, a lower clock, no background services) as from the clock.
- **The percentage does not agree with the current.** The ADC says 397 mAh went out in game. `axp_test` says 31 %,
  which on a 2500 mAh pack is about 775 mAh. That is twice as much.
  - The register dump explains where the percentage comes from. `axp_test` reads REG B9 (`a4` = valid, 36 %, matching
    its 36). REG C0–DF hold a 32-point voltage-to-% table.
  - REG E0/E1 read `00 00`. On the AXP22x family these registers seem to hold the battery's capacity for the coulomb
    counter. If so, the stock setup never programs it, and the % is a voltage estimate, not counted charge.
  - So the cross-check is not settled. Either the current scale (1 mA/LSB) is low, or the cell holds less than 2500
    mAh, or the voltage table is pessimistic.
  - 1.45 W fits a device of this class better than 2.9 W, so the current reading is the more likely one.
- **What settles it:** a full run-down, in game from 100 % to shutdown. 1.45 W on a 9.25 Wh cell means about 6 h.
  If the device dies near 3 h, the ADC reads half. A USB-C power meter on the charger would also settle it in
  minutes.

## Next

1. Input: read `event0` from the test binary (the map is in [BUTTONS.md](BUTTONS.md)).
2. Settle the battery current scale: a full run-down, or a USB-C power meter.
3. A GE blit straight into the framebuffer (needs the fb's memory-controller address first).
4. The audio-thread feeder, once BananaFront has a Flip back end.
