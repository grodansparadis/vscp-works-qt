// rs232zmodem.h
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

#ifndef RS232ZMODEM_H
#define RS232ZMODEM_H

#include "rs232xmodem.h" // CXmodemFile, CRC-16

#include <QByteArray>
#include <QList>
#include <QString>

/*!
  ZMODEM framing (headers and data subpackets), as in lrzsz.

  Headers carry a type and four bytes. For position headers (ZRPOS, ZDATA,
  ZEOF, ZACK) the four bytes are a little endian file position; for flag
  headers (ZRINIT, ZFILE ...) ZF0 is the last byte. Both are held as one
  32 bit value (arg) here: position = arg, ZF0 = arg >> 24.

  Hex headers (**^XB...) are used by the receiver and for ZRQINIT/ZFIN,
  binary headers with CRC-16 (^XA) or CRC-32 (^XC) by the sender. Data
  follows ZFILE, ZDATA, ZSINIT and ZCOMMAND headers as subpackets that end
  with ZDLE and ZCRCE/ZCRCG/ZCRCQ/ZCRCW and a CRC of the same size as the
  header's.

  The decoder is fed bytes and gives events: headers with a good CRC,
  data subpackets (with ok false for a bad CRC) and Cancel (five CAN in a
  row). XON/XOFF bytes in binary data are dropped, as they are flow control.
*/
class CZmodemCodec
{
public:
  static constexpr char ZPAD   = '*';
  static constexpr char ZDLE   = 0x18;
  static constexpr char ZBIN   = 'A';
  static constexpr char ZHEX   = 'B';
  static constexpr char ZBIN32 = 'C';

  /// Frame types
  enum Type
  {
    ZRQINIT = 0,
    ZRINIT,
    ZSINIT,
    ZACK,
    ZFILE,
    ZSKIP,
    ZNAK,
    ZABORT,
    ZFIN,
    ZRPOS,
    ZDATA,
    ZEOF,
    ZFERR,
    ZCRC,
    ZCHALLENGE,
    ZCOMPL,
    ZCAN,
    ZFREECNT,
    ZCOMMAND,
    ZSTDERR
  };

  /// Ends of data subpackets
  static constexpr char ZCRCE = 'h'; ///< End of frame, header follows
  static constexpr char ZCRCG = 'i'; ///< More data follows
  static constexpr char ZCRCQ = 'j'; ///< More data follows, ZACK expected
  static constexpr char ZCRCW = 'k'; ///< End of frame, ZACK expected
  static constexpr char ZRUB0 = 'l'; ///< Escaped 0x7f
  static constexpr char ZRUB1 = 'm'; ///< Escaped 0xff

  /// ZRINIT flags (ZF0)
  static constexpr quint8 CANFDX  = 0x01; ///< Full duplex
  static constexpr quint8 CANOVIO = 0x02; ///< Can receive while writing to disk
  static constexpr quint8 CANFC32 = 0x20; ///< CRC-32
  static constexpr quint8 ESCCTL  = 0x40; ///< Escape all control characters

  /// Longest data subpacket accepted
  static constexpr int MAX_SUBPACKET = 8192;

  struct Event
  {
    enum class Kind
    {
      Header,
      Data,
      Cancel
    };
    Kind kind = Kind::Header;
    int type    = 0;     ///< Header: frame type
    quint32 arg = 0;     ///< Header: position or flags
    bool crc32  = false; ///< Header/Data: CRC-32 was used
    QByteArray data;     ///< Data: the payload
    char end = 0;        ///< Data: ZCRCE, ZCRCG, ZCRCQ or ZCRCW
    bool ok  = true;     ///< Data: the CRC was right
  };

  CZmodemCodec() { reset(); }

  /// Forget the decoder state
  void reset(void);

  /// Escape all control characters when encoding (the receiver asked with ESCCTL)
  void setEscapeControl(bool on) { m_escapeCtl = on; }

  /// Decode received bytes
  void feed(const QByteArray& bytes);

  /// Decode one byte; true if it completed an event (see takeEvents())
  bool feedByte(char c);

  /// Ignore data until the next header (after asking for a resend)
  void skipToHeader(void) { m_st = St::Search; m_data.clear(); m_esc = false; }

  /// Events decoded since the last call
  QList<Event> takeEvents(void);

  /// Hex header (receiver headers, ZRQINIT, ZFIN)
  QByteArray hexHeader(int type, quint32 arg);

  /// Binary header with CRC-16 or CRC-32
  QByteArray binHeader(int type, quint32 arg, bool crc32);

  /// Data subpacket
  QByteArray subpacket(const QByteArray& data, char end, bool crc32);

  /// The bytes of a cancel: ten CAN and ten backspaces, as lrzsz sends
  static QByteArray cancelSequence(void);

  /// CRC-32 (IEEE, as zlib) of data, starting from crc (not inverted)
  static quint32 crc32Update(quint32 crc, const char* data, int size);

  /// CRC-32 (IEEE) of data, inverted as stored: crc32("123456789") = 0xCBF43926
  static quint32 crc32(const char* data, int size);

private:
  enum class St
  {
    Search,  ///< Looking for ZPAD
    Pad,     ///< After ZPAD
    PadDle,  ///< After ZPAD ZDLE
    Hex,     ///< Hex header digits
    Bin,     ///< Binary header bytes
    Data,    ///< Data subpacket bytes
    DataCrc  ///< CRC after a subpacket
  };

  void escape(char c, QByteArray& out);
  void decode(char c);
  bool unescape(char c, char& out) const;
  void dataEvent(bool ok);

  St m_st;
  bool m_escapeCtl;
  char m_lastSent;
  int m_canRun;      ///< CAN in a row
  bool m_esc;        ///< ZDLE seen in binary data
  bool m_binCrc32;   ///< The binary header being read uses CRC-32
  bool m_dataCrc32;  ///< The data being read uses CRC-32
  QByteArray m_buf;  ///< Header bytes or hex digits being read
  QByteArray m_data; ///< Subpacket being read
  char m_end;
  QByteArray m_crc;
  QList<Event> m_events;
};

/*!
  ZMODEM receiver of the raw RS-232 window (no port and no timers, so it can
  be tested). Receives one or more files from a ZMODEM sender (lrzsz sz),
  with CRC-32 and full streaming. Damaged data is asked for again from the
  last good position (ZRPOS).

  Received bytes go to feed(), the time that passed to tick(). Both return
  the bytes to send back. Finished files are taken with takeFiles(). The
  transfer is over when state() is Done, Failed or Cancelled.
*/
class CZmodemReceiver
{
public:
  enum class State
  {
    Idle,      ///< Not started
    Starting,  ///< ZRINIT sent, waiting for a file (or the end)
    Receiving, ///< A file is coming
    Finishing, ///< ZFIN answered, waiting for the sender's "OO"
    Done,
    Failed,
    Cancelled
  };

  /// Time between ZRINIT while waiting for the sender
  static constexpr int START_INTERVAL_MS = 3000;

  /// ZRINIT sent before giving up
  static constexpr int START_TRIES = 20;

  /// Silence while receiving before the data is asked for again
  static constexpr int DATA_TIMEOUT_MS = 10000;

  /// Time to wait for "OO" after ZFIN
  static constexpr int FINISH_TIMEOUT_MS = 1000;

  /// Errors in a row before giving up
  static constexpr int MAX_ERRORS = 10;

  /// Largest file received
  static constexpr qint64 MAX_SIZE = 64 * 1024 * 1024;

  CZmodemReceiver() { reset(); }

  /// Start; returns the first ZRINIT to send
  QByteArray start(void);

  QByteArray feed(const QByteArray& data);
  QByteArray tick(int ms);
  QByteArray cancel(void);
  void reset(void);

  State state(void) const { return m_state; }
  bool isActive(void) const
  {
    return (State::Starting == m_state) || (State::Receiving == m_state) || (State::Finishing == m_state);
  }

  /// The file being received (name, size and data so far)
  const CXmodemFile& current(void) const { return m_file; }

  /// Files received completely since the last call
  QList<CXmodemFile> takeFiles(void);

  const QString& error(void) const { return m_error; }

private:
  QByteArray zrinit(void);
  QByteArray fail(const QString& error);
  QByteArray retry(void);
  QByteArray fileInfo(const QByteArray& data);
  QByteArray handle(const CZmodemCodec::Event& event);

  CZmodemCodec m_codec;
  State m_state;
  CXmodemFile m_file;
  QList<CXmodemFile> m_files;
  QString m_error;
  bool m_inFile;         ///< A file was announced (ZFILE) and not finished
  bool m_expectFileInfo; ///< The subpacket after ZFILE comes next
  bool m_expectSinit;    ///< The subpacket after ZSINIT comes next
  bool m_acceptData;     ///< The ZDATA frame being received starts at our position
  qint64 m_offset;       ///< Bytes of the current file received
  int m_oCount;          ///< 'O' received after ZFIN
  int m_errors;
  int m_startTries;
  int m_idleMs;
};

/*!
  ZMODEM sender of the raw RS-232 window (no port and no timers, so it can
  be tested). Sends one or more files to a ZMODEM receiver (lrzsz rz), with
  CRC-32 when the receiver can (else CRC-16), streaming when the receiver
  can take it (else one subpacket at a time, waiting for ZACK). A ZRPOS from
  the receiver makes it go on from that position.

  It starts with "rz\r" and ZRQINIT, which also starts rz on a device with
  a shell. Received bytes go to feed(), the time that passed to tick(); both
  return the bytes to send. While streaming, pull() gives the next data:
  the window calls it when the port has room.
*/
class CZmodemSender
{
public:
  enum class State
  {
    Idle,
    Waiting,   ///< ZRQINIT sent, waiting for ZRINIT
    FileSent,  ///< ZFILE sent, waiting for ZRPOS or ZSKIP
    Streaming, ///< Sending data (pull())
    EofSent,   ///< ZEOF sent, waiting for ZRINIT
    FinSent,   ///< ZFIN sent, waiting for ZFIN
    Done,
    Failed,
    Cancelled
  };

  /// Time to wait for the receiver to start
  static constexpr int START_TIMEOUT_MS = 60000;

  /// Time between ZRQINIT while waiting
  static constexpr int START_INTERVAL_MS = 3000;

  /// Time to wait for an answer before sending again
  static constexpr int REPLY_TIMEOUT_MS = 10000;

  /// Time to wait for the receiver's ZFIN; all files are done by then
  static constexpr int FIN_TIMEOUT_MS = 3000;

  /// Errors in a row before giving up
  static constexpr int MAX_ERRORS = 10;

  /// Data bytes per subpacket
  static constexpr int BLOCK = 1024;

  CZmodemSender() { reset(); }

  /// Start sending files; returns "rz\r" and ZRQINIT
  QByteArray start(const QList<CXmodemFile>& files);

  QByteArray feed(const QByteArray& data);
  QByteArray tick(int ms);

  /// While streaming: the next data, about maxBytes (whole subpackets)
  QByteArray pull(int maxBytes);

  QByteArray cancel(void);
  void reset(void);

  State state(void) const { return m_state; }
  bool isActive(void) const
  {
    return (State::Waiting == m_state) || (State::FileSent == m_state) || (State::Streaming == m_state) ||
           (State::EofSent == m_state) || (State::FinSent == m_state);
  }

  /// True when pull() has data to give
  bool wantsToSend(void) const { return (State::Streaming == m_state) && !m_waitAck; }

  const QString& error(void) const { return m_error; }

  /// Bytes of the current file handed out
  qint64 sent(void) const { return m_pos; }

  /// Size of the current file
  qint64 size(void) const { return m_data.size(); }

  int fileIndex(void) const { return m_fileIndex; }
  int fileCount(void) const { return static_cast<int>(m_files.size()); }
  QString fileName(void) const;
  qint64 totalSize(void) const;

  /// True when CRC-32 is used
  bool crc32(void) const { return m_crc32; }

private:
  QByteArray fileFrame(void);
  QByteArray nextFile(void);
  QByteArray resend(void);
  QByteArray fail(const QString& error);

  CZmodemCodec m_codec;
  State m_state;
  QList<CXmodemFile> m_files;
  int m_fileIndex;
  QByteArray m_data;
  qint64 m_pos;
  bool m_frameOpen; ///< A ZDATA header was sent and its frame goes on
  bool m_waitAck;   ///< A ZCRCW subpacket was sent, waiting for ZACK
  qint64 m_packetStart; ///< Start of the subpacket waiting for ZACK
  bool m_crc32;
  int m_rxBuffer;   ///< Receiver buffer size from ZRINIT (0: streaming)
  QByteArray m_last; ///< Last control frame, sent again on ZNAK or timeout
  QString m_error;
  int m_errors;
  int m_idleMs;
  int m_waitMs; ///< Time waiting for the receiver to start
};

#endif // RS232ZMODEM_H
