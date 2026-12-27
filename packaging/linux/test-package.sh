#!/bin/bash
# Installs, starts and removes the .deb, .rpm or Arch package on the Linux this runs on
# (as root, in a throw-away container):
#   packaging/linux/test-package.sh <folder with the packages>
set -euo pipefail
. /etc/os-release; echo "== $PRETTY_NAME"
log=/tmp/packages.log
screen=$((100 + RANDOM % 800))
fail() { tail -30 "$log"; echo "::error::$PRETTY_NAME: $1"; exit 1; }
# up to three times, since a mirror can be busy or slow
quiet() {
  local pause
  for pause in 10 60 0; do
    "$@" >"$log" 2>&1 && return
    sleep $pause
  done
  fail "$*"
}
if command -v apt-get >/dev/null; then
  export DEBIAN_FRONTEND=noninteractive
  quiet apt-get update
  install() { quiet apt-get install -y "$@"; }
  remove() { quiet apt-get remove -y "$1"; }
  pkg=$(ls "$1"/*.deb); extra="xvfb"
elif command -v dnf >/dev/null; then
  install() { quiet dnf install -y "$@"; }
  remove() { quiet dnf remove -y "$1"; }
  pkg=$(ls "$1"/*.rpm); extra="xorg-x11-server-Xvfb"
elif command -v pacman >/dev/null; then
  install() { if [ -f "$1" ]; then quiet pacman -U --noconfirm "$@"; else quiet pacman -S --noconfirm "$@"; fi; }
  remove() { quiet pacman -Rns --noconfirm "$1-bin"; }
  pkg=$(ls "$1"/*.pkg.tar.zst); extra="xorg-server-xvfb"
else
  install() { quiet zypper --non-interactive install --allow-unsigned-rpm "$@"; }
  remove() { quiet zypper --non-interactive remove "$1"; }
  pkg=$(ls "$1"/*.rpm); extra="xorg-x11-server-Xvfb findutils"
fi
install "$(realpath "$pkg")"
echo "installed"

# the libraries it needs must have come with the package, before anything else is added
shopt -s globstar
checked=0 missing=
for f in /usr/lib/rclone-explorer/**; do
  case $f in *.so*|*/bin/rclone-explorer) ;; *) continue ;; esac
  checked=$((checked + 1)); missing+=$(ldd "$f" 2>&1 | grep 'not found' || true)
done
[ $checked -gt 40 ] || fail "only $checked libraries were checked"
[ -z "$missing" ] || fail "missing: $missing"
# shellcheck disable=SC2086
install $extra
Xvfb ":$screen" -ac -screen 0 1400x900x24 >/tmp/screen.log 2>&1 &
export DISPLAY=":$screen"
for _ in $(seq 1 50); do [ -e "/tmp/.X11-unix/X$screen" ] && break; sleep 0.2; done
out=$(rclone-explorer --selftest 2>&1) || { echo "$out"; fail "self-test"; }
echo "$out"
[ ! -e /usr/bin/rclone ] || fail "it brought its own /usr/bin/rclone"

# a real start: it has to find the rclone in the package by itself
mkdir -p ~/.config/rclone; printf '[Docs]\ntype = alias\nremote = /etc\n' > ~/.config/rclone/rclone.conf
own=/usr/lib/rclone-explorer/bin/rclone
mv $own /tmp/rclone.real # each call is written down for a moment
printf '#!/bin/sh\necho "$*" >> /tmp/calls\nexec /tmp/rclone.real "$@"\n' > $own; chmod +x $own
timeout 40 rclone-explorer >/tmp/app.log 2>&1 &
for _ in $(seq 1 40); do grep -qs listremotes /tmp/calls && break; sleep 0.5; done
sleep 3
for p in /proc/[0-9]*; do readlink "$p/exe" 2>/dev/null || true; done |
  grep '/usr/lib/rclone-explorer/bin/rclone-explorer$' >/dev/null || { cat /tmp/app.log; fail "it did not keep running"; }
grep -qs listremotes /tmp/calls || { cat /tmp/app.log; fail "it did not use its own rclone"; }
mv -f /tmp/rclone.real $own
echo "started, with its own rclone"

# installing it again (as an update does) and removing it
if command -v dnf >/dev/null; then quiet dnf reinstall -y "$(realpath "$pkg")"
elif command -v apt-get >/dev/null; then quiet apt-get install -y --reinstall "$(realpath "$pkg")"
elif command -v pacman >/dev/null; then quiet pacman -U --noconfirm "$(realpath "$pkg")"
else quiet zypper --non-interactive install --force --allow-unsigned-rpm "$(realpath "$pkg")"; fi
remove rclone-explorer
left=$(find /usr -name '*rclone-explorer*' -o -name '*RcloneExplorer*' | head)
[ -z "$left" ] || fail "left behind: $left"
[ -f ~/.config/rclone/rclone.conf ] || fail "the remotes are gone"
echo "removed, nothing left behind"
