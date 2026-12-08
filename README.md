# Image Writer

Native Lingmo desktop application that writes a disk image (ISO or raw) to a
removable device — a USB drive or optical media — with a live progress bar and
a cancellation path.

## Features

- **Device list** — the removable devices UDisks2 reports, excluding system
  disks a user must never select.
- **Write with progress** — streams the image through `dd` in 4 MiB blocks,
  reporting the fraction written and letting the write be cancelled.
- **Verify after write** — optionally reads the device back and compares it
  with the image block by block, reporting a mismatch or a short device.
- **Explicit confirmation** — writing erases the whole device; the target is
  named and the destructive nature stated before the write begins.
- **Global menu** — `com.canonical.dbusmenu` with an in-window fallback.

## Build

Requires the Lingmo SDK (5.3.0), `lingmo-framework`, CMake 3.22+ and a C++20
compiler.

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --parallel
```

## Preview

`lingmo-image-writer-capture` renders the window headlessly. UDisks2 needs the
system bus, so the device list is empty headless; the capture shows the chrome
and the chooser/device/write controls.

```sh
build/tests/lingmo-image-writer-capture /tmp/preview image.iso
# writes image-writer-light.png and image-writer-dark.png
```

## Safety

Writing is destructive and requires privilege (it opens `/dev/sdX` for write).
The actual write, the device list and the confirmation dialog need a real
session with a removable device and appropriate permissions.

## License

GPL-3.0-or-later.
