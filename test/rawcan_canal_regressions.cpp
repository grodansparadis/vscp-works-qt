// rawcan_canal_regressions.cpp
//
// Raw CAN window: CANAL drivers as Qt CAN bus devices (frame conversion,
// send and receive through a loopback CANAL driver, with and without the
// CAN FD functions) and the raw CAN connection helpers.
//

#include "../src/canalcanbusdevice.h"
#include "../src/rawcanconn.h"

#include <vscp-client-base.h>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QTimer>

#include <cstdio>
#include <cstring>

#ifndef LOOPBACK_FD_DRIVER
#error "LOOPBACK_FD_DRIVER must be the path of the CAN FD loopback driver"
#endif
#ifndef LOOPBACK_STD_DRIVER
#error "LOOPBACK_STD_DRIVER must be the path of the standard loopback driver"
#endif

namespace {

int failures = 0;

void
check(bool condition, const char* message)
{
  if (!condition) {
    std::fprintf(stderr, "FAIL %s\n", message);
    failures++;
  }
}

/// Wait until the device has at least n frames (or 3 s passed)
QList<QCanBusFrame>
waitForFrames(QCanBusDevice& dev, int n)
{
  QList<QCanBusFrame> frames;
  QElapsedTimer timer;
  timer.start();
  while ((frames.size() < n) && (timer.elapsed() < 3000)) {
    QEventLoop loop;
    QObject::connect(&dev, &QCanBusDevice::framesReceived, &loop, &QEventLoop::quit);
    QTimer::singleShot(100, &loop, &QEventLoop::quit);
    loop.exec();
    while (dev.framesAvailable()) {
      frames.append(dev.readFrame());
    }
  }
  return frames;
}

void
testConversion(void)
{
  // Extended data frame
  QCanBusFrame frame(0x1234567, QByteArray::fromHex("0102030405"));
  frame.setExtendedFrameFormat(true);
  canalMsgFD msg;
  check(CanalCanBusDevice::toCanal(frame, msg), "extended frame converts");
  check(0x1234567 == msg.id, "extended id");
  check(CANAL_IDFLAG_EXTENDED == msg.flags, "extended flag only");
  check(5 == msg.sizeData && 0x05 == msg.data[4], "extended data");

  QCanBusFrame back = CanalCanBusDevice::fromCanal(msg);
  check(back.hasExtendedFrameFormat() && 0x1234567 == back.frameId(), "extended id back");
  check(back.payload() == QByteArray::fromHex("0102030405"), "extended data back");
  check(QCanBusFrame::DataFrame == back.frameType(), "data frame back");

  // Remote request with length 3
  QCanBusFrame rtr(0x123, QByteArray(3, '\0'));
  rtr.setFrameType(QCanBusFrame::RemoteRequestFrame);
  check(CanalCanBusDevice::toCanal(rtr, msg), "RTR converts");
  check((msg.flags & CANAL_IDFLAG_RTR) && !(msg.flags & CANAL_IDFLAG_EXTENDED), "RTR flags");
  check(3 == msg.sizeData, "RTR length");
  back = CanalCanBusDevice::fromCanal(msg);
  check(QCanBusFrame::RemoteRequestFrame == back.frameType() && 3 == back.payload().size(), "RTR back");

  // CAN FD with bit rate switch and error state indicator, 64 bytes
  QByteArray fdData(64, '\0');
  for (int i = 0; i < 64; i++) {
    fdData[i] = static_cast<char>(i);
  }
  QCanBusFrame fd(0x7FF, fdData);
  fd.setFlexibleDataRateFormat(true);
  fd.setBitrateSwitch(true);
  fd.setErrorStateIndicator(true);
  check(CanalCanBusDevice::toCanal(fd, msg), "FD converts");
  check((CANAL_IDFLAG_FD | CANAL_IDFLAG_BRS | CANAL_IDFLAG_ESI) == msg.flags, "FD flags");
  check(64 == msg.sizeData && 63 == msg.data[63], "FD data");
  back = CanalCanBusDevice::fromCanal(msg);
  check(back.hasFlexibleDataRateFormat() && back.hasBitrateSwitch() && back.hasErrorStateIndicator(), "FD flags back");
  check(back.payload() == fdData, "FD data back");

  // A status indication from the driver is an error frame
  std::memset(&msg, 0, sizeof(msg));
  msg.flags    = CANAL_IDFLAG_STATUS;
  msg.sizeData = 2;
  msg.data[0]  = 0x12;
  back         = CanalCanBusDevice::fromCanal(msg);
  check(QCanBusFrame::ErrorFrame == back.frameType(), "status is an error frame");

  // Timestamp in microseconds
  std::memset(&msg, 0, sizeof(msg));
  msg.timestamp = 1500000;
  back          = CanalCanBusDevice::fromCanal(msg);
  check(1 == back.timeStamp().seconds() && 500000 == back.timeStamp().microSeconds(), "timestamp");
}

void
testDriver(const char* path, bool fd)
{
  CanalCanBusDevice dev(QString::fromUtf8(path), "test", 0);
  check(dev.connectDevice(), "loopback driver connects");
  check(QCanBusDevice::ConnectedState == dev.state(), "connected state");
  check(fd == dev.isFdCapable(), "FD capability found");
  check(dev.vendorString().contains("loopback"), "vendor string");

  // Standard and extended data frames and a remote request
  QCanBusFrame std1(0x123, QByteArray::fromHex("a1b2"));
  QCanBusFrame ext1(0x18FF1234, QByteArray::fromHex("0102030405060708"));
  ext1.setExtendedFrameFormat(true);
  QCanBusFrame rtr(0x456, QByteArray(2, '\0'));
  rtr.setFrameType(QCanBusFrame::RemoteRequestFrame);
  check(dev.writeFrame(std1), "write standard frame");
  check(dev.writeFrame(ext1), "write extended frame");
  check(dev.writeFrame(rtr), "write remote request");

  QList<QCanBusFrame> frames = waitForFrames(dev, 3);
  check(3 == frames.size(), "three frames back");
  if (3 == frames.size()) {
    check(0x123 == frames[0].frameId() && !frames[0].hasExtendedFrameFormat(), "standard frame id back");
    check(frames[0].payload() == QByteArray::fromHex("a1b2"), "standard frame data back");
    check(0x18FF1234 == frames[1].frameId() && frames[1].hasExtendedFrameFormat(), "extended frame id back");
    check(frames[1].payload() == QByteArray::fromHex("0102030405060708"), "extended frame data back");
    check(QCanBusFrame::RemoteRequestFrame == frames[2].frameType(), "remote request back");
  }

  // CAN FD only through a driver with the FD functions
  QCanBusFrame fdFrame(0x321, QByteArray(32, '\x5a'));
  fdFrame.setFlexibleDataRateFormat(true);
  fdFrame.setBitrateSwitch(true);
  if (fd) {
    check(dev.writeFrame(fdFrame), "write FD frame");
    frames = waitForFrames(dev, 1);
    check(1 == frames.size(), "FD frame back");
    if (1 == frames.size()) {
      check(frames[0].hasFlexibleDataRateFormat() && frames[0].hasBitrateSwitch(), "FD flags back");
      check(32 == frames[0].payload().size(), "FD length back");
    }
  }
  else {
    check(!dev.writeFrame(fdFrame), "FD frame refused by a standard driver");
    check(QCanBusDevice::WriteError == dev.error(), "write error for FD frame");
  }

  // Many frames at once
  for (int i = 0; i < 300; i++) {
    QCanBusFrame f(i, QByteArray(1, static_cast<char>(i)));
    dev.writeFrame(f);
  }
  frames = waitForFrames(dev, 300);
  check(300 == frames.size(), "300 frames back");
  bool inOrder = true;
  for (int i = 0; i < frames.size(); i++) {
    inOrder = inOrder && (static_cast<quint32>(i) == frames[i].frameId());
  }
  check(inOrder, "frames back in order");

  dev.disconnectDevice();
  check(QCanBusDevice::UnconnectedState == dev.state(), "disconnected");
  check(!dev.writeFrame(std1), "no write when disconnected");

  // Connect again after a disconnect
  check(dev.connectDevice(), "connects again");
  dev.disconnectDevice();
}

void
testOpenFailures(void)
{
  {
    CanalCanBusDevice dev("/no/such/canal/driver.so", "", 0);
    check(!dev.connectDevice(), "missing driver does not connect");
    check(QCanBusDevice::ConnectionError == dev.error(), "missing driver gives a connection error");
    check(QCanBusDevice::UnconnectedState == dev.state(), "missing driver stays unconnected");
  }
  {
    CanalCanBusDevice dev(QString::fromUtf8(LOOPBACK_STD_DRIVER), "fail", 0);
    check(!dev.connectDevice(), "failing CanalOpen does not connect");
    check(dev.errorString().contains("could not open"), "failing CanalOpen is reported");
  }
}

void
testConnectionHelpers(void)
{
  // A raw CAN connection from an earlier version
  json legacy = { { "type", static_cast<int>(CVscpClient::connType::SOCKETCAN) },
                  { "raw", true },
                  { "name", "old" },
                  { "device", "can0" } };
  check(rawcan::migrateLegacy(legacy), "legacy connection migrated");
  check(VSCPWORKS_CONNTYPE_RAWCAN == legacy["type"].get<int>(), "legacy type");
  check("qtcan" == legacy["interface"].get<std::string>() && "socketcan" == legacy["plugin"].get<std::string>(),
        "legacy uses SocketCAN");
  check(!legacy.contains("raw"), "legacy raw flag removed");
  check(legacy["canfd"].get<bool>() && legacy["receiveown"].get<bool>(), "legacy keeps CAN FD and own frames");
  check(!rawcan::migrateLegacy(legacy), "migrated only once");
  check("can0" == rawcan::templateKey(legacy), "SocketCAN keeps the old saved frames");

  // A VSCP SocketCAN connection is not touched
  json vscpConn = { { "type", static_cast<int>(CVscpClient::connType::SOCKETCAN) }, { "device", "can0" } };
  check(!rawcan::migrateLegacy(vscpConn), "VSCP SocketCAN connection not migrated");

  json peak = { { "type", VSCPWORKS_CONNTYPE_RAWCAN }, { "interface", "qtcan" }, { "plugin", "peakcan" }, { "device", "usb0" } };
  check("peakcan usb0" == rawcan::describe(peak), "plugin description");
  check("peakcan-usb0" == rawcan::templateKey(peak), "plugin key");

  json canal = { { "type", VSCPWORKS_CONNTYPE_RAWCAN }, { "interface", "canal" }, { "path", "/usr/lib/vscp/vscpl1drv-peak.so" } };
  check("CANAL vscpl1drv-peak" == rawcan::describe(canal), "CANAL description");
  check("canal-vscpl1drv-peak" == rawcan::templateKey(canal), "CANAL key");
}

} // namespace

int
main(int argc, char* argv[])
{
  QCoreApplication app(argc, argv);

  testConversion();
  testDriver(LOOPBACK_FD_DRIVER, true);
  testDriver(LOOPBACK_STD_DRIVER, false);
  testOpenFailures();
  testConnectionHelpers();

  if (failures) {
    std::fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  std::printf("rawcan_canal_regressions: OK\n");
  return 0;
}
