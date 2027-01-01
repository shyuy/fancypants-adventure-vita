#!/usr/bin/env bash
# Creates the ux0:data/fancypants folder from the Fancy Pants Adventures 1.0.53 APK.
# Needs the merged APK, not the XAPK: one that has both lib/armeabi-v7a and
# ExpansionFile.pak in it.
set -euo pipefail
[ $# -eq 1 ] || { echo "usage: $0 path/to/game.apk" >&2; exit 1; }
sha=53483fbe8e41953d525ec26d10018f5c9c810e6f145324c666cb5a9d929920d9
out="$(cd "$(dirname "$0")/.." && pwd)/gamedata/fancypants"
mkdir -p "$out/saves"
unzip -qoj "$1" lib/armeabi-v7a/libmain.so -d "$out"
echo "$sha  $out/libmain.so" | sha256sum --check --status ||
  { echo "libmain.so is not the one from version 1.0.53: $1" >&2; exit 1; }
unzip -qo "$1" 'assets/DataAndroid/*' -d "$out"
echo "Copy this folder to ux0:data/ on the Vita: $out"
