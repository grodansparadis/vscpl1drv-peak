# Configuration and flags

A host opens a CANAL driver with two values: a **configuration string** and
**flags**. Both are passed to `CanalOpen(const char *pDevice, unsigned long
flags)`. In the VSCP daemon they are `config` and `flags` in the driver's
entry, in vscp-cli `--driver-config` and `--flags`.

## Configuration string

A semicolon separated list. All parts are optional; numbers are decimal or
hex with `0x`.

```
channel;bitrate;data-bitrate;library;queue-size
```

| Part | Range | Default | Description |
| :--- | :---- | :------ | :---------- |
| `channel` | `usb0`-`usb15`, `pci0`-`pci15`, `lan0`-`lan15`, or a PCAN handle | `usb0` | The PCAN channel. The names are those of Qt's `peakcan` plugin and count from 0: `usb0` is `PCAN_USBBUS1`. A PCAN-Basic channel handle can be given as a number (`0x51` = `PCAN_USBBUS1`). |
| `bitrate` | see below | 125 | Bit rate in kbit/s. Also accepted in bit/s (125000). |
| `data-bitrate` | 2000, 4000, 8000, 10000 | 2000 | CAN FD data phase bit rate in kbit/s (flag bit 1). Also accepted in bit/s. |
| `library` | path | `PCANBasic.dll`, `libpcanbasic.so`, `libPCBUSB.dylib` | The PCAN-Basic library. Without a folder it is searched for the way the system does. |
| `queue-size` | 1-1000000 | 1000 | Frames the receive queue holds. Frames that arrive when it is full are counted as overruns. |

Bit rates: classic CAN 5, 10, 20, 50, 100, 125, 250, 500, 800 or 1000
kbit/s. CAN FD 125, 250, 500 or 1000 kbit/s (with an 80 MHz clock, as Qt's
`peakcan` plugin; PCAN-USB FD and the other FD interfaces of PEAK).

Examples:

| String | Flags | Means |
| :----- | :---: | :---- |
| *(empty)* | 0 | `usb0` at 125 kbit/s |
| `usb1;500` | 0 | The second USB channel at 500 kbit/s |
| `usb0;500;2000` | 2 | CAN FD, 500 kbit/s and 2 Mbit/s |
| `pci0;250` | 0 | The first PCI channel at 250 kbit/s |
| `usb0;125;;D:\drivers\PCANBasic.dll` | 0 | The library from a folder that is not on the `PATH` |

An invalid string, a library that can not be loaded, or a channel that is
not there makes `CanalOpen` fail and return 0.

`CanalSetBaudrate` changes the bit rate of an open channel: the channel is
opened again with the new bit rate. It takes kbit/s, bit/s or the
`CANAL_BAUD_...` codes of `canal.h`.

## Flags

| Bit | Value | Description |
| :-: | :---: | :---------- |
| 0 | 1 | Listen only: the channel never sends, not even acknowledges. `CanalSend` returns `CANAL_ERROR_NOT_SUPPORTED`. |
| 1 | 2 | CAN FD: open the channel for CAN FD with the data bit rate. Classic frames can be sent and received too. |
| 2 | 4 | Do not let the library restart the channel after bus off (`PCAN_BUSOFF_AUTORESET` off). |

## Bus state

The driver asks the library for the bus state four times a second (and when
the library reports a change). `CanalGetStatus` reports it in
`channel_status` (`CANAL_STATUS_ACTIVE`, `..._BUS_WARN`, `..._PASSIVE`,
`..._BUS_OFF`). `CanalGetStatistics` counts the times the bus reached the
warning level (`cntBusWarnings`), bus off (`cntBusOff`) and overruns.

## Filter and mask

`CanalSetFilter` and `CanalSetMask` select the received frames by id. A frame
is received when

```
((id XOR filter) AND mask) == 0
```

that is, the bits that are one in the mask must be equal in the id and the
filter. The default mask 0 receives everything. The filter is applied in the
driver.

## Driver information

`CanalGetDriverInfo` returns an XML description of the configuration string
and the flags (`src/driverinfo.h`). VSCP Works uses it to show a dialog for
them.
