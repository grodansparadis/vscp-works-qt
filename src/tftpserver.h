// tftpserver.h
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

#ifndef TFTPSERVER_H
#define TFTPSERVER_H

#include <QByteArray>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QHash>
#include <QHostAddress>
#include <QObject>
#include <QString>

class QTimer;
class QUdpSocket;
class CTftpTransfer;

/*!
  A TFTP server (RFC 1350) that serves the files in one folder, for nodes
  and boot loaders that load firmware or configuration over TFTP.

  Options (RFC 2347): blksize (RFC 2348), timeout and tsize (RFC 2349) and
  windowsize (RFC 7440). Modes octet and netascii. Every transfer has its
  own UDP socket (its transfer id), as the protocol asks. Uploads (write
  requests) are refused unless allowed; an upload is written to a temporary
  file that gets its name when the transfer is complete.

  File names are relative to the root folder. Names with "..", a drive
  letter or a backslash, and names of hidden files, are refused; a leading
  "/" is ignored, as many boot loaders send one.
*/
class CTftpServer : public QObject {
  Q_OBJECT

public:
  enum class Direction { Read = 0, Write };

  struct Settings {
    QString rootFolder;
    QHostAddress address = QHostAddress::LocalHost;
    quint16 port         = 69;
    bool allowWrite      = false; // write requests (uploads)
    bool allowOverwrite  = false; // uploads may replace a file
    int timeout          = 3;     // seconds before a packet is sent again
    int retries          = 5;     // times a packet is sent again
    int maxBlockSize     = 65464; // largest blksize the server accepts
    int maxWindowSize    = 64;    // largest windowsize the server accepts
    qint64 maxUploadSize = 64LL * 1024 * 1024;
  };

  explicit CTftpServer(QObject* parent = nullptr);
  ~CTftpServer();

  /// Start listening. Returns false, with errorString(), if the port could not be opened.
  bool start(const Settings& settings);
  void stop();
  bool isRunning() const;
  quint16 port() const;
  QString errorString() const { return m_error; }
  const Settings& settings() const { return m_settings; }
  int activeTransfers() const { return m_transfers.size(); }

  /*!
    The file in the root folder for a requested name, or an empty string if
    the name is not allowed (outside the root folder, "..", hidden ...).
  */
  static QString resolvePath(const QString& root, const QString& name);

signals:
  /// A transfer has started. size is -1 when not known.
  void transferStarted(int id, const QString& peer, const QString& file, CTftpServer::Direction dir, qint64 size);
  void transferProgress(int id, qint64 bytes);
  /// A transfer has ended, ok or with the error in message.
  void transferFinished(int id, bool ok, const QString& message, qint64 bytes, qint64 ms);
  /// A line for the log
  void logMessage(const QString& text);

private slots:
  void readRequests();

private:
  friend class CTftpTransfer;
  void handleRequest(const QByteArray& pkt, const QHostAddress& peer, quint16 peerPort);
  void transferDone(CTftpTransfer* t, bool ok, const QString& message);
  void sendError(QUdpSocket* sock, const QHostAddress& peer, quint16 peerPort, int code, const QString& text);

  Settings m_settings;
  QUdpSocket* m_socket = nullptr;
  QHash<int, CTftpTransfer*> m_transfers;
  int m_nextId = 1;
  QString m_error;
};

/// One transfer, on its own socket. Used by CTftpServer only.
class CTftpTransfer : public QObject {
  Q_OBJECT

public:
  // TFTP opcodes and error codes
  // OP_ names: ERROR is a macro in the Windows headers
  enum { OP_RRQ = 1, OP_WRQ = 2, OP_DATA = 3, OP_ACK = 4, OP_ERROR = 5, OP_OACK = 6 };
  enum {
    ERR_UNDEFINED = 0,
    ERR_NOT_FOUND = 1,
    ERR_ACCESS    = 2,
    ERR_DISK_FULL = 3,
    ERR_ILLEGAL   = 4,
    ERR_UNKNOWN_TID = 5,
    ERR_EXISTS      = 6,
    ERR_NO_USER     = 7,
    ERR_OPTIONS     = 8
  };

  CTftpTransfer(CTftpServer* server,
                int id,
                CTftpServer::Direction dir,
                const QHostAddress& peer,
                quint16 peerPort,
                const QString& path,
                const QString& name,
                bool netascii);
  ~CTftpTransfer();

  /// Start the transfer with the options of the request. False if it could not start (error already sent).
  bool begin(const QHash<QString, QString>& options, const QStringList& optionOrder);

  int id() const { return m_id; }
  CTftpServer::Direction direction() const { return m_dir; }
  QString peerText() const;
  QString name() const { return m_name; }
  qint64 bytes() const { return m_bytes; }
  qint64 elapsed() const { return m_clock.elapsed(); }
  qint64 size() const { return m_size; }
  void abort(const QString& why);

private slots:
  void readPackets();
  void timedOut();

private:
  void fail(int code, const QString& text, const QString& message);
  bool finish();
  // Read
  bool fillBlock(quint64 block, QByteArray& out);
  void sendWindow();
  void sendData(quint64 block);
  void onAck(quint16 block);
  // Write
  void sendAck(quint16 block);
  void onData(quint16 block, const QByteArray& payload);
  void send(const QByteArray& pkt);
  void armTimer();

  CTftpServer* m_server;
  int m_id;
  CTftpServer::Direction m_dir;
  QHostAddress m_peer;
  quint16 m_peerPort;
  QString m_path;
  QString m_name;
  bool m_netascii;
  QUdpSocket* m_sock = nullptr;
  QTimer* m_timer    = nullptr;
  QFile m_file;
  QString m_tempPath;
  QElapsedTimer m_clock;

  int m_blockSize  = 512;
  int m_windowSize = 1;
  int m_timeout    = 3;
  int m_tries      = 0;
  qint64 m_size    = -1;
  qint64 m_bytes   = 0;
  bool m_oackSent  = false;
  bool m_done      = false;
  QByteArray m_lastPacket; // sent again on a timeout (write, OACK)

  // Read: blocks are numbered 1, 2, ... (64 bit here, 16 bit on the wire)
  quint64 m_acked    = 0;  // last block the client has acked
  quint64 m_lastSent = 0;  // last block sent
  quint64 m_lastBlock = 0; // the last block of the file, 0 while not known
  QHash<quint64, QByteArray> m_window; // blocks not yet acked
  QByteArray m_pending;    // netascii: converted bytes not yet sent
  bool m_pendingCr = false;

  // Write
  quint64 m_received = 0;   // last block written
  int m_sinceAck     = 0;   // blocks since the last ack (windowsize)
  bool m_writeCr     = false;
};

#endif // TFTPSERVER_H
