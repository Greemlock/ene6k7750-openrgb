# OpenRGB from nixpkgs plus a driver for the board's ARGB controller: ENE 6K7750, USB 0cf2:7750,
# product "MS-ARGB" (MAXSUN B850M PRO). Upstream has no driver for it and its Lian Li Uni Hub
# detector claims the same VID:PID. Rebuilt locally whenever nixpkgs updates OpenRGB
# (README.md).
{ openrgb }:

openrgb.overrideAttrs (old: {
  pname = "openrgb-ene6k7750";
  patches = (old.patches or [ ]) ++ [
    # The Uni Hub detector skips devices whose product string is "MS-ARGB".
    ../driver/lianli-uni-hub-skip-ms-argb.patch
  ];
  # OpenRGB.pro picks up every Controllers/**/*.cpp, so copying the folder is enough.
  postPatch = (old.postPatch or "") + ''
    cp -r ${../driver/ENE6K7750Controller} Controllers/ENE6K7750Controller
    chmod -R u+w Controllers/ENE6K7750Controller
  '';
})
