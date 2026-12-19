# AimHub (Linux port)

AimHub is a standalone 3D aim training suite. This repository contains the
cross-platform port with a native Linux (X11) backend.

## Build (Linux)

Requirements: cmake, g++, and the development packages for cairo, fontconfig,
freetype2, x11, xrandr and xi.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
```

The binary is `build/aimhub`.

## Run

```sh
./build/aimhub
```

Configuration is stored in `aimhub.ini` (created on first run). Set
`language` to `tr`, `en` or `es`.

## Packaging (.deb)

```sh
dpkg-deb --build packaging/deb packaging/aimhub_1.0.0_amd64.deb
# install with root privileges:
dpkg -i packaging/aimhub_1.0.0_amd64.deb
```

## Notes

- Raw mouse motion uses XInput2 when available; otherwise it falls back to
  relative motion from `MotionNotify`.
- The window runs under XWayland on Wayland compositors.
