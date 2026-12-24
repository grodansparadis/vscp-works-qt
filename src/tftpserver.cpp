// tftpserver.cpp
//
// This file is part of the VSCP (https://www.vscp.org)
//
// The MIT License (MIT)
//
// Copyright © 2000-2026 Ake Hedman, the VSCP project
// <info@vscp.org>
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
//

#include "tftpserver.h"

#include <QFileInfo>
#include <QNetworkDatagram>
#include <QTimer>
#include <QUdpSocket>

namespace {

void
put16(QByteArray& b, quint16 v)
{
  b.append(char(v >> 8));
  b.append(char(v & 0xff));
}

quint16
get16(const QByteArray& b, int pos)
{
  return quint16((quint8(b[pos]) << 8) | quint8(b[pos + 1]));
}

QByteArray
errorPacket(int code, const QString& text)
{
  QByteArray p;
  put16(p, CTftpTransfer::OP_ERROR);
  put16(p, quint16(code));
  p.append(text.toUtf8());
  p.append('\0');
  return p;
}

QString
peerString(const QHostAddress& a, quint16 port)
{
  QHostAddress v4(a.toIPv4Address());
  QString s = (a.protocol() == QAbstractSocket::IPv6Protocol && !v4.isNull() && a.toString().startsWith("::ffff:"))
                ? v4.toString()
                : a.toString();
  return s + ":" + QString::number(port);
}

} // namespace

///////////////////////////////////////////////////////////////////////////////
// CTftpServer
//

CTftpServer::CTftpServer(QObject* parent)
  : QObject(parent)
{
}

CTftpServer::~CTftpServer()
{
  stop();
}

bool
CTftpServer::start(const Settings& settings)
{
  stop();
  m_settings = settings;
  m_error.clear();

  QFileInfo root(settings.rootFolder);
  if (settings.rootFolder.isEmpty() || !root.isDir()) {
    m_error = tr("The folder %1 does not exist").arg(settings.rootFolder);
    return false;
  }

  m_socket = new QUdpSocket(this);
  if (!m_socket->bind(settings.address, settings.port)) {
    m_error = m_socket->errorString();
    if (settings.port < 1024) {
      m_error += ". " + tr("Ports below 1024 may need extra rights; see the help for how to use port %1, "
                           "or use a port above 1024 if the client can be told the port.")
                          .arg(settings.port);
    }
    delete m_socket;
    m_socket = nullptr;
    return false;
  }
  connect(m_socket, &QUdpSocket::readyRead, this, &CTftpServer::readRequests);
  emit logMessage(tr("Listening on %1, serving %2%3")
                    .arg(peerString(settings.address, m_socket->localPort()))
                    .arg(QDir::toNativeSeparators(root.absoluteFilePath()))
                    .arg(settings.allowWrite ? tr(", uploads allowed") : QString()));
  return true;
}

void
CTftpServer::stop()
{
  const auto list = m_transfers.values();
  for (CTftpTransfer* t : list) {
    t->abort(tr("The server was stopped"));
  }
  m_transfers.clear();
  if (m_socket) {
    m_socket->close();
    delete m_socket;
    m_socket = nullptr;
    emit logMessage(tr("Stopped"));
  }
}

bool
CTftpServer::isRunning() const
{
  return m_socket != nullptr;
}

quint16
CTftpServer::port() const
{
  return m_socket ? m_socket->localPort() : 0;
}

QString
CTftpServer::resolvePath(const QString& root, const QString& name)
{
  if (name.isEmpty() || name.contains('\\') || name.contains(':') || name.contains(QChar(0))) {
    return QString();
  }
  QStringList parts;
  for (const QString& p : name.split('/', Qt::SkipEmptyParts)) {
    if (p == "." || p == ".." || p.startsWith('.')) {
      return QString();
    }
    parts << p;
  }
  if (parts.isEmpty()) {
    return QString();
  }

  const QString rootCanon = QFileInfo(root).canonicalFilePath();
  if (rootCanon.isEmpty()) {
    return QString();
  }
  QFileInfo fi(rootCanon + "/" + parts.join('/'));

  // The file, or for a new file its folder, must be inside the root folder
  // also after links are followed
  const QString canon = fi.exists() ? fi.canonicalFilePath() : QFileInfo(fi.absolutePath()).canonicalFilePath();
  if (canon.isEmpty()) {
    return fi.absoluteFilePath(); // the folder does not exist; reported later
  }
  if (canon != rootCanon && !canon.startsWith(rootCanon + "/")) {
    return QString();
  }
  if (fi.exists() && canon == rootCanon) {
    return QString();
  }
  return fi.absoluteFilePath();
}

void
CTftpServer::readRequests()
{
  while (m_socket && m_socket->hasPendingDatagrams()) {
    QNetworkDatagram d = m_socket->receiveDatagram(70000);
    if (d.isValid()) {
      handleRequest(d.data(), d.senderAddress(), quint16(d.senderPort()));
    }
  }
}

void
CTftpServer::sendError(QUdpSocket* sock, const QHostAddress& peer, quint16 peerPort, int code, const QString& text)
{
  if (sock) {
    sock->writeDatagram(errorPacket(code, text), peer, peerPort);
  }
}

void
CTftpServer::handleRequest(const QByteArray& pkt, const QHostAddress& peer, quint16 peerPort)
{
  const QString who = peerString(peer, peerPort);
  if (pkt.size() < 4) {
    return;
  }
  const quint16 op = get16(pkt, 0);
  if (op == CTftpTransfer::OP_ERROR || op == CTftpTransfer::OP_ACK || op == CTftpTransfer::OP_DATA) {
    return; // late packets of an ended transfer
  }
  if (op != CTftpTransfer::OP_RRQ && op != CTftpTransfer::OP_WRQ) {
    sendError(m_socket, peer, peerPort, CTftpTransfer::ERR_ILLEGAL, tr("Illegal TFTP operation"));
    return;
  }

  // filename \0 mode \0 [option \0 value \0]...
  QList<QByteArray> fields = pkt.mid(2).split('\0');
  if (!fields.isEmpty() && fields.last().isEmpty()) {
    fields.removeLast();
  }
  if (fields.size() < 2) {
    sendError(m_socket, peer, peerPort, CTftpTransfer::ERR_ILLEGAL, tr("Malformed request"));
    return;
  }
  const QString name = QString::fromUtf8(fields[0]);
  const QString mode = QString::fromLatin1(fields[1]).toLower();
  QHash<QString, QString> options;
  QStringList order;
  for (int i = 2; i + 1 < fields.size(); i += 2) {
    const QString k = QString::fromLatin1(fields[i]).toLower();
    options[k] = QString::fromLatin1(fields[i + 1]);
    order << k;
  }

  const Direction dir = op == CTftpTransfer::OP_RRQ ? Direction::Read : Direction::Write;
  const QString what  = dir == Direction::Read ? "RRQ" : "WRQ";
  if (mode != "octet" && mode != "netascii") {
    emit logMessage(tr("%1 %2 from %3: mode %4 is not supported").arg(what, name, who, mode));
    sendError(m_socket, peer, peerPort, CTftpTransfer::ERR_ILLEGAL, tr("Only octet and netascii mode"));
    return;
  }

  const QString path = resolvePath(m_settings.rootFolder, name);
  if (path.isEmpty()) {
    emit logMessage(tr("%1 %2 from %3: refused, not a file in the served folder").arg(what, name, who));
    sendError(m_socket, peer, peerPort, CTftpTransfer::ERR_ACCESS, tr("Access violation"));
    return;
  }
  QFileInfo fi(path);
  if (dir == Direction::Read) {
    if (!fi.exists() || !fi.isFile()) {
      emit logMessage(tr("RRQ %1 from %2: file not found").arg(name, who));
      sendError(m_socket, peer, peerPort, CTftpTransfer::ERR_NOT_FOUND, tr("File not found"));
      return;
    }
    if (!fi.isReadable()) {
      sendError(m_socket, peer, peerPort, CTftpTransfer::ERR_ACCESS, tr("Access violation"));
      return;
    }
  }
  else {
    if (!m_settings.allowWrite) {
      emit logMessage(tr("WRQ %1 from %2: refused, uploads are not allowed").arg(name, who));
      sendError(m_socket, peer, peerPort, CTftpTransfer::ERR_ACCESS, tr("Uploads are not allowed"));
      return;
    }
    if (!QFileInfo(fi.absolutePath()).isDir()) {
      sendError(m_socket, peer, peerPort, CTftpTransfer::ERR_NOT_FOUND, tr("Folder not found"));
      return;
    }
    if (fi.exists() && (!m_settings.allowOverwrite || !fi.isFile())) {
      emit logMessage(tr("WRQ %1 from %2: refused, the file exists").arg(name, who));
      sendError(m_socket, peer, peerPort, CTftpTransfer::ERR_EXISTS, tr("File already exists"));
      return;
    }
    for (CTftpTransfer* t : m_transfers) {
      if (t->direction() == Direction::Write && t->name() == name) {
        sendError(m_socket, peer, peerPort, CTftpTransfer::ERR_ACCESS, tr("The file is being written"));
        return;
      }
    }
  }

  const int id      = m_nextId++;
  CTftpTransfer* t  = new CTftpTransfer(this, id, dir, peer, peerPort, path, name, mode == "netascii");
  m_transfers[id]   = t;
  QString optText;
  for (const QString& k : order) {
    optText += " " + k + "=" + options.value(k);
  }
  emit logMessage(tr("%1 %2 from %3 (%4%5)").arg(what, name, who, mode, optText));
  emit transferStarted(id, who, name, dir, dir == Direction::Read ? fi.size() : -1);
  if (!t->begin(options, order)) {
    // begin() has reported the error through transferDone()
  }
}

void
CTftpServer::transferDone(CTftpTransfer* t, bool ok, const QString& message)
{
  if (!m_transfers.contains(t->id())) {
    return;
  }
  m_transfers.remove(t->id());
  const qint64 ms = t->elapsed();
  if (ok) {
    const double s = qMax<qint64>(ms, 1) / 1000.0;
    emit logMessage((t->direction() == Direction::Read ? tr("Sent %1 to %2: %3 bytes in %4 s (%5 kB/s)")
                                                         : tr("Received %1 from %2: %3 bytes in %4 s (%5 kB/s)"))
                      .arg(t->name(), t->peerText())
                      .arg(t->bytes())
                      .arg(s, 0, 'f', 2)
                      .arg(t->bytes() / 1024.0 / s, 0, 'f', 1));
  }
  else {
    emit logMessage(tr("%1 %2, %3: %4").arg(t->direction() == Direction::Read ? "RRQ" : "WRQ", t->name(), t->peerText(), message));
  }
  emit transferFinished(t->id(), ok, message, t->bytes(), ms);
}

///////////////////////////////////////////////////////////////////////////////
// CTftpTransfer
//

CTftpTransfer::CTftpTransfer(CTftpServer* server,
                             int id,
                             CTftpServer::Direction dir,
                             const QHostAddress& peer,
                             quint16 peerPort,
                             const QString& path,
                             const QString& name,
                             bool netascii)
  : QObject(server)
  , m_server(server)
  , m_id(id)
  , m_dir(dir)
  , m_peer(peer)
  , m_peerPort(peerPort)
  , m_path(path)
  , m_name(name)
  , m_netascii(netascii)
{
  m_clock.start();
  m_timeout = qBound(1, server->settings().timeout, 255);
  m_sock    = new QUdpSocket(this);
  m_sock->bind(server->settings().address, 0);
  connect(m_sock, &QUdpSocket::readyRead, this, &CTftpTransfer::readPackets);
  m_timer = new QTimer(this);
  m_timer->setSingleShot(true);
  connect(m_timer, &QTimer::timeout, this, &CTftpTransfer::timedOut);
}

CTftpTransfer::~CTftpTransfer()
{
  if (m_file.isOpen()) {
    m_file.close();
  }
  if (!m_tempPath.isEmpty() && QFile::exists(m_tempPath)) {
    QFile::remove(m_tempPath);
  }
}

QString
CTftpTransfer::peerText() const
{
  return peerString(m_peer, m_peerPort);
}

bool
CTftpTransfer::begin(const QHash<QString, QString>& options, const QStringList& order)
{
  const CTftpServer::Settings& s = m_server->settings();
  QByteArray oack;
  put16(oack, OP_OACK);
  bool any = false;
  auto accept = [&](const QString& k, const QString& v) {
    oack.append(k.toLatin1());
    oack.append('\0');
    oack.append(v.toLatin1());
    oack.append('\0');
    any = true;
  };

  if (m_dir == CTftpServer::Direction::Read) {
    m_file.setFileName(m_path);
    if (!m_file.open(QIODevice::ReadOnly)) {
      fail(ERR_ACCESS, tr("Access violation"), tr("could not open the file: %1").arg(m_file.errorString()));
      return false;
    }
    m_size = m_file.size();
  }
  else {
    m_tempPath = QFileInfo(m_path).absolutePath() + "/." + QFileInfo(m_path).fileName() + ".tftp-part";
    m_file.setFileName(m_tempPath);
    if (!m_file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
      fail(ERR_ACCESS, tr("Access violation"), tr("could not create the file: %1").arg(m_file.errorString()));
      return false;
    }
  }

  for (const QString& k : order) {
    bool ok      = false;
    const qint64 n = options.value(k).toLongLong(&ok);
    if (k == "blksize" && ok && n >= 8) {
      m_blockSize = int(qMin<qint64>(n, qBound(8, s.maxBlockSize, 65464)));
      accept(k, QString::number(m_blockSize));
    }
    else if (k == "timeout" && ok && n >= 1 && n <= 255) {
      m_timeout = int(n);
      accept(k, QString::number(n));
    }
    else if (k == "windowsize" && ok && n >= 1 && n <= 65535) {
      m_windowSize = int(qMin<qint64>(n, qBound(1, s.maxWindowSize, 65535)));
      accept(k, QString::number(m_windowSize));
    }
    else if (k == "tsize" && ok && n >= 0) {
      if (m_dir == CTftpServer::Direction::Read) {
        if (!m_netascii) { // the netascii size is not known before sending
          accept(k, QString::number(m_size));
        }
      }
      else {
        if (n > s.maxUploadSize) {
          fail(ERR_DISK_FULL, tr("The file is too large"), tr("the file (%1 bytes) is larger than allowed").arg(n));
          return false;
        }
        m_size = n;
        accept(k, QString::number(n));
      }
    }
    // Unknown options are left out of the OACK (RFC 2347)
  }

  if (any) {
    m_oackSent   = true;
    m_lastPacket = oack;
    send(oack);
    armTimer();
  }
  else if (m_dir == CTftpServer::Direction::Read) {
    sendWindow();
  }
  else {
    sendAck(0);
  }
  return true;
}

void
CTftpTransfer::send(const QByteArray& pkt)
{
  m_sock->writeDatagram(pkt, m_peer, m_peerPort);
}

void
CTftpTransfer::armTimer()
{
  m_timer->start(m_timeout * 1000);
}

void
CTftpTransfer::fail(int code, const QString& text, const QString& message)
{
  if (m_done) {
    return;
  }
  m_done = true;
  m_timer->stop();
  if (code >= 0) {
    send(errorPacket(code, text));
  }
  if (m_file.isOpen()) {
    m_file.close();
  }
  if (!m_tempPath.isEmpty()) {
    QFile::remove(m_tempPath);
  }
  m_server->transferDone(this, false, message);
  deleteLater();
}

void
CTftpTransfer::abort(const QString& why)
{
  fail(ERR_UNDEFINED, why, why);
}

bool
CTftpTransfer::finish()
{
  if (m_done) {
    return false;
  }
  m_done = true;
  m_timer->stop();
  m_file.close();
  if (m_dir == CTftpServer::Direction::Write) {
    if (QFile::exists(m_path)) {
      QFile::remove(m_path);
    }
    if (!QFile::rename(m_tempPath, m_path)) {
      QFile::remove(m_tempPath);
      m_tempPath.clear();
      m_server->transferDone(this, false, tr("could not save the file as %1").arg(m_path));
      deleteLater();
      return false;
    }
    m_tempPath.clear();
  }
  m_server->transferDone(this, true, QString());
  if (m_dir == CTftpServer::Direction::Write) {
    // Stay a little while to ack the last block again if the client did
    // not get the ack (it then sends the last block again)
    QTimer::singleShot(qMin(m_timeout, 5) * 2000, this, &QObject::deleteLater);
  }
  else {
    deleteLater();
  }
  return true;
}

void
CTftpTransfer::readPackets()
{
  while (m_sock->hasPendingDatagrams()) {
    QNetworkDatagram d = m_sock->receiveDatagram(70000);
    if (!d.isValid()) {
      continue;
    }
    if (d.senderAddress() != m_peer || quint16(d.senderPort()) != m_peerPort) {
      // A packet from someone else: tell them, go on (RFC 1350)
      m_sock->writeDatagram(errorPacket(ERR_UNKNOWN_TID, tr("Unknown transfer ID")), d.senderAddress(), quint16(d.senderPort()));
      continue;
    }
    const QByteArray p = d.data();
    if (p.size() < 4) {
      continue;
    }
    const quint16 op = get16(p, 0);
    if (op == OP_ERROR) {
      const QString text = QString::fromUtf8(p.mid(4).split('\0').value(0));
      if (!m_done) {
        fail(-1, QString(), tr("the client ended the transfer: %1 (%2)").arg(text).arg(get16(p, 2)));
      }
      return;
    }
    if (m_dir == CTftpServer::Direction::Read && op == OP_ACK) {
      if (!m_done) {
        onAck(get16(p, 2));
      }
    }
    else if (m_dir == CTftpServer::Direction::Write && op == OP_DATA) {
      onData(get16(p, 2), p.mid(4));
    }
    else if (!m_done) {
      fail(ERR_ILLEGAL, tr("Illegal TFTP operation"), tr("unexpected packet (opcode %1)").arg(op));
      return;
    }
  }
}

void
CTftpTransfer::timedOut()
{
  if (m_done) {
    return;
  }
  if (++m_tries > qMax(0, m_server->settings().retries)) {
    fail(ERR_UNDEFINED, tr("Timeout"), tr("no answer from the client"));
    return;
  }
  if (m_dir == CTftpServer::Direction::Read && !m_oackSent) {
    for (quint64 b = m_acked + 1; b <= m_lastSent; b++) {
      sendData(b);
    }
  }
  else {
    send(m_lastPacket);
  }
  armTimer();
}

// ---- read

bool
CTftpTransfer::fillBlock(quint64 /*block*/, QByteArray& out)
{
  if (!m_netascii) {
    out = m_file.read(m_blockSize);
    return true;
  }
  // netascii: LF is sent as CR LF and CR as CR NUL
  while (m_pending.size() < m_blockSize && !m_file.atEnd()) {
    const QByteArray chunk = m_file.read(16384);
    m_pending.reserve(m_pending.size() + chunk.size() * 2);
    for (char c : chunk) {
      if (c == '\n') {
        m_pending.append("\r\n", 2);
      }
      else if (c == '\r') {
        m_pending.append("\r\0", 2);
      }
      else {
        m_pending.append(c);
      }
    }
  }
  out = m_pending.left(m_blockSize);
  m_pending.remove(0, out.size());
  return true;
}

void
CTftpTransfer::sendData(quint64 block)
{
  QByteArray p;
  put16(p, OP_DATA);
  put16(p, quint16(block & 0xffff));
  p.append(m_window.value(block));
  send(p);
}

void
CTftpTransfer::sendWindow()
{
  while (m_lastSent < m_acked + quint64(m_windowSize) && (m_lastBlock == 0 || m_lastSent < m_lastBlock)) {
    const quint64 n = m_lastSent + 1;
    QByteArray data;
    fillBlock(n, data);
    m_window[n] = data;
    if (data.size() < m_blockSize) {
      m_lastBlock = n;
    }
    m_lastSent = n;
    sendData(n);
  }
  armTimer();
}

void
CTftpTransfer::onAck(quint16 block)
{
  if (m_oackSent) {
    if (block != 0) {
      return; // not yet the ack of the OACK
    }
    m_oackSent = false;
    m_tries    = 0;
    sendWindow();
    return;
  }

  // The 16 bit block number in the window that has not been acked yet
  const quint16 diff = quint16(block - quint16(m_acked & 0xffff));
  if (diff == 0 || quint64(diff) > m_lastSent - m_acked) {
    // An old or duplicate ack. With a window, it says the client lost the
    // blocks after it: send them again (RFC 7440). With windowsize 1 it is
    // ignored, so that duplicates do not double the traffic.
    if (diff == 0 && m_windowSize > 1 && m_lastSent > m_acked) {
      for (quint64 b = m_acked + 1; b <= m_lastSent; b++) {
        sendData(b);
      }
      armTimer();
    }
    return;
  }

  const quint64 ack = m_acked + diff;
  for (quint64 b = m_acked + 1; b <= ack; b++) {
    m_bytes += m_window.value(b).size();
    m_window.remove(b);
  }
  m_acked = ack;
  m_tries = 0;
  emit m_server->transferProgress(m_id, m_bytes);

  if (m_lastBlock != 0 && m_acked == m_lastBlock) {
    finish();
    return;
  }
  if (m_acked < m_lastSent) {
    // Part of the window was acked: go on from the block after it
    for (quint64 b = m_acked + 1; b <= m_lastSent; b++) {
      sendData(b);
    }
  }
  sendWindow();
}

// ---- write

void
CTftpTransfer::sendAck(quint16 block)
{
  QByteArray p;
  put16(p, OP_ACK);
  put16(p, block);
  m_lastPacket = p;
  send(p);
  if (!m_done) {
    armTimer();
  }
}

void
CTftpTransfer::onData(quint16 block, const QByteArray& payload)
{
  if (m_done) {
    // The last ack was lost: ack the last block again
    if (block == quint16(m_received & 0xffff)) {
      send(m_lastPacket);
    }
    return;
  }
  m_oackSent = false;
  const quint16 expected = quint16((m_received + 1) & 0xffff);
  if (block != expected) {
    // A duplicate or a block after a lost one: ack the last good block
    m_sinceAck = 0;
    sendAck(quint16(m_received & 0xffff));
    return;
  }

  QByteArray out;
  if (!m_netascii) {
    out = payload;
  }
  else {
    out.reserve(payload.size());
    for (char c : payload) {
      if (m_writeCr) {
        m_writeCr = false;
        if (c == '\n') {
          out.append('\n');
          continue;
        }
        if (c == '\0') {
          out.append('\r');
          continue;
        }
        out.append('\r');
      }
      if (c == '\r') {
        m_writeCr = true;
      }
      else {
        out.append(c);
      }
    }
  }
  const bool last = payload.size() < m_blockSize;
  if (last && m_writeCr) {
    out.append('\r');
    m_writeCr = false;
  }

  if (m_bytes + payload.size() > m_server->settings().maxUploadSize) {
    fail(ERR_DISK_FULL, tr("The file is too large"), tr("the upload is larger than allowed"));
    return;
  }
  if (m_file.write(out) != out.size()) {
    fail(ERR_DISK_FULL, tr("Disk full or allocation exceeded"), tr("could not write the file: %1").arg(m_file.errorString()));
    return;
  }
  m_received++;
  m_bytes += payload.size();
  m_tries = 0;
  emit m_server->transferProgress(m_id, m_bytes);

  if (last) {
    // The file gets its name before the last ack, so it is there when the
    // client hears the upload is done
    m_sinceAck = 0;
    if (finish()) {
      sendAck(block);
    }
    else {
      send(errorPacket(ERR_ACCESS, tr("Could not save the file")));
    }
    return;
  }
  if (++m_sinceAck >= m_windowSize) {
    m_sinceAck = 0;
    sendAck(block);
  }
  else {
    armTimer();
  }
}
