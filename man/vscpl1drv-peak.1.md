% VSCPL1DRV-PEAK(1) VSCP Level I driver
% Åke Hedman, Grodans Paradis AB
% December 2026

# NAME

vscpl1drv-peak - VSCP Level I (CANAL) driver for PEAK-System CAN interfaces

# SYNOPSIS

**vscpl1drv-peak.so** (Linux), **vscpl1drv-peak.dylib** (macOS), **vscpl1drv-peak.dll** (Windows)

A CANAL driver. It is loaded by the VSCP daemon (**vscpd**(8)), VSCP Works,
**vscp-cli**, the VSCP simulator or any other program that uses the CANAL
API. The host passes a configuration string and flags to **CanalOpen**.

# DESCRIPTION

**vscpl1drv-peak** connects a CANAL host to a CAN interface from PEAK-System through
the PCAN-Basic library (*PCANBasic.dll*, *libpcanbasic.so*, or
*libPCBUSB.dylib* from mac-can.com on macOS), which is loaded when a channel
is opened.

Classic CAN at 5 kbit/s to 1 Mbit/s and CAN FD (125 - 1000 kbit/s with a
data bit rate of 2, 4, 8 or 10 Mbit/s) are supported, with standard and
extended ids and remote frames.

# CONFIGURATION STRING

    channel;bitrate;data-bitrate;library;queue-size

*channel*
:   *usb0* - *usb15*, *pci0* - *pci15*, *lan0* - *lan15* (counted from 0:
    *usb0* is PCAN_USBBUS1) or a PCAN-Basic channel handle. Default *usb0*.

*bitrate*
:   Bit rate in kbit/s, default 125. Classic: 5, 10, 20, 50, 100, 125,
    250, 500, 800, 1000. CAN FD: 125, 250, 500, 1000.

*data-bitrate*
:   CAN FD data bit rate in kbit/s: 2000 (default), 4000, 8000, 10000.

*library*
:   Path of the PCAN-Basic library.

*queue-size*
:   Size of the receive queue in frames, 1 to 1000000, default 1000.

# FLAGS

Bit 0 (1)
:   Listen only.

Bit 1 (2)
:   CAN FD.

Bit 2 (4)
:   Do not restart the channel after bus off.

# EXAMPLES

    vscp-dump -i canal --driver /var/lib/vscp/drivers/level1/vscpl1drv-peak.so \
              --driver-config "usb0;125"

# FILES

*/var/lib/vscp/drivers/level1/vscpl1drv-peak.so*
:   The driver (Linux).

# SEE ALSO

**vscpd**(8), **vscp-dump**(1), **vscp-send**(1), **vscpsim**(1)

The CANAL API: <https://grodansparadis.github.io/vscp-doc-canal>

PEAK-System: <https://www.peak-system.com>

The source code and the documentation:
<https://github.com/grodansparadis/vscpl1drv-peak>

# COPYRIGHT

Copyright 2000-2026 Åke Hedman, Grodans Paradis AB. MIT license.
