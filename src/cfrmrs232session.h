// cfrmrs232session.h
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

#ifndef CFRMRS232SESSION_H
#define CFRMRS232SESSION_H

#include "rs232terminal.h"
#include "rs232xmodem.h"
#include "rs232zmodem.h"
#include "rs232kermit.h"

#include <QDialog>
#include <QFile>
#include <QPlainTextEdit>
#include <QSaveFile>
#include <QSerialPort>
#include <QTimer>

#include <nlohmann/json.hpp>
using json = nlohmann::json;

class QAction;
class QLabel;

/*!
  Terminal view: shows what the port sends and turns key presses into
  bytes, like minicom. Every key goes to the port; copy and paste use
  Ctrl+Shift+C and Ctrl+Shift+V (Ctrl+C sends 0x03 as on a terminal).
*/
class CRs232TerminalView : public QPlainTextEdit
{
  Q_OBJECT

public:
  explicit CRs232TerminalView(QWidget* parent = nullptr);

  /// What Enter and Backspace send
  void setEnter(const QByteArray& enter) { m_enter = enter; }
  void setBackspace(char backspace) { m_backspace = backspace; }

  /// Bytes for a key press (empty if the key sends nothing)
  QByteArray keyBytes(const QKeyEvent* event) const;

signals:
  /// Bytes to send to the port
  void sendBytes(const QByteArray& data);

  /// Paste the clipboard to the port
  void pasteRequested(void);

protected:
  void keyPressEvent(QKeyEvent* event) override;
  bool focusNextPrevChild(bool next) override;
  void contextMenuEvent(QContextMenuEvent* event) override;

private:
  QByteArray m_enter;
  char m_backspace;
};

/*!
  Raw RS-232 terminal window (minicom-like)
*/
class CFrmRs232Session : public QDialog
{
  Q_OBJECT

public:
  explicit CFrmRs232Session(QWidget* parent, json* pconn);
  ~CFrmRs232Session();

signals:
  /// The user switched the theme of this connection's window
  void connectionThemeChanged(const QString& uuid, bool darkTheme);

private slots:
  void toggleConnection(void);
  void readData(void);
  void sendBytes(const QByteArray& data);
  void pasteClipboard(void);
  void portError(QSerialPort::SerialPortError error);
  void updateLines(void);
  void clearScreen(void);
  void sendBreak(void);
  void toggleCapture(void);
  void toggleSendFile(void);
  void sendFileChunk(void);
  void sendFileXmodem(bool use1k);
  void sendFilesYmodem(void);
  void toggleReceiveFile(void);
  void receiveFile(bool ymodem);
  void sendFilesZmodem(void);
  void receiveFilesZmodem(bool automatic);
  void zmodemPump(void);
  void sendFilesKermit(void);
  void receiveFilesKermit(bool automatic = false);
  void xmodemTick(void);
  void portSettings(void);
  void toggleTheme(void);
  void showHelp(void);
  void optionsChanged(void);

private:
  void setupUi(void);
  void applyTheme(void);
  void applyConnection(void);
  bool openPort(void);
  void closePort(const QString& reason = QString());
  void showReceived(const QByteArray& data);
  void updateStatus(void);
  void stopSendFile(const QString& message);
  void writePort(const QByteArray& data);
  void finishReceiveFile(void);
  void saveYmodemFiles(void);
  void saveReceivedFiles(const QList<CXmodemFile>& files);
  void finishSendXmodem(void);
  void finishZmodemReceive(void);
  void finishZmodemSend(void);
  void finishKermitReceive(void);
  void finishKermitSend(void);
  QString receivedSummary(const QString& protocol, bool done, const QString& error, bool cancelled);
  bool detectZmodemStart(const QByteArray& data, qsizetype& start);
  bool detectKermitStart(const QByteArray& data, qsizetype& start);
  bool readSendFiles(const QString& title, QList<CXmodemFile>& files);
  bool isReceiving(void) const { return m_xmodem.isActive() || m_zmodem.isActive() || m_kermit.isActive(); }
  bool readSendFile(const QString& title, QByteArray& data, QString* name = nullptr);
  bool isSending(void) const
  {
    return m_sendTimer.isActive() || m_xmodemSend.isActive() || m_zmodemSend.isActive() || m_kermitSend.isActive();
  }

  json m_conn;
  QSerialPort m_port;
  CRs232Terminal m_terminal;
  CRs232TerminalView* m_view;

  QAction* m_actConnect;
  QAction* m_actLocalEcho;
  QAction* m_actHex;
  QAction* m_actAddLf;
  QAction* m_actAddCr;
  QAction* m_actDtr;
  QAction* m_actRts;
  QAction* m_actBreak;
  QAction* m_actCapture;
  QAction* m_actSendFile;
  QAction* m_actReceiveFile;
  QAction* m_actTheme;

  QLabel* m_labelState;
  QLabel* m_labelLines;
  QLabel* m_labelCount;

  QTimer m_lineTimer; ///< Polls the modem lines
  QTimer m_sendTimer; ///< Sends a file in chunks
  QTimer m_xmodemTimer; ///< Timeouts of an XMODEM, YMODEM or ZMODEM transfer
  QTimer m_zmodemPump;  ///< Feeds the port while ZMODEM streams data

  CXmodemReceiver m_xmodem;
  CXmodemSender m_xmodemSend;
  CZmodemReceiver m_zmodem;
  CZmodemSender m_zmodemSend;
  CKermitReceiver m_kermit;
  CKermitSender m_kermitSend;
  QByteArray m_zmodemSeen; ///< Last received bytes, to find a ZMODEM start in them
  bool m_zmodemAutoPending; ///< A ZMODEM start was seen; the folder is being asked for
  QByteArray m_kermitSeen;  ///< Received bytes from the last SOH, to find a Kermit S packet in them
  QByteArray m_kermitStart; ///< The S packet (and what came after it) that started a Kermit receive
  bool m_kermitAutoPending; ///< A Kermit start was seen; the folder is being asked for
  QString m_xmodemSendName; ///< File name of an XMODEM send
  QSaveFile m_receiveFile; ///< Where an XMODEM receive is saved
  QString m_receiveDir;     ///< Where the files of a YMODEM receive are saved
  QStringList m_receivedNames; ///< Files saved by a YMODEM receive
  QStringList m_receiveErrors; ///< Files of a YMODEM receive that could not be saved
  QString m_transferMessage;   ///< Result of the last file transfer, for the status line

  QFile m_capture;
  QByteArray m_sendData;
  qint64 m_sendPos;

  quint64 m_rxCount;
  quint64 m_txCount;
  bool m_darkTheme;
};

#endif // CFRMRS232SESSION_H
