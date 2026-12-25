#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
cd "$(dirname "$0")"
umask 077
dir="$HOME/.local/opt/personal-pinyin"
unit=org.freedesktop.IBus.session.GNOME.service
drop="$HOME/.config/systemd/user/$unit.d"
test -x ./personal-pinyin || { echo 'Run bash build.sh first'; exit 1; }
systemctl --user is-active --quiet "$unit" || { echo 'Requires GNOME IBus'; exit 1; }
[[ "$HOME" =~ ^/[a-zA-Z0-9_./-]+$ ]] || { echo 'Unsupported home path'; exit 1; }
mkdir -p "$dir/component" "$drop" "$HOME/.config/personal-pinyin"
install -m700 personal-pinyin "$dir/engine.new"
mv "$dir/engine.new" "$dir/personal-pinyin"
sed "s@EXE_PATH@$dir/personal-pinyin@" component.xml >"$dir/component/personal.xml"
export IBUS_COMPONENT_PATH="/usr/share/ibus/component:$dir/component"
printf '[Service]\nEnvironment="IBUS_COMPONENT_PATH=%s"\n' "$IBUS_COMPONENT_PATH" > "$drop/50-personal-pinyin.conf"
mkdir -p "$HOME/.cache/ibus/bus"
ibus write-cache --file="$dir/registry"
install -m600 "$dir/registry" "$HOME/.cache/ibus/bus/registry"
systemctl --user daemon-reload
systemctl --user restart "$unit"
sleep 2
ibus list-engine | grep personal-pinyin
if [[ "${1:-}" = --default ]]; then
  mkdir -p "$HOME/.config/autostart"
  install -m700 login.sh "$dir/login.sh"
  printf '[Desktop Entry]\nType=Application\nName=个人拼音\nExec=%s/login.sh\nNoDisplay=true\n' "$dir" > "$HOME/.config/autostart/personal-pinyin.desktop"
  /usr/bin/python3 - <<'PY'
from gi.repository import Gio, GLib
s=Gio.Settings.new('org.gnome.desktop.input-sources')
target=('ibus','personal-pinyin')
sources=[target]+[x for x in s.get_value('sources').unpack() if x!=target]
s.set_value('sources',GLib.Variant('a(ss)',sources))
Gio.Settings.sync()
PY
  "$dir/login.sh"
fi
