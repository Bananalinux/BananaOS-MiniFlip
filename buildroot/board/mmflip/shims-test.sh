#!/bin/sh
# The Miyoo Mini Flip's shims over its stock BusyBox 1.20 (rootfs/usr/bin: flock, grep, timeout), run against a stand-in
# that writes down what BusyBox was asked and does it with the PC's own tools; and Banana's scripts where the Flip's
# stock tools have less than the RG DS (share with no SMB server: SFTP alone).
#   sh buildroot/board/mmflip/shims-test.sh
HERE=$(cd "$(dirname "$0")" && pwd)
B=$HERE/rootfs/usr/bin
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
pass=0; fail=0
ok() { pass=$((pass + 1)); }
bad() { fail=$((fail + 1)); echo "FAIL flip shims: $1"; }
# the stand-in: "busybox <applet> args", written to $W/asked; grep and flock done by the PC's, timeout -t N as timeout N
cat > "$W/bb" <<'BB'
#!/bin/sh
echo "$*" >> "$ASKED"
a=$1; shift
case $a in
    timeout)
        t=; s=
        [ "$1" = -t ] && { t=$2; shift 2; }
        [ "$1" = -s ] && { s=$2; shift 2; }
        if [ -n "$s" ]; then exec timeout -s "$s" "$t" "$@"; fi
        exec timeout "$t" "$@" ;;
    *) exec "$a" "$@" ;;
esac
BB
chmod +x "$W/bb"
export BANANA_BUSYBOX="$W/bb" ASKED="$W/asked"
asked() { tail -n 1 "$W/asked"; }
# grep -x with a pattern: anchored, still whole lines only
for t in "wpa_state=COMPLETED|-qx|wpa_state=COMPLETED|0" "wpa_state=COMPLETEDX|-qx|wpa_state=COMPLETED|1" \
         "xwpa_state=COMPLETED|-qx|wpa_state=COMPLETED|1" "gbc|-qxE|gbc?|0" "gb|-qxE|gbc?|0" "gbcx|-qxE|gbc?|1" \
         "0123456789abcdef0123456789abcdef|-qx|[0-9a-f]\{32\}|0" "0123|-qx|[0-9a-f]\{32\}|1" "abc|-x -q|abc|0"; do
    in=${t%%|*}; r=${t#*|}; opts=${r%%|*}; r=${r#*|}; pat=${r%|*}; want=${r##*|}
    # shellcheck disable=SC2086
    echo "$in" | sh "$B/grep" $opts "$pat"; got=$?
    [ "$got" = "$want" ] && ok || bad "echo $in | grep $opts '$pat': $got, not $want (asked: $(asked))"
done
echo abc | sh "$B/grep" -qx abc; asked | grep -q -- '-q ^\\(abc\\)\$' && ok || bad "grep -qx abc asked BusyBox for: $(asked)"
echo abc | sh "$B/grep" -Fxq abc; [ "$(asked)" = "grep -Fxq abc" ] && ok || bad "grep -Fxq passed on changed: $(asked)"
echo abc | sh "$B/grep" -q abc; [ "$(asked)" = "grep -q abc" ] && ok || bad "grep without -x changed: $(asked)"
# timeout: the newer form turned into 1.20's
sh "$B/timeout" 2 true; [ "$(asked)" = "timeout -t 2 true" ] && ok || bad "timeout 2 true asked: $(asked)"
sh "$B/timeout" -s KILL 3 true; [ "$(asked)" = "timeout -t 3 -s KILL true" ] && ok || bad "timeout -s KILL 3 asked: $(asked)"
sh "$B/timeout" -t 4 true; [ "$(asked)" = "timeout -t 4 true" ] && ok || bad "timeout -t 4 changed: $(asked)"
t0=$(date +%s); sh "$B/timeout" 1 sleep 5; rc=$?; t1=$(date +%s)
[ $((t1 - t0)) -le 3 ] && [ $rc != 0 ] && ok || bad "timeout 1 sleep 5: $((t1 - t0)) s, rc $rc"
# flock -o: the lock on a descriptor of its own, the command run without it
sh "$B/flock" -o "$W/lock" sh -c 'echo ran > "$0"' "$W/ran"
[ "$(cat "$W/ran" 2>/dev/null)" = ran ] && [ "$(asked)" = "flock 8" ] && ok || bad "flock -o: ran $(cat "$W/ran" 2>/dev/null), asked $(asked)"
# flock -w: free, taken at once; held by another for good, given up after the seconds (-n tries, BusyBox has no -w)
( exec 9> "$W/wlock"; sh "$B/flock" -w 2 9 ) && [ "$(asked)" = "flock -n 9" ] && ok || bad "flock -w on a free lock: asked $(asked)"
flock "$W/wlock" sleep 5 & H=$!; sleep 0.3
s0=$(date +%s); ( exec 9> "$W/wlock"; sh "$B/flock" -w 1 9 ); r=$?; s1=$(date +%s)
[ $r = 1 ] && [ $((s1 - s0)) -ge 1 ] && [ $((s1 - s0)) -le 3 ] && ok || bad "flock -w on a held lock: exit $r after $((s1 - s0)) s"
kill $H 2>/dev/null; wait $H 2>/dev/null
# share up with no ksmbd.mountd (the Flip): SFTP alone with the share's name and password (it ran on to ksmbd.adduser,
# "not found"); a guest login: nothing, said. Its paths moved under $W, ra-secrets and ssh stand-ins writing down what
# they were asked
mkdir -p "$W/nobin" "$W/lx" "$W/data"
printf '#!/bin/sh\necho "$0 $*" >> "%s/adduser-ran"\n' "$W" > "$W/nobin/ksmbd.adduser"
printf '#!/bin/sh\nexit 0\n' > "$W/lx/ra-secrets"
printf '#!/bin/sh\n{ echo "ssh $*"; [ "$1" = sftp-on ] && cat; } >> "%s/ssh-asked"\nexit 0\n' "$W" > "$W/lx/ssh"
chmod +x "$W/nobin/ksmbd.adduser" "$W/lx/ra-secrets" "$W/lx/ssh"
tr -d '\r' < "$HERE/../../../system/rootfs/usr/libexec/banana/share" |
    sed "s|/usr/libexec/banana/|$W/lx/|g; s|/data/banana/|$W/data/|g" > "$W/share"
printf 'smb_user = player1\nsmb_password = s3cret\n' > "$W/data/accounts.conf"
printf 'share = on\nshare_login = password\n' > "$W/data/settings.conf"
out=$(SHARE_LOCKED=1 PATH="$W/nobin:/usr/bin:/bin" sh "$W/share" up 2>&1 < /dev/null); rc=$?
[ $rc = 0 ] && [ "$(cat "$W/ssh-asked" 2>/dev/null)" = "$(printf 'ssh sftp-on\nplayer1\ns3cret')" ] && [ ! -f "$W/adduser-ran" ] && ok ||
    bad "share up with no ksmbd.mountd: rc $rc, said: $out, ssh asked: $(cat "$W/ssh-asked" 2>/dev/null), adduser: $(cat "$W/adduser-ran" 2>/dev/null)"
rm -f "$W/ssh-asked"; printf 'share = on\nshare_login = guest\n' > "$W/data/settings.conf"
out=$(SHARE_LOCKED=1 PATH="$W/nobin:/usr/bin:/bin" sh "$W/share" up 2>&1 < /dev/null); rc=$?
[ $rc = 1 ] && echo "$out" | grep -q "SFTP needs a name and a password" && [ "$(cat "$W/ssh-asked" 2>/dev/null)" = "ssh sftp-off" ] && ok ||
    bad "share up as guest with no ksmbd.mountd: rc $rc, said: $out, ssh asked: $(cat "$W/ssh-asked" 2>/dev/null)"
echo "flip shims: $pass passed, $fail failed"
[ $fail = 0 ]
