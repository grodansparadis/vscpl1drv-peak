# vscpl1drv-peak

A VSCP Level I driver, a *CANAL driver*, for the CAN interfaces of
[PEAK-System](https://www.peak-system.com). A CANAL driver is a shared
library with a small, fixed set of C functions — the
[CANAL API](https://grodansparadis.github.io/vscp-doc-canal) — that hosts
such as the VSCP daemon, VSCP Works, vscp-cli and the VSCP simulator load at
run time to talk to a CAN bus.

* Windows, Linux (also Raspberry Pi) and macOS, through PCAN-Basic (PCBUSB
  on macOS).
* USB, PCI and LAN channels, classic CAN and CAN FD.
* Listen only, the bus state in the CANAL status, the restart after bus
  off.
* The PCAN-Basic library is loaded at run time: no PEAK SDK is needed to
  build the driver.
* All CANAL 1.0.6 functions plus the CAN FD functions of CANAL 1.1.
* Tested against a stand-in for the PCAN-Basic library, so the tests need
  no interface.

The driver was made from
[vscpl1drv-template](https://github.com/grodansparadis/vscpl1drv-template).
It replaces the old driver for the PCAN-Light libraries.

## Files

| File | What it is |
| :--- | :--------- |
| `src/canal-api.cpp` | The exported CANAL functions. They look up the driver object for a handle and call it. |
| `src/peak-driver.h/.cpp` | The driver object. The `HARDWARE` section at the end uses the PCAN-Basic library. |
| `src/pcan-lib.h/.cpp` | The parts of the PCAN-Basic API the driver uses, loaded at run time, and the channel names. |
| `src/dynlib.h/.cpp` | Loads a shared library at run time. |
| `src/driverinfo.h` | The XML returned by `CanalGetDriverInfo`. |
| `src/version.h` | The driver version, also returned by `CanalGetDllVersion`. |
| `src/vscpl1drv-peak.def` | The export list of the Windows DLL. |
| `tests/test-driver.cpp` | Loads the built driver and tests the CANAL API. |
| `tests/fake-pcanbasic.cpp` | A stand-in for the PCAN-Basic library. |
| `cmake/dependencies.cmake` | Fetches the VSCP sources (for `canal.h`). |
| `man/vscpl1drv-peak.1.md` | The man page. |

## License

MIT. PCAN is a trademark of PEAK-System Technik GmbH; this driver is not
made by PEAK-System.
