#!/bin/sh
# The Miyoo Mini Flip's card: the files that go at the top of a FAT32 card, from programs built for the Flip and this
# repository's scripts and pictures, and a zip of them. The card it makes runs Banana from the stock firmware
# (.tmp_update/runtime.sh) with the system in .banana; the user's files (banana/, saves/, Roms/) are the card's own and
# never in the zip, so unpacking it over a card in use updates the system alone.
#   make-card.sh <out dir>
# The programs, built beforehand (research/miyoo-mini-flip/PHASE3.md has how), named by the environment:
#   BANANA_UI      banana-ui, the Flip build (make FBDEV=1 ALSA=0)
#   BANANAFRONT    bananafront, the Flip build (make flip)
#   FLIPD          flipd, built for ARMv7
#   DROPBEAR       dropbearmulti (dropbear, dropbearkey, scp)
#   CORES          a folder with gpsp_libretro.so (and bananagba_libretro.so, when built)
#   SYSROOT        the toolchain's sysroot: glibc's libutil.so.1, which dropbear needs and the stock firmware's glibc
#                  (the same 2.28) leaves out
#   WIFI_KO        the Wi-Fi chip's driver, 8188fu.ko, for the stock kernel (optional: no Wi-Fi without it)
#   SFTPSERVER     gesftpserver (sftpserver 2, as Buildroot builds it for the RG DS: --enable-daemon, Banana's patch)
#   UNSHARE        unshare.c (here) built: the SFTP sessions' mount namespace (both optional: no file sharing without)
#   SCRAPE         banana-scrape, built for the Flip (make -C ui banana-scrape with its compilers)
#   LIBCURL        libcurl.so.4 for the Flip, with TLS (Mbed TLS) and its CA bundle at
#                  /usr/share/banana/ca-certificates.crt (configure --with-ca-bundle): the stock firmware has no curl
#   CACERT         the CA certificates as one PEM file (Mozilla's, as a distribution's ca-certificates.crt)
#                  (the three required together unless BANANA_ALLOW_NO_SCRAPE=1: a card without them has no
#                  box art at all, and the tester finds out on the device, not here -- "it doesn't work", 2026-12-30)
# For a card to develop on (optional; written into <out>/banana, the card's own folder, not into the zip):
#   DEV_KEY        a public key that may log in as root over SSH (SSH switched on)
#   DEV_WIFI       a wpa_supplicant network block for banana/wifi.conf
# Text files are written with LF line ends (a Windows checkout has CRLF: busybox's sh reads a CR as part of a word).
set -e
OUT=${1:?usage: make-card.sh <out dir>}
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../../.." && pwd)
for v in BANANA_UI BANANAFRONT FLIPD DROPBEAR CORES SYSROOT; do
    eval "p=\${$v:-}"
    [ -n "$p" ] && [ -e "$p" ] || { echo "make-card.sh: $v (the built program) isn't there: '$p'" >&2; exit 1; }
done
# box art is a feature the menu offers unconditionally; a card missing the helper must not be made by
# accident (the v0.8.0-test release shipped without it). BANANA_ALLOW_NO_SCRAPE=1 is the deliberate exception.
if [ -z "${BANANA_ALLOW_NO_SCRAPE:-}" ]; then
    for v in SCRAPE LIBCURL CACERT; do
        eval "p=\${$v:-}"
        if [ -z "$p" ] || [ ! -e "$p" ]; then echo "make-card.sh: $v (box art) isn't there: '$p' -- refusing to make a card without box art (or set BANANA_ALLOW_NO_SCRAPE=1)" >&2; exit 1; fi
    done
fi
rm -rf "$OUT"; mkdir -p "$OUT"
S=$OUT/.banana

# text <src> <dst>: a copy with LF line ends; a binary file as it is
text() {
    mkdir -p "$(dirname "$2")"
    if grep -Iq . "$1" 2>/dev/null; then tr -d '\r' < "$1" > "$2"; else cp "$1" "$2"; fi
}
# tree <src dir> <dst dir> [excluded names...]: every file, text ones with LF
tree() {
    src=$1; dst=$2; shift 2
    (cd "$src" && find . -type f) | while read -r f; do
        for x in "$@"; do case $f in "./$x"|"./$x"/*) continue 2 ;; esac; done
        text "$src/$f" "$dst/$f"
    done
}

# box art (Find box art): the helper, the libcurl it opens and the certificates its HTTPS checks against
if [ -n "$SCRAPE" ] && [ -n "$LIBCURL" ] && [ -n "$CACERT" ]; then
    mkdir -p "$S/usr/bin" "$S/usr/lib" "$S/usr/share/banana"
    cp "$SCRAPE" "$S/usr/bin/banana-scrape"; cp "$LIBCURL" "$S/usr/lib/libcurl.so.4"
    cp "$CACERT" "$S/usr/share/banana/ca-certificates.crt"
else
    echo "make-card.sh: BANANA_ALLOW_NO_SCRAPE set: a card without box art" >&2
fi
# the hook the stock firmware runs
text "$HERE/runtime.sh" "$OUT/.tmp_update/runtime.sh"
# the programs
mkdir -p "$S/usr/bin" "$S/usr/lib/libretro" "$S/lib/modules"
cp "$BANANA_UI" "$S/usr/bin/banana-ui"
cp "$BANANAFRONT" "$S/usr/bin/bananafront"
cp "$FLIPD" "$S/usr/bin/flipd"
cp "$DROPBEAR" "$S/usr/bin/dropbearmulti"
text "$REPO/system/rootfs/usr/bin/banana-ui-session" "$S/usr/bin/banana-ui-session"
for c in "$CORES"/*_libretro.so; do cp "$c" "$S/usr/lib/libretro/"; done
cp -L "$SYSROOT/lib/libutil.so.1" "$S/usr/lib/libutil.so.1"
if [ -n "$WIFI_KO" ]; then cp "$WIFI_KO" "$S/lib/modules/8188fu.ko"; else echo "make-card.sh: no WIFI_KO: a card without Wi-Fi" >&2; fi
# file sharing: SFTP alone (no SMB server on the stock kernel); sftp-session runs it as /usr/libexec/gesftpserver
if [ -n "$SFTPSERVER" ] && [ -n "$UNSHARE" ]; then
    mkdir -p "$S/usr/libexec"; cp "$SFTPSERVER" "$S/usr/libexec/gesftpserver"; cp "$UNSHARE" "$S/usr/bin/unshare"
else
    echo "make-card.sh: no SFTPSERVER or UNSHARE: a card without file sharing" >&2
fi
# the scripts, the start, the settings' defaults (the Flip's systems list and board over the RG DS's)
tree "$REPO/system/rootfs/usr/libexec/banana" "$S/usr/libexec/banana"
text "$HERE/flip-init" "$S/usr/libexec/banana/flip-init"
tree "$REPO/system/rootfs/etc/banana" "$S/etc/banana"
tree "$HERE/rootfs" "$S"
# the pictures, fonts and words: the menu's (ui/assets, as ui/Makefile installs them) and the system's (no DS
# companions: no DS on the Flip)
for a in rnds splash banana lang; do tree "$REPO/ui/assets/$a" "$S/usr/share/banana/$a"; done
tree "$REPO/system/rootfs/usr/share/banana" "$S/usr/share/banana" companions
# (the card is FAT32: modes aren't kept, everything can run; this is for the zip read on Linux)
chmod -R a+rX "$OUT"; chmod a+x "$S/usr/bin/"* "$S/usr/libexec/banana/"* "$OUT/.tmp_update/runtime.sh"
[ -f "$S/usr/libexec/gesftpserver" ] && chmod a+x "$S/usr/libexec/gesftpserver"
# the zip: the system alone
VER=$(tr -d '\r\n' < "$REPO/VERSION" 2>/dev/null || echo dev)
(cd "$OUT" && rm -f "../banana-mmflip-$VER.zip" && zip -qr "../banana-mmflip-$VER.zip" .tmp_update .banana)
echo "make-card.sh: $OUT ($(du -sh "$OUT" | cut -f1)), $(dirname "$OUT")/banana-mmflip-$VER.zip"

# a card to develop on: SSH with this key, this network
if [ -n "$DEV_KEY" ]; then
    mkdir -p "$OUT/banana/ssh"
    tr -d '\r' < "$DEV_KEY" > "$OUT/banana/ssh/authorized_keys"
    printf 'ssh = on\n' >> "$OUT/banana/settings.conf"
fi
[ -n "$DEV_WIFI" ] && { mkdir -p "$OUT/banana"; tr -d '\r' < "$DEV_WIFI" > "$OUT/banana/wifi.conf"; }
exit 0
