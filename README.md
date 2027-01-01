# vscpl1drv-peak

![License](https://img.shields.io/badge/license-MIT-blue.svg)
[![Linux](https://github.com/grodansparadis/vscpl1drv-peak/actions/workflows/build-linux.yml/badge.svg?branch=master)](https://github.com/grodansparadis/vscpl1drv-peak/actions/workflows/build-linux.yml?query=branch%3Amaster+is%3Asuccess)
[![Raspberry Pi arm64](https://github.com/grodansparadis/vscpl1drv-peak/actions/workflows/build-raspberry-pi-arm64.yml/badge.svg?branch=master)](https://github.com/grodansparadis/vscpl1drv-peak/actions/workflows/build-raspberry-pi-arm64.yml?query=branch%3Amaster+is%3Asuccess)
[![Raspberry Pi armhf](https://github.com/grodansparadis/vscpl1drv-peak/actions/workflows/build-raspberry-pi-armhf.yml/badge.svg?branch=master)](https://github.com/grodansparadis/vscpl1drv-peak/actions/workflows/build-raspberry-pi-armhf.yml?query=branch%3Amaster+is%3Asuccess)
[![macOS](https://github.com/grodansparadis/vscpl1drv-peak/actions/workflows/build-macos.yml/badge.svg?branch=master)](https://github.com/grodansparadis/vscpl1drv-peak/actions/workflows/build-macos.yml?query=branch%3Amaster+is%3Asuccess)
[![Windows](https://github.com/grodansparadis/vscpl1drv-peak/actions/workflows/build-windows.yml/badge.svg?branch=master)](https://github.com/grodansparadis/vscpl1drv-peak/actions/workflows/build-windows.yml?query=branch%3Amaster+is%3Asuccess)
[![Project Status: Active](https://www.repostatus.org/badges/latest/active.svg)](https://www.repostatus.org/#active)

**Documentation:** <https://grodansparadis.github.io/vscpl1drv-peak/>

A VSCP Level I ([CANAL](https://grodansparadis.github.io/vscp-doc-canal))
driver for the CAN interfaces of [PEAK-System](https://www.peak-system.com)
(PCAN-USB, PCAN-USB FD, PCAN-USB Pro, PCAN-PCI, PCAN-PCIe, ...). The VSCP
daemon, VSCP Works, vscp-cli, the VSCP simulator and any other CANAL host
can use a PCAN interface with it.

* Windows, Linux (also Raspberry Pi) and macOS, through the PCAN-Basic
  library of PEAK-System (`PCANBasic.dll`, `libpcanbasic.so`) or, on macOS,
  [PCBUSB](https://www.mac-can.com) (`libPCBUSB.dylib`).
* USB, PCI and LAN channels, 5 kbit/s to 1 Mbit/s, standard and extended
  ids and remote frames.
* **CAN FD**: 125, 250, 500 or 1000 kbit/s with a data bit rate of 2, 4, 8
  or 10 Mbit/s, up to 64 data bytes, bit rate switch.
* Listen only, the bus state (warning, passive, bus off) in the CANAL status
  and the library's restart after bus off.
* The PCAN-Basic library is loaded when the driver opens a channel: the
  driver builds without the PEAK SDK.
* The whole CANAL API (1.0.6) plus the CAN FD functions (1.1), with
  blocking calls, filter/mask, statistics and status. Made from
  [vscpl1drv-template](https://github.com/grodansparadis/vscpl1drv-template).

This version replaces the old driver for the PCAN-Light libraries. The
configuration string is new; see [Configuration and flags](docs/configure.md).

## Install the PCAN-Basic library

* **Windows**: install the PEAK device driver; `PCANBasic.dll` comes with
  it, or with the PCAN-Basic package from PEAK-System.
* **Linux**: install PEAK's Linux driver (or use the kernel's `peak_usb`
  driver with SocketCAN instead of this driver) and the PCAN-Basic for Linux
  package, which installs `libpcanbasic.so`.
* **macOS**: install PCBUSB from [mac-can.com](https://www.mac-can.com).

## Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
sudo cmake --install build      # Linux: /var/lib/vscp/drivers/level1
```

Windows: `cmake -S . -B build -G "Visual Studio 17 2022" -A x64` and
`cmake --build build --config Release`. See [Build](docs/build.md). The
tests use a stand-in for the PCAN-Basic library; no interface is needed.

## Configuration

```
channel;bitrate;data-bitrate;library;queue-size
```

All parts are optional: the channel (`usb0` - `usb15`, `pci0` - `pci15`,
`lan0` - `lan15`, the names Qt's `peakcan` plugin uses; default `usb0`),
the bit rate in kbit/s (default 125), the CAN FD data bit rate in kbit/s
(default 2000), the path of the PCAN-Basic library and the size of the
receive queue (default 1000). Flags: bit 0 listen only, bit 1 CAN FD, bit 2
no restart after bus off. See [Configuration and flags](docs/configure.md).

```bash
vscp-dump -i canal --driver build/vscpl1drv-peak.so --driver-config "usb0;125"
```

## Download

Click a badge above to see the successful runs and download a build from a
run page: `vscpl1drv-peak-linux-x86_64`, `-linux-arm64`, `-linux-armhf`,
`-macos-arm64`, `-macos-x86_64`, `-windows-x64` and `-windows-x86`. Each has a
`SHA256SUMS-<artifact>` file.

## Documentation

Read it at <https://grodansparadis.github.io/vscpl1drv-peak/>. The [docs](docs/README.md) folder (a docsify site): overview, configuration,
how the driver works, the CANAL API, building and testing. `man vscpl1drv-peak` after
installing.

## License

MIT, see [LICENSE](LICENSE). Changes are listed in
[README_CHANGES.md](README_CHANGES.md). PCAN is a trademark of PEAK-System
Technik GmbH; this driver is not made by PEAK-System.

Copyright (C) 2000-2027 Ake Hedman, Grodans Paradis AB.

## Manual as PDF

The whole manual is available as a PDF:
[vscpl1drv-peak.pdf](https://github.com/grodansparadis/vscpl1drv-peak/releases/download/docs-latest/vscpl1drv-peak.pdf) (latest, made from the docs on master).
Every release includes the PDF manual of its own version, made by the
**PDF manual** workflow; see [docs/tools/README.md](docs/tools/README.md).
