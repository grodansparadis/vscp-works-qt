// rawcanconn.h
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

#ifndef RAWCANCONN_H
#define RAWCANCONN_H

#include <QString>

#include <nlohmann/json.hpp>
using json = nlohmann::json;

/*!
  Connection type number of raw CAN connections. They are handled by VSCP
  Works itself (the raw CAN frame window, no CVscpClient), so the number is
  outside the CVscpClient::connType range. It is the same number as the
  raw CAN selection in the new connection dialog (VSCPWORKS_NEWCONN_RAWCAN).

  Connection object fields

    type          VSCPWORKS_CONNTYPE_RAWCAN
    name, uuid    as for every connection
    interface     "qtcan" (a Qt CAN bus plugin) or "canal" (a CANAL driver)

  Qt CAN bus plugin ("qtcan")
    plugin        Qt CAN bus plugin: "socketcan", "peakcan", "systeccan",
                  "tinycan", "vectorcan", "virtualcan", "passthrucan"...
    device        Interface name for the plugin, e.g. "can0" or "usb0"
    bitrate       Bit rate in bit/s, 0 to keep the interface's setting
    canfd         Use CAN FD
    databitrate   CAN FD data phase bit rate in bit/s, 0 to keep the setting
    receiveown    Also receive the frames sent from this window

  CANAL driver ("canal")
    path          Path to the CANAL driver (.dll, .so or .dylib)
    config        Driver configuration string
    flags         Driver flags

  Raw CAN connections from earlier versions are SocketCAN connections
  ("type" SOCKETCAN with "raw": true); rawcan::migrateLegacy() turns them
  into this form.
*/
constexpr int VSCPWORKS_CONNTYPE_RAWCAN = 103;

namespace rawcan {

/// "interface" values
extern const char* const IF_QTCAN;
extern const char* const IF_CANAL;

/*!
  Turn a raw CAN connection from an earlier version (a SocketCAN connection
  with "raw": true) into a raw CAN connection.
  @return true if the connection was changed
*/
bool
migrateLegacy(json& conn);

/// Short description of the interface, e.g. "peakcan usb0" or "CANAL vscpl1drv-peak"
QString
describe(const json& conn);

/// Settings key part for the frames saved for this interface
QString
templateKey(const json& conn);

/// Hint about the device names a Qt CAN bus plugin uses
QString
deviceHint(const QString& plugin);

} // namespace rawcan

#endif // RAWCANCONN_H
