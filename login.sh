#!/bin/bash
set -eu
for i in {1..30}; do
 if ibus list-engine 2>/dev/null | grep -E '^[[:space:]]*personal-pinyin[[:space:]]' >/dev/null; then
  /usr/bin/python3 - <<'PY'
from gi.repository import Gio, GLib
s=Gio.Settings.new('org.gnome.desktop.input-sources')
target=('ibus','personal-pinyin')
sources=s.get_value('sources').unpack()
if target in sources:
    order=[target]+[x for x in s.get_value('mru-sources').unpack() if x in sources and x!=target]
    order.extend(x for x in sources if x not in order)
    s.set_value('mru-sources',GLib.Variant('a(ss)',order))
    Gio.Settings.sync()
PY
  ibus engine personal-pinyin || true
  sleep .3
  if [ "$(ibus engine)" = personal-pinyin ]; then exit 0; fi
 fi
 sleep 1
done
exit 1
