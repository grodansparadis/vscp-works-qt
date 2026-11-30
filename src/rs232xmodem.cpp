// rs232xmodem.cpp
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

#include "rs232xmodem.h"

#include <QCoreApplication>

///////////////////////////////////////////////////////////////////////////////
// crc16
//

quint16
CXmodemReceiver::crc16(const char* data, int size)
{
  quint16 crc = 0;
  for (int i = 0; i < size; i++) {
    crc ^= static_cast<quint16>(static_cast<quint8>(data[i])) << 8;
    for (int bit = 0; bit < 8; bit++) {
      crc = (crc & 0x8000) ? static_cast<quint16>((crc << 1) ^ 0x1021) : static_cast<quint16>(crc << 1);
    }
  }
  return crc;
}

///////////////////////////////////////////////////////////////////////////////
// reset / start / cancel
//

void
CXmodemReceiver::reset(void)
{
  m_state = State::Idle;
  m_buf.clear();
  m_data.clear();
  m_error.clear();
  m_crc        = true;
  m_canSeen    = false;
  m_expected   = 1;
  m_blocks     = 0;
  m_errors     = 0;
  m_startTries = 0;
  m_idleMs     = 0;
}

QByteArray
CXmodemReceiver::start(void)
{
  reset();
  m_state      = State::Starting;
  m_startTries = 1;
  return QByteArray(1, CRC);
}

QByteArray
CXmodemReceiver::cancel(void)
{
  if (!isActive()) {
    return QByteArray();
  }
  m_state = State::Cancelled;
  m_buf.clear();
  return QByteArray(3, CAN);
}

///////////////////////////////////////////////////////////////////////////////
// fail / nak
//

QByteArray
CXmodemReceiver::fail(const QString& error)
{
  m_state = State::Failed;
  m_error = error;
  m_buf.clear();
  return QByteArray(3, CAN); // Tell the sender to stop
}

QByteArray
CXmodemReceiver::nak(void)
{
  m_buf.clear();
  m_idleMs = 0;
  if (++m_errors >= MAX_ERRORS) {
    return fail(QCoreApplication::translate("CXmodemReceiver", "Too many errors in a row"));
  }
  return QByteArray(1, NAK);
}

///////////////////////////////////////////////////////////////////////////////
// tick
//

QByteArray
CXmodemReceiver::tick(int ms)
{
  if (!isActive()) {
    return QByteArray();
  }
  m_idleMs += ms;

  // A block that stopped half way is asked for again
  if (!m_buf.isEmpty()) {
    if (m_idleMs < BYTE_TIMEOUT_MS) {
      return QByteArray();
    }
    if (State::Receiving == m_state) {
      return nak();
    }
    m_buf.clear(); // Not a block (text from the sender before it started)
  }

  if (State::Starting == m_state) {
    if (m_idleMs < START_INTERVAL_MS) {
      return QByteArray();
    }
    if (m_startTries >= START_TRIES) {
      return fail(QCoreApplication::translate("CXmodemReceiver", "The sender did not start"));
    }
    m_startTries++;
    m_idleMs = 0;
    if (m_startTries <= CRC_TRIES) {
      return QByteArray(1, CRC);
    }
    m_crc = false; // The sender may only know the checksum
    return QByteArray(1, NAK);
  }

  // Receiving
  if (m_idleMs >= BLOCK_TIMEOUT_MS) {
    return nak();
  }
  return QByteArray();
}

///////////////////////////////////////////////////////////////////////////////
// feed
//

QByteArray
CXmodemReceiver::feed(const QByteArray& data)
{
  if (!isActive() || data.isEmpty()) {
    return QByteArray();
  }
  m_idleMs = 0;
  m_buf.append(data);
  return parse();
}

QByteArray
CXmodemReceiver::parse(void)
{
  QByteArray reply;

  while (!m_buf.isEmpty() && isActive()) {
    const char c = m_buf.at(0);

    // Two CAN in a row: the sender gave up
    if (CAN == c) {
      m_buf.remove(0, 1);
      if (m_canSeen) {
        m_state = State::Failed;
        m_error = QCoreApplication::translate("CXmodemReceiver", "The sender cancelled the transfer");
        m_buf.clear();
        return reply;
      }
      m_canSeen = true;
      continue;
    }
    m_canSeen = false;

    if (EOT == c) {
      m_buf.clear();
      m_state = State::Done;
      reply.append(ACK);
      return reply;
    }

    if ((SOH != c) && (STX != c)) {
      m_buf.remove(0, 1); // Noise, or text the sender wrote before starting
      continue;
    }

    const int size  = (SOH == c) ? 128 : 1024;
    const int total = 3 + size + (m_crc ? 2 : 1);
    if (m_buf.size() < total) {
      return reply; // Wait for the rest of the block
    }

    const quint8 block   = static_cast<quint8>(m_buf.at(1));
    const quint8 inverse = static_cast<quint8>(m_buf.at(2));
    const char* payload  = m_buf.constData() + 3;
    bool ok              = (0xff == (block ^ inverse));
    if (ok) {
      if (m_crc) {
        const quint16 crc = static_cast<quint16>((static_cast<quint8>(m_buf.at(3 + size)) << 8) |
                                                 static_cast<quint8>(m_buf.at(3 + size + 1)));
        ok                = (crc == crc16(payload, size));
      }
      else {
        quint8 sum = 0;
        for (int i = 0; i < size; i++) {
          sum = static_cast<quint8>(sum + static_cast<quint8>(payload[i]));
        }
        ok = (sum == static_cast<quint8>(m_buf.at(3 + size)));
      }
    }
    if (!ok) {
      reply.append(nak());
      continue;
    }

    if (block == m_expected) {
      if (m_data.size() + size > MAX_SIZE) {
        reply.append(fail(QCoreApplication::translate("CXmodemReceiver", "The file is larger than 64 MB")));
        return reply;
      }
      m_data.append(payload, size);
      m_buf.remove(0, total);
      m_expected++;
      m_blocks++;
      m_errors = 0;
      m_state  = State::Receiving;
      reply.append(ACK);
    }
    else if ((m_blocks > 0) && (block == static_cast<quint8>(m_expected - 1))) {
      m_buf.remove(0, total); // Our ACK got lost: the sender repeats the block
      reply.append(ACK);
    }
    else {
      reply.append(fail(QCoreApplication::translate("CXmodemReceiver", "Block %1 came when %2 was expected")
                          .arg(block)
                          .arg(m_expected)));
      return reply;
    }
  }
  return reply;
}

///////////////////////////////////////////////////////////////////////////////
// CXmodemSender
//

void
CXmodemSender::reset(void)
{
  m_state = State::Idle;
  m_data.clear();
  m_error.clear();
  m_1k        = false;
  m_crc       = true;
  m_canSeen   = false;
  m_pos       = 0;
  m_blockSize = 128;
  m_number    = 1;
  m_errors    = 0;
  m_idleMs    = 0;
}

void
CXmodemSender::start(const QByteArray& data, bool use1k)
{
  reset();
  m_data  = data;
  m_1k    = use1k;
  m_state = State::Waiting;
}

QByteArray
CXmodemSender::cancel(void)
{
  if (!isActive()) {
    return QByteArray();
  }
  m_state = State::Cancelled;
  return QByteArray(3, CXmodemReceiver::CAN);
}

QByteArray
CXmodemSender::fail(const QString& error)
{
  m_state = State::Failed;
  m_error = error;
  return QByteArray(3, CXmodemReceiver::CAN); // Tell the receiver to stop
}

///////////////////////////////////////////////////////////////////////////////
// block
//
// The block at m_pos, as the receiver gets it

QByteArray
CXmodemSender::block(void)
{
  m_blockSize        = (m_1k && m_crc && ((m_data.size() - m_pos) > 896)) ? 1024 : 128;
  QByteArray payload = m_data.mid(m_pos, m_blockSize);
  payload.append(QByteArray(m_blockSize - payload.size(), 0x1a)); // Padding

  QByteArray out;
  out.reserve(m_blockSize + 5);
  out.append((1024 == m_blockSize) ? CXmodemReceiver::STX : CXmodemReceiver::SOH);
  out.append(static_cast<char>(m_number));
  out.append(static_cast<char>(0xff - m_number));
  out.append(payload);
  if (m_crc) {
    const quint16 crc = CXmodemReceiver::crc16(payload.constData(), payload.size());
    out.append(static_cast<char>(crc >> 8));
    out.append(static_cast<char>(crc & 0xff));
  }
  else {
    quint8 sum = 0;
    for (const char ch : payload) {
      sum = static_cast<quint8>(sum + static_cast<quint8>(ch));
    }
    out.append(static_cast<char>(sum));
  }
  m_idleMs = 0;
  return out;
}

///////////////////////////////////////////////////////////////////////////////
// resend
//
// The block (or EOT) again, after a NAK or a timeout

QByteArray
CXmodemSender::resend(void)
{
  m_idleMs = 0;
  if (++m_errors >= MAX_ERRORS) {
    return fail(QCoreApplication::translate("CXmodemSender", "Too many errors in a row"));
  }
  if (State::Ending == m_state) {
    return QByteArray(1, CXmodemReceiver::EOT);
  }
  return block();
}

///////////////////////////////////////////////////////////////////////////////
// tick
//

QByteArray
CXmodemSender::tick(int ms)
{
  if (!isActive()) {
    return QByteArray();
  }
  m_idleMs += ms;
  if (State::Waiting == m_state) {
    if (m_idleMs >= START_TIMEOUT_MS) {
      return fail(QCoreApplication::translate("CXmodemSender", "The receiver did not start"));
    }
    return QByteArray();
  }
  if (m_idleMs >= REPLY_TIMEOUT_MS) {
    return resend();
  }
  return QByteArray();
}

///////////////////////////////////////////////////////////////////////////////
// feed
//
// One answer is acted on per call: what follows it in the same read was sent
// before the receiver got our reply (repeated start requests, for example).

QByteArray
CXmodemSender::feed(const QByteArray& data)
{
  if (!isActive()) {
    return QByteArray();
  }

  for (const char c : data) {

    // Two CAN in a row: the receiver gave up
    if (CXmodemReceiver::CAN == c) {
      if (m_canSeen) {
        m_state = State::Failed;
        m_error = QCoreApplication::translate("CXmodemSender", "The receiver cancelled the transfer");
        return QByteArray();
      }
      m_canSeen = true;
      continue;
    }
    m_canSeen = false;

    switch (m_state) {

      case State::Waiting:
        if ((CXmodemReceiver::CRC != c) && (CXmodemReceiver::NAK != c)) {
          continue; // Text from the device before it starts receiving
        }
        m_crc    = (CXmodemReceiver::CRC == c);
        m_errors = 0;
        if (m_data.isEmpty()) {
          m_state  = State::Ending;
          m_idleMs = 0;
          return QByteArray(1, CXmodemReceiver::EOT);
        }
        m_state = State::Sending;
        return block();

      case State::Sending:
        if (CXmodemReceiver::ACK == c) {
          m_pos += m_blockSize;
          m_number++;
          m_errors = 0;
          if (m_pos >= m_data.size()) {
            m_pos    = m_data.size();
            m_state  = State::Ending;
            m_idleMs = 0;
            return QByteArray(1, CXmodemReceiver::EOT);
          }
          return block();
        }
        if (CXmodemReceiver::NAK == c) {
          return resend();
        }
        continue; // A late start request ('C') or noise: the timeout sends again

      case State::Ending:
        if (CXmodemReceiver::ACK == c) {
          m_state = State::Done;
          return QByteArray();
        }
        if (CXmodemReceiver::NAK == c) {
          return resend(); // Some receivers NAK the first EOT
        }
        continue;

      default:
        return QByteArray();
    }
  }
  return QByteArray();
}
