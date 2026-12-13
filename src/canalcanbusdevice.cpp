// canalcanbusdevice.cpp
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

#include "canalcanbusdevice.h"

#include <QList>
#include <QMetaObject>

#include <chrono>
#include <cstring>

namespace {

// Time-out for one wait in the worker thread. Closing waits at most this long.
constexpr unsigned long RECEIVE_TIMEOUT_MS = 100;

// Most frames handed over at a time
constexpr int MAX_BATCH = 256;

/// True for the codes that only mean "nothing received this time"
bool
isEmptyCode(int rv)
{
  return (CANAL_ERROR_TIMEOUT == rv) || (CANAL_ERROR_FIFO_EMPTY == rv) || (CANAL_ERROR_RCV_EMPTY == rv);
}

void
fdToStandard(canalMsg& msg, const canalMsgFD& fd)
{
  std::memset(&msg, 0, sizeof(msg));
  msg.flags     = fd.flags;
  msg.obid      = fd.obid;
  msg.id        = fd.id;
  msg.timestamp = fd.timestamp;
  msg.sizeData  = (fd.sizeData > CANAL_MAX_DATA) ? CANAL_MAX_DATA : fd.sizeData;
  std::memcpy(msg.data, fd.data, msg.sizeData);
}

void
standardToFd(canalMsgFD& fd, const canalMsg& msg)
{
  std::memset(&fd, 0, sizeof(fd));
  fd.flags     = static_cast<uint32_t>(msg.flags) & ~uint32_t(CANAL_IDFLAG_FD | CANAL_IDFLAG_BRS | CANAL_IDFLAG_ESI);
  fd.obid      = static_cast<uint32_t>(msg.obid);
  fd.id        = static_cast<uint32_t>(msg.id);
  fd.timestamp = static_cast<uint32_t>(msg.timestamp);
  fd.sizeData  = (msg.sizeData > CANAL_MAX_DATA) ? CANAL_MAX_DATA : msg.sizeData;
  std::memcpy(fd.data, msg.data, fd.sizeData);
}

} // namespace

///////////////////////////////////////////////////////////////////////////////
// CanalCanBusDevice
//

CanalCanBusDevice::CanalCanBusDevice(const QString& path, const QString& config, quint32 flags, QObject* parent)
  : QCanBusDevice(parent)
  , m_path(path)
  , m_config(config.toUtf8())
  , m_flags(flags)
  , m_handle(0)
  , m_run(false)
  , m_open(nullptr)
  , m_close(nullptr)
  , m_send(nullptr)
  , m_receive(nullptr)
  , m_dataAvailable(nullptr)
  , m_blockingReceive(nullptr)
  , m_getVendorString(nullptr)
  , m_sendFD(nullptr)
  , m_receiveFD(nullptr)
  , m_blockingReceiveFD(nullptr)
{
}

CanalCanBusDevice::~CanalCanBusDevice()
{
  shutdown();
}

///////////////////////////////////////////////////////////////////////////////
// resolve
//

bool
CanalCanBusDevice::resolve(QString& err)
{
  m_open            = reinterpret_cast<LPFNDLL_CANALOPEN>(m_lib.resolve("CanalOpen"));
  m_close           = reinterpret_cast<LPFNDLL_CANALCLOSE>(m_lib.resolve("CanalClose"));
  m_send            = reinterpret_cast<LPFNDLL_CANALSEND>(m_lib.resolve("CanalSend"));
  m_receive         = reinterpret_cast<LPFNDLL_CANALRECEIVE>(m_lib.resolve("CanalReceive"));
  m_dataAvailable   = reinterpret_cast<LPFNDLL_CANALDATAAVAILABLE>(m_lib.resolve("CanalDataAvailable"));
  m_blockingReceive = reinterpret_cast<LPFNDLL_CANALBLOCKINGRECEIVE>(m_lib.resolve("CanalBlockingReceive"));
  m_getVendorString = reinterpret_cast<LPFNDLL_CANALGETVENDORSTRING>(m_lib.resolve("CanalGetVendorString"));

  // CAN FD (CANAL 1.1) is used only if the driver has the send and a receive
  m_sendFD            = reinterpret_cast<LPFNDLL_CANALSENDFD>(m_lib.resolve("CanalSendFD"));
  m_receiveFD         = reinterpret_cast<LPFNDLL_CANALRECEIVEFD>(m_lib.resolve("CanalReceiveFD"));
  m_blockingReceiveFD = reinterpret_cast<LPFNDLL_CANALBLOCKINGRECEIVEFD>(m_lib.resolve("CanalBlockingReceiveFD"));
  if ((nullptr == m_sendFD) || ((nullptr == m_receiveFD) && (nullptr == m_blockingReceiveFD))) {
    m_sendFD            = nullptr;
    m_receiveFD         = nullptr;
    m_blockingReceiveFD = nullptr;
  }

  QStringList missing;
  if (nullptr == m_open) {
    missing << "CanalOpen";
  }
  if (nullptr == m_close) {
    missing << "CanalClose";
  }
  if (nullptr == m_send) {
    missing << "CanalSend";
  }
  if ((nullptr == m_receive) && (nullptr == m_blockingReceive)) {
    missing << "CanalReceive";
  }
  if (!missing.isEmpty()) {
    err = tr("%1 is not a CANAL driver (missing %2).").arg(m_path, missing.join(", "));
    return false;
  }
  return true;
}

///////////////////////////////////////////////////////////////////////////////
// open
//

bool
CanalCanBusDevice::open()
{
  if (m_path.isEmpty()) {
    setError(tr("No CANAL driver is set for this connection."), QCanBusDevice::ConnectionError);
    setState(QCanBusDevice::UnconnectedState);
    return false;
  }

  m_lib.setFileName(m_path);
  if (!m_lib.load()) {
    setError(tr("Could not load the CANAL driver %1: %2").arg(m_path, m_lib.errorString()),
             QCanBusDevice::ConnectionError);
    setState(QCanBusDevice::UnconnectedState);
    return false;
  }

  QString err;
  if (!resolve(err)) {
    m_lib.unload();
    setError(err, QCanBusDevice::ConnectionError);
    setState(QCanBusDevice::UnconnectedState);
    return false;
  }

  m_handle = m_open(m_config.constData(), m_flags);
  if (m_handle <= 0) {
    m_handle = 0;
    m_lib.unload();
    setError(tr("The CANAL driver %1 could not open the device. "
                "Check the configuration string and flags.")
               .arg(m_path),
             QCanBusDevice::ConnectionError);
    setState(QCanBusDevice::UnconnectedState);
    return false;
  }

  m_vendor.clear();
  if (nullptr != m_getVendorString) {
    const char* vendor = m_getVendorString();
    if (nullptr != vendor) {
      m_vendor = QString::fromUtf8(vendor);
    }
  }

  m_run    = true;
  m_thread = std::thread(&CanalCanBusDevice::receiveLoop, this);

  setState(QCanBusDevice::ConnectedState);
  return true;
}

///////////////////////////////////////////////////////////////////////////////
// close
//

void
CanalCanBusDevice::close()
{
  shutdown();
  setState(QCanBusDevice::UnconnectedState);
}

///////////////////////////////////////////////////////////////////////////////
// shutdown
//

void
CanalCanBusDevice::shutdown(void)
{
  m_run = false;
  if (m_thread.joinable()) {
    m_thread.join();
  }
  if ((0 != m_handle) && (nullptr != m_close)) {
    m_close(m_handle);
  }
  m_handle = 0;
  if (m_lib.isLoaded()) {
    m_lib.unload();
  }
}

///////////////////////////////////////////////////////////////////////////////
// writeFrame
//

bool
CanalCanBusDevice::writeFrame(const QCanBusFrame& frame)
{
  if ((QCanBusDevice::ConnectedState != state()) || (0 == m_handle)) {
    setError(tr("Cannot write the frame: the CANAL driver is not open."), QCanBusDevice::OperationError);
    return false;
  }

  if (!frame.isValid()) {
    setError(tr("Cannot write an invalid frame."), QCanBusDevice::WriteError);
    return false;
  }

  if (QCanBusFrame::ErrorFrame == frame.frameType()) {
    setError(tr("Error frames can not be sent through a CANAL driver."), QCanBusDevice::WriteError);
    return false;
  }

  canalMsgFD msg;
  if (!toCanal(frame, msg)) {
    setError(tr("The frame does not fit in a CANAL message."), QCanBusDevice::WriteError);
    return false;
  }

  int rv;
  if (nullptr != m_sendFD) {
    rv = m_sendFD(m_handle, &msg);
  }
  else {
    if ((msg.flags & CANAL_IDFLAG_FD) || (msg.sizeData > CANAL_MAX_DATA)) {
      setError(tr("This CANAL driver does not support CAN FD frames."), QCanBusDevice::WriteError);
      return false;
    }
    canalMsg stdMsg;
    fdToStandard(stdMsg, msg);
    rv = m_send(m_handle, &stdMsg);
  }

  if (CANAL_ERROR_SUCCESS != rv) {
    setError(tr("The CANAL driver could not send the frame: %1").arg(errorText(rv)), QCanBusDevice::WriteError);
    return false;
  }

  emit framesWritten(1);
  return true;
}

///////////////////////////////////////////////////////////////////////////////
// interpretErrorFrame
//

QString
CanalCanBusDevice::interpretErrorFrame(const QCanBusFrame& frame)
{
  if (QCanBusFrame::ErrorFrame != frame.frameType()) {
    return QString();
  }
  return tr("Status from the CANAL driver: %1").arg(QString::fromLatin1(frame.payload().toHex(' ')));
}

///////////////////////////////////////////////////////////////////////////////
// receive
//

int
CanalCanBusDevice::receive(canalMsgFD& msg, unsigned long timeout)
{
  if (nullptr != m_blockingReceiveFD) {
    return m_blockingReceiveFD(m_handle, &msg, timeout);
  }

  if ((nullptr != m_blockingReceive) && (nullptr == m_receiveFD)) {
    canalMsg stdMsg;
    const int rv = m_blockingReceive(m_handle, &stdMsg, timeout);
    if (CANAL_ERROR_SUCCESS == rv) {
      standardToFd(msg, stdMsg);
    }
    return rv;
  }

  // No blocking receive: poll
  const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout);
  do {
    if ((nullptr == m_dataAvailable) || (m_dataAvailable(m_handle) > 0)) {
      int rv;
      if (nullptr != m_receiveFD) {
        rv = m_receiveFD(m_handle, &msg);
      }
      else {
        canalMsg stdMsg;
        rv = m_receive(m_handle, &stdMsg);
        if (CANAL_ERROR_SUCCESS == rv) {
          standardToFd(msg, stdMsg);
        }
      }
      if (!isEmptyCode(rv)) {
        return rv;
      }
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  } while (m_run && (std::chrono::steady_clock::now() < until));

  return CANAL_ERROR_TIMEOUT;
}

///////////////////////////////////////////////////////////////////////////////
// receiveLoop
//

void
CanalCanBusDevice::receiveLoop(void)
{
  int lastError = CANAL_ERROR_SUCCESS;

  while (m_run) {
    canalMsgFD msg;
    std::memset(&msg, 0, sizeof(msg));
    const int rv = receive(msg, RECEIVE_TIMEOUT_MS);

    if (CANAL_ERROR_SUCCESS == rv) {
      lastError = CANAL_ERROR_SUCCESS;
      QList<QCanBusFrame> frames;
      frames.append(fromCanal(msg));

      // Take what else is waiting without blocking
      while (m_run && (frames.size() < MAX_BATCH) && (nullptr != m_dataAvailable) &&
             (m_dataAvailable(m_handle) > 0)) {
        std::memset(&msg, 0, sizeof(msg));
        int rv2;
        if (nullptr != m_receiveFD) {
          rv2 = m_receiveFD(m_handle, &msg);
        }
        else if (nullptr != m_receive) {
          canalMsg stdMsg;
          rv2 = m_receive(m_handle, &stdMsg);
          if (CANAL_ERROR_SUCCESS == rv2) {
            standardToFd(msg, stdMsg);
          }
        }
        else {
          break;
        }
        if (CANAL_ERROR_SUCCESS != rv2) {
          break;
        }
        frames.append(fromCanal(msg));
      }

      // Hand over in the device's thread. Dropped if the device is gone.
      QMetaObject::invokeMethod(
        this,
        [this, frames]() {
          enqueueReceivedFrames(frames);
        },
        Qt::QueuedConnection);
    }
    else if (!isEmptyCode(rv)) {
      // Report a new error once, then wait a little so a broken driver
      // does not keep this thread busy
      if (rv != lastError) {
        lastError         = rv;
        const QString txt = tr("The CANAL driver could not receive: %1").arg(errorText(rv));
        QMetaObject::invokeMethod(
          this,
          [this, txt]() {
            setError(txt, QCanBusDevice::ReadError);
          },
          Qt::QueuedConnection);
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(RECEIVE_TIMEOUT_MS));
    }
  }
}

///////////////////////////////////////////////////////////////////////////////
// fromCanal
//

QCanBusFrame
CanalCanBusDevice::fromCanal(const canalMsgFD& msg)
{
  const int size = (msg.sizeData > CANAL_FD_MAX_DATA) ? CANAL_FD_MAX_DATA : msg.sizeData;
  const QByteArray payload(reinterpret_cast<const char*>(msg.data), size);

  QCanBusFrame frame;
  if (msg.flags & CANAL_IDFLAG_STATUS) {
    // A status indication from the driver, not a frame from the bus
    frame.setFrameType(QCanBusFrame::ErrorFrame);
    frame.setError(QCanBusFrame::ControllerError);
    frame.setPayload(payload);
  }
  else {
    frame.setExtendedFrameFormat(0 != (msg.flags & CANAL_IDFLAG_EXTENDED));
    frame.setFrameId(msg.id & ((msg.flags & CANAL_IDFLAG_EXTENDED) ? CAN_MAX_EXTENDED_ID : CAN_MAX_STANDARD_ID));
    if (msg.flags & CANAL_IDFLAG_RTR) {
      frame.setFrameType(QCanBusFrame::RemoteRequestFrame);
      frame.setPayload(QByteArray(size, '\0')); // Only the length counts
    }
    else {
      frame.setFrameType(QCanBusFrame::DataFrame);
      frame.setFlexibleDataRateFormat(0 != (msg.flags & CANAL_IDFLAG_FD));
      frame.setBitrateSwitch(0 != (msg.flags & CANAL_IDFLAG_BRS));
      frame.setErrorStateIndicator(0 != (msg.flags & CANAL_IDFLAG_ESI));
      frame.setPayload(payload);
    }
  }
  frame.setTimeStamp(QCanBusFrame::TimeStamp::fromMicroSeconds(msg.timestamp));
  return frame;
}

///////////////////////////////////////////////////////////////////////////////
// toCanal
//

bool
CanalCanBusDevice::toCanal(const QCanBusFrame& frame, canalMsgFD& msg)
{
  std::memset(&msg, 0, sizeof(msg));

  const QByteArray payload = frame.payload();
  if (payload.size() > CANAL_FD_MAX_DATA) {
    return false;
  }

  msg.id    = frame.frameId();
  msg.flags = frame.hasExtendedFrameFormat() ? CANAL_IDFLAG_EXTENDED : CANAL_IDFLAG_STANDARD;
  if (QCanBusFrame::RemoteRequestFrame == frame.frameType()) {
    msg.flags |= CANAL_IDFLAG_RTR;
    msg.sizeData = static_cast<uint8_t>(payload.size()); // Requested length, no data
  }
  else {
    if (frame.hasFlexibleDataRateFormat()) {
      msg.flags |= CANAL_IDFLAG_FD;
      if (frame.hasBitrateSwitch()) {
        msg.flags |= CANAL_IDFLAG_BRS;
      }
      if (frame.hasErrorStateIndicator()) {
        msg.flags |= CANAL_IDFLAG_ESI;
      }
    }
    msg.sizeData = static_cast<uint8_t>(payload.size());
    std::memcpy(msg.data, payload.constData(), payload.size());
  }
  return true;
}

///////////////////////////////////////////////////////////////////////////////
// errorText
//

QString
CanalCanBusDevice::errorText(int code)
{
  switch (code) {
    case CANAL_ERROR_SUCCESS:
      return tr("no error");
    case CANAL_ERROR_BAUDRATE:
      return tr("bit rate error");
    case CANAL_ERROR_BUS_OFF:
      return tr("bus off");
    case CANAL_ERROR_BUS_PASSIVE:
      return tr("bus passive");
    case CANAL_ERROR_BUS_WARNING:
      return tr("bus warning");
    case CANAL_ERROR_CAN_ID:
      return tr("invalid CAN id");
    case CANAL_ERROR_CAN_MESSAGE:
      return tr("invalid CAN message");
    case CANAL_ERROR_FIFO_FULL:
      return tr("queue full");
    case CANAL_ERROR_GENERIC:
      return tr("generic error");
    case CANAL_ERROR_HARDWARE:
      return tr("hardware error");
    case CANAL_ERROR_NOT_SUPPORTED:
      return tr("not supported");
    case CANAL_ERROR_OVERRUN:
      return tr("overrun");
    case CANAL_ERROR_TRM_FULL:
      return tr("transmit buffer full");
    case CANAL_ERROR_TIMEOUT:
      return tr("time-out");
    case CANAL_ERROR_NOT_OPEN:
      return tr("device not open");
    case CANAL_ERROR_PARAMETER:
      return tr("invalid parameter");
    case CANAL_ERROR_COMMUNICATION:
      return tr("communication error");
    case CANAL_ERROR_MTU:
      return tr("frame does not fit");
    default:
      return tr("CANAL error %1").arg(code);
  }
}
