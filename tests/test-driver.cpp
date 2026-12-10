// test-driver.cpp
//
// Tests the built driver the way a host uses it: the shared library is
// loaded at run time and the CANAL functions are looked up by name.
//
//   test-driver path/to/vscpl1drv-peak.so path/to/fake-pcanbasic.so
//
// The driver is pointed at fake-pcanbasic, a stand-in for the PCAN-Basic
// library whose channels usb0 and usb1 are wired together.
//
// Run by ctest. Exit status 0 when all checks pass.
//
// This file is part of the VSCP (https://www.vscp.org)
// SPDX-License-Identifier: MIT
// Copyright (C) 2000-2026 Ake Hedman, Grodans Paradis AB <info@grodansparadis.com>
//

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#define CALLCONV __stdcall
#else
#include <dlfcn.h>
#define CALLCONV
#endif

#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>

#include <canal.h>

#include <cstdint>

// The CANAL functions as the host sees them
typedef long(CALLCONV *fnOpen)(const char *, unsigned long);
typedef int(CALLCONV *fnClose)(long);
typedef unsigned long(CALLCONV *fnGetLevel)(long);
typedef int(CALLCONV *fnSend)(long, PCANALMSG);
typedef int(CALLCONV *fnBlockingSend)(long, PCANALMSG, unsigned long);
typedef int(CALLCONV *fnReceive)(long, PCANALMSG);
typedef int(CALLCONV *fnBlockingReceive)(long, PCANALMSG, unsigned long);
typedef int(CALLCONV *fnDataAvailable)(long);
typedef int(CALLCONV *fnGetStatus)(long, PCANALSTATUS);
typedef int(CALLCONV *fnGetStatistics)(long, PCANALSTATISTICS);
typedef int(CALLCONV *fnSetUlong)(long, unsigned long);
typedef unsigned long(CALLCONV *fnGetUlong)(void);
typedef const char *(CALLCONV *fnGetString)(void);
typedef int(CALLCONV *fnSendFD)(long, PCANALMSGFD);
typedef int(CALLCONV *fnReceiveFD)(long, PCANALMSGFD);
typedef int(CALLCONV *fnBlockingReceiveFD)(long, PCANALMSGFD, unsigned long);

static int g_failed = 0;
static int g_checks = 0;

#define CHECK(cond)                                                                                                    \
  do {                                                                                                                 \
    g_checks++;                                                                                                        \
    if (!(cond)) {                                                                                                     \
      g_failed++;                                                                                                      \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                                                      \
    }                                                                                                                  \
  } while (0)

struct Api {
  fnOpen open;
  fnClose close;
  fnGetLevel getLevel;
  fnSend send;
  fnBlockingSend blockingSend;
  fnReceive receive;
  fnBlockingReceive blockingReceive;
  fnDataAvailable dataAvailable;
  fnGetStatus getStatus;
  fnGetStatistics getStatistics;
  fnSetUlong setFilter;
  fnSetUlong setMask;
  fnSetUlong setBaudrate;
  fnGetUlong getVersion;
  fnGetUlong getDllVersion;
  fnGetString getVendor;
  fnGetString getDriverInfo;
  fnSendFD sendFD;
  fnReceiveFD receiveFD;
  fnBlockingReceiveFD blockingReceiveFD;
};

#ifdef _WIN32
static HMODULE g_lib;
static void *
sym(const char *name)
{
  return (void *) GetProcAddress(g_lib, name);
}
#else
static void *g_lib;
static void *
sym(const char *name)
{
  return dlsym(g_lib, name);
}
#endif

template<typename T>
static bool
load(T &fn, const char *name)
{
  fn = (T) sym(name);
  if (nullptr == fn) {
    std::printf("FAIL: the driver does not export %s\n", name);
    g_failed++;
    return false;
  }
  return true;
}

static canalMsg
frame(unsigned long id, unsigned char n, unsigned long flags = CANAL_IDFLAG_STANDARD)
{
  canalMsg m;
  std::memset(&m, 0, sizeof(m));
  m.flags    = flags;
  m.id       = id;
  m.sizeData = n;
  for (unsigned char i = 0; i < n; i++) {
    m.data[i] = (unsigned char) (0x10 + i);
  }
  return m;
}

int
main(int argc, char **argv)
{
  if (argc < 3) {
    std::printf("Usage: %s path-to-driver path-to-fake-pcanbasic\n", argv[0]);
    return 2;
  }

#ifdef _WIN32
  g_lib = LoadLibraryA(argv[1]);
#else
  g_lib = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
#endif
  if (!g_lib) {
    std::printf("FAIL: unable to load %s\n", argv[1]);
    return 1;
  }

  Api a;
  bool ok = load(a.open, "CanalOpen") & load(a.close, "CanalClose") & load(a.getLevel, "CanalGetLevel") &
            load(a.send, "CanalSend") & load(a.blockingSend, "CanalBlockingSend") &
            load(a.receive, "CanalReceive") & load(a.blockingReceive, "CanalBlockingReceive") &
            load(a.dataAvailable, "CanalDataAvailable") & load(a.getStatus, "CanalGetStatus") &
            load(a.getStatistics, "CanalGetStatistics") & load(a.setFilter, "CanalSetFilter") &
            load(a.setMask, "CanalSetMask") & load(a.setBaudrate, "CanalSetBaudrate") &
            load(a.getVersion, "CanalGetVersion") & load(a.getDllVersion, "CanalGetDllVersion") &
            load(a.getVendor, "CanalGetVendorString") & load(a.getDriverInfo, "CanalGetDriverInfo") &
            load(a.sendFD, "CanalSendFD") & load(a.receiveFD, "CanalReceiveFD") &
            load(a.blockingReceiveFD, "CanalBlockingReceiveFD");
  if (!ok) {
    return 1;
  }

  // --- Information ---------------------------------------------------------
  CHECK((a.getVersion() >> 24) == CANAL_MAIN_VERSION);
  CHECK(((a.getVersion() >> 16) & 0xff) == CANAL_MINOR_VERSION);
  CHECK(a.getDllVersion() != 0);
  CHECK(std::strlen(a.getVendor()) > 0);
  CHECK(std::strstr(a.getDriverInfo(), "<config>") != nullptr);
  CHECK(std::strstr(a.getDriverInfo(), "<level>1</level>") != nullptr);

  // --- The fake PCAN-Basic library ----------------------------------------
  typedef long (*fnFakeGet)(int, int);
  typedef const char *(*fnFakeTiming)(int);
  typedef void (*fnFakeSetStatus)(int, uint32_t);
  typedef void (*fnFakeInjectStatus)(int);
  const std::string fake = argv[2];
#ifdef _WIN32
  HMODULE fakeLib = LoadLibraryA(fake.c_str());
  auto fakeSym    = [&](const char *n) { return (void *) GetProcAddress(fakeLib, n); };
#else
  void *fakeLib = dlopen(fake.c_str(), RTLD_NOW | RTLD_LOCAL);
  auto fakeSym  = [&](const char *n) { return dlsym(fakeLib, n); };
#endif
  if (!fakeLib) {
    std::printf("FAIL: unable to load %s\n", fake.c_str());
    return 1;
  }
  fnFakeGet fakeGet                   = (fnFakeGet) fakeSym("FakeGet");
  fnFakeTiming fakeTiming             = (fnFakeTiming) fakeSym("FakeTiming");
  fnFakeSetStatus fakeSetStatus       = (fnFakeSetStatus) fakeSym("FakeSetStatus");
  fnFakeInjectStatus fakeInjectStatus = (fnFakeInjectStatus) fakeSym("FakeInjectStatus");
  if (!fakeGet || !fakeTiming || !fakeSetStatus || !fakeInjectStatus) {
    std::printf("FAIL: %s is not the fake PCAN-Basic library\n", fake.c_str());
    return 1;
  }
  auto cfg = [&](const std::string &ch, const std::string &rate, const std::string &data = "") {
    return ch + ";" + rate + ";" + data + ";" + fake;
  };
  enum { OPEN = 0, FD = 1, BTR = 2, AUTORESET = 3, LISTENONLY = 4, OPENS = 5 };

  // --- Invalid configuration and handles -----------------------------------
  CHECK(a.open(cfg("usb16", "125").c_str(), 0) <= 0); // usb0 - usb15
  CHECK(a.open(cfg("xyz", "125").c_str(), 0) <= 0);
  CHECK(a.open(cfg("usb0", "300").c_str(), 0) <= 0);   // No such bit rate
  CHECK(a.open(cfg("usb0", "800", "2000").c_str(), 2) <= 0); // No 800 kbit/s for CAN FD
  CHECK(a.open(cfg("usb0", "500", "3000").c_str(), 2) <= 0); // No such data bit rate
  CHECK(a.open((cfg("usb0", "125") + ";0").c_str(), 0) <= 0); // Queue size 0
  CHECK(a.open(cfg("pci0", "125").c_str(), 0) <= 0);   // Not there
  CHECK(a.open("usb0;125;;no-such-library-here", 0) <= 0);
  CHECK(fakeGet(0, OPEN) == 0);
  canalMsg m = frame(0x100, 2);
  CHECK(a.send(9999, &m) == CANAL_ERROR_NOT_OPEN);
  CHECK(a.close(9999) == CANAL_ERROR_NOT_OPEN);

  // --- Classic CAN ---------------------------------------------------------
  long h1 = a.open(cfg("usb0", "125").c_str(), 0);
  long h2 = a.open(cfg("0x52", "250000").c_str(), 0); // usb1 as a handle
  CHECK((h1 > 0) && (h2 > 0));
  CHECK(fakeGet(0, OPEN) && fakeGet(1, OPEN));
  CHECK(!fakeGet(0, FD));
  CHECK(fakeGet(0, BTR) == 0x031c); // 125 kbit/s
  CHECK(fakeGet(1, BTR) == 0x011c); // 250 kbit/s
  CHECK(fakeGet(0, AUTORESET) == 1);
  CHECK(fakeGet(0, LISTENONLY) == 0);
  CHECK(a.getLevel(h1) == CANAL_LEVEL_STANDARD);

  canalMsg rx;
  CHECK(a.receive(h2, &rx) == CANAL_ERROR_FIFO_EMPTY);

  m = frame(0x123, 3);
  CHECK(a.send(h1, &m) == CANAL_ERROR_SUCCESS);
  CHECK(a.blockingReceive(h2, &rx, 1000) == CANAL_ERROR_SUCCESS);
  CHECK((rx.id == 0x123) && (rx.sizeData == 3) && !(rx.flags & CANAL_IDFLAG_EXTENDED));
  CHECK(0 == std::memcmp(rx.data, m.data, 3));

  m = frame(0x1abcdef, 8, CANAL_IDFLAG_EXTENDED);
  CHECK(a.blockingSend(h2, &m, 100) == CANAL_ERROR_SUCCESS);
  CHECK(a.blockingReceive(h1, &rx, 1000) == CANAL_ERROR_SUCCESS);
  CHECK((rx.id == 0x1abcdef) && (rx.flags & CANAL_IDFLAG_EXTENDED) && (rx.sizeData == 8));
  CHECK(0 == std::memcmp(rx.data, m.data, 8));

  m = frame(0x456, 4, CANAL_IDFLAG_RTR);
  CHECK(a.send(h1, &m) == CANAL_ERROR_SUCCESS);
  CHECK(a.blockingReceive(h2, &rx, 1000) == CANAL_ERROR_SUCCESS);
  CHECK((rx.id == 0x456) && (rx.flags & CANAL_IDFLAG_RTR) && (rx.sizeData == 4) && (rx.data[0] == 0));

  m = frame(0x800, 1);
  CHECK(a.send(h1, &m) == CANAL_ERROR_CAN_ID);
  m          = frame(0x100, 1);
  m.sizeData = 9;
  CHECK(a.send(h1, &m) == CANAL_ERROR_MTU);

  canalMsgFD fd;
  std::memset(&fd, 0, sizeof(fd));
  fd.flags    = CANAL_IDFLAG_FD;
  fd.id       = 0x10;
  fd.sizeData = 12;
  CHECK(a.sendFD(h1, &fd) == CANAL_ERROR_FD_SUPPORT); // Not opened for CAN FD

  // A PCAN status message is not a frame
  fakeInjectStatus(1);
  m = frame(0x124, 1);
  a.send(h1, &m);
  CHECK(a.blockingReceive(h2, &rx, 1000) == CANAL_ERROR_SUCCESS);
  CHECK(rx.id == 0x124);

  // --- Many frames in order ------------------------------------------------
  for (unsigned i = 0; i < 300; i++) {
    m         = frame(i & 0x7ff, 1);
    m.data[0] = (unsigned char) i;
    a.send(h1, &m);
  }
  bool inOrder = true;
  int got      = 0;
  for (unsigned i = 0; i < 300; i++) {
    if (a.blockingReceive(h2, &rx, 1000) != CANAL_ERROR_SUCCESS) {
      break;
    }
    got++;
    inOrder = inOrder && (rx.data[0] == (unsigned char) i);
  }
  CHECK(got == 300);
  CHECK(inOrder);

  // --- Filter and mask -----------------------------------------------------
  CHECK(a.setFilter(h2, 0x100) == CANAL_ERROR_SUCCESS);
  CHECK(a.setMask(h2, 0x7ff) == CANAL_ERROR_SUCCESS);
  m = frame(0x200, 1);
  a.send(h1, &m);
  m = frame(0x100, 1);
  a.send(h1, &m);
  CHECK(a.blockingReceive(h2, &rx, 1000) == CANAL_ERROR_SUCCESS);
  CHECK(rx.id == 0x100);
  CHECK(a.blockingReceive(h2, &rx, 100) == CANAL_ERROR_TIMEOUT);
  a.setMask(h2, 0);

  // --- Bit rate: the channel is opened again --------------------------------
  CHECK(a.setBaudrate(h1, CANAL_BAUD_500) == CANAL_ERROR_SUCCESS);
  CHECK(fakeGet(0, BTR) == 0x001c);
  CHECK(fakeGet(0, OPENS) == 2);
  CHECK(a.setBaudrate(h1, 1000000) == CANAL_ERROR_SUCCESS);
  CHECK(fakeGet(0, BTR) == 0x0014);
  CHECK(a.setBaudrate(h1, 300) == CANAL_ERROR_BAUDRATE);
  CHECK(fakeGet(0, BTR) == 0x0014);
  CHECK(fakeGet(0, OPEN) == 1);
  m = frame(0x77, 1);
  CHECK(a.send(h1, &m) == CANAL_ERROR_SUCCESS); // Still works
  CHECK(a.blockingReceive(h2, &rx, 1000) == CANAL_ERROR_SUCCESS);
  CHECK(rx.id == 0x77);

  // --- Bus status ----------------------------------------------------------
  canalStatus status;
  canalStatistics st;
  CHECK(a.getStatus(h2, &status) == CANAL_ERROR_SUCCESS);
  CHECK(status.channel_status & CANAL_STATUS_ACTIVE);
  fakeSetStatus(1, 0x00008); // PCAN_ERROR_BUSHEAVY (bus warning)
  std::this_thread::sleep_for(std::chrono::milliseconds(600));
  CHECK(a.getStatus(h2, &status) == CANAL_ERROR_SUCCESS);
  CHECK(status.channel_status & CANAL_STATUS_BUS_WARN);
  fakeSetStatus(1, 0x40000); // PCAN_ERROR_BUSPASSIVE
  std::this_thread::sleep_for(std::chrono::milliseconds(600));
  CHECK(a.getStatus(h2, &status) == CANAL_ERROR_SUCCESS);
  CHECK(status.channel_status & CANAL_STATUS_PASSIVE);
  fakeSetStatus(1, 0x00010); // PCAN_ERROR_BUSOFF
  std::this_thread::sleep_for(std::chrono::milliseconds(600));
  CHECK(a.getStatus(h2, &status) == CANAL_ERROR_SUCCESS);
  CHECK(status.channel_status & CANAL_STATUS_BUS_OFF);
  fakeSetStatus(1, 0);
  std::this_thread::sleep_for(std::chrono::milliseconds(600));
  CHECK(a.getStatus(h2, &status) == CANAL_ERROR_SUCCESS);
  CHECK(status.channel_status & CANAL_STATUS_ACTIVE);
  CHECK(a.getStatistics(h2, &st) == CANAL_ERROR_SUCCESS);
  CHECK(st.cntBusWarnings == 1);
  CHECK(st.cntBusOff == 1);
  CHECK(a.getStatistics(h1, &st) == CANAL_ERROR_SUCCESS);
  CHECK(st.cntTransmitFrames == 1 + 1 + 1 + 300 + 2 + 1);

  // --- Close while another thread is blocked in a receive ------------------
  int blockedRv = -1;
  std::thread t([&]() {
    canalMsg msg;
    blockedRv = a.blockingReceive(h2, &msg, 0); // Forever
  });
  std::this_thread::sleep_for(std::chrono::milliseconds(200));
  CHECK(a.close(h2) == CANAL_ERROR_SUCCESS);
  t.join();
  CHECK(blockedRv == CANAL_ERROR_NOT_OPEN);
  CHECK(fakeGet(1, OPEN) == 0);
  CHECK(a.close(h1) == CANAL_ERROR_SUCCESS);
  CHECK(fakeGet(0, OPEN) == 0);

  // --- CAN FD --------------------------------------------------------------
  h1 = a.open(cfg("usb0", "500", "2000").c_str(), 2); // PEAK_FLAG_FD
  h2 = a.open(cfg("usb1", "500000", "4000000").c_str(), 2);
  CHECK((h1 > 0) && (h2 > 0));
  CHECK(fakeGet(0, FD) && fakeGet(1, FD));
  CHECK(nullptr != std::strstr(fakeTiming(0), "nom_brp=10, nom_tseg1=12"));
  CHECK(nullptr != std::strstr(fakeTiming(0), "data_brp=4"));
  CHECK(nullptr != std::strstr(fakeTiming(1), "data_brp=2"));

  std::memset(&fd, 0, sizeof(fd));
  fd.flags    = CANAL_IDFLAG_FD | CANAL_IDFLAG_BRS | CANAL_IDFLAG_EXTENDED;
  fd.id       = 0x1234567;
  fd.sizeData = 64;
  for (int i = 0; i < 64; i++) {
    fd.data[i] = (uint8_t) i;
  }
  CHECK(a.sendFD(h1, &fd) == CANAL_ERROR_SUCCESS);
  canalMsgFD rxfd;
  CHECK(a.blockingReceiveFD(h2, &rxfd, 1000) == CANAL_ERROR_SUCCESS);
  CHECK((rxfd.id == 0x1234567) && (rxfd.sizeData == 64) && (rxfd.flags & CANAL_IDFLAG_FD) &&
        (rxfd.flags & CANAL_IDFLAG_BRS) && (rxfd.flags & CANAL_IDFLAG_EXTENDED) && (rxfd.data[63] == 63));

  fd.flags    = CANAL_IDFLAG_FD;
  fd.id       = 0x22;
  fd.sizeData = 12;
  CHECK(a.sendFD(h1, &fd) == CANAL_ERROR_SUCCESS);
  CHECK(a.blockingReceiveFD(h2, &rxfd, 1000) == CANAL_ERROR_SUCCESS);
  CHECK((rxfd.id == 0x22) && (rxfd.sizeData == 12) && !(rxfd.flags & CANAL_IDFLAG_BRS));
  fd.sizeData = 13;
  CHECK(a.sendFD(h1, &fd) == CANAL_ERROR_MTU);

  // A classic frame on a CAN FD channel
  m = frame(0x55, 2);
  CHECK(a.send(h1, &m) == CANAL_ERROR_SUCCESS);
  CHECK(a.blockingReceive(h2, &rx, 1000) == CANAL_ERROR_SUCCESS);
  CHECK((rx.id == 0x55) && (rx.sizeData == 2));

  // CAN FD bit rate change
  CHECK(a.setBaudrate(h1, 1000) == CANAL_ERROR_SUCCESS);
  CHECK(nullptr != std::strstr(fakeTiming(0), "nom_brp=10, nom_tseg1=5"));
  CHECK(a.setBaudrate(h1, 800) == CANAL_ERROR_BAUDRATE);
  a.close(h1);
  a.close(h2);

  // --- Flags ---------------------------------------------------------------
  h1 = a.open(cfg("usb0", "125").c_str(), 1); // PEAK_FLAG_LISTEN_ONLY
  CHECK(h1 > 0);
  CHECK(fakeGet(0, LISTENONLY) == 1);
  m = frame(0x10, 1);
  CHECK(a.send(h1, &m) == CANAL_ERROR_NOT_SUPPORTED);
  a.close(h1);

  h1 = a.open(cfg("usb0", "125").c_str(), 4); // PEAK_FLAG_NO_BUSOFF_RESET
  CHECK(h1 > 0);
  CHECK(fakeGet(0, AUTORESET) == 0);
  a.close(h1);
  CHECK(fakeGet(0, OPEN) == 0);

  std::printf("%d checks, %d failed\n", g_checks, g_failed);
  return g_failed ? 1 : 0;
}
