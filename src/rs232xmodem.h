// rs232xmodem.h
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

#ifndef RS232XMODEM_H
#define RS232XMODEM_H

#include <QByteArray>
#include <QString>

/*!
  XMODEM receiver of the raw RS-232 window (no port and no timers, so it can
  be tested).

  Handles XMODEM with checksum, XMODEM-CRC and XMODEM-1K (128 and 1024 byte
  blocks, also mixed). The receiver starts the transfer: it sends 'C' to ask
  for CRC mode and, if the sender does not answer, falls back to NAK
  (checksum mode), as rx and lrzsz do.

  Received bytes go to feed(), the time that passed to tick(). Both return
  the bytes to send back to the sender (ACK, NAK, CAN ...), which may be
  empty. The transfer is over when state() is Done, Failed or Cancelled.

  XMODEM has no file length: the last block is padded (usually with 0x1A)
  and the padding is kept in data().
*/
class CXmodemReceiver
{
public:
  enum class State
  {
    Idle,      ///< Not started
    Starting,  ///< Asking the sender to start ('C' or NAK)
    Receiving, ///< Blocks are coming
    Done,      ///< The sender sent EOT, data() holds the file
    Failed,    ///< Gave up (see error())
    Cancelled  ///< Cancelled with cancel()
  };

  static constexpr char SOH = 0x01; ///< 128 byte block
  static constexpr char STX = 0x02; ///< 1024 byte block
  static constexpr char EOT = 0x04;
  static constexpr char ACK = 0x06;
  static constexpr char NAK = 0x15;
  static constexpr char CAN = 0x18;
  static constexpr char CRC = 'C';

  /// Time between start requests
  static constexpr int START_INTERVAL_MS = 3000;

  /// 'C' requests before falling back to checksum mode (NAK)
  static constexpr int CRC_TRIES = 3;

  /// Start requests in all before giving up
  static constexpr int START_TRIES = 20;

  /// Silence before a block is asked for again
  static constexpr int BLOCK_TIMEOUT_MS = 10000;

  /// Silence inside a block before the partial block is thrown away
  static constexpr int BYTE_TIMEOUT_MS = 1000;

  /// Errors in a row before giving up
  static constexpr int MAX_ERRORS = 10;

  /// Largest file received
  static constexpr qint64 MAX_SIZE = 64 * 1024 * 1024;

  CXmodemReceiver() { reset(); }

  /// Start a transfer; returns the first request ('C') to send
  QByteArray start(void);

  /// Process received bytes; returns the reply
  QByteArray feed(const QByteArray& data);

  /// Let ms milliseconds pass; returns what to send because of a timeout
  QByteArray tick(int ms);

  /// Stop the transfer; returns the cancel sequence to send
  QByteArray cancel(void);

  /// Back to Idle, everything forgotten
  void reset(void);

  State state(void) const { return m_state; }

  /// True while a transfer is going on
  bool isActive(void) const { return (State::Starting == m_state) || (State::Receiving == m_state); }

  /// The received file (with the padding of the last block)
  const QByteArray& data(void) const { return m_data; }

  /// Why the transfer failed
  const QString& error(void) const { return m_error; }

  /// True if the blocks use CRC-16, false for the 8 bit checksum
  bool crcMode(void) const { return m_crc; }

  /// Blocks received
  int blocks(void) const { return m_blocks; }

  /// CRC-16/XMODEM (polynomial 0x1021, start 0)
  static quint16 crc16(const char* data, int size);

private:
  QByteArray parse(void);
  QByteArray fail(const QString& error);
  QByteArray nak(void);

  State m_state;
  QByteArray m_buf;  ///< Received bytes not yet handled
  QByteArray m_data; ///< The file
  QString m_error;
  bool m_crc;
  bool m_canSeen;    ///< A CAN was received (two in a row cancel)
  quint8 m_expected; ///< Number of the next block
  int m_blocks;
  int m_errors;
  int m_startTries;
  int m_idleMs; ///< Time since something was received or requested
};

#endif // RS232XMODEM_H
