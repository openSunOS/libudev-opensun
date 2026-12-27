# libudev-opensun

**The libudev C API for illumos.** illumos has no udev; this library gives any
libudev user a device view built from illumos device nodes and firmware
tables, so Linux-first software (Wayland compositors, Mesa, PipeWire, SDL,
fwupd, ...) builds and runs without patches to its device discovery.

It started in [OpenSun](https://github.com/openSunOS) but depends only on
standard illumos interfaces, so it is meant for **any illumos distribution**:
OpenIndiana, OmniOS, SmartOS, Tribblix, OpenSun. Patches and packaging for
other distributions are welcome.

## Build and install
Requirements: a C++17 compiler (GCC 10+), meson, ninja. `libsmbios` is part of
the illumos base system.

```sh
meson setup build --prefix=/usr --libdir=lib/amd64   # use your distribution's libdir
ninja -C build
meson test -C build
meson install -C build
```

This installs `libudev.so.1`, `libudev.h`, `libudev.pc` (reporting udev ABI
level 254) and the `udev-list` tool. It replaces nothing on stock illumos
distributions, which ship no libudev.

## Who uses libudev
libinput, wlroots (DRM backend), Smithay/cosmic-comp (`backend_udev`), Mesa
(device lookup), Xwayland/Xorg (`config/udev`), PipeWire/WirePlumber, SDL2/3
(joysticks), GLFW, fwupd, and Rust crates via `udev`/`libudev-sys`.

## Subsystems (providers)
Each provider in `src/providers/` turns one illumos device class into udev
devices; `src/registry.cc` lists them. Add a file there to add a subsystem.

| Subsystem | Source on illumos | Notes |
|---|---|---|
| `drm` | `/dev/dri/card*`, `renderD*` | PCI parent with `boot_vga`; cards tagged `master-of-seat` |
| `input` | `/dev/input/event*` (+ `/dev/input/evdev-info`) | evdev devices, classified like udev's input_id (`ID_INPUT_KEYBOARD`, `_MOUSE`, `_TOUCHPAD`, ...). Uses illumos-evdev's world-readable info node so unprivileged enumeration works; falls back to opening the node. Maps illumos-evdev clone-minor devnums back to their node. |
| `sound` | `/dev/sound/N`, `/dev/dsp*`, `/dev/mixer*` | OSS-style; cardN with dsp/mixer children |
| `block` | `/dev/dsk/cXtYdZp0` (+ `sN`, `pN`) | disks and partitions |
| `net` | `/dev/net/*` | GLDv3 datalinks; no device node, `INTERFACE` set |
| `dmi` | SMBIOS (`libsmbios`) | `/sys/devices/virtual/dmi/id`: `MODALIAS` + sysattrs (libinput quirks, fwupd) |

## API coverage
Implemented: context, list entries, devices (lookups by syspath, devnum,
subsystem+sysname, device id; parents; properties, tags, sysattrs),
enumerate (subsystem/sysname/property/tag matching), monitor, queue, hwdb
(empty), `udev_util_encode_string`. Device scans are cached for 500 ms.

Not yet: hotplug events (monitors return a valid fd that never fires; the
plan is illumos `sysevent`), writing sysattrs, hwdb data, parent matching in
enumerate.

## Debugging
`OPENSUN_UDEV_DEBUG=1` prints per-provider device counts to stderr.
`udev-list [subsystem]` shows what the library reports.

## License
MIT. See `LICENSE`.
