// rawcanconn.cpp
//
// This file is part of the VSCP (https://www.vscp.org)
//
// The MIT License (MIT)
//
// Copyright © 2000-2026 Ake Hedman, the VSCP project <info@vscp.org>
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

#include "rawcanconn.h"

#include <vscp-client-base.h>

#include <QCoreApplication>
#include <QFileInfo>

namespace rawcan {

const char* const IF_QTCAN = "qtcan";
const char* const IF_CANAL = "canal";

namespace {

QString
tr(const char* text)
{
  return QCoreApplication::translate("rawcan", text);
}

} // namespace

///////////////////////////////////////////////////////////////////////////////
// migrateLegacy
//

bool
migrateLegacy(json& conn)
{
  if (!conn.is_object() || !conn.contains("type") || !conn["type"].is_number_integer()) {
    return false;
  }
  if (static_cast<int>(CVscpClient::connType::SOCKETCAN) != conn["type"].get<int>()) {
    return false;
  }
  if (!(conn.contains("raw") && conn["raw"].is_boolean() && conn["raw"].get<bool>())) {
    return false;
  }

  // The raw CAN window used SocketCAN with CAN FD and own frames on
  conn.erase("raw");
  conn["type"]       = VSCPWORKS_CONNTYPE_RAWCAN;
  conn["interface"]  = IF_QTCAN;
  conn["plugin"]     = "socketcan";
  conn["canfd"]      = true;
  conn["receiveown"] = true;
  if (!conn.contains("bitrate")) {
    conn["bitrate"] = 0;
  }
  if (!conn.contains("databitrate")) {
    conn["databitrate"] = 0;
  }
  return true;
}

///////////////////////////////////////////////////////////////////////////////
// describe
//

QString
describe(const json& conn)
{
  if (IF_CANAL == conn.value("interface", std::string(IF_QTCAN))) {
    const QString path = QString::fromStdString(conn.value("path", std::string()));
    return QString("CANAL %1").arg(path.isEmpty() ? tr("(no driver)") : QFileInfo(path).completeBaseName());
  }
  const QString plugin = QString::fromStdString(conn.value("plugin", std::string("socketcan")));
  const QString device = QString::fromStdString(conn.value("device", std::string()));
  return QString("%1 %2").arg(plugin, device.isEmpty() ? tr("(no interface)") : device);
}

///////////////////////////////////////////////////////////////////////////////
// deviceHint
//

QString
deviceHint(const QString& plugin)
{
  if ("socketcan" == plugin) {
    return tr("Linux network interface, e.g. can0 or vcan0. Set the bit rates with \"ip link\" "
              "(the data bit rate can only be set there).");
  }
  if ("peakcan" == plugin) {
    return tr("PEAK-System PCAN interface, usb0 to usb15 or pci0 to pci15. Needs the PCAN drivers and the "
              "PCAN-Basic library (PCBUSB on macOS, USB only).");
  }
  if ("systeccan" == plugin) {
    return tr("SYS TEC USB-CANmodul, can<module>.<channel>, e.g. can0.0 or can1.1. Needs the SYS TEC CAN drivers "
              "(usbcan32.dll or usbcan64.dll).");
  }
  if ("tinycan" == plugin) {
    return tr("MHS Elektronik Tiny-CAN, always can0.0.");
  }
  if ("vectorcan" == plugin) {
    return tr("Vector channel, can0 to can63 (Vector Hardware Config lists them). Needs the Vector drivers "
              "(vxlapi.dll or vxlapi64.dll).");
  }
  if ("virtualcan" == plugin) {
    return tr("Qt virtual CAN bus over TCP, can0 to can9, or tcp://host:35468/can0 for a bus on another "
              "computer. Every program using the same channel shares the bus.");
  }
  if ("passthrucan" == plugin) {
    return tr("SAE J2534 Pass-Thru interface: the name of the vendor's J2534 library.");
  }
  return QString();
}

///////////////////////////////////////////////////////////////////////////////
// templateKey
//
// Saved frames are kept per interface. SocketCAN uses the interface name
// alone, as earlier versions did.

QString
templateKey(const json& conn)
{
  if (!conn.is_object()) {
    return QString();
  }
  const std::string iface = conn.value("interface", std::string(IF_QTCAN));
  const QString device    = QString::fromStdString(conn.value("device", std::string()));
  const QString plugin    = QString::fromStdString(conn.value("plugin", std::string("socketcan")));
  QString key;
  if (IF_CANAL == iface) {
    key = "canal-" + QFileInfo(QString::fromStdString(conn.value("path", std::string()))).completeBaseName();
  }
  else {
    key = ("socketcan" == plugin) ? device : (plugin + "-" + device);
  }
  key.replace('/', '_').replace('\\', '_');
  return key;
}

} // namespace rawcan
