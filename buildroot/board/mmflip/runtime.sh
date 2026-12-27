#!/bin/sh
# BananaOS on the Miyoo Mini Flip: the card's .tmp_update/runtime.sh. The stock firmware (/customer/main) runs it once
# the card is mounted, with the screen, the sound's amplifier and the AXP already on, and before it starts its own
# sound server, keymon or menu; and again each time it returns (a .tmp_update with no runtime.sh is taken for an update
# and deleted, so the card always has this file).
#
# The stock root is a read-only squashfs with no /run, and the kernel has no loop devices for an image of our own. So
# this builds a root in RAM (a tmpfs, a few hundred KB of links) and starts Banana in it with chroot: the stock /bin,
# /sbin, /lib and its MI libraries (/config, /customer) as they are; Banana's programs, scripts and pictures from the
# card's .banana folder; /data the card itself; /run a tmpfs. Every path BananaLinux uses (/data/banana,
# /run/banana, /usr/libexec/banana, /etc/banana) then is where it is on the RG DS, and the scripts run unchanged.
#   .banana/usr/bin, usr/lib, usr/libexec, usr/share, etc/banana, lib/modules (the Wi-Fi driver)
# The card is FAT32 (no links): the links are made here, in RAM, each boot.
C=/mnt/SDCARD
B=$C/.banana
R=/var/banana-root
L=$C/banana/logs
mkdir -p $L
# (the boot's words on the card, the boot before in boot.1.txt; a second start in the same boot adds to it)
if ! mountpoint -q $R 2>/dev/null; then mv -f $L/boot.txt $L/boot.1.txt 2>/dev/null; fi
exec >> $L/boot.txt 2>&1
echo "runtime.sh: $(cut -d' ' -f1 /proc/uptime) s after power on"

# merge <dir>: the root's /<dir>, the stock one's entries and the card's together (the card's win), as links
merge() {
    mkdir -p "$R/$1"
    for f in /"$1"/* "$B/$1"/*; do
        [ -e "$f" ] || [ -L "$f" ] || continue
        n=${f##*/}
        case $f in
        "$B"/*) t=/.banana/$1/$n ;;
        *) t=/stock/$1/$n ;;
        esac
        # (a folder on both sides: merged a level down, as /usr/lib's libretro beside the stock libraries)
        if [ -d "/$1/$n" ] && [ ! -L "/$1/$n" ] && [ -d "$B/$1/$n" ] && [ "$f" = "/$1/$n" ]; then
            merge "$1/$n"
        elif [ ! -e "$R/$1/$n" ] || [ "$t" = "/.banana/$1/$n" ]; then
            [ -d "$R/$1/$n" ] && [ ! -L "$R/$1/$n" ] && continue
            ln -sfn "$t" "$R/$1/$n"
        fi
    done
}

build_root() {
    mkdir -p $R && mount -t tmpfs -o mode=0755 tmpfs $R || return 1
    cd $R || return 1
    mkdir -p stock .banana proc sys dev tmp run data config customer appconfigs mnt/SDCARD var root etc
    # (not recursive: the squashfs alone, without what is mounted on it)
    mount --bind / stock
    mount --bind $B .banana
    for d in proc sys dev tmp config customer appconfigs; do mount --bind /$d $d; done
    [ -d /dev/pts ] && mount --bind /dev/pts dev/pts
    [ -d /dev/shm ] && mount --bind /dev/shm dev/shm
    mount --bind $C data
    mount --bind $C mnt/SDCARD
    mount -t tmpfs -o mode=0755,nosuid,nodev tmpfs run
    mount -t tmpfs -o mode=0755 tmpfs var
    mkdir -p var/log var/lib; ln -s /run var/run
    ln -s /stock/bin bin; ln -s /stock/sbin sbin; ln -s /stock/lib lib
    merge usr
    # dropbear is one program under three names (the card can't hold links)
    for n in dropbear dropbearkey scp; do [ -f $B/usr/bin/dropbearmulti ] && ln -sfn /.banana/usr/bin/dropbearmulti usr/bin/$n; done
    # the stock Wi-Fi tools (/customer/app, off the PATH) on it for Banana's wifi script (in usr/bin: usr/sbin is the
    # stock one, read-only, linked whole)
    for n in wpa_supplicant wpa_cli; do [ -x /customer/app/$n ] && ln -sfn /customer/app/$n usr/bin/$n; done
    # /etc: the stock files, copied (a few hundred KB, written by Banana: resolv.conf, passwd), and Banana's own
    cp -a /etc/. etc/
    rm -f etc/resolv.conf; : > etc/resolv.conf
    ln -sfn /.banana/etc/banana etc/banana
    # root logs in over SSH with a key alone (Banana's ssh script: no passwords), its home /root, its keys in /run
    # (nobody: what File sharing's SFTP sessions become, sftp-session's gesftpserver --user nobody)
    printf 'root:x:0:0:root:/root:/bin/sh\nnobody:x:65534:65534:nobody:/nonexistent:/bin/false\n' > etc/passwd
    printf 'root:*:0:0:99999:7:::\nnobody:*:0:0:99999:7:::\n' > etc/shadow; chmod 600 etc/shadow
    printf 'root:x:0:\nnogroup:x:65534:\n' > etc/group
    printf '/bin/sh\n' > etc/shells
    ln -s /run/banana/ssh root/.ssh
    printf 'export PATH=/usr/bin:/usr/sbin:/bin:/sbin LD_LIBRARY_PATH=/config/lib:/customer/lib\n' > etc/profile
    cd /
}

if ! mountpoint -q $R 2>/dev/null; then
    build_root || { echo "runtime.sh: the root couldn't be made"; sleep 5; exit 1; }
    echo "runtime.sh: root made at $(cut -d' ' -f1 /proc/uptime) s"
fi
# (a clean environment: the stock one's paths are the stock's)
exec env -i PATH=/usr/bin:/usr/sbin:/bin:/sbin LD_LIBRARY_PATH=/config/lib:/customer/lib HOME=/root TERM=linux \
    chroot $R /usr/libexec/banana/flip-init
