// rs232kermit.cpp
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

#include "rs232kermit.h"

#include <QCoreApplication>

#include <algorithm>

namespace {

QString
tr(const char* text)
{
  return QCoreApplication::translate("CKermit", text);
}

/// A valid prefix character (for the 8th bit prefix)
bool
isPrefix(char c)
{
  const int b = static_cast<quint8>(c);
  return ((b >= 33) && (b <= 62)) || ((b >= 96) && (b <= 126));
}

} // namespace

///////////////////////////////////////////////////////////////////////////////
// Block checks
//

quint16
CKermit::crc16Kermit(const char* data, int size)
{
  quint16 crc = 0;
  for (int i = 0; i < size; i++) {
    crc ^= static_cast<quint8>(data[i]);
    for (int bit = 0; bit < 8; bit++) {
      crc = (crc & 1) ? static_cast<quint16>((crc >> 1) ^ 0x8408) : static_cast<quint16>(crc >> 1);
    }
  }
  return crc;
}

QByteArray
CKermit::check1(const QByteArray& bytes)
{
  int s = 0;
  for (const char c : bytes) {
    s += static_cast<quint8>(c);
  }
  return QByteArray(1, tochar((s + ((s & 192) >> 6)) & 63));
}

QByteArray
CKermit::check2(const QByteArray& bytes)
{
  int s = 0;
  for (const char c : bytes) {
    s += static_cast<quint8>(c);
  }
  s &= 0xfff;
  QByteArray out;
  out.append(tochar((s >> 6) & 63));
  out.append(tochar(s & 63));
  return out;
}

QByteArray
CKermit::check3(const QByteArray& bytes)
{
  const quint16 crc = crc16Kermit(bytes.constData(), bytes.size());
  QByteArray out;
  out.append(tochar((crc >> 12) & 0x0f));
  out.append(tochar((crc >> 6) & 0x3f));
  out.append(tochar(crc & 0x3f));
  return out;
}

///////////////////////////////////////////////////////////////////////////////
// Parameters
//

void
CKermit::resetKermit(void)
{
  m_check       = 1;
  m_agreedCheck = 1;
  m_qctl        = '#';
  m_peerQctl    = '#';
  m_qbin        = 0;
  m_rept        = 0;
  m_eol         = '\r';
  m_npad        = 0;
  m_padc        = 0;
  m_peerMaxl    = 80;
  m_peerMaxLong = 0;
  m_long        = false;
  m_attributes  = false;
  m_in.clear();
  m_bad = 0;
}

QByteArray
CKermit::initData(void) const
{
  QByteArray d;
  d.append(tochar(94));                // MAXL
  d.append(tochar(TIMEOUT_MS / 1000)); // TIME: when the other side should time out
  d.append(tochar(0));                 // NPAD
  d.append(ctl(0));                    // PADC
  d.append(tochar('\r'));              // EOL
  d.append(m_qctl);                    // QCTL
  d.append('Y');                       // QBIN: can prefix the 8th bit, does not need it
  d.append('3');                       // CHKT: CRC
  d.append('~');                       // REPT
  d.append(tochar(2 | 8));             // CAPAS: long packets, attribute packets
  d.append(tochar(1));                 // WINDO: no sliding windows
  d.append(tochar(MAX_LONG / 95));     // MAXLX1
  d.append(tochar(MAX_LONG % 95));     // MAXLX2
  return d;
}

void
CKermit::takeInit(const QByteArray& d)
{
  auto field = [&d](int i, char dflt) { return (i < d.size()) ? d.at(i) : dflt; };

  m_peerMaxl = unchar(field(0, tochar(80)));
  if ((m_peerMaxl < 10) || (m_peerMaxl > 94)) {
    m_peerMaxl = 80;
  }
  m_npad = std::clamp(unchar(field(2, tochar(0))), 0, 94);
  m_padc = ctl(field(3, ctl(0)));
  const int eol = unchar(field(4, tochar('\r')));
  m_eol         = static_cast<char>(((eol >= 1) && (eol < 32)) ? eol : '\r');

  const char qctl = field(5, '#');
  m_peerQctl      = ((qctl > 32) && (qctl < 127)) ? qctl : '#';

  // 8th bit prefix: used when one side asks for it ('&' ...) and the other agrees ('Y')
  const char qbin = field(6, 'N');
  m_qbin          = isPrefix(qbin) && (qbin != m_qctl) ? qbin : 0;

  // Block check: the one both asked for, else type 1
  m_agreedCheck = ('3' == field(7, '1')) ? 3 : 1;

  // Repeat prefix: when both use the same one
  m_rept = ('~' == field(8, ' ')) ? '~' : 0;

  // Capabilities (more bytes follow while bit 0 is set), then WINDO, MAXLX1, MAXLX2
  int i          = 9;
  int capas      = 0;
  bool firstCapa = true;
  while (i < d.size()) {
    const int c = unchar(d.at(i++));
    if (firstCapa) {
      capas     = c;
      firstCapa = false;
    }
    if (!(c & 1)) {
      break;
    }
  }
  m_long       = (capas & 2);
  m_attributes = (capas & 8);
  if (m_long) {
    const int maxlx = (i + 2 < d.size()) ? (unchar(d.at(i + 1)) * 95 + unchar(d.at(i + 2))) : 0;
    m_peerMaxLong   = (maxlx > 0) ? std::min(maxlx, 9024) : 500; // 500 when not given
  }
}

int
CKermit::maxData(void) const
{
  if (m_long && (m_peerMaxLong > 94)) {
    return m_peerMaxLong - m_check - 10; // Room for the header and the check
  }
  return m_peerMaxl - 2 - m_check;
}

///////////////////////////////////////////////////////////////////////////////
// Data encoding
//

QByteArray
CKermit::encode(const QByteArray& data, int from, int max, int& used) const
{
  QByteArray out;
  int i = from;
  while (i < data.size()) {
    const char b = data.at(i);
    int n        = 1;
    if (m_rept) {
      while ((i + n < data.size()) && (data.at(i + n) == b) && (n < 94)) {
        n++;
      }
    }
    QByteArray piece;
    if (m_rept && (n >= 3)) {
      piece.append(m_rept);
      piece.append(tochar(n));
    }
    else {
      n = 1;
    }
    char c = b;
    if (m_qbin && (static_cast<quint8>(c) & 0x80)) {
      piece.append(m_qbin);
      c = static_cast<char>(static_cast<quint8>(c) & 0x7f);
    }
    const int c7 = static_cast<quint8>(c) & 0x7f;
    if ((c7 < 32) || (127 == c7)) {
      piece.append(m_qctl);
      piece.append(ctl(c));
    }
    else if ((c7 == m_qctl) || (m_qbin && (c7 == m_qbin)) || (m_rept && (c7 == m_rept))) {
      piece.append(m_qctl);
      piece.append(c);
    }
    else {
      piece.append(c);
    }
    if (out.size() + piece.size() > max) {
      break;
    }
    out.append(piece);
    i += n;
  }
  used = i - from;
  return out;
}

bool
CKermit::decode(const QByteArray& data, QByteArray& out) const
{
  int i = 0;
  while (i < data.size()) {
    char c = data.at(i++);
    int n  = 1;
    if (m_rept && (c == m_rept)) {
      if (i + 1 >= data.size()) {
        return false;
      }
      n = unchar(data.at(i++));
      c = data.at(i++);
    }
    quint8 hib = 0;
    if (m_qbin && (c == m_qbin)) {
      if (i >= data.size()) {
        return false;
      }
      hib = 0x80;
      c   = data.at(i++);
    }
    if (c == m_peerQctl) {
      if (i >= data.size()) {
        return false;
      }
      c            = data.at(i++);
      const int c7 = static_cast<quint8>(c) & 0x7f;
      if (((c7 >= 64) && (c7 <= 95)) || (63 == c7)) {
        c = ctl(c);
      }
    }
    out.append(QByteArray(std::max(n, 0), static_cast<char>(static_cast<quint8>(c) | hib)));
  }
  return true;
}

///////////////////////////////////////////////////////////////////////////////
// Packets
//

QByteArray
CKermit::packet(int seq, char type, const QByteArray& data, bool initCheck) const
{
  const int check = initCheck ? 1 : m_check;
  QByteArray body;
  if (data.size() + 2 + check <= 94) {
    body.append(tochar(data.size() + 2 + check));
    body.append(tochar(seq & 63));
    body.append(type);
  }
  else {
    // Long packet: LEN ' ', then the length in two characters and a header check
    const int lx = data.size() + check;
    body.append(tochar(0));
    body.append(tochar(seq & 63));
    body.append(type);
    body.append(tochar(lx / 95));
    body.append(tochar(lx % 95));
    body.append(check1(body));
  }
  body.append(data);

  QByteArray out(m_npad, m_padc);
  out.append(MARK);
  out.append(body);
  out.append((3 == check) ? check3(body) : (2 == check) ? check2(body) : check1(body));
  out.append(m_eol);
  return out;
}

int
CKermit::takeBadPackets(void)
{
  const int bad = m_bad;
  m_bad         = 0;
  return bad;
}

bool
CKermit::nextPacket(Packet& packet, bool initCheck)
{
  for (;;) {
    const qsizetype mark = m_in.indexOf(MARK);
    if (mark < 0) {
      m_in.clear(); // Text, echo or line ends: no packet
      return false;
    }
    m_in.remove(0, mark);
    if (m_in.size() < 4) {
      return false;
    }

    // A MARK inside a packet: it was cut off, a new one starts there. Other
    // control characters may be in a packet: C-Kermit leaves the ones that
    // are safe on most lines unprefixed (SET PREFIXING CAUTIOUS).
    auto cutAt = [this](qsizetype end) -> qsizetype {
      const qsizetype at = m_in.indexOf(MARK, 1);
      return ((at > 0) && (at < end)) ? at : -1;
    };

    const char type  = m_in.at(3);
    const int check  = (initCheck || ('S' == type)) ? 1 : m_check;
    const int len    = unchar(m_in.at(1));
    qsizetype total  = 0;
    qsizetype dataAt = 0;
    if (0 == len) {
      if (m_in.size() < 7) {
        const qsizetype cut = cutAt(m_in.size());
        if (cut > 0) {
          m_in.remove(0, cut);
          continue;
        }
        return false;
      }
      if (check1(m_in.mid(1, 5)).at(0) != m_in.at(6)) {
        m_bad++;
        m_in.remove(0, 1);
        continue;
      }
      total  = 7 + unchar(m_in.at(4)) * 95 + unchar(m_in.at(5));
      dataAt = 7;
    }
    else {
      total  = 2 + len;
      dataAt = 4;
    }
    if ((len > 0) && (len < 2 + check)) {
      m_bad++;
      m_in.remove(0, 1);
      continue;
    }
    const qsizetype cut = cutAt(total);
    if (cut > 0) {
      m_bad++;
      m_in.remove(0, cut);
      continue;
    }
    if (m_in.size() < total) {
      return false;
    }

    const QByteArray body = m_in.mid(1, total - 1 - check);
    const QByteArray sum  = m_in.mid(total - check, check);
    const QByteArray want = (3 == check) ? check3(body) : (2 == check) ? check2(body) : check1(body);
    if (sum != want) {
      m_bad++;
      m_in.remove(0, 1);
      continue;
    }
    packet.seq  = unchar(m_in.at(2));
    packet.type = type;
    packet.data = m_in.mid(dataAt, total - check - dataAt);
    m_in.remove(0, total);
    return true;
  }
}

///////////////////////////////////////////////////////////////////////////////
// CKermitReceiver
//

void
CKermitReceiver::reset(void)
{
  resetKermit();
  m_state = State::Idle;
  m_file  = CXmodemFile();
  m_files.clear();
  m_error.clear();
  m_inFile   = false;
  m_expected = 0;
  m_lastAck.clear();
  m_retries = 0;
  m_idleMs  = 0;
  m_waitMs  = 0;
}

QByteArray
CKermitReceiver::start(void)
{
  reset();
  m_state = State::Starting; // The sender starts with its S packet
  return QByteArray();
}

QByteArray
CKermitReceiver::cancel(void)
{
  if (!isActive()) {
    return QByteArray();
  }
  int used                 = 0;
  const QByteArray message = encode("Cancelled", 0, 80, used);
  const bool init          = (State::Starting == m_state); // No parameters agreed yet
  m_state                  = State::Cancelled;
  return packet(m_expected, 'E', message, init);
}

QByteArray
CKermitReceiver::fail(const QString& error)
{
  int used                 = 0;
  const QByteArray message = encode(error.toUtf8(), 0, 80, used);
  m_state                  = State::Failed;
  m_error                  = error;
  return packet(m_expected, 'E', message);
}

QList<CXmodemFile>
CKermitReceiver::takeFiles(void)
{
  QList<CXmodemFile> files;
  files.swap(m_files);
  return files;
}

QByteArray
CKermitReceiver::ack(int seq, const QByteArray& data, bool initCheck)
{
  m_lastAck = packet(seq, 'Y', data, initCheck);
  return m_lastAck;
}

QByteArray
CKermitReceiver::feed(const QByteArray& data)
{
  if (!isActive() || data.isEmpty()) {
    return QByteArray();
  }
  m_idleMs = 0;
  addBytes(data);
  QByteArray reply;
  Packet p;
  while (isActive() && nextPacket(p, State::Starting == m_state)) {
    reply.append(handle(p));
  }
  // A damaged packet: ask for it again (unless something was answered already)
  if ((takeBadPackets() > 0) && isActive() && reply.isEmpty() && (State::Receiving == m_state)) {
    reply.append(packet(m_expected, 'N', QByteArray()));
  }
  return reply;
}

QByteArray
CKermitReceiver::handle(const Packet& p)
{
  if ('E' == p.type) {
    QByteArray text;
    decode(p.data, text);
    m_state = State::Failed;
    m_error = tr("The sender stopped: %1").arg(QString::fromUtf8(text));
    return QByteArray();
  }

  if (State::Starting == m_state) {
    if ('S' != p.type) {
      return QByteArray(); // Wait for the start
    }
    takeInit(p.data);
    m_expected      = (p.seq + 1) % 64;
    QByteArray out  = ack(p.seq, initData(), true); // The ACK of S has our parameters, type 1 check
    useAgreedCheck();
    m_state   = State::Receiving;
    m_retries = 0;
    return out;
  }

  if (p.seq != m_expected) {
    // The sender did not get our ACK: send it again
    if (p.seq == (m_expected + 63) % 64) {
      return m_lastAck;
    }
    return QByteArray();
  }

  m_retries = 0;
  QByteArray out;
  QByteArray decoded;
  switch (p.type) {
    case 'F':
      decode(p.data, decoded);
      m_file      = CXmodemFile();
      m_file.name = QString::fromUtf8(decoded);
      // A name in Kermit's common form (all upper case) is stored in lower
      // case, as C-Kermit does; a name with lower case letters is kept
      if (m_file.name == m_file.name.toUpper()) {
        m_file.name = m_file.name.toLower();
      }
      m_inFile    = true;
      out         = ack(p.seq, p.data); // The ACK may carry the name the file is saved as
      break;
    case 'A': {
      // Attributes: '1' is the size in bytes
      decode(p.data, decoded);
      for (int i = 0; i + 1 < decoded.size();) {
        const char attr = decoded.at(i);
        const int len   = unchar(decoded.at(i + 1));
        if ('1' == attr) {
          bool ok             = false;
          const qint64 length = decoded.mid(i + 2, len).toLongLong(&ok);
          if (ok) {
            m_file.size = length;
          }
        }
        i += 2 + std::max(len, 0);
      }
      out = ack(p.seq);
      break;
    }
    case 'D':
      if (!m_inFile || !decode(p.data, decoded)) {
        return packet(m_expected, 'N', QByteArray());
      }
      if (m_file.data.size() + decoded.size() > MAX_SIZE) {
        return fail(tr("The file is larger than 64 MB"));
      }
      m_file.data.append(decoded);
      out = ack(p.seq);
      break;
    case 'Z':
      decode(p.data, decoded);
      if (m_inFile && ("D" != decoded)) { // "D": the sender discarded the file
        m_files.append(m_file);
      }
      m_file   = CXmodemFile();
      m_inFile = false;
      out      = ack(p.seq);
      break;
    case 'B':
      out     = ack(p.seq);
      m_state = State::Done;
      break;
    default: // X (text to show), S again ...: nothing to do
      out = ack(p.seq);
      break;
  }
  m_expected = (m_expected + 1) % 64;
  return out;
}

QByteArray
CKermitReceiver::tick(int ms)
{
  if (!isActive()) {
    return QByteArray();
  }
  m_idleMs += ms;
  if (State::Starting == m_state) {
    m_waitMs += ms;
    if (m_waitMs >= START_TIMEOUT_MS) {
      m_state = State::Failed;
      m_error = tr("The sender did not start");
      return QByteArray();
    }
    if (m_idleMs >= TIMEOUT_MS) {
      m_idleMs = 0;
      return packet(0, 'N', QByteArray(), true); // Ready: prods a sender that is waiting
    }
    return QByteArray();
  }
  if (m_idleMs < TIMEOUT_MS) {
    return QByteArray();
  }
  m_idleMs = 0;
  if (++m_retries >= MAX_RETRIES) {
    return fail(tr("Too many errors in a row"));
  }
  return packet(m_expected, 'N', QByteArray());
}

///////////////////////////////////////////////////////////////////////////////
// CKermitSender
//

void
CKermitSender::reset(void)
{
  resetKermit();
  m_state = State::Idle;
  m_files.clear();
  m_fileIndex = 0;
  m_data.clear();
  m_pos     = 0;
  m_pending = 0;
  m_skip    = false;
  m_seq     = 0;
  m_last.clear();
  m_error.clear();
  m_retries = 0;
  m_idleMs  = 0;
  m_waitMs  = 0;
}

QString
CKermitSender::fileName(void) const
{
  return (m_fileIndex < m_files.size()) ? m_files.at(m_fileIndex).name : QString();
}

qint64
CKermitSender::totalSize(void) const
{
  qint64 total = 0;
  for (const CXmodemFile& file : m_files) {
    total += file.data.size();
  }
  return total;
}

QByteArray
CKermitSender::start(const QList<CXmodemFile>& files)
{
  reset();
  m_files = files;
  m_state = State::Init;
  m_seq   = 0;
  m_last  = packet(0, 'S', initData(), true);
  return m_last;
}

QByteArray
CKermitSender::cancel(void)
{
  if (!isActive()) {
    return QByteArray();
  }
  int used                 = 0;
  const QByteArray message = encode("Cancelled", 0, 80, used);
  const bool init          = (State::Init == m_state);
  m_state                  = State::Cancelled;
  return packet(m_seq, 'E', message, init);
}

QByteArray
CKermitSender::fail(const QString& error)
{
  int used                 = 0;
  const QByteArray message = encode(error.toUtf8(), 0, 80, used);
  const bool init          = (State::Init == m_state);
  m_state                  = State::Failed;
  m_error                  = error;
  return packet(m_seq, 'E', message, init);
}

/// A new packet (the next sequence number)
QByteArray
CKermitSender::send(char type, const QByteArray& data)
{
  m_seq     = (m_seq + 1) % 64;
  m_last    = packet(m_seq, type, data);
  m_retries = 0;
  m_idleMs  = 0;
  return m_last;
}

/// F for the next file, or B after the last one
QByteArray
CKermitSender::nextFile(void)
{
  if (m_fileIndex >= m_files.size()) {
    m_state = State::Break;
    return send('B', QByteArray());
  }
  m_data    = m_files.at(m_fileIndex).data;
  m_pos     = 0;
  m_pending = 0;
  m_skip    = false;
  m_state   = State::File;
  int used  = 0;
  return send('F', encode(m_files.at(m_fileIndex).name.toUtf8(), 0, maxData(), used));
}

/// The next D packet, or Z at the end of the file
QByteArray
CKermitSender::next(void)
{
  if (m_skip || (m_pos >= m_data.size())) {
    m_state = State::Eof;
    return send('Z', m_skip ? QByteArray("D") : QByteArray());
  }
  m_state = State::Data;
  int used                = 0;
  const QByteArray packed = encode(m_data, static_cast<int>(m_pos), maxData(), used);
  m_pending               = used;
  return send('D', packed);
}

QByteArray
CKermitSender::feed(const QByteArray& data)
{
  if (!isActive() || data.isEmpty()) {
    return QByteArray();
  }
  addBytes(data);
  QByteArray reply;
  Packet p;
  while (isActive() && nextPacket(p, State::Init == m_state)) {
    reply.append(handle(p));
  }
  // A damaged answer: send the packet again without waiting for the timeout
  if ((takeBadPackets() > 0) && isActive() && reply.isEmpty()) {
    m_idleMs = 0;
    if (++m_retries >= MAX_RETRIES) {
      return fail(tr("Too many errors in a row"));
    }
    reply = m_last;
  }
  return reply;
}

QByteArray
CKermitSender::handle(const Packet& p)
{
  if ('E' == p.type) {
    QByteArray text;
    decode(p.data, text);
    m_state = State::Failed;
    m_error = tr("The receiver stopped: %1").arg(QString::fromUtf8(text));
    return QByteArray();
  }

  bool acked = false;
  if ('Y' == p.type) {
    acked = (p.seq == m_seq);
  }
  else if ('N' == p.type) {
    if (p.seq == (m_seq + 1) % 64) {
      acked = (State::Init != m_state); // NAK of the next packet means ACK of this one
    }
    else if (p.seq == m_seq) {
      m_idleMs = 0;
      if (++m_retries >= MAX_RETRIES) {
        return fail(tr("Too many errors in a row"));
      }
      return m_last;
    }
    else if ((State::Init == m_state) && (0 == p.seq)) {
      return m_last; // A receiver that is ready: send S again
    }
  }
  if (!acked) {
    return QByteArray();
  }

  switch (m_state) {
    case State::Init:
      takeInit(p.data);
      useAgreedCheck();
      return nextFile();
    case State::File:
      if (m_attributes) {
        // Binary (no text conversion), and the size in bytes
        const QByteArray size = QByteArray::number(m_data.size());
        QByteArray attr;
        attr.append('"');
        attr.append(tochar(2));
        attr.append("B8");
        attr.append('1');
        attr.append(tochar(static_cast<int>(size.size())));
        attr.append(size);
        int used = 0;
        m_state  = State::Attr;
        return send('A', encode(attr, 0, maxData(), used));
      }
      return next();
    case State::Attr: {
      QByteArray text;
      decode(p.data, text);
      if (text.startsWith('N')) {
        m_skip = true; // The receiver refuses the file
      }
      return next();
    }
    case State::Data: {
      QByteArray text;
      decode(p.data, text);
      if (text.startsWith('X') || text.startsWith('Z')) {
        m_skip = true; // The receiver does not want this file (Z: nor the rest)
        if (text.startsWith('Z')) {
          m_fileIndex = static_cast<int>(m_files.size()) - 1;
        }
      }
      else {
        m_pos += m_pending;
      }
      m_pending = 0;
      return next();
    }
    case State::Eof:
      m_fileIndex++;
      return nextFile();
    case State::Break:
      m_state = State::Done;
      return QByteArray();
    default:
      return QByteArray();
  }
}

QByteArray
CKermitSender::tick(int ms)
{
  if (!isActive()) {
    return QByteArray();
  }
  m_idleMs += ms;
  if (State::Init == m_state) {
    m_waitMs += ms;
    if (m_waitMs >= START_TIMEOUT_MS) {
      return fail(tr("The receiver did not start"));
    }
  }
  if (m_idleMs < TIMEOUT_MS) {
    return QByteArray();
  }
  if (State::Break == m_state) {
    m_state = State::Done; // Every file was ACKed; the receiver may be gone
    return QByteArray();
  }
  m_idleMs = 0;
  if ((State::Init != m_state) && (++m_retries >= MAX_RETRIES)) {
    return fail(tr("Too many errors in a row"));
  }
  return m_last;
}
