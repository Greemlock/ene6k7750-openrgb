#!/usr/bin/env bash
# Puts the driver into an OpenRGB source tree (made for release 1.1). Then build OpenRGB as usual.
# Usage: apply.sh <OpenRGB source folder>
set -euo pipefail
driver="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/driver"
source="${1:?Usage: apply.sh <OpenRGB source folder>}"
patch="$driver/lianli-uni-hub-skip-ms-argb.patch"

[[ -f "$source/OpenRGB.pro" ]] || { echo "$source is not OpenRGB's source: no OpenRGB.pro" >&2; exit 1; }
if grep -q 'MS-ARGB' "$source/Controllers/LianLiController/LianLiControllerDetect.cpp"; then
  echo "The Lian Li detector is patched already."
else
  patch -d "$source" -p1 --dry-run --force < "$patch" > /dev/null ||
    { echo "The patch does not fit this version of OpenRGB; nothing was changed." >&2; exit 1; }
  patch -d "$source" -p1 --force < "$patch"
fi
mkdir -p "$source/Controllers/ENE6K7750Controller"
cp "$driver"/ENE6K7750Controller/*.{cpp,h} "$source/Controllers/ENE6K7750Controller/"
echo "The driver is in $source."
