# ENE 6K7750 (MAXSUN "MS-ARGB") for OpenRGB

An OpenRGB driver for the ARGB controller on MAXSUN motherboards: ENE 6K7750, USB `0cf2:7750`, product string `MS-ARGB`.

| Board with this controller | This driver |
|---|---|
| MAXSUN MS-Terminator B850M PRO | **works** (NixOS, BIOS B3.0D) |
| MAXSUN MS-Terminator B760M D4 | not tried; same protocol and layout, by [ene-6k7750-rgb](https://github.com/TeamLocaBit/ene-6k7750-rgb) |
| MAXSUN MS-B760M GAMING WIFI ACE D4 | not tried; same registers, by [MaxsunRgb](https://github.com/GGboom0408/MaxsunRgb) |

Other boards may have it too. Look for the ID and the product name `MS-ARGB`:

```sh
lsusb -d 0cf2:7750 -v 2>/dev/null | grep -E 'idVendor|iProduct'
```

A real Lian Li Uni Hub has the same ID but another product name: this driver leaves it alone.

**Why it is needed:** OpenRGB 1.1 has no driver for this chip. Its Lian Li Uni Hub detector takes the board for a hub, and
the lighting goes dark. The patch here stops that.

## Install

Every way builds OpenRGB 1.1 from source, with the driver in it. It replaces the OpenRGB of the distribution. A plugin is
no option: OpenRGB's server loads none.

The packages were built and installed in clean containers of Arch, Ubuntu 24.04 and 26.04 (December 2026), without a board
there. On real hardware the driver has run only on NixOS.

First get this repository (`git clone …`) and go into its folder.

### Arch Linux and its relatives

```sh
cd arch
makepkg -si
```

The package is `openrgb-ene6k7750`; it takes the place of `openrgb`. A new version of OpenRGB does not come by itself.

### Ubuntu 24.04 or newer

```sh
debian/build-deb.sh          # says first what to install with apt; JOBS=4 limits the compiler
sudo apt install ./build/openrgb_1.1+ene6k7750.1_*.deb
sudo apt-mark hold openrgb   # or a newer version without the driver replaces it one day
```

Ubuntu has no `hidapi-hotplug` (nor has Arch), so OpenRGB does not notice HID devices plugged in while it runs. This driver does
not need it.
Debian 13 has the same libraries; not tried.

### NixOS

```nix
services.hardware.openrgb = {
  enable = true;
  package = pkgs.callPackage ./ene6k7750-openrgb/nix { };
};
```

The driver is built into the `openrgb` of nixpkgs, again after each of its updates.

### Other distributions

```sh
./apply.sh <folder with the OpenRGB 1.1 source>
```

Then build OpenRGB as [its guide](https://gitlab.com/CalcProgrammer1/OpenRGB/-/blob/master/Documentation/Compiling.md) says.
The script changes nothing if the patch does not fit.

### After installing

Arch and Ubuntu: start the server, which then also runs after each boot. On NixOS the option above does it.

```sh
sudo systemctl enable --now openrgb
```

Open OpenRGB, set the size of each ARGB zone to the number of LEDs connected, choose the colours and save a profile. RAM
lighting needs the kernel module `i2c-dev` as well (Arch: comes with the package; Ubuntu:
`echo i2c-dev | sudo tee /etc/modules-load.d/i2c-dev.conf`, then reboot). The board's lighting does not.

## What it does in OpenRGB

The device is called "MAXSUN Motherboard ARGB" and has these zones:

| Zone | LEDs |
|---|---|
| ARGB Header 1, 2 (5 V, 3 pins) | up to 128 each, set to the number connected |
| 12V RGB Header 1, 2 (4 pins) | 1 each: everything connected has one colour |
| Onboard LEDs | 6, on boards that have them |

A board with another layout gets zones "Group 1", "Group 2", … instead. The only mode is Direct: effects come from OpenRGB,
not from the board. Fan speeds are never touched.

## Problems

| What | Where to look |
|---|---|
| No "MAXSUN Motherboard ARGB" | the `lsusb` line above; then `[ENE 6K7750]` in OpenRGB's log |
| A "Lian Li Uni Hub" instead, lighting dark | an OpenRGB without the patch is running: `apt policy openrgb`, `pacman -Q openrgb-ene6k7750` |
| Wrong colours | the byte order is fixed to R,B,G, and some strips differ: find it with `calib.py`, then change `known_groups` in `driver/ENE6K7750Controller/RGBController_ENE6K7750.cpp` and build again |
| Lighting fades after 1 to 2 minutes | nothing sends the frames again: OpenRGB is not running |
| Dark after suspend | the driver opens the device again by itself, trying every 1.5 s; "Reconnected" in the log |
| The patch or the build fails with a newer OpenRGB | its code changed. Look first whether it has a driver for this chip by now |

## The tools

They talk to the controller without OpenRGB. They need `pyusb` (Arch `python-pyusb`, Ubuntu `python3-usb`) and root. Only one
program may drive the controller: `sudo systemctl stop openrgb` first, start it again afterwards.

```sh
sudo python3 probe.py ledram.json            # reads only: layout, registers, a copy of the LED RAM
sudo python3 calib.py lane 0                 # 0, 1 or 2: lights one byte of every LED, to see its colour
sudo python3 calib.py restore ledram.json    # puts the copy back
```

Run `probe.py` first and keep its file. `restore` refuses a file from a board with another layout; the effect registers it
sets are those of the B850M PRO (`docs/protocol.md`), not from the file. With Nix, `pyusb` comes from:
`nix shell --impure --expr 'with import <nixpkgs> {}; python3.withPackages (p: [ p.pyusb ])'`.

## What is where

| Path | What |
|---|---|
| `driver/` | the driver (C++) and the patch for the Lian Li detector |
| `apply.sh` | puts both into an OpenRGB source tree |
| `arch/`, `debian/`, `nix/` | packages |
| `docs/protocol.md` | registers, frames, what was measured and what was not |
| `probe.py`, `calib.py` | the tools |

## Sources and licence

- The protocol comes from [TeamLocaBit/ene-6k7750-rgb](https://github.com/TeamLocaBit/ene-6k7750-rgb) (Linux) and
  [GGboom0408/MaxsunRgb](https://github.com/GGboom0408/MaxsunRgb) (Windows), both MIT: `LICENSES/`.
- This repository: GPL-2.0-or-later, like OpenRGB (`LICENSE`). `arch/PKGBUILD` follows Arch's own (0BSD).
- The code was written with an AI (Claude). OpenRGB as a rule takes no AI-generated submissions
  ([its rules](https://gitlab.com/CalcProgrammer1/OpenRGB/-/blob/master/CONTRIBUTING.md)): do not send it there as it is.
