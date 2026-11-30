// rs232kermit.h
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

#ifndef RS232KERMIT_H
#define RS232KERMIT_H

#include "rs232xmodem.h" // CXmodemFile

#include <QByteArray>
#include <QList>
#include <QString>

/*!
  Kermit packets and parameters shared by the sender and the receiver of
  the raw RS-232 window (no port and no timers, so it can be tested).

  A packet is MARK (SOH) LEN SEQ TYPE DATA CHECK EOL, all printable except
  MARK and EOL. Long packets (LEN = ' ') carry LENX1 LENX2 HCHECK after
  TYPE. The block check is type 1 (6 bit sum), 2 (12 bit sum) or 3
  (CRC-16/KERMIT); S packets and their ACK always use type 1.

  The parameters are exchanged in the S packet and its ACK: packet length
  (and long packets, attribute packets), end of line, control prefix ('#'), 8th bit prefix
  ('&' when one side needs it; this side says 'Y': it can do it but does
  not need it), block check type and repeat prefix ('~').

  Data is encoded with these prefixes: control characters as '#' and the
  character XOR 64, the prefixes themselves after '#', repeated bytes as
  '~' count byte, bytes with the 8th bit set after '&' when 8th bit
  prefixing is used.
*/
class CKermit
{
public:
  struct Packet
  {
    int seq   = 0;
    char type = 0;
    QByteArray data; ///< Still encoded (prefixes)
  };

  /// Kermit's tochar(), unchar() and ctl()
  static char tochar(int x) { return static_cast<char>(x + 32); }
  static int unchar(char c) { return static_cast<quint8>(c) - 32; }
  static char ctl(char c) { return static_cast<char>(static_cast<quint8>(c) ^ 64); }

  /// Block checks over the packet from LEN to the end of DATA
  static QByteArray check1(const QByteArray& bytes);
  static QByteArray check2(const QByteArray& bytes);
  static QByteArray check3(const QByteArray& bytes);

  /// CRC-16/KERMIT (crc16Kermit("123456789") = 0x2189)
  static quint16 crc16Kermit(const char* data, int size);

  static constexpr char MARK = 0x01;

  /// Longest packet this side receives (long packets)
  static constexpr int MAX_LONG = 4000;

  /// Packets sent again before giving up
  static constexpr int MAX_RETRIES = 10;

  /// Time to wait for the other side's packet before sending again
  static constexpr int TIMEOUT_MS = 5000;

  CKermit() { resetKermit(); }

  /// Encode data bytes for a packet, as many as fit in max characters;
  /// used gets the number of bytes taken
  QByteArray encode(const QByteArray& data, int from, int max, int& used) const;

  /// Decode packet data (false if a prefix is not followed by its character)
  bool decode(const QByteArray& data, QByteArray& out) const;

  /// Data of an S packet or its ACK with this side's parameters
  QByteArray initData(void) const;

  /// Take the other side's parameters (from its S packet or the ACK of ours)
  void takeInit(const QByteArray& data);

  /// A packet with the current block check (type 1 for S and its ACK)
  QByteArray packet(int seq, char type, const QByteArray& data, bool initCheck = false) const;

  /// Add received bytes
  void addBytes(const QByteArray& bytes) { m_in.append(bytes); }

  /*!
    The next good packet from the received bytes, if there is one. Damaged
    packets are counted in badPackets() and dropped. initCheck: expect the
    type 1 block check (before the parameters are agreed).
  */
  bool nextPacket(Packet& packet, bool initCheck);

  /// Damaged packets found since the last call
  int takeBadPackets(void);

  /// Most data characters in a packet to the other side
  int maxData(void) const;

  /// Block check type in use (1, 2 or 3)
  int checkType(void) const { return m_check; }

  /// Agreed block check type, used after the S/ACK exchange
  void useAgreedCheck(void) { m_check = m_agreedCheck; }

protected:
  void resetKermit(void);

  // Agreed parameters
  int m_check;       ///< Block check in use
  int m_agreedCheck; ///< Block check agreed on
  char m_qctl;       ///< Control prefix this side sends
  char m_peerQctl;   ///< Control prefix the other side sends
  char m_qbin;       ///< 8th bit prefix, 0 if not used
  char m_rept;       ///< Repeat prefix, 0 if not used
  char m_eol;        ///< End of line the other side wants
  int m_npad;        ///< Padding the other side wants
  char m_padc;
  int m_peerMaxl;    ///< Longest normal packet the other side takes (LEN)
  int m_peerMaxLong; ///< Longest long packet the other side takes
  bool m_attributes; ///< Attribute packets (A) agreed
  bool m_long;       ///< Long packets agreed

private:
  QByteArray m_in;
  int m_bad;
};

/*!
  Kermit receiver: receives one or more files (C-Kermit, G-Kermit, E-Kermit
  send). A file name in Kermit's common form (all upper case, as G-Kermit
  and C-Kermit send by default) is stored in lower case, as C-Kermit does. Waits for the sender's S packet; damaged or missing packets are
  NAKed, a repeated packet is ACKed again. Finished files are taken with
  takeFiles(). Received bytes go to feed(), the time that passed to tick();
  both return the bytes to send.
*/
class CKermitReceiver : public CKermit
{
public:
  enum class State
  {
    Idle,
    Starting,  ///< Waiting for the S packet
    Receiving, ///< Files are coming
    Done,
    Failed,
    Cancelled
  };

  /// Time to wait for the sender to start
  static constexpr int START_TIMEOUT_MS = 60000;

  /// Largest file received
  static constexpr qint64 MAX_SIZE = 64 * 1024 * 1024;

  CKermitReceiver() { reset(); }

  /// Start; nothing is sent until the sender starts
  QByteArray start(void);

  QByteArray feed(const QByteArray& data);
  QByteArray tick(int ms);
  QByteArray cancel(void);
  void reset(void);

  State state(void) const { return m_state; }
  bool isActive(void) const { return (State::Starting == m_state) || (State::Receiving == m_state); }

  /// The file being received (no size is known unless the sender sent attributes)
  const CXmodemFile& current(void) const { return m_file; }
  bool inFile(void) const { return m_inFile; }

  QList<CXmodemFile> takeFiles(void);
  const QString& error(void) const { return m_error; }

private:
  QByteArray handle(const Packet& packet);
  QByteArray ack(int seq, const QByteArray& data = QByteArray(), bool initCheck = false);
  QByteArray fail(const QString& error);

  State m_state;
  CXmodemFile m_file;
  QList<CXmodemFile> m_files;
  QString m_error;
  bool m_inFile;
  int m_expected;     ///< Sequence number of the next packet
  QByteArray m_lastAck; ///< Sent again when the sender repeats a packet
  int m_retries;
  int m_idleMs;
  int m_waitMs;
};

/*!
  Kermit sender: sends one or more files (to C-Kermit, G-Kermit, E-Kermit
  receive). Each packet waits for its ACK; NAKed or unanswered packets are
  sent again. When the receiver takes attribute packets, each file is
  announced as binary with its size, so the receiver does not convert it
  as text. If the B packet at the end is not answered the transfer still
  counts as done: every file was ACKed already. Received bytes go to
  feed(), the time that passed to tick(); both return the bytes to send.
*/
class CKermitSender : public CKermit
{
public:
  enum class State
  {
    Idle,
    Init,    ///< S sent
    File,    ///< F sent
    Attr,    ///< A sent (file type binary and size)
    Data,    ///< D sent
    Eof,     ///< Z sent
    Break,   ///< B sent
    Done,
    Failed,
    Cancelled
  };

  /// Time to wait for the receiver to start
  static constexpr int START_TIMEOUT_MS = 60000;

  CKermitSender() { reset(); }

  /// Start sending files; returns the S packet
  QByteArray start(const QList<CXmodemFile>& files);

  QByteArray feed(const QByteArray& data);
  QByteArray tick(int ms);
  QByteArray cancel(void);
  void reset(void);

  State state(void) const { return m_state; }
  bool isActive(void) const
  {
    return (State::Init == m_state) || (State::File == m_state) || (State::Attr == m_state) || (State::Data == m_state) ||
           (State::Eof == m_state) || (State::Break == m_state);
  }

  const QString& error(void) const { return m_error; }

  /// Bytes of the current file ACKed
  qint64 sent(void) const { return m_pos; }
  qint64 size(void) const { return m_data.size(); }
  int fileIndex(void) const { return m_fileIndex; }
  int fileCount(void) const { return static_cast<int>(m_files.size()); }
  QString fileName(void) const;
  qint64 totalSize(void) const;

private:
  QByteArray handle(const Packet& packet);
  QByteArray send(char type, const QByteArray& data);
  QByteArray next(void);
  QByteArray nextFile(void);
  QByteArray fail(const QString& error);

  State m_state;
  QList<CXmodemFile> m_files;
  int m_fileIndex;
  QByteArray m_data;
  qint64 m_pos;      ///< Bytes of the file ACKed
  int m_pending;     ///< Bytes in the D packet waiting for ACK
  bool m_skip;       ///< The receiver asked to skip the file
  int m_seq;         ///< Sequence number of the packet waiting for ACK
  QByteArray m_last; ///< The packet waiting for ACK
  QString m_error;
  int m_retries;
  int m_idleMs;
  int m_waitMs;
};

#endif // RS232KERMIT_H
