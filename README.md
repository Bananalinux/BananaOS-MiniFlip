<p align="center">
  <img src="docs/img/readme-flip/banner.png" width="100%" alt="BananaOS on the Miyoo Mini Flip: the home screen with Game Boy Advance selected">
</p>

# BananaOS for the Miyoo Mini Flip

An early proof of concept: the BananaOS menu on the Miyoo Mini Flip, playing Game Boy Advance games from the microSD card.

<p align="center">
  <a href="#get-it">Install</a> ·
  <a href="#tour">Tour</a> ·
  <a href="#status">Status</a> ·
  <a href="https://github.com/Bananalinux/BananaLinux">BananaOS for the RG DS</a> ·
  <a href="https://discord.gg/3wf73cK2Qq">Discord</a>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/status-proof%20of%20concept-F0B429?style=for-the-badge&labelColor=17161C" alt="Status: proof of concept">
  <img src="https://img.shields.io/badge/handheld-Miyoo%20Mini%20Flip-F1EDE2?style=for-the-badge&labelColor=17161C" alt="For the Miyoo Mini Flip">
  <img src="https://img.shields.io/badge/plays-Game%20Boy%20Advance-F1EDE2?style=for-the-badge&labelColor=17161C" alt="Plays Game Boy Advance">
  <a href="https://discord.gg/3wf73cK2Qq"><img src="https://img.shields.io/badge/discord-join-F0B429?style=for-the-badge&logo=discord&logoColor=F1EDE2&labelColor=17161C" alt="Discord"></a>
</p>

> [!WARNING]
> **Early stage.** This is a proof of concept, and for now it only plays Game Boy Advance games. Expect rough edges and things that change. It runs from the microSD card and leaves the Flip's own firmware alone, so taking the card out always gives you the stock system back.

<a id="what-it-is"></a>
<img src="docs/img/readme-flip/h-what.png" width="100%" alt="">

## What it is

BananaOS started on the Anbernic RG DS ([BananaLinux](https://github.com/Bananalinux/BananaLinux)). This is its first step onto the Miyoo Mini Flip: the same menu and the same look, fitted to the Flip's one 752 x 560 screen and its clamshell.

When the Flip starts, its stock system finds BananaOS on the card and hands over. Nothing is written to the Flip's internal storage. Your games, saves and settings stay on the card.

- **Game Boy Advance**, with gpSP or BananaGBA (mGBA), a screen border and colour correction.
- **The BananaOS menu:** a shelf with box art, play time and favourites, search, and a page of options for each game.
- **The lid, the power button and sleep**, the backlight, the battery level and the volume keys.
- **Wi-Fi** and file sharing over SFTP, set up in Settings.
- **A welcome on the first boot:** a pixel-art animation, then a short setup (language, Wi-Fi, time zone).

<a id="get-it"></a>
<img src="docs/img/readme-flip/h-install.png" width="100%" alt="">

## Get it

Download `banana-mmflip-<version>.zip` from [Releases](https://github.com/Bananalinux/BananaOS-MiniFlip/releases). It is a test build: expect rough edges.

You need:

- a Miyoo Mini Flip;
- an empty microSD card, formatted FAT32 (use a card of its own, not one with another system on it);
- some Game Boy Advance games of your own (`.gba`, zipped is fine).

To install:

1. Put the microSD card in your computer.
2. Unzip `banana-mmflip-<version>.zip` onto the card. Two folders appear: `.tmp_update` and `.banana`. Their names start with a dot, so your computer may hide them; that's fine.
3. On the card, make a folder called `Roms`, and inside it a folder called `GBA`. Copy your games into `Roms/GBA`.
4. Take the card out, put it in the Flip and switch it on.

The first start plays the welcome animation and asks a few questions (language, Wi-Fi, time zone). Then you're in the menu.

**Update:** unzip a newer build onto the card the same way. Your games, saves and settings stay.
**Go back to the stock system:** take the card out, or delete `.tmp_update` and `.banana` from it.

### Buttons

| | |
|---|---|
| D-pad, A, B | Choose, open, go back |
| X on a game | Its options: box art, name, achievements, delete |
| SELECT | Search |
| START | Settings |
| Volume keys | The volume, with a pop-up |
| Power, a short press | Sleep (closing the lid does the same) |
| Power, held | Shut down; a running game is saved and starts again where you left it |

<a id="tour"></a>
<img src="docs/img/readme-flip/h-tour.png" width="100%" alt="">

## A tour

<table>
  <tr>
    <td align="center" width="33%"><img src="docs/img/readme-flip/shot-su-language-s.png" alt="The first-boot setup's language step"><br><sub>First boot: the setup, one step a screen</sub></td>
    <td align="center" width="33%"><img src="docs/img/readme-flip/shot-home-home.png" alt="Home: Favourites, Game Boy Advance and Recently played as tiles"><br><sub>Home: Favourites, Game Boy Advance, Recently played</sub></td>
    <td align="center" width="33%"><img src="docs/img/readme-flip/shot-home-shelf.png" alt="The GBA shelf: game carts in a row, the selected game's play time below"><br><sub>The shelf: box art, play time, favourites</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="docs/img/readme-flip/shot-home-gamepage.png" alt="A game's options: achievements, name, sort title, box art"><br><sub>X on a game: its options</sub></td>
    <td align="center"><img src="docs/img/readme-flip/shot-home-search.png" alt="Search: an on-screen keyboard"><br><sub>Search: SELECT, then type a name</sub></td>
    <td align="center"><img src="docs/img/readme-flip/shot-set-groups.png" alt="Settings: six groups as tiles"><br><sub>Settings: six groups as tiles</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="docs/img/readme-flip/shot-gba-gbapage.png" alt="Game Boy Advance settings: screen border, colour correction, button swaps"><br><sub>Game Boy Advance: border, colours, buttons</sub></td>
    <td align="center"><img src="docs/img/readme-flip/shot-set-look.png" alt="Look and sound: volume, brightness, menu sounds, theme options, clock"><br><sub>Look &amp; sound</sub></td>
    <td align="center"><img src="docs/img/readme-flip/shot-vol-volume.png" alt="The volume pop-up over the home screen"><br><sub>The volume keys' pop-up</sub></td>
  </tr>
</table>

<p align="center">
  <img src="docs/img/readme-flip/boot.gif" width="376" alt="The boot and shutdown animation: the Flip opens, the pixel bunch lands on its screen, then it closes again"><br>
  <sub>Opening and closing: the animation the Flip plays at start-up and shut-down</sub>
</p>

<sub>The screens are the menu's own renders at the Flip's 752 x 560, with a made-up test library.</sub>

<a id="gba"></a>
<img src="docs/img/readme-flip/h-gba.png" width="100%" alt="">

## Game Boy Advance

Two emulators come with it:

- **gpSP**, the default: the fastest on the Flip.
- **BananaGBA**, built on mGBA: closer to the real console, for games that need it.

Settings › Games › Game Boy Advance picks the emulator and sets the rest for every GBA game:

- **Screen border:** a border around the game, which sits in a 720 x 480 window at the top of the screen.
- **Colour correction:** the GBA's darker, warmer screen colours, or the emulator's own.
- **Swap A and B, swap X and Y.**

Saves go in `saves/gba` on the card. When the Flip shuts down with a game running (power held, or after sleeping a while), it saves a state of the game first, and the next start goes straight back into it where you left it. Your own save states are separate and stay as they are.

<a id="hardware"></a>
<img src="docs/img/readme-flip/h-hardware.png" width="100%" alt="">

## Built for the Flip

- **The lid:** closing it sleeps, opening it wakes, in a game or in the menu.
- **Sleep:** the game is paused, the screen and Wi-Fi go off and the processor slows down. The Flip can't sleep as deeply as a phone, so after 30 minutes asleep on the battery it saves the game and shuts down; Settings › Sleep & power changes the time or turns it off.
- **Power button:** a short press sleeps, and pressing it again wakes. Asleep with the lid open, any button wakes it too. Held, the Flip saves the game, plays its closing animation and shuts down.
- **Battery:** the level comes from the Flip's power chip, and the menu shows when it's charging or low.
- **Charging while off:** plugging in the charger shows the charging screen for 15 seconds, then the Flip turns off again and keeps charging. Hold power on that screen to start it instead.

<a id="status"></a>
<img src="docs/img/readme-flip/h-status.png" width="100%" alt="">

## Status

An early proof of concept, version 0.8.0, tested on one Mini Flip so far. It only plays Game Boy Advance games for now.

**Found a problem?** Write down what you did and what happened, shut the Flip down, and send the `banana/logs` folder from the card on the [Discord](https://discord.gg/3wf73cK2Qq). A photo of the screen helps too.

<a id="credits"></a>
<img src="docs/img/readme-flip/h-credits.png" width="100%" alt="">

## Built on community work

- **The Mini Flip port:** marlupatrocinio.
- **BananaOS:** JorreFog (maintainer) · jesussaves-ai · marlupatrocinio, with the translators, QA and UI/UX people named in [BananaOS's README](https://github.com/Bananalinux/BananaLinux#credits) and in Settings › System › Credits.
- The menu is ROCKNIXDS Pixel, from [ROCKNIXDS](https://github.com/Bananalinux/ROCKNIXDS), where BananaOS started. Chinese characters are drawn with [Fusion Pixel Font](https://github.com/TakWolf/fusion-pixel-font) by TakWolf.
- GBA emulation: [gpSP](https://github.com/libretro/gpsp) and [mGBA](https://mgba.io) (BananaGBA).
- Miyoo's stock firmware starts BananaOS and powers the Wi-Fi chip; its driver comes from Miyoo's own Mini Flip card.

Nothing here comes from other custom firmware for Miyoo's handhelds: no code, scripts, configs or binaries. The sources are Miyoo's stock files (used on the device, not copied in), SigmaStar's documents, mainline Linux and BananaOS's own code.

### Development and AI

Much of the code, tests and documentation was developed with Claude as a coding assistant. The port is directed, reviewed and tested on a real Mini Flip. Bug reports and contributions are welcome.

### Licenses

BananaOS is MIT licensed ([LICENSE](LICENSE)); bundled components keep their own licenses, listed in [THIRD_PARTY.md](THIRD_PARTY.md). BananaOS contains no games, ROMs or BIOS files.

<p align="center"><a href="https://discord.gg/3wf73cK2Qq"><b>Questions, reports, setups: join the Discord</b></a></p>
