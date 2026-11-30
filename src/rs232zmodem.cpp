// rs232zmodem.cpp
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

#include "rs232zmodem.h"

#include <QCoreApplication>

#include <algorithm>

namespace {

QString
tr(const char* text)
{
  return QCoreApplication::translate("CZmodem", text);
}

constexpr char XON  = 0x11;
constexpr char XOFF = 0x13;
constexpr char CAN  = 0x18;

/// Flow control bytes, dropped from binary data
bool
isFlowControl(char c)
{
  const quint8 b = static_cast<quint8>(c) & 0x7f;
  return (XON == b) || (XOFF == b);
}

int
hexValue(char c)
{
  if ((c >= '0') && (c <= '9')) {
    return c - '0';
  }
  if ((c >= 'a') && (c <= 'f')) {
    return c - 'a' + 10;
  }
  if ((c >= 'A') && (c <= 'F')) {
    return c - 'A' + 10;
  }
  return -1;
}

/// The four header bytes of arg, ZP0 (least significant) first
QByteArray
argBytes(quint32 arg)
{
  QByteArray b;
  for (int i = 0; i < 4; i++) {
    b.append(static_cast<char>((arg >> (8 * i)) & 0xff));
  }
  return b;
}

quint32
argFrom(const QByteArray& b, int at)
{
  quint32 arg = 0;
  for (int i = 0; i < 4; i++) {
    arg |= static_cast<quint32>(static_cast<quint8>(b.at(at + i))) << (8 * i);
  }
  return arg;
}

} // namespace

///////////////////////////////////////////////////////////////////////////////
// CRC-32
//

quint32
CZmodemCodec::crc32Update(quint32 crc, const char* data, int size)
{
  static quint32 table[256];
  static bool init = false;
  if (!init) {
    for (quint32 i = 0; i < 256; i++) {
      quint32 c = i;
      for (int k = 0; k < 8; k++) {
        c = (c & 1) ? (0xedb88320u ^ (c >> 1)) : (c >> 1);
      }
      table[i] = c;
    }
    init = true;
  }
  for (int i = 0; i < size; i++) {
    crc = table[(crc ^ static_cast<quint8>(data[i])) & 0xff] ^ (crc >> 8);
  }
  return crc;
}

quint32
CZmodemCodec::crc32(const char* data, int size)
{
  return ~crc32Update(0xffffffffu, data, size);
}

QByteArray
CZmodemCodec::cancelSequence(void)
{
  return QByteArray(10, CAN) + QByteArray(10, '\b');
}

///////////////////////////////////////////////////////////////////////////////
// Encoding
//

/// One byte as lrzsz zsendline() sends it
void
CZmodemCodec::escape(char c, QByteArray& out)
{
  const quint8 b = static_cast<quint8>(c);
  bool esc       = false;
  switch (b) {
    case 0x18: // ZDLE
    case 0x10:
    case 0x11:
    case 0x13:
    case 0x90:
    case 0x91:
    case 0x93:
      esc = true;
      break;
    case 0x0d:
    case 0x8d:
      // CR after @ could start a Telenet escape
      esc = m_escapeCtl || ('@' == (static_cast<quint8>(m_lastSent) & 0x7f));
      break;
    default:
      esc = m_escapeCtl && !(b & 0x60);
      break;
  }
  if (esc) {
    out.append(ZDLE);
    c = static_cast<char>(b ^ 0x40);
  }
  out.append(c);
  m_lastSent = c;
}

QByteArray
CZmodemCodec::hexHeader(int type, quint32 arg)
{
  static const char digits[] = "0123456789abcdef";
  QByteArray raw;
  raw.append(static_cast<char>(type));
  raw.append(argBytes(arg));
  const quint16 crc = CXmodemReceiver::crc16(raw.constData(), raw.size());
  raw.append(static_cast<char>(crc >> 8));
  raw.append(static_cast<char>(crc & 0xff));

  QByteArray out("**");
  out.append(ZDLE);
  out.append(ZHEX);
  for (const char b : raw) {
    out.append(digits[(static_cast<quint8>(b) >> 4) & 0x0f]);
    out.append(digits[static_cast<quint8>(b) & 0x0f]);
  }
  out.append('\r');
  out.append(static_cast<char>(0x8a)); // LF with the high bit, as lrzsz
  if ((ZFIN != type) && (ZACK != type)) {
    out.append(XON);
  }
  m_lastSent = out.back();
  return out;
}

QByteArray
CZmodemCodec::binHeader(int type, quint32 arg, bool crc32)
{
  QByteArray raw;
  raw.append(static_cast<char>(type));
  raw.append(argBytes(arg));
  if (crc32) {
    const quint32 crc = CZmodemCodec::crc32(raw.constData(), raw.size());
    raw.append(argBytes(crc));
  }
  else {
    const quint16 crc = CXmodemReceiver::crc16(raw.constData(), raw.size());
    raw.append(static_cast<char>(crc >> 8));
    raw.append(static_cast<char>(crc & 0xff));
  }
  QByteArray out;
  out.append(ZPAD);
  out.append(ZDLE);
  out.append(crc32 ? ZBIN32 : ZBIN);
  m_lastSent = out.back();
  for (const char b : raw) {
    escape(b, out);
  }
  return out;
}

QByteArray
CZmodemCodec::subpacket(const QByteArray& data, char end, bool crc32)
{
  QByteArray out;
  out.reserve(data.size() + data.size() / 8 + 8);
  for (const char b : data) {
    escape(b, out);
  }
  out.append(ZDLE);
  out.append(end);
  m_lastSent = end;

  QByteArray crcBytes;
  if (crc32) {
    quint32 crc = crc32Update(0xffffffffu, data.constData(), data.size());
    crc         = ~crc32Update(crc, &end, 1);
    crcBytes    = argBytes(crc);
  }
  else {
    QByteArray all = data;
    all.append(end);
    const quint16 crc = CXmodemReceiver::crc16(all.constData(), all.size());
    crcBytes.append(static_cast<char>(crc >> 8));
    crcBytes.append(static_cast<char>(crc & 0xff));
  }
  for (const char b : crcBytes) {
    escape(b, out);
  }
  return out;
}

///////////////////////////////////////////////////////////////////////////////
// Decoding
//

void
CZmodemCodec::reset(void)
{
  m_st        = St::Search;
  m_escapeCtl = false;
  m_lastSent  = 0;
  m_canRun    = 0;
  m_esc       = false;
  m_binCrc32  = false;
  m_dataCrc32 = false;
  m_buf.clear();
  m_data.clear();
  m_end = 0;
  m_crc.clear();
  m_events.clear();
}

QList<CZmodemCodec::Event>
CZmodemCodec::takeEvents(void)
{
  QList<Event> events;
  events.swap(m_events);
  return events;
}

void
CZmodemCodec::feed(const QByteArray& bytes)
{
  for (const char c : bytes) {
    decode(c);
  }
}

bool
CZmodemCodec::feedByte(char c)
{
  const auto before = m_events.size();
  decode(c);
  return m_events.size() != before;
}

/// The byte after ZDLE (false if it is not a valid escape)
bool
CZmodemCodec::unescape(char c, char& out) const
{
  if (ZRUB0 == c) {
    out = 0x7f;
    return true;
  }
  if (ZRUB1 == c) {
    out = static_cast<char>(0xff);
    return true;
  }
  if (0x40 == (static_cast<quint8>(c) & 0x60)) {
    out = static_cast<char>(static_cast<quint8>(c) ^ 0x40);
    return true;
  }
  return false;
}

void
CZmodemCodec::dataEvent(bool ok)
{
  Event event;
  event.kind  = Event::Kind::Data;
  event.crc32 = m_dataCrc32;
  event.data  = m_data;
  event.end   = m_end;
  event.ok    = ok;
  m_events.append(event);
  m_data.clear();
  m_crc.clear();
  m_esc = false;
  // ZCRCG and ZCRCQ: more subpackets follow; else a header comes
  m_st = (ok && ((ZCRCG == m_end) || (ZCRCQ == m_end))) ? St::Data : St::Search;
}

void
CZmodemCodec::decode(char c)
{
  // Five CAN in a row cancel, whatever is being read (once per run of CAN)
  if (CAN == c) {
    if (5 == ++m_canRun) {
      m_st = St::Search;
      m_data.clear();
      Event event;
      event.kind = Event::Kind::Cancel;
      m_events.append(event);
      return;
    }
  }
  else {
    m_canRun = 0;
  }

  switch (m_st) {

    case St::Search:
      if (ZPAD == c) {
        m_st = St::Pad;
      }
      return;

    case St::Pad:
      if (ZDLE == c) {
        m_st = St::PadDle;
      }
      else if (ZPAD != c) {
        m_st = St::Search;
      }
      return;

    case St::PadDle:
      m_buf.clear();
      m_esc = false;
      if (ZHEX == c) {
        m_st = St::Hex;
      }
      else if ((ZBIN == c) || (ZBIN32 == c)) {
        m_binCrc32 = (ZBIN32 == c);
        m_st       = St::Bin;
      }
      else {
        m_st = St::Search;
      }
      return;

    case St::Hex: {
      if (hexValue(c) < 0) {
        m_st = St::Search; // Not a header after all
        return;
      }
      m_buf.append(c);
      if (14 > m_buf.size()) {
        return;
      }
      QByteArray raw;
      for (int i = 0; i < 14; i += 2) {
        raw.append(static_cast<char>((hexValue(m_buf.at(i)) << 4) | hexValue(m_buf.at(i + 1))));
      }
      m_st              = St::Search;
      const quint16 crc = CXmodemReceiver::crc16(raw.constData(), 5);
      if (crc != ((static_cast<quint8>(raw.at(5)) << 8) | static_cast<quint8>(raw.at(6)))) {
        return; // Damaged header: the other side asks again on its timeout
      }
      Event event;
      event.type = static_cast<quint8>(raw.at(0));
      event.arg  = argFrom(raw, 1);
      m_events.append(event);
      break;
    }

    case St::Bin: {
      char b = c;
      if (m_esc) {
        m_esc = false;
        if (!unescape(c, b)) {
          m_st = St::Search;
          return;
        }
      }
      else if (ZDLE == c) {
        m_esc = true;
        return;
      }
      else if (isFlowControl(c)) {
        return;
      }
      m_buf.append(b);
      const int size = m_binCrc32 ? 9 : 7;
      if (m_buf.size() < size) {
        return;
      }
      m_st    = St::Search;
      bool ok = false;
      if (m_binCrc32) {
        ok = (crc32(m_buf.constData(), 5) == argFrom(m_buf, 5));
      }
      else {
        ok = (CXmodemReceiver::crc16(m_buf.constData(), 5) ==
              ((static_cast<quint8>(m_buf.at(5)) << 8) | static_cast<quint8>(m_buf.at(6))));
      }
      if (!ok) {
        return;
      }
      Event event;
      event.type  = static_cast<quint8>(m_buf.at(0));
      event.arg   = argFrom(m_buf, 1);
      event.crc32 = m_binCrc32;
      m_events.append(event);
      break;
    }

    case St::Data: {
      char b = c;
      if (m_esc) {
        m_esc = false;
        if ((ZCRCE == c) || (ZCRCG == c) || (ZCRCQ == c) || (ZCRCW == c)) {
          m_end = c;
          m_crc.clear();
          m_st = St::DataCrc;
          return;
        }
        if (!unescape(c, b)) {
          dataEvent(false);
          return;
        }
      }
      else if (ZDLE == c) {
        m_esc = true;
        return;
      }
      else if (isFlowControl(c)) {
        return;
      }
      m_data.append(b);
      if (m_data.size() > MAX_SUBPACKET) {
        dataEvent(false);
      }
      return;
    }

    case St::DataCrc: {
      char b = c;
      if (m_esc) {
        m_esc = false;
        if (!unescape(c, b)) {
          dataEvent(false);
          return;
        }
      }
      else if (ZDLE == c) {
        m_esc = true;
        return;
      }
      else if (isFlowControl(c)) {
        return;
      }
      m_crc.append(b);
      if (m_crc.size() < (m_dataCrc32 ? 4 : 2)) {
        return;
      }
      bool ok = false;
      if (m_dataCrc32) {
        quint32 crc = crc32Update(0xffffffffu, m_data.constData(), m_data.size());
        crc         = ~crc32Update(crc, &m_end, 1);
        ok          = (crc == argFrom(m_crc, 0));
      }
      else {
        QByteArray all = m_data;
        all.append(m_end);
        ok = (CXmodemReceiver::crc16(all.constData(), all.size()) ==
              ((static_cast<quint8>(m_crc.at(0)) << 8) | static_cast<quint8>(m_crc.at(1))));
      }
      dataEvent(ok);
      return;
    }
  }

  // A header was added: data subpackets follow these
  const Event& header = m_events.back();
  if ((ZFILE == header.type) || (ZDATA == header.type) || (ZSINIT == header.type) || (ZCOMMAND == header.type)) {
    m_st        = St::Data;
    m_dataCrc32 = header.crc32;
    m_data.clear();
    m_esc = false;
  }
}

///////////////////////////////////////////////////////////////////////////////
// CZmodemReceiver
//

void
CZmodemReceiver::reset(void)
{
  m_codec.reset();
  m_state = State::Idle;
  m_file  = CXmodemFile();
  m_files.clear();
  m_error.clear();
  m_inFile         = false;
  m_expectFileInfo = false;
  m_expectSinit    = false;
  m_acceptData     = false;
  m_offset         = 0;
  m_oCount         = 0;
  m_errors         = 0;
  m_startTries     = 0;
  m_idleMs         = 0;
}

QByteArray
CZmodemReceiver::zrinit(void)
{
  // Full duplex, can receive while saving, CRC-32; buffer size 0 (streaming)
  const quint32 flags = CZmodemCodec::CANFDX | CZmodemCodec::CANOVIO | CZmodemCodec::CANFC32;
  m_idleMs            = 0;
  return m_codec.hexHeader(CZmodemCodec::ZRINIT, flags << 24);
}

QByteArray
CZmodemReceiver::start(void)
{
  reset();
  m_state      = State::Starting;
  m_startTries = 1;
  return zrinit();
}

QByteArray
CZmodemReceiver::cancel(void)
{
  if (!isActive()) {
    return QByteArray();
  }
  m_state = State::Cancelled;
  return CZmodemCodec::cancelSequence();
}

QByteArray
CZmodemReceiver::fail(const QString& error)
{
  m_state = State::Failed;
  m_error = error;
  return CZmodemCodec::cancelSequence();
}

QList<CXmodemFile>
CZmodemReceiver::takeFiles(void)
{
  QList<CXmodemFile> files;
  files.swap(m_files);
  return files;
}

/// Ask for the data again from the last good position
QByteArray
CZmodemReceiver::retry(void)
{
  m_codec.skipToHeader(); // The sender starts again with a ZDATA header
  m_acceptData = false;
  m_idleMs     = 0;
  if (++m_errors >= MAX_ERRORS) {
    return fail(tr("Too many errors in a row"));
  }
  return m_codec.hexHeader(CZmodemCodec::ZRPOS, static_cast<quint32>(m_offset));
}

/// The subpacket after ZFILE: "name\0size mtime mode ...\0"
QByteArray
CZmodemReceiver::fileInfo(const QByteArray& data)
{
  const int nameEnd = data.indexOf('\0');
  m_file            = CXmodemFile();
  m_file.name       = QString::fromUtf8(data.left((nameEnd < 0) ? data.size() : nameEnd));
  if (nameEnd >= 0) {
    QByteArray info = data.mid(nameEnd + 1);
    info            = info.left(info.indexOf('\0'));
    bool ok         = false;
    const qint64 n  = info.split(' ').value(0).toLongLong(&ok);
    if (ok && (n >= 0)) {
      m_file.size = n;
    }
  }
  if (m_file.size > MAX_SIZE) {
    // Skip it and go on with the next file
    m_file = CXmodemFile();
    return m_codec.hexHeader(CZmodemCodec::ZSKIP, 0);
  }
  m_inFile     = true;
  m_acceptData = false;
  m_offset     = 0;
  m_errors     = 0;
  m_state      = State::Receiving;
  return m_codec.hexHeader(CZmodemCodec::ZRPOS, 0);
}

QByteArray
CZmodemReceiver::feed(const QByteArray& data)
{
  if (!isActive() || data.isEmpty()) {
    return QByteArray();
  }
  m_idleMs = 0;

  // After ZFIN the sender ends with "OO"
  if (State::Finishing == m_state) {
    m_oCount += static_cast<int>(data.count('O'));
    if (m_oCount >= 2) {
      m_state = State::Done;
    }
    return QByteArray();
  }

  // Events are handled as they are decoded: what the receiver decides (for
  // example to skip data after asking for a resend) applies to the next byte
  QByteArray reply;
  for (qsizetype i = 0; i < data.size(); i++) {
    if (State::Finishing == m_state) {
      // "OO" may come in the same read as ZFIN
      m_oCount += static_cast<int>(data.mid(i).count('O'));
      if (m_oCount >= 2) {
        m_state = State::Done;
      }
      break;
    }
    if (!isActive()) {
      break;
    }
    const char c = data.at(i);
    if (m_codec.feedByte(c)) {
      for (const CZmodemCodec::Event& event : m_codec.takeEvents()) {
        reply.append(handle(event));
      }
    }
  }
  return reply;
}

QByteArray
CZmodemReceiver::handle(const CZmodemCodec::Event& event)
{
  QByteArray reply;
  if (!isActive() || (State::Finishing == m_state)) {
    return reply;
  }
  switch (event.kind) {

    case CZmodemCodec::Event::Kind::Cancel:
      m_state = State::Failed;
      m_error = tr("The sender cancelled the transfer");
      return reply;

    case CZmodemCodec::Event::Kind::Header:
      m_expectFileInfo = false;
      m_expectSinit    = false;
      switch (event.type) {
        case CZmodemCodec::ZRQINIT:
          if (!m_inFile) {
            reply.append(zrinit());
          }
          break;
        case CZmodemCodec::ZSINIT:
          m_expectSinit = true;
          break;
        case CZmodemCodec::ZFILE:
          m_expectFileInfo = true;
          break;
        case CZmodemCodec::ZDATA:
          if (!m_inFile) {
            m_codec.skipToHeader();
            reply.append(zrinit());
          }
          else if (static_cast<qint64>(event.arg) != m_offset) {
            reply.append(retry()); // Not where we are: ask for our position
          }
          else {
            m_acceptData = true;
          }
          break;
        case CZmodemCodec::ZEOF:
          // A ZEOF that does not match our position is ignored, as lrzsz does
          if (m_inFile && (static_cast<qint64>(event.arg) == m_offset)) {
            m_files.append(m_file);
            m_file       = CXmodemFile();
            m_inFile     = false;
            m_acceptData = false;
            m_state      = State::Starting;
            m_startTries = 1;
            reply.append(zrinit());
          }
          break;
        case CZmodemCodec::ZFIN:
          reply.append(m_codec.hexHeader(CZmodemCodec::ZFIN, 0));
          m_state  = State::Finishing;
          m_oCount = 0;
          return reply;
        default:
          break;
      }
      break;

    case CZmodemCodec::Event::Kind::Data:
      if (m_expectFileInfo) {
        m_expectFileInfo = false;
        if (!event.ok) {
          reply.append(m_codec.hexHeader(CZmodemCodec::ZNAK, 0)); // Send ZFILE again
        }
        else {
          reply.append(fileInfo(event.data));
        }
      }
      else if (m_expectSinit) {
        m_expectSinit = false;
        reply.append(m_codec.hexHeader(event.ok ? CZmodemCodec::ZACK : CZmodemCodec::ZNAK, 0));
      }
      else if (m_inFile && m_acceptData) {
        if (!event.ok) {
          reply.append(retry());
          break;
        }
        if (m_file.data.size() + event.data.size() > MAX_SIZE) {
          reply.append(fail(tr("The file is larger than 64 MB")));
          return reply;
        }
        m_file.data.append(event.data);
        m_offset += event.data.size();
        m_errors = 0;
        if ((CZmodemCodec::ZCRCQ == event.end) || (CZmodemCodec::ZCRCW == event.end)) {
          reply.append(m_codec.hexHeader(CZmodemCodec::ZACK, static_cast<quint32>(m_offset)));
        }
      }
      break;
  }
  return reply;
}

QByteArray
CZmodemReceiver::tick(int ms)
{
  if (!isActive()) {
    return QByteArray();
  }
  m_idleMs += ms;
  switch (m_state) {
    case State::Starting:
      if (m_idleMs < START_INTERVAL_MS) {
        return QByteArray();
      }
      if (m_startTries >= START_TRIES) {
        return fail(tr("The sender did not start"));
      }
      m_startTries++;
      return zrinit();
    case State::Receiving:
      if (m_idleMs < DATA_TIMEOUT_MS) {
        return QByteArray();
      }
      return retry();
    case State::Finishing:
      if (m_idleMs >= FINISH_TIMEOUT_MS) {
        m_state = State::Done; // "OO" is optional
      }
      return QByteArray();
    default:
      return QByteArray();
  }
}

///////////////////////////////////////////////////////////////////////////////
// CZmodemSender
//

void
CZmodemSender::reset(void)
{
  m_codec.reset();
  m_state = State::Idle;
  m_files.clear();
  m_fileIndex = 0;
  m_data.clear();
  m_pos       = 0;
  m_frameOpen = false;
  m_waitAck   = false;
  m_packetStart = 0;
  m_crc32     = false;
  m_rxBuffer  = 0;
  m_last.clear();
  m_error.clear();
  m_errors = 0;
  m_idleMs = 0;
  m_waitMs = 0;
}

QByteArray
CZmodemSender::start(const QList<CXmodemFile>& files)
{
  reset();
  m_files = files;
  m_state = State::Waiting;
  m_last  = m_codec.hexHeader(CZmodemCodec::ZRQINIT, 0);
  return QByteArray("rz\r") + m_last; // "rz" starts the receiver on a shell
}

QByteArray
CZmodemSender::cancel(void)
{
  if (!isActive()) {
    return QByteArray();
  }
  m_state = State::Cancelled;
  return CZmodemCodec::cancelSequence();
}

QByteArray
CZmodemSender::fail(const QString& error)
{
  m_state = State::Failed;
  m_error = error;
  return CZmodemCodec::cancelSequence();
}

QString
CZmodemSender::fileName(void) const
{
  return (m_fileIndex < m_files.size()) ? m_files.at(m_fileIndex).name : QString();
}

qint64
CZmodemSender::totalSize(void) const
{
  qint64 total = 0;
  for (const CXmodemFile& file : m_files) {
    total += file.data.size();
  }
  return total;
}

/// ZFILE with its subpacket for the current file
QByteArray
CZmodemSender::fileFrame(void)
{
  const CXmodemFile& file = m_files.at(m_fileIndex);
  qint64 bytesLeft        = 0;
  for (int i = m_fileIndex; i < m_files.size(); i++) {
    bytesLeft += m_files.at(i).data.size();
  }
  QByteArray info = file.name.toUtf8();
  info.append('\0');
  // size, mtime (octal), mode (octal), serial, files left, bytes left
  info.append(QString("%1 0 0 0 %2 %3").arg(file.data.size()).arg(m_files.size() - m_fileIndex).arg(bytesLeft).toUtf8());
  info.append('\0');
  // ZF0 = ZCBIN: binary, no conversion
  return m_codec.binHeader(CZmodemCodec::ZFILE, quint32(1) << 24, m_crc32) +
         m_codec.subpacket(info, CZmodemCodec::ZCRCW, m_crc32);
}

/// ZFILE for the next file, or ZFIN after the last one
QByteArray
CZmodemSender::nextFile(void)
{
  m_idleMs = 0;
  if (m_fileIndex >= m_files.size()) {
    m_state = State::FinSent;
    m_last  = m_codec.hexHeader(CZmodemCodec::ZFIN, 0);
    return m_last;
  }
  m_data      = m_files.at(m_fileIndex).data;
  m_pos       = 0;
  m_frameOpen = false;
  m_waitAck   = false;
  m_state     = State::FileSent;
  m_last      = fileFrame();
  return m_last;
}

QByteArray
CZmodemSender::resend(void)
{
  m_idleMs = 0;
  if (++m_errors >= MAX_ERRORS) {
    return fail(tr("Too many errors in a row"));
  }
  return m_last;
}

QByteArray
CZmodemSender::pull(int maxBytes)
{
  if (!wantsToSend()) {
    return QByteArray();
  }
  QByteArray out;
  if (m_data.isEmpty()) {
    // Nothing to send: just the end of the file
    m_state = State::EofSent;
    m_last  = m_codec.binHeader(CZmodemCodec::ZEOF, 0, m_crc32);
    m_idleMs = 0;
    return m_last;
  }
  if (!m_frameOpen) {
    out.append(m_codec.binHeader(CZmodemCodec::ZDATA, static_cast<quint32>(m_pos), m_crc32));
    m_frameOpen = true;
  }
  const int block = ((m_rxBuffer > 0) && (m_rxBuffer < BLOCK)) ? m_rxBuffer : BLOCK;
  while ((out.size() < maxBytes) && (m_pos < m_data.size())) {
    const QByteArray chunk = m_data.mid(m_pos, block);
    m_packetStart          = m_pos;
    m_pos += chunk.size();
    char end = CZmodemCodec::ZCRCG;
    if (m_pos >= m_data.size()) {
      end = CZmodemCodec::ZCRCE; // Last one: the frame ends, ZEOF follows
    }
    else if (m_rxBuffer > 0) {
      end = CZmodemCodec::ZCRCW; // The receiver has a small buffer: wait for ZACK
    }
    out.append(m_codec.subpacket(chunk, end, m_crc32));
    if (CZmodemCodec::ZCRCW == end) {
      m_frameOpen = false;
      m_waitAck   = true;
      m_idleMs    = 0;
      break;
    }
    if (CZmodemCodec::ZCRCE == end) {
      m_frameOpen = false;
      m_state     = State::EofSent;
      m_last      = m_codec.binHeader(CZmodemCodec::ZEOF, static_cast<quint32>(m_data.size()), m_crc32);
      out.append(m_last);
      m_idleMs = 0;
      break;
    }
  }
  return out;
}

QByteArray
CZmodemSender::feed(const QByteArray& data)
{
  if (!isActive() || data.isEmpty()) {
    return QByteArray();
  }
  QByteArray reply;
  m_codec.feed(data);
  for (const CZmodemCodec::Event& event : m_codec.takeEvents()) {
    if (!isActive()) {
      break;
    }
    if (CZmodemCodec::Event::Kind::Cancel == event.kind) {
      m_state = State::Failed;
      m_error = tr("The receiver cancelled the transfer");
      return reply;
    }
    if (CZmodemCodec::Event::Kind::Header != event.kind) {
      continue;
    }
    switch (event.type) {

      case CZmodemCodec::ZRINIT: {
        const quint8 flags = static_cast<quint8>(event.arg >> 24);
        m_crc32            = (flags & CZmodemCodec::CANFC32);
        m_rxBuffer         = static_cast<int>(event.arg & 0xffff);
        m_codec.setEscapeControl(flags & CZmodemCodec::ESCCTL);
        if (State::Waiting == m_state) {
          m_errors = 0;
          reply.append(nextFile());
        }
        else if (State::EofSent == m_state) {
          m_errors = 0;
          m_fileIndex++; // The receiver has the file
          reply.append(nextFile());
        }
        else if (State::FileSent == m_state) {
          reply.append(resend()); // ZFILE got lost
        }
        else if (State::FinSent == m_state) {
          reply.append(resend());
        }
        break;
      }

      case CZmodemCodec::ZRPOS:
        if ((State::FileSent == m_state) || (State::Streaming == m_state) || (State::EofSent == m_state)) {
          if (State::FileSent != m_state) {
            // Data was lost: go back
            if (++m_errors >= MAX_ERRORS) {
              reply.append(fail(tr("Too many errors in a row")));
              return reply;
            }
          }
          m_pos       = std::min<qint64>(event.arg, m_data.size());
          m_frameOpen = false;
          m_waitAck   = false;
          m_state     = State::Streaming;
          m_idleMs    = 0;
        }
        break;

      case CZmodemCodec::ZSKIP:
        if ((State::FileSent == m_state) || (State::Streaming == m_state) || (State::EofSent == m_state)) {
          m_fileIndex++;
          reply.append(nextFile());
        }
        break;

      case CZmodemCodec::ZACK:
        if (m_waitAck && (static_cast<qint64>(event.arg) == m_pos)) {
          m_waitAck = false;
          m_errors  = 0;
        }
        break;

      case CZmodemCodec::ZFIN:
        if (State::FinSent == m_state) {
          m_state = State::Done;
          reply.append("OO");
          return reply;
        }
        break;

      case CZmodemCodec::ZNAK:
        if ((State::FileSent == m_state) || (State::EofSent == m_state) || (State::FinSent == m_state)) {
          reply.append(resend());
        }
        break;

      case CZmodemCodec::ZABORT:
      case CZmodemCodec::ZFERR:
        reply.append(fail(tr("The receiver stopped the transfer")));
        return reply;

      default:
        break;
    }
  }
  return reply;
}

QByteArray
CZmodemSender::tick(int ms)
{
  if (!isActive()) {
    return QByteArray();
  }
  m_idleMs += ms;
  switch (m_state) {
    case State::Waiting:
      m_waitMs += ms;
      if (m_waitMs >= START_TIMEOUT_MS) {
        return fail(tr("The receiver did not start"));
      }
      if (m_idleMs >= START_INTERVAL_MS) {
        m_idleMs = 0;
        return m_last; // ZRQINIT again
      }
      return QByteArray();
    case State::FinSent:
      if (m_idleMs >= FIN_TIMEOUT_MS) {
        m_state = State::Done; // Every file was received; the receiver may be gone
      }
      return QByteArray();
    case State::Streaming:
      if (m_waitAck && (m_idleMs >= REPLY_TIMEOUT_MS)) {
        // No ZACK: send the last subpacket again
        m_idleMs = 0;
        if (++m_errors >= MAX_ERRORS) {
          return fail(tr("Too many errors in a row"));
        }
        m_pos       = m_packetStart;
        m_waitAck   = false;
        m_frameOpen = false;
      }
      return QByteArray();
    case State::FileSent:
    case State::EofSent:
      if (m_idleMs >= REPLY_TIMEOUT_MS) {
        return resend();
      }
      return QByteArray();
    default:
      return QByteArray();
  }
}
