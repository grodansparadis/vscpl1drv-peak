// fake-pcanbasic.cpp
//
// A stand-in for the PCAN-Basic library for the tests. Channels usb0
// (PCAN_USBBUS1) and usb1 (PCAN_USBBUS2) are wired together: a frame sent
// on one is received on the other. Other channels are not there. Like the
// real library it refuses the classic functions on a CAN FD channel and the
// FD functions on a classic one. Functions named Fake* let the test look at
// and change the state.
//
// This file is part of the VSCP (https://www.vscp.org)
// SPDX-License-Identifier: MIT
// Copyright (C) 2000-2026 Ake Hedman, Grodans Paradis AB <info@grodansparadis.com>
//

#include "../src/pcan-lib.h"

#include <cstring>
#include <deque>
#include <mutex>
#include <string>

#ifdef _WIN32
#define FAKE_EXPORT extern "C" // Exported by fake-pcanbasic.def
#else
#define FAKE_EXPORT extern "C" __attribute__((visibility("default")))
#endif

using namespace pcan;

namespace {

const TPCANStatus ILLOPERATION = 0x8000000;
const TPCANStatus INITIALIZE   = 0x4000000;

struct Channel {
  bool init           = false;
  bool fd             = false;
  uint16_t btr        = 0;
  std::string timing; // CAN FD bit rate string
  uint32_t autoReset  = 0;
  uint32_t listenOnly = 0;
  TPCANStatus status  = 0;
  int inits           = 0;
  std::deque<TPCANMsgFD> rx;
};

std::mutex g_mutex;
Channel g_ch[2];

Channel *
channel(TPCANHandle h)
{
  if (0x51 == h) {
    return &g_ch[0];
  }
  if (0x52 == h) {
    return &g_ch[1];
  }
  return nullptr;
}

TPCANStatus
put(TPCANHandle h, const TPCANMsgFD &m)
{
  Channel *c = channel(h);
  if (!c->init) {
    return INITIALIZE;
  }
  if (c->listenOnly) {
    return PCAN_ERROR_ILLPARAMVAL;
  }
  Channel &other = (c == &g_ch[0]) ? g_ch[1] : g_ch[0];
  if (other.init && (other.fd || !(m.MSGTYPE & PCAN_MESSAGE_FD))) {
    other.rx.push_back(m);
  }
  return PCAN_ERROR_OK;
}

} // namespace

FAKE_EXPORT TPCANStatus PCAN_CALL
CAN_Initialize(TPCANHandle h, TPCANBaudrate btr, TPCANType, uint32_t, uint16_t)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  Channel *c = channel(h);
  if (!c) {
    return PCAN_ERROR_ILLHW;
  }
  if (c->init) {
    return 0x00400; // PCAN_ERROR_HWINUSE
  }
  *c      = Channel{ true, false, btr, "", 0, 0, 0, c->inits + 1, {} };
  return PCAN_ERROR_OK;
}

FAKE_EXPORT TPCANStatus PCAN_CALL
CAN_InitializeFD(TPCANHandle h, char *timing)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  Channel *c = channel(h);
  if (!c) {
    return PCAN_ERROR_ILLHW;
  }
  if (c->init) {
    return 0x00400;
  }
  if ((nullptr == timing) || (nullptr == std::strstr(timing, "f_clock="))) {
    return PCAN_ERROR_ILLPARAMVAL;
  }
  *c = Channel{ true, true, 0, timing, 0, 0, 0, c->inits + 1, {} };
  return PCAN_ERROR_OK;
}

FAKE_EXPORT TPCANStatus PCAN_CALL
CAN_Uninitialize(TPCANHandle h)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  Channel *c = channel(h);
  if (!c) {
    return PCAN_ERROR_ILLHW;
  }
  c->init = false;
  c->rx.clear();
  return PCAN_ERROR_OK;
}

FAKE_EXPORT TPCANStatus PCAN_CALL
CAN_Reset(TPCANHandle h)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  Channel *c = channel(h);
  if (!c || !c->init) {
    return INITIALIZE;
  }
  c->rx.clear();
  return PCAN_ERROR_OK;
}

FAKE_EXPORT TPCANStatus PCAN_CALL
CAN_GetStatus(TPCANHandle h)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  Channel *c = channel(h);
  if (!c || !c->init) {
    return INITIALIZE;
  }
  return c->status;
}

FAKE_EXPORT TPCANStatus PCAN_CALL
CAN_Read(TPCANHandle h, TPCANMsg *msg, TPCANTimestamp *ts)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  Channel *c = channel(h);
  if (!c || !c->init) {
    return INITIALIZE;
  }
  if (c->fd) {
    return ILLOPERATION;
  }
  if (c->rx.empty()) {
    return PCAN_ERROR_QRCVEMPTY;
  }
  const TPCANMsgFD m = c->rx.front();
  c->rx.pop_front();
  std::memset(msg, 0, sizeof(*msg));
  msg->ID      = m.ID;
  msg->MSGTYPE = m.MSGTYPE;
  msg->LEN     = m.DLC;
  std::memcpy(msg->DATA, m.DATA, 8);
  if (ts) {
    std::memset(ts, 0, sizeof(*ts));
  }
  return PCAN_ERROR_OK;
}

FAKE_EXPORT TPCANStatus PCAN_CALL
CAN_ReadFD(TPCANHandle h, TPCANMsgFD *msg, TPCANTimestampFD *ts)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  Channel *c = channel(h);
  if (!c || !c->init) {
    return INITIALIZE;
  }
  if (!c->fd) {
    return ILLOPERATION;
  }
  if (c->rx.empty()) {
    return PCAN_ERROR_QRCVEMPTY;
  }
  *msg = c->rx.front();
  c->rx.pop_front();
  if (ts) {
    *ts = 0;
  }
  return PCAN_ERROR_OK;
}

FAKE_EXPORT TPCANStatus PCAN_CALL
CAN_Write(TPCANHandle h, TPCANMsg *msg)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  Channel *c = channel(h);
  if (!c || !c->init) {
    return INITIALIZE;
  }
  if (c->fd || (msg->LEN > 8)) {
    return ILLOPERATION;
  }
  TPCANMsgFD m;
  std::memset(&m, 0, sizeof(m));
  m.ID      = msg->ID;
  m.MSGTYPE = msg->MSGTYPE;
  m.DLC     = msg->LEN;
  std::memcpy(m.DATA, msg->DATA, 8);
  return put(h, m);
}

FAKE_EXPORT TPCANStatus PCAN_CALL
CAN_WriteFD(TPCANHandle h, TPCANMsgFD *msg)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  Channel *c = channel(h);
  if (!c || !c->init) {
    return INITIALIZE;
  }
  if (!c->fd || (msg->DLC > 15) || (!(msg->MSGTYPE & PCAN_MESSAGE_FD) && (msg->DLC > 8))) {
    return ILLOPERATION;
  }
  return put(h, *msg);
}

FAKE_EXPORT TPCANStatus PCAN_CALL
CAN_SetValue(TPCANHandle h, TPCANParameter parameter, void *buffer, uint32_t length)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  Channel *c = channel(h);
  if (!c || !c->init) {
    return INITIALIZE;
  }
  if (length != sizeof(uint32_t)) {
    return PCAN_ERROR_ILLPARAMVAL;
  }
  const uint32_t value = *(const uint32_t *) buffer;
  if (PCAN_BUSOFF_AUTORESET == parameter) {
    c->autoReset = value;
  }
  else if (PCAN_LISTEN_ONLY == parameter) {
    c->listenOnly = value;
  }
  else {
    return 0x04000; // PCAN_ERROR_ILLPARAMTYPE
  }
  return PCAN_ERROR_OK;
}

FAKE_EXPORT TPCANStatus PCAN_CALL
CAN_GetErrorText(TPCANStatus, uint16_t, char *buffer)
{
  std::strcpy(buffer, "Fake PCAN error");
  return PCAN_ERROR_OK;
}

// --- For the test ---------------------------------------------------------

/// what: 0 open, 1 FD, 2 BTR0/BTR1, 3 bus off reset, 4 listen only, 5 opens
FAKE_EXPORT long
FakeGet(int ch, int what)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  const Channel &c = g_ch[ch & 1];
  switch (what) {
    case 0:
      return c.init;
    case 1:
      return c.fd;
    case 2:
      return c.btr;
    case 3:
      return (long) c.autoReset;
    case 4:
      return (long) c.listenOnly;
    case 5:
      return c.inits;
    default:
      return -1;
  }
}

/// The CAN FD bit rate string the channel was opened with
FAKE_EXPORT const char *
FakeTiming(int ch)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  static std::string copy;
  copy = g_ch[ch & 1].timing;
  return copy.c_str();
}

FAKE_EXPORT void
FakeSetStatus(int ch, uint32_t status)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  g_ch[ch & 1].status = status;
}

/// Put a PCAN status message in the receive queue of a channel
FAKE_EXPORT void
FakeInjectStatus(int ch)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  TPCANMsgFD m;
  std::memset(&m, 0, sizeof(m));
  m.ID      = 0x01;
  m.MSGTYPE = PCAN_MESSAGE_STATUS;
  m.DLC     = 4;
  g_ch[ch & 1].rx.push_back(m);
}
