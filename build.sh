#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
cd "$(dirname "$0")"
inc="${INCLUDE_ROOT:-/usr/include}"
mkdir -p obj
export inc
compile_unit() {
  local f="$1"
  g++ -std=c++17 -O1 -I. -I"$inc" -I"$inc"/{ibus-1.0,libpinyin-2.8.1,opencc} $(pkg-config --cflags gio-2.0) \
    -DVERSION='"1.15.7-personal"' -DGETTEXT_PACKAGE='"ibus-libpinyin"' -DLOCALEDIR='"/usr/share/locale"' \
    -DPKGDATADIR='"/usr/share/ibus-libpinyin"' -DLIBEXECDIR='"/usr/libexec"' \
    -DLIBPINYIN_DATADIR='"/usr/lib/x86_64-linux-gnu/libpinyin/data"' -DIBUS_BUILD_ENGLISH_INPUT_MODE \
    -DIBUS_BUILD_TABLE_INPUT_MODE -DHAVE_OPENCC -c "$f" -o "obj/${f%.cc}.o"
}
export -f compile_unit
objects=()
for f in *.cc; do
  case "$f" in *Cloud*|*Lua*|PYExt*) continue;; esac
  objects+=("obj/${f%.cc}.o")
done
printf '%s\n' "${objects[@]}" | sed 's|^obj/||;s/\.o$/.cc/' | xargs -P4 -n1 bash -ec 'compile_unit "$1"' _
g++ "${objects[@]}" -o personal-pinyin -l:libibus-1.0.so.5 -l:libpinyin.so.15 -l:libsqlite3.so.0 -l:libopencc.so.1.1 $(pkg-config --libs gio-2.0)
