#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
cd "$(dirname "$0")"
test -x ./personal-pinyin
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
export HOME="$tmp" XDG_CONFIG_HOME="$tmp/config" XDG_CACHE_HOME="$tmp/cache" XDG_RUNTIME_DIR="$tmp/run"
unset WAYLAND_DISPLAY
export IBUS_ADDRESS="unix:path=$tmp/run/bus" GIO_USE_VFS=local
export IBUS_COMPONENT_PATH="/usr/share/ibus/component:$tmp/component"
mkdir -p "$tmp/run" "$tmp/component" "$tmp/config/personal-pinyin"
ln -s "$PWD/personal-pinyin" "$tmp/engine"
sed "s@EXE_PATH@$tmp/engine@" component.xml > "$tmp/component/personal.xml"
printf 'd\t的\ndi\t第\n' > "$tmp/config/personal-pinyin/pins.tsv"
printf 'sy\t试验\t20\ntest\t测试\t20\n' > "$tmp/config/personal-pinyin/abbr.tsv"
printf 'shi\t是\t50\n' > "$tmp/config/personal-pinyin/personal.tsv"
dbus-run-session -- bash -ec '
ibus-daemon -p disable -E disable -a "$IBUS_ADDRESS" &
pid=$!
trap "kill $pid" EXIT
sleep 1
/usr/bin/python3 smoke.py'
