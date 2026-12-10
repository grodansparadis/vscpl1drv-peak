// pcan-lib.h
//
// The PCAN-Basic API of PEAK-System (PCANBasic.dll, libpcanbasic.so) and
// of PCBUSB on macOS (libPCBUSB.dylib), loaded at run time. Only the parts
// this driver uses. The types and values are those of PCANBasic.h.
//
// This file is part of the VSCP (https://www.vscp.org)
// SPDX-License-Identifier: MIT
// Copyright (C) 2000-2026 Ake Hedman, Grodans Paradis AB <info@grodansparadis.com>
//

#ifndef PCAN_LIB_H
#define PCAN_LIB_H

#include <cstdint>
#include <string>

#ifdef _WIN32
#define PCAN_CALL __stdcall
#else
#define PCAN_CALL
#endif

namespace pcan {

typedef uint16_t TPCANHandle;
typedef uint32_t TPCANStatus;
typedef uint8_t TPCANParameter;
typedef uint16_t TPCANBaudrate;
typedef uint8_t TPCANType;
typedef uint64_t TPCANTimestampFD;

/// TPCANMsg (natural alignment, as in PCANBasic.h)
struct TPCANMsg {
  uint32_t ID;
  uint8_t MSGTYPE; // PCAN_MESSAGE_*
  uint8_t LEN;
  uint8_t DATA[8];
};

/// TPCANTimestamp
struct TPCANTimestamp {
  uint32_t millis;
  uint16_t millis_overflow;
  uint16_t micros;
};

/// TPCANMsgFD
struct TPCANMsgFD {
  uint32_t ID;
  uint8_t MSGTYPE;
  uint8_t DLC; // 0-15
  uint8_t DATA[64];
};

// Channel handles: PCAN_USBBUS1 = 0x51 ... PCAN_USBBUS8 = 0x58,
// PCAN_USBBUS9 = 0x509 ... PCAN_USBBUS16 = 0x510, the same for PCI with
// 0x41/0x409 and LAN 0x801 ... 0x810.
const TPCANHandle PCAN_USBBUS1 = 0x51;

// TPCANStatus
const TPCANStatus PCAN_ERROR_OK          = 0x00000;
const TPCANStatus PCAN_ERROR_XMTFULL     = 0x00001;
const TPCANStatus PCAN_ERROR_OVERRUN     = 0x00002;
const TPCANStatus PCAN_ERROR_BUSLIGHT    = 0x00004;
const TPCANStatus PCAN_ERROR_BUSHEAVY    = 0x00008; // Also "bus warning"
const TPCANStatus PCAN_ERROR_BUSOFF      = 0x00010;
const TPCANStatus PCAN_ERROR_QRCVEMPTY   = 0x00020;
const TPCANStatus PCAN_ERROR_QOVERRUN    = 0x00040;
const TPCANStatus PCAN_ERROR_QXMTFULL    = 0x00080;
const TPCANStatus PCAN_ERROR_BUSPASSIVE  = 0x40000;
const TPCANStatus PCAN_ERROR_ILLHW       = 0x01400;
const TPCANStatus PCAN_ERROR_ILLPARAMVAL = 0x08000;

// Parameters of CAN_SetValue
const TPCANParameter PCAN_BUSOFF_AUTORESET = 0x07;
const TPCANParameter PCAN_LISTEN_ONLY      = 0x08;
const uint32_t PCAN_PARAMETER_OFF          = 0x00;
const uint32_t PCAN_PARAMETER_ON           = 0x01;

// TPCANMsg.MSGTYPE
const uint8_t PCAN_MESSAGE_STANDARD = 0x00;
const uint8_t PCAN_MESSAGE_RTR      = 0x01;
const uint8_t PCAN_MESSAGE_EXTENDED = 0x02;
const uint8_t PCAN_MESSAGE_FD       = 0x04;
const uint8_t PCAN_MESSAGE_BRS      = 0x08;
const uint8_t PCAN_MESSAGE_ESI      = 0x10;
const uint8_t PCAN_MESSAGE_STATUS   = 0x80;

typedef TPCANStatus(PCAN_CALL *fnCAN_Initialize)(TPCANHandle channel, TPCANBaudrate btr0btr1, TPCANType type,
                                                 uint32_t ioPort, uint16_t interrupt);
typedef TPCANStatus(PCAN_CALL *fnCAN_InitializeFD)(TPCANHandle channel, char *bitrate);
typedef TPCANStatus(PCAN_CALL *fnCAN_Uninitialize)(TPCANHandle channel);
typedef TPCANStatus(PCAN_CALL *fnCAN_Reset)(TPCANHandle channel);
typedef TPCANStatus(PCAN_CALL *fnCAN_GetStatus)(TPCANHandle channel);
typedef TPCANStatus(PCAN_CALL *fnCAN_Read)(TPCANHandle channel, TPCANMsg *msg, TPCANTimestamp *timestamp);
typedef TPCANStatus(PCAN_CALL *fnCAN_ReadFD)(TPCANHandle channel, TPCANMsgFD *msg, TPCANTimestampFD *timestamp);
typedef TPCANStatus(PCAN_CALL *fnCAN_Write)(TPCANHandle channel, TPCANMsg *msg);
typedef TPCANStatus(PCAN_CALL *fnCAN_WriteFD)(TPCANHandle channel, TPCANMsgFD *msg);
typedef TPCANStatus(PCAN_CALL *fnCAN_SetValue)(TPCANHandle channel, TPCANParameter parameter, void *buffer,
                                               uint32_t length);
typedef TPCANStatus(PCAN_CALL *fnCAN_GetErrorText)(TPCANStatus error, uint16_t language, char *buffer);

/// The functions of the loaded library. The FD functions are nullptr in
/// libraries without CAN FD.
struct Api {
  fnCAN_Initialize CAN_Initialize;
  fnCAN_Uninitialize CAN_Uninitialize;
  fnCAN_Reset CAN_Reset;
  fnCAN_GetStatus CAN_GetStatus;
  fnCAN_Read CAN_Read;
  fnCAN_Write CAN_Write;
  fnCAN_SetValue CAN_SetValue;
  fnCAN_GetErrorText CAN_GetErrorText;
  fnCAN_InitializeFD CAN_InitializeFD; // Optional
  fnCAN_ReadFD CAN_ReadFD;             // Optional
  fnCAN_WriteFD CAN_WriteFD;           // Optional
};

/*!
  Load the PCAN-Basic library, once for the process. Every successful call
  needs a release().
  @param path The library to load, empty for the default name
  @param err Why it failed
  @return The functions, or nullptr
*/
const Api *
acquire(const std::string &path, std::string &err);

/// Unload the library after the last user
void
release(void);

/// Text for a status (CAN_GetErrorText, in English)
std::string
errorText(TPCANStatus status);

/*!
  A channel name as a channel handle: usb0 - usb15 (PCAN_USBBUS1 - 16, the
  names Qt's peakcan plugin uses), pci0 - pci15, lan0 - lan15, or a handle
  as a number (0x51). 0 if the name is not a channel.
*/
TPCANHandle
channelFromName(const std::string &name);

/// The CAN FD length of a DLC (0 - 15) and the other way
uint8_t
dlcToLength(uint8_t dlc);
uint8_t
lengthToDlc(uint8_t length);

} // namespace pcan

#endif
