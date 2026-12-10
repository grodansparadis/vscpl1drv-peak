// pcan-lib.cpp
//
// The PCAN-Basic API loaded at run time. See pcan-lib.h.
//
// This file is part of the VSCP (https://www.vscp.org)
// SPDX-License-Identifier: MIT
// Copyright (C) 2000-2026 Ake Hedman, Grodans Paradis AB <info@grodansparadis.com>
//

#include "pcan-lib.h"

#include "dynlib.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <vector>

namespace pcan {

namespace {

std::mutex g_mutex;
CDynLib g_lib;
Api g_api;
int g_users = 0;

std::vector<std::string>
defaultNames(void)
{
#if defined(_WIN32)
  return { "PCANBasic.dll" };
#elif defined(__APPLE__)
  return { "libPCBUSB.dylib", "/usr/local/lib/libPCBUSB.dylib" };
#else
  return { "libpcanbasic.so" };
#endif
}

bool
resolveAll(std::string &err)
{
  bool ok = true;
#define PC_RESOLVE(f)                                                                                                  \
  if (!g_lib.resolve(#f, g_api.f)) {                                                                                   \
    err += std::string(#f) + " ";                                                                                      \
    ok = false;                                                                                                        \
  }
  PC_RESOLVE(CAN_Initialize)
  PC_RESOLVE(CAN_Uninitialize)
  PC_RESOLVE(CAN_Reset)
  PC_RESOLVE(CAN_GetStatus)
  PC_RESOLVE(CAN_Read)
  PC_RESOLVE(CAN_Write)
  PC_RESOLVE(CAN_SetValue)
  PC_RESOLVE(CAN_GetErrorText)
#undef PC_RESOLVE
  g_lib.resolve("CAN_InitializeFD", g_api.CAN_InitializeFD);
  g_lib.resolve("CAN_ReadFD", g_api.CAN_ReadFD);
  g_lib.resolve("CAN_WriteFD", g_api.CAN_WriteFD);
  if (!ok) {
    err = "The PCAN-Basic library " + g_lib.name() + " does not have: " + err;
  }
  return ok;
}

} // namespace

const Api *
acquire(const std::string &path, std::string &err)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  if (0 == g_users) {
    std::vector<std::string> names = path.empty() ? defaultNames() : std::vector<std::string>{ path };
    if (!g_lib.load(names, err)) {
      err = "Unable to load the PCAN-Basic library: " + err;
      return nullptr;
    }
    if (!resolveAll(err)) {
      g_lib.unload();
      return nullptr;
    }
  }
  g_users++;
  return &g_api;
}

void
release(void)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  if ((g_users > 0) && (0 == --g_users)) {
    g_lib.unload();
  }
}

std::string
errorText(TPCANStatus status)
{
  char hex[16];
  std::snprintf(hex, sizeof(hex), "0x%05x", (unsigned) status);
  char text[256] = { 0 };
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    if ((g_users > 0) && (nullptr != g_api.CAN_GetErrorText) &&
        (PCAN_ERROR_OK == g_api.CAN_GetErrorText(status, 0x09, text)) && text[0]) {
      return std::string(text) + " (" + hex + ")";
    }
  }
  return std::string("PCAN error ") + hex;
}

TPCANHandle
channelFromName(const std::string &nameIn)
{
  std::string name;
  for (char c : nameIn) {
    name += (char) std::tolower((unsigned char) c);
  }
  struct Bus {
    const char *prefix;
    TPCANHandle first;  // Channel 1
    TPCANHandle ninth;  // Channel 9
  };
  static const Bus buses[] = { { "usb", 0x51, 0x509 }, { "pci", 0x41, 0x409 }, { "lan", 0x801, 0x809 } };
  for (const Bus &b : buses) {
    if (0 == name.compare(0, 3, b.prefix)) {
      const std::string num = name.substr(3);
      if (num.empty() || (std::string::npos != num.find_first_not_of("0123456789")) || (num.size() > 2)) {
        return 0;
      }
      const int n = std::atoi(num.c_str()); // 0-based, as in Qt
      if (n < 8) {
        return (TPCANHandle) (b.first + n);
      }
      if (n < 16) {
        return (TPCANHandle) (b.ninth + (n - 8));
      }
      return 0;
    }
  }
  // A handle as a number
  char *end               = nullptr;
  const unsigned long val = std::strtoul(name.c_str(), &end, 0);
  if (!name.empty() && (nullptr != end) && ('\0' == *end) && (val > 0) && (val <= 0xffff)) {
    return (TPCANHandle) val;
  }
  return 0;
}

uint8_t
dlcToLength(uint8_t dlc)
{
  static const uint8_t lengths[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 16, 20, 24, 32, 48, 64 };
  return lengths[dlc & 0x0f];
}

uint8_t
lengthToDlc(uint8_t length)
{
  for (uint8_t dlc = 0; dlc < 16; dlc++) {
    if (dlcToLength(dlc) >= length) {
      return dlc;
    }
  }
  return 15;
}

} // namespace pcan
