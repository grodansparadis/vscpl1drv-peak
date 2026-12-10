# Changes in vscpl1drv-peak

Every change that goes into a release is listed here, newest release first.
Add each change under **Unreleased** when it is made. When a release is
tagged, rename **Unreleased** to the version and date, and start a new
**Unreleased** section above it.

## Unreleased

- Rebuilt from vscpl1drv-template on the PCAN-Basic API of PEAK-System
  (PCANBasic.dll, libpcanbasic.so, PCBUSB on macOS), loaded at run time.
  Windows, Linux and macOS, CMake and CI instead of the Visual Studio
  projects. CAN FD, listen only, bus state. **The configuration string is
  new** (`channel;bitrate;data-bitrate;library;queue-size`, see
  docs/configure.md); the PCAN-Light libraries of the old driver are no
  longer used.
- The vscp submodule is replaced by CMake FetchContent.
- The vscp submodule (vscp) points to the latest vscp master (d75d4f5c6)
- Updated copyright (52d21b6)
- Added submodule (18fbf2c)
- Moved from main repo. (03f66cc)
- Initial commit (279b54d)

No release has been tagged yet.
