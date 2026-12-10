# Test and use

## The tests

```bash
ctest --test-dir build --output-on-failure
```

| Test | What it checks |
| :--- | :------------- |
| `driver` | `tests/test-driver.cpp` loads the built library, finds every CANAL function by name and checks them against `fake-pcanbasic`, a stand-in for the PCAN-Basic library whose channels usb0 and usb1 are wired together and which, like the real library, refuses classic functions on a CAN FD channel: invalid configurations and bit rates, a library that can not be loaded, a missing channel, frames both ways, standard, extended and remote frames, PCAN status messages, 300 frames in order, filter/mask, bit rate changes, bus state, closing while another thread waits, CAN FD (timing strings, 64 bytes, bit rate switch, valid lengths, classic frames on an FD channel), and the flags. |
| `update_version` | The version updater used by the *Update version* workflow. |

## Try it with vscp-cli

```bash
vscp-dump -i canal --driver build/vscpl1drv-peak.so --driver-config "usb0;125"
```

## Use it in the VSCP daemon

```json
"drivers": {
  "level1": [
    {
      "enable": true,
      "name": "peak",
      "config": "usb0;125",
      "flags": 0,
      "translation": 0,
      "path": "/var/lib/vscp/drivers/level1/vscpl1drv-peak.so",
      "guid": "FF:FF:FF:FF:FF:FF:FF:F5:00:00:00:00:00:00:00:00"
    }
  ]
}
```

## Use it in VSCP Works

* As a VSCP connection: add a *CANAL* connection with this driver.
* As a raw CAN bus: add a *Raw CAN* connection with this driver as a CANAL
  driver, or with the Qt CAN bus plugin `peakcan`.
