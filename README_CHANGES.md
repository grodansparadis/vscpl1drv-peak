# Changes in vscpl1drv-peak

Every change that goes into a release is listed here, newest release first.
Add each change under **Unreleased** when it is made. When a release is
tagged, rename **Unreleased** to the version and date, and start a new
**Unreleased** section above it.

## v26.12.9 - 2026-12-29

- Packages: a Debian package for amd64, arm64 and armhf (Raspberry Pi), built in Debian bookworm, also in the VSCP apt repository, https://apt.vscp.org
- CI: a version tag makes the release, with the changes, all packages and their checksums, and the PDF manual (`.github/workflows/release.yml`; run by hand it is a dry run)
- Docs: link to the documentation at the top of the README
- vscp library b77097bc: VSCP event dates read from JSON and XML were one month late, and the legacy JSON key `vscpObId` is read
- Rebuilt from vscpl1drv-template on the PCAN-Basic API of PEAK-System
  (PCANBasic.dll, libpcanbasic.so, PCBUSB on macOS), loaded at run time.
  Windows, Linux and macOS, CMake and CI instead of the Visual Studio
  projects. CAN FD, listen only, bus state. **The configuration string is
  new** (`channel;bitrate;data-bitrate;library;queue-size`, see
  docs/configure.md); the PCAN-Light libraries of the old driver are no
  longer used.
- The vscp submodule is replaced by CMake FetchContent.
- Updated copyright (52d21b6)
- Moved from main repo. (03f66cc)
- Initial commit (279b54d)

No release has been tagged yet.
