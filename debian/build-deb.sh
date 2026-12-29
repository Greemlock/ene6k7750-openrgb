#!/usr/bin/env bash
# Builds a .deb of OpenRGB with the driver for the ENE 6K7750, on Ubuntu 24.04 or newer, with OpenRGB's own packaging.
# Installs nothing: at the end it says how to. Usage: debian/build-deb.sh   (JOBS=4 limits the compiler)
set -euo pipefail
version=1.1
sum=5983cd8daf5fd0d56c83e3d0699bdb7429a69702d7147f8883a27c252dcc367d
repo="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
build="$repo/build"
needed=(build-essential debhelper pkg-config curl patch qt6-base-dev qt6-base-dev-tools qt6-tools-dev-tools qmake6
  libusb-1.0-0-dev libhidapi-dev libmbedtls-dev)

missing=()
for package in "${needed[@]}"; do
  [[ "$(dpkg-query -W -f='${db:Status-Status}' "$package" 2>/dev/null)" == installed ]] || missing+=("$package")
done
if ((${#missing[@]})); then
  printf 'First install what the build needs:\n\n  sudo apt install %s\n' "${missing[*]}" >&2
  exit 1
fi

mkdir -p "$build"
archive="$build/OpenRGB-release_$version.tar.gz"
if ! sha256sum --check --status <<< "$sum  $archive" 2>/dev/null; then
  curl -fL --retry 3 -o "$archive" \
    "https://gitlab.com/CalcProgrammer1/OpenRGB/-/archive/release_$version/OpenRGB-release_$version.tar.gz"
  sha256sum --check <<< "$sum  $archive"
fi
source="$build/OpenRGB-release_$version"
rm -rf -- "${source:?}"
tar -xzf "$archive" -C "$build"
bash "$repo/apply.sh" "$source"

cd "$source"
# Debian and Ubuntu do not have hidapi-hotplug; OpenRGB then takes the usual hidapi.
sed -i -e 's/libhidapi-hotplug-dev/libhidapi-dev/' -e '/libhidapi-hotplug-libusb0/d' debian/control
cat > debian/changelog <<LOG
openrgb ($version+ene6k7750.1) unstable; urgency=medium

  * OpenRGB $version with the driver for the ENE 6K7750 (MAXSUN MS-ARGB).

 -- ene6k7750-openrgb <root@localhost>  Tue, 29 Dec 2026 12:00:00 +0000
LOG
DEB_BUILD_OPTIONS="parallel=${JOBS:-$(nproc)} noddebs" dpkg-buildpackage -us -uc -b
package="$(ls "$build/openrgb_$version+ene6k7750.1"_*.deb)"
printf '\nBuilt. Install it with:\n\n  sudo apt install %s\n' "$package"
