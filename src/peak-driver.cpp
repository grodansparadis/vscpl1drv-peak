// peak-driver.cpp
//
// The driver object of the VSCP Level I (CANAL) driver for PEAK-System
// CAN interfaces.
// See peak-driver.h.
//
// This file is part of the VSCP (https://www.vscp.org)
//
// The MIT License (MIT)
//
// Copyright (C) 2000-2026 Ake Hedman, Grodans Paradis AB <info@grodansparadis.com>
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
//

#include "peak-driver.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <vector>

///////////////////////////////////////////////////////////////////////////////
// Helpers
//

// Split "a;b;c" into its parts (empty parts kept)
static std::vector<std::string>
splitConfig(const std::string &str)
{
  std::vector<std::string> parts;
  std::string part;
  std::istringstream in(str);
  while (std::getline(in, part, ';')) {
    // Trim white space
    size_t b = part.find_first_not_of(" \t\r\n");
    size_t e = part.find_last_not_of(" \t\r\n");
    parts.push_back((std::string::npos == b) ? std::string() : part.substr(b, e - b + 1));
  }
  return parts;
}

// Parse a decimal or 0x hex number. Empty gives the default.
static bool
parseNumber(const std::string &str, uint32_t def, uint32_t max, uint32_t &value)
{
  if (str.empty()) {
    value = def;
    return true;
  }
  char *end              = nullptr;
  unsigned long long val = std::strtoull(str.c_str(), &end, 0); // 0x.. = hex
  if ((nullptr == end) || ('\0' != *end) || (val > max)) {
    return false;
  }
  value = (uint32_t) val;
  return true;
}

///////////////////////////////////////////////////////////////////////////////
// CPeakDriver
//

CPeakDriver::CPeakDriver()
  : m_flags(0)
  , m_channel(pcan::PCAN_USBBUS1)
  , m_bitrate(PEAK_DEFAULT_BITRATE)
  , m_dataBitrate(PEAK_DEFAULT_DATA_BITRATE)
  , m_maxQueue(PEAK_DEFAULT_QUEUE_SIZE)
  , m_bOpen(false)
  , m_bRun(false)
  , m_filter(0)
  , m_mask(0)
  , m_api(nullptr)
  , m_busStatus(0)
{
  std::memset(&m_stat, 0, sizeof(m_stat));
  std::memset(&m_status, 0, sizeof(m_status));
}

CPeakDriver::~CPeakDriver()
{
  close();
}

/// A CANAL_BAUD_* code (1-9), kbit/s or bit/s as kbit/s (0 for an invalid value)
static uint32_t
toKbit(uint32_t bitrate)
{
  static const uint32_t canalCodes[] = { 0, 1000, 800, 500, 250, 125, 100, 50, 20, 10 };
  if ((bitrate >= CANAL_BAUD_1000) && (bitrate <= CANAL_BAUD_10)) {
    return canalCodes[bitrate];
  }
  if (bitrate >= 100000) {
    return (bitrate % 1000) ? 0 : bitrate / 1000;
  }
  return bitrate;
}

/// The SJA1000 bus timing (BTR0/BTR1) PCAN-Basic uses for a classic bit rate, 0 if none
static pcan::TPCANBaudrate
classicTiming(uint32_t kbit)
{
  switch (kbit) {
    case 5:
      return 0x7f7f;
    case 10:
      return 0x672f;
    case 20:
      return 0x532f;
    case 50:
      return 0x472f;
    case 100:
      return 0x432f;
    case 125:
      return 0x031c;
    case 250:
      return 0x011c;
    case 500:
      return 0x001c;
    case 800:
      return 0x0016;
    case 1000:
      return 0x0014;
    default:
      return 0;
  }
}

/// The CAN FD bit rate string of PCAN-Basic (80 MHz clock, as Qt), empty if none
static std::string
fdTiming(uint32_t kbit, uint32_t dataKbit)
{
  std::string nominal;
  switch (kbit) {
    case 125:
      nominal = "f_clock=80000000, nom_brp=40, nom_tseg1=12, nom_tseg2=3, nom_sjw=1";
      break;
    case 250:
      nominal = "f_clock=80000000, nom_brp=20, nom_tseg1=12, nom_tseg2=3, nom_sjw=1";
      break;
    case 500:
      nominal = "f_clock=80000000, nom_brp=10, nom_tseg1=12, nom_tseg2=3, nom_sjw=1";
      break;
    case 1000:
      nominal = "f_clock=80000000, nom_brp=10, nom_tseg1=5, nom_tseg2=2, nom_sjw=1";
      break;
    default:
      return std::string();
  }
  switch (dataKbit) {
    case 2000:
      return nominal + ", data_brp=4, data_tseg1=7, data_tseg2=2, data_sjw=1";
    case 4000:
      return nominal + ", data_brp=2, data_tseg1=7, data_tseg2=2, data_sjw=1";
    case 8000:
      return nominal + ", data_brp=1, data_tseg1=7, data_tseg2=2, data_sjw=1";
    case 10000:
      return nominal + ", data_brp=1, data_tseg1=5, data_tseg2=2, data_sjw=1";
    default:
      return std::string();
  }
}

bool
CPeakDriver::parseConfig(const char *config)
{
  std::vector<std::string> parts = splitConfig((nullptr == config) ? "" : config);
  parts.resize(5); // Missing parts are empty, i.e. defaults

  m_channel = parts[0].empty() ? pcan::PCAN_USBBUS1 : pcan::channelFromName(parts[0]);
  if (0 == m_channel) {
    setError(CANAL_ERROR_PARAMETER, "Invalid channel, usb0 - usb15, pci0 - pci15 or lan0 - lan15 (part 1 of the configuration)");
    return false;
  }

  uint32_t bitrate, dataBitrate;
  if (!parseNumber(parts[1], PEAK_DEFAULT_BITRATE, 0xffffffff, bitrate) ||
      !parseNumber(parts[2], PEAK_DEFAULT_DATA_BITRATE, 0xffffffff, dataBitrate)) {
    setError(CANAL_ERROR_PARAMETER, "Invalid bit rate (part 2 or 3 of the configuration)");
    return false;
  }
  m_bitrate     = toKbit(bitrate);
  m_dataBitrate = (dataBitrate >= 100000) ? dataBitrate / 1000 : dataBitrate;
  if (isFd()) {
    if (fdTiming(m_bitrate, m_dataBitrate).empty()) {
      setError(CANAL_ERROR_PARAMETER, "Invalid CAN FD bit rates: 125, 250, 500 or 1000 kbit/s with a data bit rate "
                                      "of 2000, 4000, 8000 or 10000 kbit/s (parts 2 and 3 of the configuration)");
      return false;
    }
  }
  else if (0 == classicTiming(m_bitrate)) {
    setError(CANAL_ERROR_PARAMETER,
             "Invalid bit rate, 5, 10, 20, 50, 100, 125, 250, 500, 800 or 1000 kbit/s (part 2 of the configuration)");
    return false;
  }

  m_library = parts[3];

  uint32_t queue;
  if (!parseNumber(parts[4], PEAK_DEFAULT_QUEUE_SIZE, 1000000, queue) || (0 == queue)) {
    setError(CANAL_ERROR_PARAMETER, "Invalid receive queue size (part 5 of the configuration)");
    return false;
  }
  m_maxQueue = queue;
  return true;
}

int
CPeakDriver::open(const char *config, unsigned long flags)
{
  if (m_bOpen) {
    return CANAL_ERROR_INIT_READY;
  }

  m_flags = flags;
  if (!parseConfig(config)) {
    return CANAL_ERROR_PARAMETER;
  }

  m_start = std::chrono::steady_clock::now();
  if (!hwOpen()) {
    return CANAL_ERROR_HARDWARE; // hwOpen() set the error
  }

  m_bRun   = true;
  m_worker = std::thread(&CPeakDriver::workerThread, this);
  m_bOpen  = true;

  std::lock_guard<std::mutex> lock(m_mutex);
  m_status.channel_status = CANAL_STATUS_ACTIVE;
  return CANAL_ERROR_SUCCESS;
}

void
CPeakDriver::close(void)
{
  if (!m_bRun && !m_worker.joinable()) {
    return;
  }

  m_bRun = false;
  m_hwCv.notify_all();
  if (m_worker.joinable()) {
    m_worker.join();
  }
  hwClose();
  m_bOpen = false;

  // Wake blocking receivers so they can return
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_status.channel_status = CANAL_STATUS_STOPPED;
  }
  m_cv.notify_all();
}

int
CPeakDriver::send(const canalMsgFD &msg, uint32_t /*timeout*/)
{
  if (!m_bOpen) {
    return CANAL_ERROR_NOT_OPEN;
  }

  const bool fdFrame = (msg.flags & CANAL_IDFLAG_FD);
  if (fdFrame && !isFd()) {
    return CANAL_ERROR_FD_SUPPORT;
  }
  if (fdFrame) {
    // CAN FD has these lengths only
    static const uint8_t fdSizes[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 16, 20, 24, 32, 48, 64 };
    bool ok = false;
    for (uint8_t n : fdSizes) {
      ok = ok || (n == msg.sizeData);
    }
    if (!ok) {
      return CANAL_ERROR_MTU;
    }
  }
  else if (msg.sizeData > 8) {
    return CANAL_ERROR_MTU;
  }
  const uint32_t maxId = (msg.flags & CANAL_IDFLAG_EXTENDED) ? CAN_MAX_EXTENDED_ID : CAN_MAX_STANDARD_ID;
  if (msg.id > maxId) {
    return CANAL_ERROR_CAN_ID;
  }

  int rv = hwWrite(msg);
  if (CANAL_ERROR_SUCCESS == rv) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_stat.cntTransmitFrames++;
    m_stat.cntTransmitData += msg.sizeData;
  }
  return rv;
}

void
CPeakDriver::addReceived(const canalMsgFD &msgIn)
{
  canalMsgFD msg = msgIn;

  // The filter is applied to the id. A mask bit set to one means that
  // bit must be equal to the filter bit. Mask 0 lets everything through.
  if ((msg.id ^ m_filter) & m_mask) {
    return;
  }

  // Time stamp in microseconds (wraps after ~71 minutes, as in CANAL)
  msg.timestamp = (uint32_t) std::chrono::duration_cast<std::chrono::microseconds>(
                    std::chrono::steady_clock::now() - m_start)
                    .count();

  {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_queue.size() >= m_maxQueue) {
      m_stat.cntOverruns++;
      m_status.channel_status |= CANAL_STATUS_RECIVE_BUFFER_FULL;
      return;
    }
    m_status.channel_status &= ~CANAL_STATUS_RECIVE_BUFFER_FULL;
    m_queue.push_back(msg);
    m_stat.cntReceiveFrames++;
    m_stat.cntReceiveData += msg.sizeData;
  }
  m_cv.notify_one();
}

int
CPeakDriver::receive(canalMsgFD &msg, bool fd, bool block, uint32_t timeout)
{
  std::unique_lock<std::mutex> lock(m_mutex);

  // Classic callers do not get FD frames: drop them from the head
  auto dropFd = [&]() {
    if (!fd) {
      while (!m_queue.empty() && (m_queue.front().flags & CANAL_IDFLAG_FD)) {
        m_queue.pop_front();
      }
    }
  };

  dropFd();
  if (m_queue.empty()) {
    if (!block) {
      return m_bOpen ? CANAL_ERROR_FIFO_EMPTY : CANAL_ERROR_NOT_OPEN;
    }
    auto ready = [&]() {
      dropFd();
      return !m_queue.empty() || !m_bOpen;
    };
    if (CANAL_BLOCK_FOREVER == timeout) {
      m_cv.wait(lock, ready);
    }
    else if (!m_cv.wait_for(lock, std::chrono::milliseconds(timeout), ready)) {
      return CANAL_ERROR_TIMEOUT;
    }
    if (m_queue.empty()) {
      return CANAL_ERROR_NOT_OPEN; // Closed while waiting
    }
  }

  msg = m_queue.front();
  m_queue.pop_front();
  return CANAL_ERROR_SUCCESS;
}

int
CPeakDriver::dataAvailable(bool fd)
{
  std::lock_guard<std::mutex> lock(m_mutex);
  if (fd) {
    return (int) m_queue.size();
  }
  int count = 0;
  for (const auto &m : m_queue) {
    if (!(m.flags & CANAL_IDFLAG_FD)) {
      count++;
    }
  }
  return count;
}

void
CPeakDriver::setFilter(uint32_t filter)
{
  m_filter = filter;
}

void
CPeakDriver::setMask(uint32_t mask)
{
  m_mask = mask;
}

int
CPeakDriver::setBaudrate(uint32_t baudrate)
{
  if (!m_bOpen) {
    return CANAL_ERROR_NOT_OPEN;
  }
  return hwSetBaudrate(baudrate);
}

void
CPeakDriver::getStatus(canalStatus &status)
{
  std::lock_guard<std::mutex> lock(m_mutex);
  status = m_status;
}

void
CPeakDriver::getStatistics(canalStatistics &statistics)
{
  std::lock_guard<std::mutex> lock(m_mutex);
  statistics = m_stat;
}

void
CPeakDriver::setError(unsigned long code, const std::string &text)
{
  std::lock_guard<std::mutex> lock(m_mutex);
  m_status.lasterrorcode    = code;
  m_status.lasterrorsubcode = 0;
  std::strncpy(m_status.lasterrorstr, text.c_str(), sizeof(m_status.lasterrorstr) - 1);
  m_status.lasterrorstr[sizeof(m_status.lasterrorstr) - 1] = '\0';
}

void
CPeakDriver::workerThread(void)
{
  canalMsgFD msg;
  while (m_bRun) {
    std::memset(&msg, 0, sizeof(msg));
    if (hwRead(msg, 100)) {
      addReceived(msg);
    }
  }
}

///////////////////////////////////////////////////////////////////////////////
//                                HARDWARE
//
// A PCAN channel through the PCAN-Basic library, which is loaded at run
// time (pcan-lib.cpp). hwRead() polls the library's receive queue.
///////////////////////////////////////////////////////////////////////////////

/*!
  Open the channel with a bit rate (and the data bit rate for CAN FD) and
  set the bus off reset and listen only. Called with m_hwMutex held, or
  from hwOpen() before the driver runs.
*/
pcan::TPCANStatus
CPeakDriver::hwInit(const pcan::Api *api, uint32_t kbit)
{
  pcan::TPCANStatus rv;
  if (isFd()) {
    std::string timing = fdTiming(kbit, m_dataBitrate);
    rv                 = api->CAN_InitializeFD(m_channel, &timing[0]);
  }
  else {
    rv = api->CAN_Initialize(m_channel, classicTiming(kbit), 0, 0, 0);
  }
  if (pcan::PCAN_ERROR_OK != rv) {
    return rv;
  }

  uint32_t value = (m_flags & PEAK_FLAG_NO_BUSOFF_RESET) ? pcan::PCAN_PARAMETER_OFF : pcan::PCAN_PARAMETER_ON;
  api->CAN_SetValue(m_channel, pcan::PCAN_BUSOFF_AUTORESET, &value, sizeof(value));

  if (m_flags & PEAK_FLAG_LISTEN_ONLY) {
    value = pcan::PCAN_PARAMETER_ON;
    rv    = api->CAN_SetValue(m_channel, pcan::PCAN_LISTEN_ONLY, &value, sizeof(value));
    if (pcan::PCAN_ERROR_OK != rv) {
      api->CAN_Uninitialize(m_channel);
      return rv;
    }
  }
  return pcan::PCAN_ERROR_OK;
}

bool
CPeakDriver::hwOpen(void)
{
  std::string err;
  const pcan::Api *api = pcan::acquire(m_library, err);
  if (nullptr == api) {
    setError(CANAL_ERROR_LIBRARY, err);
    return false;
  }

  if (isFd() && ((nullptr == api->CAN_InitializeFD) || (nullptr == api->CAN_ReadFD) || (nullptr == api->CAN_WriteFD))) {
    setError(CANAL_ERROR_FD_SUPPORT, "The PCAN-Basic library has no CAN FD functions");
    pcan::release();
    return false;
  }

  const pcan::TPCANStatus rv = hwInit(api, m_bitrate);
  if (pcan::PCAN_ERROR_OK != rv) {
    setError(CANAL_ERROR_HARDWARE, "Unable to open the PCAN channel: " + pcan::errorText(rv));
    pcan::release();
    return false;
  }

  std::lock_guard<std::mutex> lock(m_hwMutex);
  m_api        = api;
  m_busStatus  = 0;
  m_nextStatus = std::chrono::steady_clock::now();
  return true;
}

void
CPeakDriver::hwClose(void)
{
  const pcan::Api *api;
  {
    std::lock_guard<std::mutex> lock(m_hwMutex);
    api   = m_api;
    m_api = nullptr;
  }
  if (nullptr == api) {
    return;
  }
  api->CAN_Uninitialize(m_channel);
  pcan::release();
}

int
CPeakDriver::hwWrite(const canalMsgFD &msg)
{
  if (m_flags & PEAK_FLAG_LISTEN_ONLY) {
    return CANAL_ERROR_NOT_SUPPORTED;
  }

  uint8_t type = (msg.flags & CANAL_IDFLAG_EXTENDED) ? pcan::PCAN_MESSAGE_EXTENDED : pcan::PCAN_MESSAGE_STANDARD;
  if (msg.flags & CANAL_IDFLAG_RTR) {
    type |= pcan::PCAN_MESSAGE_RTR;
  }

  std::lock_guard<std::mutex> lock(m_hwMutex);
  if (nullptr == m_api) {
    return CANAL_ERROR_NOT_OPEN;
  }

  pcan::TPCANStatus rv;
  if (isFd()) {
    // An FD channel sends all frames with CAN_WriteFD
    pcan::TPCANMsgFD tx;
    std::memset(&tx, 0, sizeof(tx));
    tx.ID = msg.id;
    if (msg.flags & CANAL_IDFLAG_FD) {
      type |= pcan::PCAN_MESSAGE_FD;
      if (msg.flags & CANAL_IDFLAG_BRS) {
        type |= pcan::PCAN_MESSAGE_BRS;
      }
    }
    tx.MSGTYPE = type;
    tx.DLC     = pcan::lengthToDlc(msg.sizeData);
    if (!(msg.flags & CANAL_IDFLAG_RTR)) {
      std::memcpy(tx.DATA, msg.data, msg.sizeData);
    }
    rv = m_api->CAN_WriteFD(m_channel, &tx);
  }
  else {
    pcan::TPCANMsg tx;
    std::memset(&tx, 0, sizeof(tx));
    tx.ID      = msg.id;
    tx.MSGTYPE = type;
    tx.LEN     = msg.sizeData;
    if (!(msg.flags & CANAL_IDFLAG_RTR)) {
      std::memcpy(tx.DATA, msg.data, msg.sizeData);
    }
    rv = m_api->CAN_Write(m_channel, &tx);
  }

  if (rv & (pcan::PCAN_ERROR_QXMTFULL | pcan::PCAN_ERROR_XMTFULL)) {
    return CANAL_ERROR_TRM_FULL;
  }
  if (rv & pcan::PCAN_ERROR_BUSOFF) {
    return CANAL_ERROR_BUS_OFF;
  }
  if (pcan::PCAN_ERROR_OK != (rv & ~(pcan::PCAN_ERROR_BUSLIGHT | pcan::PCAN_ERROR_BUSHEAVY | pcan::PCAN_ERROR_BUSPASSIVE))) {
    return CANAL_ERROR_HARDWARE;
  }
  return CANAL_ERROR_SUCCESS;
}

// Called with m_hwMutex held
void
CPeakDriver::hwUpdateStatus(void)
{
  const pcan::TPCANStatus st = m_api->CAN_GetStatus(m_channel);
  const pcan::TPCANStatus busBits =
    st & (pcan::PCAN_ERROR_BUSLIGHT | pcan::PCAN_ERROR_BUSHEAVY | pcan::PCAN_ERROR_BUSPASSIVE | pcan::PCAN_ERROR_BUSOFF);

  unsigned long bus = CANAL_STATUS_ACTIVE;
  if (busBits & pcan::PCAN_ERROR_BUSOFF) {
    bus = CANAL_STATUS_BUS_OFF;
  }
  else if (busBits & pcan::PCAN_ERROR_BUSPASSIVE) {
    bus = CANAL_STATUS_PASSIVE;
  }
  else if (busBits & (pcan::PCAN_ERROR_BUSHEAVY | pcan::PCAN_ERROR_BUSLIGHT)) {
    bus = CANAL_STATUS_BUS_WARN;
  }

  const pcan::TPCANStatus added = busBits & ~m_busStatus;
  m_busStatus                   = busBits;

  std::lock_guard<std::mutex> lock(m_mutex);
  const unsigned long keep = CANAL_STATUS_RECIVE_BUFFER_FULL | CANAL_STATUS_TRANSMIT_BUFFER_FULL;
  m_status.channel_status  = (m_status.channel_status & keep) | bus;
  if (added & (pcan::PCAN_ERROR_BUSHEAVY | pcan::PCAN_ERROR_BUSLIGHT)) {
    m_stat.cntBusWarnings++;
  }
  if (added & pcan::PCAN_ERROR_BUSOFF) {
    m_stat.cntBusOff++;
  }
  if (st & (pcan::PCAN_ERROR_OVERRUN | pcan::PCAN_ERROR_QOVERRUN)) {
    m_stat.cntOverruns++;
  }
}

bool
CPeakDriver::hwRead(canalMsgFD &msg, uint32_t timeout)
{
  const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout);

  while (m_bRun) {
    {
      std::lock_guard<std::mutex> lock(m_hwMutex);
      if (nullptr == m_api) {
        return false;
      }

      const auto now = std::chrono::steady_clock::now();
      if (now >= m_nextStatus) {
        m_nextStatus = now + std::chrono::milliseconds(250);
        hwUpdateStatus();
      }

      for (;;) {
        uint32_t id;
        uint8_t type, length;
        const uint8_t *data;
        pcan::TPCANMsgFD fd;
        pcan::TPCANMsg classic;
        pcan::TPCANStatus rv;
        if (isFd()) {
          pcan::TPCANTimestampFD ts = 0;
          std::memset(&fd, 0, sizeof(fd));
          rv     = m_api->CAN_ReadFD(m_channel, &fd, &ts);
          id     = fd.ID;
          type   = fd.MSGTYPE;
          length = pcan::dlcToLength(fd.DLC);
          data   = fd.DATA;
        }
        else {
          pcan::TPCANTimestamp ts;
          std::memset(&classic, 0, sizeof(classic));
          rv     = m_api->CAN_Read(m_channel, &classic, &ts);
          id     = classic.ID;
          type   = classic.MSGTYPE;
          length = (classic.LEN > 8) ? 8 : classic.LEN;
          data   = classic.DATA;
        }
        if (pcan::PCAN_ERROR_OK != rv) {
          break; // PCAN_ERROR_QRCVEMPTY or an error: wait
        }
        if (type & pcan::PCAN_MESSAGE_STATUS) {
          m_nextStatus = std::chrono::steady_clock::now(); // The bus state changed
          continue;
        }

        msg.flags = 0;
        if (type & pcan::PCAN_MESSAGE_EXTENDED) {
          msg.flags |= CANAL_IDFLAG_EXTENDED;
        }
        if (type & pcan::PCAN_MESSAGE_RTR) {
          msg.flags |= CANAL_IDFLAG_RTR;
        }
        if (type & pcan::PCAN_MESSAGE_FD) {
          msg.flags |= CANAL_IDFLAG_FD;
          if (type & pcan::PCAN_MESSAGE_BRS) {
            msg.flags |= CANAL_IDFLAG_BRS;
          }
          if (type & pcan::PCAN_MESSAGE_ESI) {
            msg.flags |= CANAL_IDFLAG_ESI;
          }
        }
        else if (length > 8) {
          length = 8;
        }
        msg.id       = id & ((msg.flags & CANAL_IDFLAG_EXTENDED) ? CAN_MAX_EXTENDED_ID : CAN_MAX_STANDARD_ID);
        msg.sizeData = length;
        if (!(msg.flags & CANAL_IDFLAG_RTR)) {
          std::memcpy(msg.data, data, length);
        }
        return true;
      }
    }

    // Nothing there: wait a little (close() wakes us)
    const auto now = std::chrono::steady_clock::now();
    if (now >= end) {
      return false;
    }
    std::unique_lock<std::mutex> lock(m_hwMutex);
    const auto wake = std::min(end, now + std::chrono::milliseconds(2));
    m_hwCv.wait_until(lock, wake, [&]() { return !m_bRun; });
  }
  return false;
}

int
CPeakDriver::hwSetBaudrate(uint32_t baudrate)
{
  // PCAN-Basic takes the bit rate when the channel is opened: open it again
  const uint32_t kbit = toKbit(baudrate);
  if (isFd() ? fdTiming(kbit, m_dataBitrate).empty() : (0 == classicTiming(kbit))) {
    return CANAL_ERROR_BAUDRATE;
  }

  std::lock_guard<std::mutex> lock(m_hwMutex);
  if (nullptr == m_api) {
    return CANAL_ERROR_NOT_OPEN;
  }
  m_api->CAN_Uninitialize(m_channel);
  if (pcan::PCAN_ERROR_OK != hwInit(m_api, kbit)) {
    hwInit(m_api, m_bitrate); // Back to the old bit rate
    return CANAL_ERROR_BAUDRATE;
  }
  m_bitrate = kbit;
  return CANAL_ERROR_SUCCESS;
}
