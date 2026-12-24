// tftp_server_regressions.cpp
//
// Transfers against CTftpServer with a small TFTP client: reads in octet
// and netascii mode, the options (blksize, tsize, timeout, windowsize),
// block number rollover, lost packets, uploads, and the refused requests.
//
// The MIT License (MIT)
// Copyright © 2000-2026 Ake Hedman, the VSCP project <info@vscp.org>

#include "tftpserver.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QNetworkDatagram>
#include <QRandomGenerator>
#include <QTemporaryDir>
#include <QThread>
#include <QUdpSocket>

#include <cstdio>
#include <functional>

static int g_failed = 0;
static int g_passed = 0;

#define CHECK(cond, what)                                                                                              \
  do {                                                                                                                 \
    if (cond) {                                                                                                        \
      g_passed++;                                                                                                      \
    }                                                                                                                  \
    else {                                                                                                             \
      g_failed++;                                                                                                      \
      std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, what);                                              \
    }                                                                                                                  \
  } while (0)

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
request(int op, const QString& name, const QString& mode, const QList<QPair<QString, QString>>& opts)
{
  QByteArray p;
  put16(p, quint16(op));
  p.append(name.toUtf8());
  p.append('\0');
  p.append(mode.toLatin1());
  p.append('\0');
  for (const auto& o : opts) {
    p.append(o.first.toLatin1());
    p.append('\0');
    p.append(o.second.toLatin1());
    p.append('\0');
  }
  return p;
}

QByteArray
randomBytes(int n)
{
  QByteArray b(n, 0);
  for (int i = 0; i < n; i++) {
    b[i] = char(QRandomGenerator::global()->bounded(256));
  }
  return b;
}

struct Result {
  bool ok = false;
  int errorCode = -1;
  QString errorText;
  QByteArray data;
  QHash<QString, QString> oack;
  int dataPackets = 0;
};

// A TFTP client. drop(block, attempt) returns true to drop a received DATA
// block (reading) or to not send a block (writing), to test lost packets.
class Client {
public:
  explicit Client(quint16 serverPort)
    : m_port(serverPort)
  {
    m_sock.bind(QHostAddress::LocalHost, 0);
  }

  bool wait(QNetworkDatagram& d, int ms = 4000)
  {
    if (!m_sock.hasPendingDatagrams() && !m_sock.waitForReadyRead(ms)) {
      return false;
    }
    d = m_sock.receiveDatagram(70000);
    return d.isValid();
  }

  void sendTo(const QByteArray& p, quint16 port) { m_sock.writeDatagram(p, QHostAddress::LocalHost, port); }

  Result read(const QString& name,
              const QString& mode                           = "octet",
              const QList<QPair<QString, QString>>& opts    = {},
              std::function<bool(quint64, int)> drop        = nullptr)
  {
    Result r;
    int blksize = 512, window = 1;
    sendTo(request(1, name, mode, opts), m_port);
    quint64 expected = 1;
    int inWindow = 0;
    QHash<quint64, int> seen;
    for (;;) {
      QNetworkDatagram d;
      if (!wait(d)) {
        r.errorText = "timeout";
        return r;
      }
      m_tid          = quint16(d.senderPort());
      const QByteArray p = d.data();
      const quint16 op   = get16(p, 0);
      if (op == 5) {
        r.errorCode = get16(p, 2);
        r.errorText = QString::fromUtf8(p.mid(4).split('\0').value(0));
        return r;
      }
      if (op == 6) {
        QList<QByteArray> f = p.mid(2).split('\0');
        for (int i = 0; i + 1 < f.size(); i += 2) {
          r.oack[QString::fromLatin1(f[i])] = QString::fromLatin1(f[i + 1]);
        }
        blksize = r.oack.value("blksize", "512").toInt();
        window  = r.oack.value("windowsize", "1").toInt();
        QByteArray a;
        put16(a, 4);
        put16(a, 0);
        sendTo(a, m_tid);
        continue;
      }
      if (op != 3) {
        r.errorText = "unexpected opcode";
        return r;
      }
      r.dataPackets++;
      const quint16 b       = get16(p, 2);
      const QByteArray load = p.mid(4);
      if (b != quint16(expected & 0xffff)) {
        // Out of order: ack the last good block (RFC 7440), once per window
        if (inWindow >= 0) {
          QByteArray a;
          put16(a, 4);
          put16(a, quint16((expected - 1) & 0xffff));
          sendTo(a, m_tid);
          inWindow = -1;
        }
        continue;
      }
      if (drop && drop(expected, seen[expected]++)) {
        continue;
      }
      r.data.append(load);
      const bool last = load.size() < blksize;
      if (inWindow < 0) {
        inWindow = 0;
      }
      if (++inWindow >= window || last) {
        QByteArray a;
        put16(a, 4);
        put16(a, b);
        sendTo(a, m_tid);
        inWindow = 0;
      }
      expected++;
      if (last) {
        r.ok = true;
        return r;
      }
    }
  }

  Result write(const QString& name,
               const QByteArray& data,
               const QString& mode                        = "octet",
               const QList<QPair<QString, QString>>& opts = {},
               std::function<bool(quint64, int)> drop     = nullptr)
  {
    Result r;
    sendTo(request(2, name, mode, opts), m_port);
    QNetworkDatagram d;
    if (!wait(d)) {
      r.errorText = "timeout";
      return r;
    }
    m_tid = quint16(d.senderPort());
    QByteArray p = d.data();
    quint16 op   = get16(p, 0);
    int blksize = 512, window = 1;
    if (op == 5) {
      r.errorCode = get16(p, 2);
      r.errorText = QString::fromUtf8(p.mid(4).split('\0').value(0));
      return r;
    }
    if (op == 6) {
      QList<QByteArray> f = p.mid(2).split('\0');
      for (int i = 0; i + 1 < f.size(); i += 2) {
        r.oack[QString::fromLatin1(f[i])] = QString::fromLatin1(f[i + 1]);
      }
      blksize = r.oack.value("blksize", "512").toInt();
      window  = r.oack.value("windowsize", "1").toInt();
    }
    else if (!(op == 4 && get16(p, 2) == 0)) {
      r.errorText = "no ack 0";
      return r;
    }
    const quint64 blocks = quint64(data.size()) / quint64(blksize) + 1;
    quint64 acked        = 0;
    QHash<quint64, int> tries;
    while (acked < blocks) {
      const quint64 end = qMin(blocks, acked + quint64(window));
      for (quint64 b = acked + 1; b <= end; b++) {
        if (drop && drop(b, tries[b]++)) {
          continue;
        }
        QByteArray pk;
        put16(pk, 3);
        put16(pk, quint16(b & 0xffff));
        pk.append(data.mid(int((b - 1) * quint64(blksize)), blksize));
        sendTo(pk, m_tid);
      }
      // the ack of this window (or of the last good block)
      for (;;) {
        if (!wait(d, 6000)) {
          r.errorText = "timeout";
          return r;
        }
        p  = d.data();
        op = get16(p, 0);
        if (op == 5) {
          r.errorCode = get16(p, 2);
          r.errorText = QString::fromUtf8(p.mid(4).split('\0').value(0));
          return r;
        }
        if (op == 4) {
          const quint16 diff = quint16(get16(p, 2) - quint16(acked & 0xffff));
          if (diff <= end - acked) {
            acked += diff;
            break;
          }
        }
      }
    }
    r.ok = true;
    return r;
  }

  quint16 tid() const { return m_tid; }
  QUdpSocket& socket() { return m_sock; }

private:
  QUdpSocket m_sock;
  quint16 m_port;
  quint16 m_tid = 0;
};

void
writeFile(const QString& path, const QByteArray& data)
{
  QFile f(path);
  if (!f.open(QIODevice::WriteOnly)) {
    return;
  }
  f.write(data);
}

QByteArray
readFile(const QString& path)
{
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly)) {
    return QByteArray();
  }
  return f.readAll();
}

} // namespace

int
main(int argc, char** argv)
{
  QCoreApplication app(argc, argv);
  QTemporaryDir tmp;
  const QString root = tmp.path() + "/root";
  QDir().mkpath(root + "/fw");
  QDir().mkpath(tmp.path() + "/outside");

  const QByteArray small = randomBytes(1000);
  const QByteArray exact = randomBytes(1024);
  const QByteArray big   = randomBytes(700 * 1024);
  writeFile(root + "/small.bin", small);
  writeFile(root + "/exact.bin", exact);
  writeFile(root + "/empty.bin", QByteArray());
  writeFile(root + "/fw/node.hex", big);
  writeFile(root + "/text.txt", QByteArray("line 1\nline 2\r\nend\r"));
  writeFile(root + "/.hidden", QByteArray("secret"));
  writeFile(tmp.path() + "/outside/secret.txt", QByteArray("secret"));
  QFile::link(tmp.path() + "/outside/secret.txt", root + "/link.txt");

  // The server runs in its own thread with its own event loop, the client here
  QThread thread;
  CTftpServer* server = new CTftpServer;
  server->moveToThread(&thread);
  thread.start();
  CTftpServer::Settings s;
  s.rootFolder = root;
  s.address    = QHostAddress::LocalHost;
  s.port       = 0;
  s.timeout    = 1;
  s.retries    = 4;
  s.allowWrite = false;
  bool started = false;
  QMetaObject::invokeMethod(server, [&] { started = server->start(s); }, Qt::BlockingQueuedConnection);
  CHECK(started, "the server starts on a free port");
  quint16 port = 0;
  QMetaObject::invokeMethod(server, [&] { port = server->port(); }, Qt::BlockingQueuedConnection);
  auto restart = [&](std::function<void(CTftpServer::Settings&)> change) {
    change(s);
    s.port = port;
    QMetaObject::invokeMethod(server, [&] { started = server->start(s); }, Qt::BlockingQueuedConnection);
    CHECK(started, "the server starts again with new settings");
  };

  {
    Client c(port);
    Result r = c.read("small.bin");
    CHECK(r.ok && r.data == small, "read a small file, octet");
    CHECK(r.oack.isEmpty() && r.dataPackets == 2, "no options: no OACK, 512 byte blocks");
  }
  {
    Client c(port);
    Result r = c.read("/small.bin");
    CHECK(r.ok && r.data == small, "a leading / is ignored");
  }
  {
    Client c(port);
    Result r = c.read("exact.bin");
    CHECK(r.ok && r.data == exact && r.dataPackets == 3, "a multiple of 512 ends with an empty block");
  }
  {
    Client c(port);
    Result r = c.read("empty.bin");
    CHECK(r.ok && r.data.isEmpty() && r.dataPackets == 1, "an empty file is one empty block");
  }
  {
    Client c(port);
    Result r = c.read("fw/node.hex", "octet", { { "blksize", "1428" }, { "tsize", "0" }, { "timeout", "2" } });
    CHECK(r.ok && r.data == big, "read with blksize 1428 from a subfolder");
    CHECK(r.oack.value("blksize") == "1428" && r.oack.value("tsize") == QString::number(big.size()) &&
            r.oack.value("timeout") == "2",
          "OACK has blksize, tsize and timeout");
  }
  {
    Client c(port);
    Result r = c.read("fw/node.hex", "octet", { { "blksize", "8" } });
    CHECK(r.ok && r.data == big && r.dataPackets > 65536, "block numbers roll over after 65535");
  }
  {
    Client c(port);
    Result r = c.read("fw/node.hex", "octet", { { "blksize", "1024" }, { "windowsize", "8" } });
    CHECK(r.ok && r.data == big && r.oack.value("windowsize") == "8", "read with windowsize 8");
  }
  {
    Client c(port);
    Result r = c.read("fw/node.hex", "octet", { { "blksize", "1024" }, { "windowsize", "8" } }, [](quint64 b, int n) {
      return (b == 3 || b == 100 || b == 701) && n == 0;
    });
    CHECK(r.ok && r.data == big, "windowsize 8 with lost blocks: sent again from the lost one");
  }
  {
    Client c(port);
    Result r = c.read("small.bin", "octet", { { "timeout", "1" } }, [](quint64 b, int n) { return b == 1 && n < 2; });
    CHECK(r.ok && r.data == small, "a lost block is sent again after the timeout");
  }
  {
    Client c(port);
    Result r = c.read("small.bin", "octet", { { "blksize", "100000" }, { "bogus", "1" } });
    CHECK(r.ok && r.data == small && r.oack.value("blksize") == "65464" && !r.oack.contains("bogus"),
          "blksize is limited to 65464, unknown options are left out");
  }
  {
    Client c(port);
    Result r = c.read("text.txt", "netascii");
    CHECK(r.ok && r.data == QByteArray("line 1\r\nline 2\r\0\r\nend\r\0", 23), "netascii: LF as CR LF, CR as CR NUL");
  }
  {
    Client c(port);
    Result r = c.read("missing.bin");
    CHECK(!r.ok && r.errorCode == 1, "a missing file: error 1");
  }
  for (const char* bad : { "../outside/secret.txt", "fw/../../outside/secret.txt", ".hidden", "link.txt", "fw", "C:/x", "fw\\node.hex" }) {
    Client c(port);
    Result r = c.read(bad);
    CHECK(!r.ok && (r.errorCode == 2 || r.errorCode == 1), (QByteArray("refused: ") + bad).constData());
    CHECK(r.data.isEmpty(), "nothing is sent for a refused name");
  }
  {
    Client c(port);
    Result r = c.read("small.bin", "mail");
    CHECK(!r.ok && r.errorCode == 4, "mail mode: error 4");
  }
  {
    // A packet to the transfer's port from another port gets error 5, and the transfer goes on
    Client c(port);
    c.sendTo(request(1, "small.bin", "octet", {}), port);
    QNetworkDatagram d;
    CHECK(c.wait(d) && get16(d.data(), 0) == 3, "first block");
    const quint16 tid = quint16(d.senderPort());
    QUdpSocket other;
    other.bind(QHostAddress::LocalHost, 0);
    QByteArray a;
    put16(a, 4);
    put16(a, 1);
    other.writeDatagram(a, QHostAddress::LocalHost, tid);
    CHECK(other.waitForReadyRead(3000), "the stranger gets an answer");
    QNetworkDatagram e = other.receiveDatagram();
    CHECK(get16(e.data(), 0) == 5 && get16(e.data(), 2) == 5, "error 5, unknown transfer ID");
    c.sendTo(a, tid);
    CHECK(c.wait(d) && get16(d.data(), 0) == 3 && get16(d.data(), 2) == 2, "the transfer goes on");
    put16(a = QByteArray(), 4);
    put16(a, 2);
    c.sendTo(a, tid);
  }
  {
    Client c(port);
    Result r = c.write("up.bin", small);
    CHECK(!r.ok && r.errorCode == 2 && !QFile::exists(root + "/up.bin"), "uploads are refused by default");
  }

  restart([](CTftpServer::Settings& x) { x.allowWrite = true; });
  {
    Client c(port);
    Result r = c.write("up.bin", big, "octet", { { "blksize", "1400" }, { "tsize", QString::number(big.size()) } });
    CHECK(r.ok && readFile(root + "/up.bin") == big, "upload with blksize and tsize");
  }
  {
    Client c(port);
    Result r = c.write("up.bin", small);
    CHECK(!r.ok && r.errorCode == 6 && readFile(root + "/up.bin") == big, "an existing file is not replaced");
  }
  {
    Client c(port);
    Result r = c.write("fw/up2.bin", big, "octet", { { "blksize", "512" }, { "windowsize", "16" } }, [](quint64 b, int n) {
      return (b == 5 || b == 300) && n == 0;
    });
    CHECK(r.ok && readFile(root + "/fw/up2.bin") == big, "upload with windowsize 16 and lost blocks");
  }
  {
    Client c(port);
    Result r = c.write("exact-up.bin", exact);
    CHECK(r.ok && readFile(root + "/exact-up.bin") == exact, "upload of a multiple of 512");
  }
  {
    Client c(port);
    Result r = c.write("text-up.txt", QByteArray("a\r\nb\r\0c\r\n", 9), "netascii");
    CHECK(r.ok && readFile(root + "/text-up.txt") == QByteArray("a\nb\rc\n"), "netascii upload: CR LF to LF, CR NUL to CR");
  }
  {
    Client c(port);
    Result r = c.write("../outside/evil.bin", small);
    CHECK(!r.ok && r.errorCode == 2 && !QFile::exists(tmp.path() + "/outside/evil.bin"), "an upload outside the folder is refused");
  }
  {
    Client c(port);
    Result r = c.write("nofolder/x.bin", small);
    CHECK(!r.ok && r.errorCode == 1, "an upload to a missing folder is refused");
  }
  {
    // The client stops answering: the upload ends, nothing is left behind
    Client c(port);
    c.sendTo(request(2, "stalled.bin", "octet", { { "timeout", "1" } }), port);
    QNetworkDatagram d;
    CHECK(c.wait(d), "OACK");
    QThread::msleep(7000);
    QDir dir(root);
    CHECK(!QFile::exists(root + "/stalled.bin") && !dir.entryList(QDir::Hidden | QDir::Files).join(",").contains("stalled"),
          "a stalled upload leaves no file");
  }

  restart([](CTftpServer::Settings& x) { x.allowOverwrite = true; x.maxUploadSize = 10000; });
  {
    Client c(port);
    Result r = c.write("up.bin", small);
    CHECK(r.ok && readFile(root + "/up.bin") == small, "with overwrite, an existing file is replaced");
  }
  {
    Client c(port);
    Result r = c.write("toolarge.bin", big, "octet", { { "tsize", QString::number(big.size()) } });
    CHECK(!r.ok && r.errorCode == 3, "a tsize above the upload limit: error 3");
    Client c2(port);
    r = c2.write("toolarge.bin", big);
    CHECK(!r.ok && r.errorCode == 3 && !QFile::exists(root + "/toolarge.bin"), "an upload above the limit is stopped");
  }

  QMetaObject::invokeMethod(server, [&] { server->stop(); delete server; }, Qt::BlockingQueuedConnection);
  thread.quit();
  thread.wait();

  std::printf("tftp_server_regressions: %d passed, %d failed\n", g_passed, g_failed);
  return g_failed ? 1 : 0;
}
