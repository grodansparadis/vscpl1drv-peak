// driverinfo.h
//
// What CanalGetDriverInfo returns: an XML description of the configuration
// string and the flags, so that a host such as VSCP Works can show a dialog
// for them. Format: https://grodansparadis.github.io/vscp-doc-canal/#/canalgetdriverinfo
//
// Update it when the configuration string or the flags change.
//
// This file is part of the VSCP (https://www.vscp.org)
// SPDX-License-Identifier: MIT
// Copyright (C) 2000-2026 Ake Hedman, Grodans Paradis AB <info@grodansparadis.com>
//

#ifndef DRIVERINFO_H
#define DRIVERINFO_H

// clang-format off
#define DRIVER_INFO_XML \
"<?xml version = \"1.0\" encoding = \"UTF-8\" ?>\n" \
"<config>\n" \
"  <description format=\"text\">VSCP Level I (CANAL) driver for the CAN interfaces of PEAK-System, with CAN FD. Needs the PCAN-Basic library (PCANBasic.dll, libpcanbasic.so or PCBUSB on macOS).</description>\n" \
"  <level>1</level>\n" \
"  <blocking>yes</blocking>\n" \
"  <infourl>https://github.com/grodansparadis/vscpl1drv-peak</infourl>\n" \
"  <items>\n" \
"    <item optional=\"true\" type=\"string\" default=\"usb0\" description=\"Channel: usb0 - usb15, pci0 - pci15, lan0 - lan15 (default usb0).\" infourl=\"https://github.com/grodansparadis/vscpl1drv-peak/blob/master/docs/configure.md\" />\n" \
"    <item optional=\"true\" type=\"choice\" default=\"125\" description=\"Bit rate in kbit/s (default 125). CAN FD: 125, 250, 500 or 1000.\" infourl=\"https://github.com/grodansparadis/vscpl1drv-peak/blob/master/docs/configure.md\">\n" \
"      <choice value=\"5\" description=\"5 kbit/s\" />\n" \
"      <choice value=\"10\" description=\"10 kbit/s\" />\n" \
"      <choice value=\"20\" description=\"20 kbit/s\" />\n" \
"      <choice value=\"50\" description=\"50 kbit/s\" />\n" \
"      <choice value=\"100\" description=\"100 kbit/s\" />\n" \
"      <choice value=\"125\" description=\"125 kbit/s\" />\n" \
"      <choice value=\"250\" description=\"250 kbit/s\" />\n" \
"      <choice value=\"500\" description=\"500 kbit/s\" />\n" \
"      <choice value=\"800\" description=\"800 kbit/s\" />\n" \
"      <choice value=\"1000\" description=\"1 Mbit/s\" />\n" \
"    </item>\n" \
"    <item optional=\"true\" type=\"choice\" default=\"2000\" description=\"CAN FD data bit rate in kbit/s (default 2000).\" infourl=\"https://github.com/grodansparadis/vscpl1drv-peak/blob/master/docs/configure.md\">\n" \
"      <choice value=\"2000\" description=\"2 Mbit/s\" />\n" \
"      <choice value=\"4000\" description=\"4 Mbit/s\" />\n" \
"      <choice value=\"8000\" description=\"8 Mbit/s\" />\n" \
"      <choice value=\"10000\" description=\"10 Mbit/s\" />\n" \
"    </item>\n" \
"    <item optional=\"true\" type=\"string\" description=\"Path of the PCAN-Basic library (default PCANBasic.dll / libpcanbasic.so / libPCBUSB.dylib).\" infourl=\"https://github.com/grodansparadis/vscpl1drv-peak/blob/master/docs/configure.md\" />\n" \
"    <item optional=\"true\" type=\"uint32\" min=\"1\" max=\"1000000\" description=\"Size of the receive queue in frames (default 1000).\" infourl=\"https://github.com/grodansparadis/vscpl1drv-peak/blob/master/docs/configure.md\" />\n" \
"  </items>\n" \
"  <flags>\n" \
"    <bit pos=\"0\" width=\"1\" type=\"bool\" description=\"Listen only: never send or acknowledge.\" infourl=\"https://github.com/grodansparadis/vscpl1drv-peak/blob/master/docs/configure.md\" />\n" \
"    <bit pos=\"1\" width=\"1\" type=\"bool\" description=\"CAN FD.\" infourl=\"https://github.com/grodansparadis/vscpl1drv-peak/blob/master/docs/configure.md\" />\n" \
"    <bit pos=\"2\" width=\"1\" type=\"bool\" description=\"Do not restart the channel after bus off.\" infourl=\"https://github.com/grodansparadis/vscpl1drv-peak/blob/master/docs/configure.md\" />\n" \
"  </flags>\n" \
"</config>\n"
// clang-format on

#endif
