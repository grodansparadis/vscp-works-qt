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
#include <QList>
#include <QString>

/*!
  A file of a YMODEM batch (or the one file of an XMODEM transfer)
*/
struct CXmodemFile
{
  QString name;     ///< Name as the sender gave it (empty for XMODEM)
  qint64 size = -1; ///< Size from the YMODEM header, -1 if not known
  QByteArray data;
};

/*!
  XMODEM and YMODEM receiver of the raw RS-232 window (no port and no
  timers, so it can be tested).

  XMODEM: checksum, CRC and 1K (128 and 1024 byte blocks, also mixed). The
  receiver starts the transfer: it sends 'C' to ask for CRC mode and, if the
  sender does not answer, falls back to NAK (checksum mode), as rx and lrzsz
  do. XMODEM has no file length: the last block is padded (usually with
  0x1A) and the padding is kept in data().

  YMODEM (batch): always CRC. Each file starts with block 0, which holds the
  file name and size; then come the data blocks (1, 2, ...) and EOT. The
  data is cut to the size from block 0. A block 0 with an empty name ends
  the batch. Finished files are taken with takeFiles().

  Received bytes go to feed(), the time that passed to tick(). Both return
  the bytes to send back to the sender (ACK, NAK, CAN ...), which may be
  empty. The transfer is over when state() is Done, Failed or Cancelled.
*/
class CXmodemReceiver
{
public:
  enum class State
  {
    Idle,      ///< Not started
    Starting,  ///< Asking the sender to start a file ('C' or NAK)
    Receiving, ///< Blocks are coming
    Done,      ///< The transfer is over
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

  /// 'C' requests before falling back to checksum mode (NAK), XMODEM only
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
  QByteArray start(bool ymodem = false);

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

  /// True for a YMODEM transfer
  bool ymodem(void) const { return m_ymodem; }

  /// XMODEM: the received file (with the padding of the last block)
  const QByteArray& data(void) const { return m_file.data; }

  /// YMODEM: the file being received (name, size and data so far)
  const CXmodemFile& current(void) const { return m_file; }

  /// YMODEM: files received completely since the last call
  QList<CXmodemFile> takeFiles(void);

  /// Why the transfer failed
  const QString& error(void) const { return m_error; }

  /// True if the blocks use CRC-16, false for the 8 bit checksum
  bool crcMode(void) const { return m_crc; }

  /// Data blocks received of the current file
  int blocks(void) const { return m_blocks; }

  /// CRC-16/XMODEM (polynomial 0x1021, start 0)
  static quint16 crc16(const char* data, int size);

private:
  QByteArray parse(void);
  QByteArray fail(const QString& error);
  QByteArray nak(void);
  QByteArray header(const char* payload, int size);
  QByteArray nextFile(void);

  State m_state;
  QByteArray m_buf; ///< Received bytes not yet handled
  CXmodemFile m_file;
  QList<CXmodemFile> m_files; ///< YMODEM: finished files not yet taken
  QString m_error;
  bool m_ymodem;
  bool m_header; ///< YMODEM: block 0 (file name and size) comes next
  bool m_crc;
  bool m_canSeen;    ///< A CAN was received (two in a row cancel)
  quint8 m_expected; ///< Number of the next block
  int m_blocks;
  int m_errors;
  int m_startTries;
  int m_idleMs; ///< Time since something was received or requested
};

/*!
  XMODEM and YMODEM sender of the raw RS-232 window (no port and no timers,
  so it can be tested).

  The receiver starts each file: 'C' asks for CRC-16, NAK for the 8 bit
  checksum (XMODEM only; YMODEM is always CRC). With 1K, 1024 byte blocks
  are sent when the receiver asked for CRC and more than 896 bytes are left;
  the rest goes in 128 byte blocks. A checksum receiver always gets 128 byte
  blocks. Blocks are padded with 0x1A. YMODEM always uses 1K.

  YMODEM sends block 0 with the file name and size before each file, and a
  block 0 with no name after the last one. If that last block is not
  answered within END_TIMEOUT_MS the transfer is still Done: every file was
  ACKed already, and receivers (lrzsz rb) may exit before their ACK gets
  through.

  Received bytes go to feed(), the time that passed to tick(). Both return
  the bytes to send (a block, EOT, CAN ...), which may be empty. The
  transfer is over when state() is Done, Failed or Cancelled.
*/
class CXmodemSender
{
public:
  enum class State
  {
    Idle,      ///< Not started
    Waiting,   ///< Waiting for the receiver to ask for a file ('C' or NAK)
    Sending,   ///< A block was sent, waiting for ACK
    Ending,    ///< EOT was sent, waiting for ACK
    Done,      ///< The transfer is over
    Failed,    ///< Gave up (see error())
    Cancelled  ///< Cancelled with cancel()
  };

  /// Time to wait for the receiver to start
  static constexpr int START_TIMEOUT_MS = 60000;

  /// Time to wait for the answer to a block or EOT before sending it again
  static constexpr int REPLY_TIMEOUT_MS = 10000;

  /// YMODEM: time to wait for the ACK of the block that ends the batch
  static constexpr int END_TIMEOUT_MS = 2000;

  /// Errors in a row before giving up
  static constexpr int MAX_ERRORS = 10;

  CXmodemSender() { reset(); }

  /// Start sending data with XMODEM; nothing is sent until the receiver asks
  void start(const QByteArray& data, bool use1k);

  /// Start sending files with YMODEM (name and data of each)
  void startYmodem(const QList<CXmodemFile>& files);

  /// Process received bytes; returns what to send
  QByteArray feed(const QByteArray& data);

  /// Let ms milliseconds pass; returns what to send because of a timeout
  QByteArray tick(int ms);

  /// Stop the transfer; returns the cancel sequence to send
  QByteArray cancel(void);

  /// Back to Idle, everything forgotten
  void reset(void);

  State state(void) const { return m_state; }

  /// True while a transfer is going on
  bool isActive(void) const
  {
    return (State::Waiting == m_state) || (State::Sending == m_state) || (State::Ending == m_state);
  }

  /// True for a YMODEM transfer
  bool ymodem(void) const { return m_ymodem; }

  /// Why the transfer failed
  const QString& error(void) const { return m_error; }

  /// True if the blocks use CRC-16, false for the 8 bit checksum
  bool crcMode(void) const { return m_crc; }

  /// True if 1024 byte blocks may be sent
  bool use1k(void) const { return m_1k; }

  /// Bytes of the current file the receiver has ACKed
  qint64 sent(void) const { return m_pos; }

  /// Size of the current file
  qint64 size(void) const { return m_data.size(); }

  /// YMODEM: index of the current file (equal to fileCount() at the end)
  int fileIndex(void) const { return m_fileIndex; }

  /// Number of files (1 for XMODEM)
  int fileCount(void) const { return m_ymodem ? static_cast<int>(m_files.size()) : 1; }

  /// YMODEM: name of the current file
  QString fileName(void) const;

  /// Bytes of all files
  qint64 totalSize(void) const;

private:
  QByteArray block(void);
  QByteArray headerBlock(void);
  QByteArray makeBlock(quint8 number, QByteArray payload, int size);
  QByteArray resend(void);
  QByteArray fail(const QString& error);
  void selectFile(int index);

  State m_state;
  QByteArray m_data; ///< The current file
  QList<CXmodemFile> m_files;
  QString m_error;
  bool m_ymodem;
  bool m_header; ///< YMODEM: block 0 is what is sent (or asked for) next
  int m_fileIndex;
  bool m_1k;
  bool m_crc;
  bool m_canSeen;
  qint64 m_pos;    ///< Start of the block being sent
  int m_blockSize; ///< Size of the block being sent
  quint8 m_number; ///< Number of the block being sent
  int m_errors;
  int m_idleMs;
};

#endif // RS232XMODEM_H
