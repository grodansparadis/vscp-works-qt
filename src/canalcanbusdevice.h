// canalcanbusdevice.h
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

#ifndef CANALCANBUSDEVICE_H
#define CANALCANBUSDEVICE_H

#include <QCanBusDevice>
#include <QCanBusFrame>
#include <QLibrary>
#include <QString>

#include <atomic>
#include <thread>

#include <canaldlldef.h>

/*!
  A CANAL (VSCP Level I) driver as a Qt CAN bus device.

  The driver (a .dll, .so or .dylib) is loaded with QLibrary when the device
  is connected and the CANAL functions are looked up by name, so any CANAL
  driver can be used: the vscpl1drv-* drivers and drivers from other vendors.
  The CAN FD functions (CANAL 1.1) are used when the driver exports them,
  otherwise frames are standard CAN frames.

  A worker thread waits for frames (CanalBlockingReceive, or polling with
  CanalDataAvailable/CanalReceive for drivers without it) and hands them to
  the device in its own thread, where framesReceived() is emitted as for
  any other Qt CAN bus device.
*/
class CanalCanBusDevice : public QCanBusDevice
{
  Q_OBJECT

public:
  /*!
    @param path   Path to the CANAL driver
    @param config Driver configuration string (given to CanalOpen)
    @param flags  Driver flags (given to CanalOpen)
  */
  CanalCanBusDevice(const QString& path, const QString& config, quint32 flags, QObject* parent = nullptr);
  ~CanalCanBusDevice() override;

  bool writeFrame(const QCanBusFrame& frame) override;
  QString interpretErrorFrame(const QCanBusFrame& frame) override;

  /// True if the open driver exports the CAN FD functions
  bool isFdCapable(void) const { return nullptr != m_sendFD; }

  /// Vendor string of the open driver
  QString vendorString(void) const { return m_vendor; }

  /// CANAL message to a Qt CAN bus frame
  static QCanBusFrame fromCanal(const canalMsgFD& msg);

  /*!
    Qt CAN bus frame to a CANAL message
    @return false if the frame does not fit (more than 64 data bytes)
  */
  static bool toCanal(const QCanBusFrame& frame, canalMsgFD& msg);

  /// Text for a CANAL error code
  static QString errorText(int code);

protected:
  bool open() override;
  void close() override;

private:
  /// Look up the CANAL functions in the loaded driver
  bool resolve(QString& err);

  /// Worker thread: wait for frames and hand them over
  void receiveLoop(void);

  /// Read one frame. Returns a CANAL error code.
  int receive(canalMsgFD& msg, unsigned long timeout);

  /// Stop the worker thread, close the driver and unload it
  void shutdown(void);

  QString m_path;
  QByteArray m_config;
  quint32 m_flags;
  QString m_vendor;

  QLibrary m_lib;
  long m_handle;
  std::thread m_thread;
  std::atomic<bool> m_run;

  LPFNDLL_CANALOPEN m_open;
  LPFNDLL_CANALCLOSE m_close;
  LPFNDLL_CANALSEND m_send;
  LPFNDLL_CANALRECEIVE m_receive;
  LPFNDLL_CANALDATAAVAILABLE m_dataAvailable;
  LPFNDLL_CANALBLOCKINGRECEIVE m_blockingReceive;
  LPFNDLL_CANALGETVENDORSTRING m_getVendorString;
  LPFNDLL_CANALSENDFD m_sendFD;
  LPFNDLL_CANALRECEIVEFD m_receiveFD;
  LPFNDLL_CANALBLOCKINGRECEIVEFD m_blockingReceiveFD;
};

#endif // CANALCANBUSDEVICE_H
