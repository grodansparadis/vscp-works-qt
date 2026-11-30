// cfrmrs232session.cpp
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

#ifdef WIN32
#include <pch.h> // First: windows.h, needed by the VSCP headers
#endif

#include "cfrmrs232session.h"

#include "cdlgconnsettingsrs232.h"
#include "explorerstyle.h"
#include "vscpworks.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QFileDialog>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextCursor>
#include <QToolBar>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

namespace {

/// Largest file sent with "Send file"
constexpr qint64 MAX_SEND_FILE = 64 * 1024 * 1024;

/// Bytes handed to the port at a time when sending a file
constexpr int SEND_CHUNK = 256;

/// Lines kept in the terminal view
constexpr int MAX_LINES = 10000;

/// Timer resolution of an XMODEM receive
constexpr int XMODEM_TICK_MS = 100;

QByteArray
enterBytes(const json& conn)
{
  const std::string enter = conn.value("enter", std::string("cr"));
  if ("lf" == enter) {
    return QByteArray("\n");
  }
  if ("crlf" == enter) {
    return QByteArray("\r\n");
  }
  return QByteArray("\r");
}

} // namespace

///////////////////////////////////////////////////////////////////////////////
// CRs232TerminalView
//

CRs232TerminalView::CRs232TerminalView(QWidget* parent)
  : QPlainTextEdit(parent)
  , m_enter("\r")
  , m_backspace(0x08)
{
  setReadOnly(true);
  setUndoRedoEnabled(false);
  setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
  setMaximumBlockCount(MAX_LINES);
  setFont(explorerstyle::monospaceFont());
  setCursorWidth(8);
  setLineWrapMode(QPlainTextEdit::WidgetWidth);
  setFocusPolicy(Qt::StrongFocus);
}

bool
CRs232TerminalView::focusNextPrevChild(bool /*next*/)
{
  return false; // Tab goes to the port
}

QByteArray
CRs232TerminalView::keyBytes(const QKeyEvent* event) const
{
  const Qt::KeyboardModifiers mods = event->modifiers();
#ifdef Q_OS_MACOS
  const bool ctrl = mods & Qt::MetaModifier; // The Control key on a Mac
#else
  const bool ctrl = mods & Qt::ControlModifier;
#endif
  const int key = event->key();

  switch (key) {
    case Qt::Key_Return:
    case Qt::Key_Enter:
      return m_enter;
    case Qt::Key_Backspace:
      return QByteArray(1, m_backspace);
    case Qt::Key_Tab:
      return QByteArray("\t");
    case Qt::Key_Backtab:
      return QByteArray("\x1b[Z");
    case Qt::Key_Escape:
      return QByteArray("\x1b");
    case Qt::Key_Up:
      return QByteArray("\x1b[A");
    case Qt::Key_Down:
      return QByteArray("\x1b[B");
    case Qt::Key_Right:
      return QByteArray("\x1b[C");
    case Qt::Key_Left:
      return QByteArray("\x1b[D");
    case Qt::Key_Home:
      return QByteArray("\x1b[H");
    case Qt::Key_End:
      return QByteArray("\x1b[F");
    case Qt::Key_Insert:
      return QByteArray("\x1b[2~");
    case Qt::Key_Delete:
      return QByteArray("\x1b[3~");
    case Qt::Key_PageUp:
      return QByteArray("\x1b[5~");
    case Qt::Key_PageDown:
      return QByteArray("\x1b[6~");
    default:
      break;
  }

  if (ctrl) {
    // Control characters as on a terminal
    if ((key >= Qt::Key_A) && (key <= Qt::Key_Z)) {
      return QByteArray(1, static_cast<char>(key - Qt::Key_A + 1));
    }
    switch (key) {
      case Qt::Key_At:
      case Qt::Key_Space:
        return QByteArray(1, '\0');
      case Qt::Key_BracketLeft:
        return QByteArray(1, 0x1b);
      case Qt::Key_Backslash:
        return QByteArray(1, 0x1c);
      case Qt::Key_BracketRight:
        return QByteArray(1, 0x1d);
      case Qt::Key_AsciiCircum:
        return QByteArray(1, 0x1e);
      case Qt::Key_Underscore:
        return QByteArray(1, 0x1f);
      default:
        return QByteArray();
    }
  }

  return event->text().toUtf8();
}

void
CRs232TerminalView::keyPressEvent(QKeyEvent* event)
{
  const Qt::KeyboardModifiers mods = event->modifiers();
  const bool ctrlShift             = (mods & Qt::ControlModifier) && (mods & Qt::ShiftModifier);

  if (ctrlShift && (Qt::Key_C == event->key())) {
    copy();
    return;
  }
  if (ctrlShift && (Qt::Key_V == event->key())) {
    emit pasteRequested();
    return;
  }
  // Shift+PageUp/PageDown scroll the view, as in a terminal
  if ((mods & Qt::ShiftModifier) &&
      ((Qt::Key_PageUp == event->key()) || (Qt::Key_PageDown == event->key()))) {
    QScrollBar* bar = verticalScrollBar();
    bar->setValue(bar->value() + ((Qt::Key_PageUp == event->key()) ? -bar->pageStep() : bar->pageStep()));
    return;
  }

  const QByteArray bytes = keyBytes(event);
  if (!bytes.isEmpty()) {
    emit sendBytes(bytes);
    return;
  }
  QPlainTextEdit::keyPressEvent(event);
}

void
CRs232TerminalView::contextMenuEvent(QContextMenuEvent* event)
{
  QMenu menu(this);
  QAction* actCopy = menu.addAction(tr("Copy"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_C), this,
                                    &QPlainTextEdit::copy);
  actCopy->setEnabled(textCursor().hasSelection());
  menu.addAction(tr("Paste to port"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_V), this,
                 &CRs232TerminalView::pasteRequested);
  menu.addSeparator();
  menu.addAction(tr("Select all"), this, &QPlainTextEdit::selectAll);
  menu.exec(event->globalPos());
}

///////////////////////////////////////////////////////////////////////////////
// CFrmRs232Session
//

CFrmRs232Session::CFrmRs232Session(QWidget* parent, json* pconn)
  : QDialog(parent)
  , m_view(nullptr)
  , m_actReceiveFile(nullptr)
  , m_zmodemAutoPending(false)
  , m_kermitAutoPending(false)
  , m_actTheme(nullptr)
  , m_sendPos(0)
  , m_rxCount(0)
  , m_txCount(0)
{
  if (nullptr != pconn) {
    m_conn = *pconn;
  }
  m_darkTheme = vscpworks_connectionDarkTheme(m_conn,
                                              QCoreApplication::instance()->property("defaultDarkTheme").toBool());

  setupUi();
  applyConnection();
  applyTheme();

  connect(&m_port, &QSerialPort::readyRead, this, &CFrmRs232Session::readData);
  connect(&m_port, &QSerialPort::errorOccurred, this, &CFrmRs232Session::portError);

  m_lineTimer.setInterval(250);
  connect(&m_lineTimer, &QTimer::timeout, this, &CFrmRs232Session::updateLines);
  m_sendTimer.setInterval(5);
  connect(&m_sendTimer, &QTimer::timeout, this, &CFrmRs232Session::sendFileChunk);
  m_xmodemTimer.setInterval(XMODEM_TICK_MS);
  connect(&m_xmodemTimer, &QTimer::timeout, this, &CFrmRs232Session::xmodemTick);
  m_zmodemPump.setInterval(5);
  connect(&m_zmodemPump, &QTimer::timeout, this, &CFrmRs232Session::zmodemPump);

  // Open the port right away, as minicom does
  QTimer::singleShot(0, this, &CFrmRs232Session::toggleConnection);
}

CFrmRs232Session::~CFrmRs232Session()
{
  m_sendTimer.stop();
  m_lineTimer.stop();
  m_xmodemTimer.stop();
  m_zmodemPump.stop();
  if (m_port.isOpen() && (isReceiving() || isSending())) {
    // Do not leave the other side waiting
    m_port.write(m_xmodem.cancel() + m_xmodemSend.cancel() + m_zmodem.cancel() + m_zmodemSend.cancel() +
                 m_kermit.cancel() + m_kermitSend.cancel());
    m_port.waitForBytesWritten(100);
  }
  if (m_port.isOpen()) {
    m_port.close();
  }
  if (m_capture.isOpen()) {
    m_capture.close();
  }
}

///////////////////////////////////////////////////////////////////////////////
// setupUi
//

void
CFrmRs232Session::setupUi(void)
{
  resize(1120, 680);
  setMinimumSize(640, 400);

  QToolBar* toolbar = new QToolBar(tr("RS-232"), this);
  toolbar->setMovable(false);
  toolbar->setFloatable(false);
  toolbar->setIconSize(QSize(18, 18));
  toolbar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon); // Actions without an icon show only text

  m_actConnect = toolbar->addAction(QIcon(":/connect.png"), tr("Connect"));
  m_actConnect->setToolTip(tr("Open or close the serial port"));
  QAction* actClear = toolbar->addAction(QIcon(":/clear.png"), tr("Clear"));
  actClear->setToolTip(tr("Clear the screen"));
  toolbar->addSeparator();

  m_actLocalEcho = toolbar->addAction(tr("Echo"));
  m_actLocalEcho->setCheckable(true);
  m_actLocalEcho->setToolTip(tr("Local echo: show what is typed (for devices that do not echo)"));
  m_actHex = toolbar->addAction(tr("Hex"));
  m_actHex->setCheckable(true);
  m_actHex->setToolTip(tr("Show received bytes as hex"));
  m_actAddLf = toolbar->addAction(tr("Add LF"));
  m_actAddLf->setCheckable(true);
  m_actAddLf->setToolTip(tr("A received CR also starts a new line"));
  m_actAddCr = toolbar->addAction(tr("Add CR"));
  m_actAddCr->setCheckable(true);
  m_actAddCr->setToolTip(tr("A received LF also returns to the start of the line"));
  toolbar->addSeparator();

  m_actDtr = toolbar->addAction(tr("DTR"));
  m_actDtr->setCheckable(true);
  m_actDtr->setToolTip(tr("Data Terminal Ready line"));
  m_actRts = toolbar->addAction(tr("RTS"));
  m_actRts->setCheckable(true);
  m_actRts->setToolTip(tr("Request To Send line (set by the port when hardware flow control is used)"));
  m_actBreak = toolbar->addAction(tr("Break"));
  m_actBreak->setToolTip(tr("Send a break (250 ms)"));
  toolbar->addSeparator();

  m_actCapture = toolbar->addAction(QIcon(":/notes_edit.png"), tr("Capture"));
  m_actCapture->setCheckable(true);
  m_actCapture->setToolTip(tr("Save everything received to a file (raw bytes, appended)"));
  m_actSendFile = toolbar->addAction(QIcon(":/page_up.png"), tr("Send file"));
  m_actSendFile->setCheckable(true);
  m_actSendFile->setToolTip(tr("Send a file as it is (raw, no protocol); the arrow sends with XMODEM. "
                               "Click again to stop."));
  QMenu* sendMenu = new QMenu(this);
  sendMenu->addAction(tr("Send file as it is (raw)..."), this, &CFrmRs232Session::toggleSendFile);
  sendMenu->addAction(tr("Send file with XMODEM..."), this, [this]() { sendFileXmodem(false); });
  sendMenu->addAction(tr("Send file with XMODEM-1K..."), this, [this]() { sendFileXmodem(true); });
  sendMenu->addAction(tr("Send files with YMODEM..."), this, &CFrmRs232Session::sendFilesYmodem);
  sendMenu->addAction(tr("Send files with ZMODEM..."), this, &CFrmRs232Session::sendFilesZmodem);
  sendMenu->addAction(tr("Send files with Kermit..."), this, &CFrmRs232Session::sendFilesKermit);
  m_actSendFile->setMenu(sendMenu);
  m_actReceiveFile = toolbar->addAction(QIcon(":/page_down.png"), tr("Receive file"));
  m_actReceiveFile->setCheckable(true);
  m_actReceiveFile->setToolTip(tr("Receive a file with XMODEM (checksum, CRC or 1K); the arrow also "
                                  "receives with YMODEM. Start the sender on the device. Click again to stop."));
  QMenu* receiveMenu = new QMenu(this);
  receiveMenu->addAction(tr("Receive file with XMODEM..."), this, [this]() { receiveFile(false); });
  receiveMenu->addAction(tr("Receive files with YMODEM..."), this, [this]() { receiveFile(true); });
  receiveMenu->addAction(tr("Receive files with ZMODEM..."), this, [this]() { receiveFilesZmodem(false); });
  receiveMenu->addAction(tr("Receive files with Kermit..."), this, [this]() { receiveFilesKermit(false); });
  m_actReceiveFile->setMenu(receiveMenu);
  toolbar->addSeparator();

  QAction* actSettings = toolbar->addAction(QIcon(":/images/gear_850666.png"), tr("Settings"));
  actSettings->setToolTip(tr("Change the port and terminal settings for this window. "
                             "Edit the connection to keep them."));
  m_actTheme = toolbar->addAction(QString());
  m_actTheme->setToolTip(tr("Switch between dark and light theme"));
  QWidget* spacer = new QWidget(this);
  spacer->setObjectName("toolbarSpacer");
  spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
  toolbar->addWidget(spacer);
  QAction* actHelp = toolbar->addAction(QIcon(":/info.png"), tr("Help"));
  actHelp->setToolTip(tr("Open the manual (F1)"));
  actHelp->setShortcut(QKeySequence(Qt::Key_F1));
  actHelp->setShortcutContext(Qt::WindowShortcut);

  // Click sends raw or receives with XMODEM (or stops), the arrow chooses the protocol
  for (QAction* act : { m_actSendFile, m_actReceiveFile }) {
    if (QToolButton* button = qobject_cast<QToolButton*>(toolbar->widgetForAction(act))) {
      button->setPopupMode(QToolButton::MenuButtonPopup);
    }
  }

  // Well known icons: no text, so the toolbar fits
  for (QAction* act : { actSettings, actHelp }) {
    if (QToolButton* button = qobject_cast<QToolButton*>(toolbar->widgetForAction(act))) {
      button->setToolButtonStyle(Qt::ToolButtonIconOnly);
    }
  }

  connect(m_actConnect, &QAction::triggered, this, &CFrmRs232Session::toggleConnection);
  connect(actClear, &QAction::triggered, this, &CFrmRs232Session::clearScreen);
  for (QAction* act : { m_actLocalEcho, m_actHex, m_actAddLf, m_actAddCr }) {
    connect(act, &QAction::toggled, this, &CFrmRs232Session::optionsChanged);
  }
  connect(m_actDtr, &QAction::toggled, this, [this](bool on) {
    if (m_port.isOpen()) {
      m_port.setDataTerminalReady(on);
    }
  });
  connect(m_actRts, &QAction::toggled, this, [this](bool on) {
    if (m_port.isOpen() && (QSerialPort::HardwareControl != m_port.flowControl())) {
      m_port.setRequestToSend(on);
    }
  });
  connect(m_actBreak, &QAction::triggered, this, &CFrmRs232Session::sendBreak);
  connect(m_actCapture, &QAction::triggered, this, &CFrmRs232Session::toggleCapture);
  connect(m_actSendFile, &QAction::triggered, this, &CFrmRs232Session::toggleSendFile);
  connect(m_actReceiveFile, &QAction::triggered, this, &CFrmRs232Session::toggleReceiveFile);
  connect(actSettings, &QAction::triggered, this, &CFrmRs232Session::portSettings);
  connect(m_actTheme, &QAction::triggered, this, &CFrmRs232Session::toggleTheme);
  connect(actHelp, &QAction::triggered, this, &CFrmRs232Session::showHelp);

  m_view = new CRs232TerminalView(this);
  connect(m_view, &CRs232TerminalView::sendBytes, this, &CFrmRs232Session::sendBytes);
  connect(m_view, &CRs232TerminalView::pasteRequested, this, &CFrmRs232Session::pasteClipboard);

  // Status line
  m_labelState = new QLabel(this);
  explorerstyle::makeBadge(m_labelState);
  m_labelLines = new QLabel(this);
  m_labelLines->setToolTip(tr("Modem lines from the device: Clear To Send, Data Set Ready, "
                              "Data Carrier Detect, Ring Indicator"));
  m_labelLines->setTextFormat(Qt::RichText);
  m_labelCount = new QLabel(this);
  QHBoxLayout* status = new QHBoxLayout;
  status->addWidget(m_labelState);
  status->addSpacing(12);
  status->addWidget(m_labelLines);
  status->addStretch();
  status->addWidget(m_labelCount);

  QVBoxLayout* layout = new QVBoxLayout(this);
  layout->addWidget(toolbar);
  layout->addWidget(m_view, 1);
  layout->addLayout(status);

  m_view->setFocus();
}

///////////////////////////////////////////////////////////////////////////////
// applyConnection
//
// Use the settings of m_conn (at start and after "Port settings")

void
CFrmRs232Session::applyConnection(void)
{
  CRs232Terminal::Options options;
  options.addLf = m_conn.value("addlf", false);
  options.addCr = m_conn.value("addcr", true);
  options.hex   = m_conn.value("hex", false);
  m_terminal.setOptions(options);

  m_view->setEnter(enterBytes(m_conn));
  m_view->setBackspace(("del" == m_conn.value("backspace", std::string("bs"))) ? 0x7f : 0x08);

  const struct
  {
    QAction* act;
    bool on;
  } toggles[] = { { m_actLocalEcho, m_conn.value("localecho", false) },
                  { m_actHex, options.hex },
                  { m_actAddLf, options.addLf },
                  { m_actAddCr, options.addCr } };
  for (const auto& t : toggles) {
    QSignalBlocker block(t.act);
    t.act->setChecked(t.on);
  }

  setWindowTitle(tr("VSCP Works - RS-232 - %1")
                   .arg(QString::fromStdString(m_conn.value("name", std::string()))));
  updateStatus();
}

///////////////////////////////////////////////////////////////////////////////
// optionsChanged
//
// Terminal toggles in the toolbar (for this window only)

void
CFrmRs232Session::optionsChanged(void)
{
  m_conn["localecho"] = m_actLocalEcho->isChecked();
  m_conn["hex"]       = m_actHex->isChecked();
  m_conn["addlf"]     = m_actAddLf->isChecked();
  m_conn["addcr"]     = m_actAddCr->isChecked();

  CRs232Terminal::Options options;
  options.addLf = m_actAddLf->isChecked();
  options.addCr = m_actAddCr->isChecked();
  options.hex   = m_actHex->isChecked();
  m_terminal.setOptions(options);
  showReceived(QByteArray()); // Shows the line the mode switch finished
  m_view->setFocus();
}

///////////////////////////////////////////////////////////////////////////////
// openPort
//

bool
CFrmRs232Session::openPort(void)
{
  const QString port = QString::fromStdString(m_conn.value("port", std::string()));
  if (port.isEmpty()) {
    explorerstyle::setBadge(m_labelState, explorerstyle::State::Error, tr("No port set"));
    return false;
  }

  m_port.setPortName(port);
  m_port.setBaudRate(m_conn.value("baudrate", 115200));
  m_port.setDataBits(static_cast<QSerialPort::DataBits>(std::clamp(m_conn.value("databits", 8), 5, 8)));

  const std::string parity = m_conn.value("parity", std::string("none"));
  m_port.setParity(("even" == parity)    ? QSerialPort::EvenParity
                   : ("odd" == parity)   ? QSerialPort::OddParity
                   : ("mark" == parity)  ? QSerialPort::MarkParity
                   : ("space" == parity) ? QSerialPort::SpaceParity
                                         : QSerialPort::NoParity);

  const std::string stop = m_conn.value("stopbits", std::string("1"));
  m_port.setStopBits(("2" == stop) ? QSerialPort::TwoStop
                     : ("1.5" == stop) ? QSerialPort::OneAndHalfStop
                                       : QSerialPort::OneStop);

  const std::string flow = m_conn.value("flowcontrol", std::string("none"));
  m_port.setFlowControl(("hardware" == flow)   ? QSerialPort::HardwareControl
                        : ("software" == flow) ? QSerialPort::SoftwareControl
                                               : QSerialPort::NoFlowControl);

  if (!m_port.open(QIODevice::ReadWrite)) {
    explorerstyle::setBadge(m_labelState,
                            explorerstyle::State::Error,
                            tr("Cannot open %1: %2").arg(port, m_port.errorString()));
    return false;
  }

  // Assert DTR (and RTS without hardware flow control), as minicom does
  m_port.setDataTerminalReady(true);
  const bool bHardware = (QSerialPort::HardwareControl == m_port.flowControl());
  if (!bHardware) {
    m_port.setRequestToSend(true);
  }
  {
    QSignalBlocker blockDtr(m_actDtr);
    QSignalBlocker blockRts(m_actRts);
    m_actDtr->setChecked(m_port.isDataTerminalReady());
    m_actRts->setChecked(m_port.isRequestToSend());
  }
  m_actRts->setEnabled(!bHardware);
  m_lineTimer.start();
  return true;
}

///////////////////////////////////////////////////////////////////////////////
// closePort
//

void
CFrmRs232Session::closePort(const QString& reason)
{
  m_lineTimer.stop();
  if (m_sendTimer.isActive()) {
    stopSendFile(tr("File transfer stopped: the port was closed"));
  }
  if (m_xmodem.isActive()) {
    if (m_port.isOpen()) {
      writePort(m_xmodem.cancel());
    }
    else {
      m_xmodem.cancel();
    }
    finishReceiveFile();
  }
  if (m_xmodemSend.isActive()) {
    if (m_port.isOpen()) {
      writePort(m_xmodemSend.cancel());
    }
    else {
      m_xmodemSend.cancel();
    }
    finishSendXmodem();
  }
  if (m_zmodem.isActive()) {
    const QByteArray bytes = m_zmodem.cancel();
    writePort(bytes);
    finishZmodemReceive();
  }
  if (m_zmodemSend.isActive()) {
    const QByteArray bytes = m_zmodemSend.cancel();
    writePort(bytes);
    finishZmodemSend();
  }
  if (m_kermit.isActive()) {
    const QByteArray bytes = m_kermit.cancel();
    writePort(bytes);
    finishKermitReceive();
  }
  if (m_kermitSend.isActive()) {
    const QByteArray bytes = m_kermitSend.cancel();
    writePort(bytes);
    finishKermitSend();
  }
  if (m_port.isOpen()) {
    m_port.close();
  }
  updateStatus();
  if (!reason.isEmpty()) {
    explorerstyle::setBadge(m_labelState, explorerstyle::State::Error, reason);
  }
}

///////////////////////////////////////////////////////////////////////////////
// toggleConnection
//

void
CFrmRs232Session::toggleConnection(void)
{
  if (m_port.isOpen()) {
    closePort();
  }
  else if (openPort()) {
    updateStatus();
  }
  m_view->setFocus();
}

///////////////////////////////////////////////////////////////////////////////
// portError
//

void
CFrmRs232Session::portError(QSerialPort::SerialPortError error)
{
  switch (error) {
    case QSerialPort::NoError:
    case QSerialPort::TimeoutError:
      return;

    case QSerialPort::ResourceError:
    case QSerialPort::PermissionError:
    case QSerialPort::DeviceNotFoundError:
      // The device was unplugged or taken by someone else
      if (m_port.isOpen()) {
        closePort(tr("Port lost: %1").arg(m_port.errorString()));
      }
      return;

    default:
      if (m_port.isOpen()) {
        explorerstyle::setBadge(m_labelState, explorerstyle::State::Error, m_port.errorString());
      }
      m_port.clearError();
      return;
  }
}

///////////////////////////////////////////////////////////////////////////////
// readData
//

void
CFrmRs232Session::readData(void)
{
  const QByteArray data = m_port.readAll();
  if (data.isEmpty()) {
    return;
  }
  m_rxCount += static_cast<quint64>(data.size());
  if (m_xmodem.isActive()) {
    // XMODEM blocks are not shown or captured
    writePort(m_xmodem.feed(data));
    saveYmodemFiles();
    if (m_xmodem.isActive()) {
      updateStatus();
    }
    else {
      finishReceiveFile(); // Shows the result in the status line
    }
    return;
  }
  if (m_xmodemSend.isActive()) {
    // The receiver's answers are not shown or captured
    writePort(m_xmodemSend.feed(data));
    if (m_xmodemSend.isActive()) {
      updateStatus();
    }
    else {
      finishSendXmodem();
    }
    return;
  }
  if (m_zmodem.isActive()) {
    writePort(m_zmodem.feed(data));
    saveReceivedFiles(m_zmodem.takeFiles());
    if (m_zmodem.isActive()) {
      updateStatus();
    }
    else {
      finishZmodemReceive();
    }
    return;
  }
  if (m_zmodemSend.isActive()) {
    writePort(m_zmodemSend.feed(data));
    if (m_zmodemSend.isActive()) {
      updateStatus();
    }
    else {
      finishZmodemSend();
    }
    return;
  }
  if (m_kermit.isActive()) {
    writePort(m_kermit.feed(data));
    saveReceivedFiles(m_kermit.takeFiles());
    if (m_kermit.isActive()) {
      updateStatus();
    }
    else {
      finishKermitReceive();
    }
    return;
  }
  if (m_kermitSend.isActive()) {
    writePort(m_kermitSend.feed(data));
    if (m_kermitSend.isActive()) {
      updateStatus();
    }
    else {
      finishKermitSend();
    }
    return;
  }

  // A device that runs sz, or a Kermit that sends, starts a transfer:
  // receive it, as minicom does
  qsizetype zmodemAt     = data.size();
  qsizetype kermitAt     = data.size();
  const bool zmodemStart = detectZmodemStart(data, zmodemAt);
  const bool kermitStart = !zmodemStart && detectKermitStart(data, kermitAt);
  const QByteArray shown = data.left(std::min(zmodemAt, kermitAt)); // The start is not shown
  if (m_capture.isOpen()) {
    m_capture.write(shown);
  }
  showReceived(shown);
  updateStatus();
  if (zmodemStart && !m_zmodemAutoPending && !m_kermitAutoPending) {
    m_zmodemAutoPending = true;
    QTimer::singleShot(0, this, [this]() { receiveFilesZmodem(true); });
  }
  if (kermitStart && !m_zmodemAutoPending && !m_kermitAutoPending) {
    m_kermitAutoPending = true;
    QTimer::singleShot(0, this, [this]() { receiveFilesKermit(true); });
  }
}

///////////////////////////////////////////////////////////////////////////////
// detectKermitStart
//
// True if data (with what came just before it) holds a Kermit S packet with
// a good block check: the start of a Kermit send. start is where it begins
// in data; the packet and what follows it are kept in m_kermitStart.

bool
CFrmRs232Session::detectKermitStart(const QByteArray& data, qsizetype& start)
{
  start = data.size();
  if (m_kermitSeen.isEmpty() && !data.contains(CKermit::MARK)) {
    return false; // The usual case: text
  }
  const QByteArray seen = m_kermitSeen + data;
  const qsizetype before = seen.size() - data.size();
  for (qsizetype at = seen.indexOf(CKermit::MARK); at >= 0; at = seen.indexOf(CKermit::MARK, at + 1)) {
    if ((at + 3 < seen.size()) && ('S' == seen.at(at + 3))) {
      CKermit check;
      CKermit::Packet packet;
      check.addBytes(seen.mid(at));
      if (check.nextPacket(packet, true) && ('S' == packet.type)) {
        m_kermitStart = seen.mid(at);
        m_kermitSeen.clear();
        start = std::max<qsizetype>(0, at - before);
        return true;
      }
    }
  }
  // Keep what may be the start of a packet that is not complete yet
  const qsizetype last = seen.lastIndexOf(CKermit::MARK);
  m_kermitSeen         = ((last >= 0) && (seen.size() - last < 2000)) ? seen.mid(last) : QByteArray();
  return false;
}

///////////////////////////////////////////////////////////////////////////////
// detectZmodemStart
//
// True if data (with what came just before it) holds the ZRQINIT a ZMODEM
// sender starts with ("**", ZDLE, "B00"). start is where it begins in data.

bool
CFrmRs232Session::detectZmodemStart(const QByteArray& data, qsizetype& start)
{
  static const QByteArray zrqinit("**\x18" "B00");
  const QByteArray seen = m_zmodemSeen + data;
  const qsizetype at    = seen.indexOf(zrqinit);
  m_zmodemSeen          = seen.right(zrqinit.size() - 1);
  if (at < 0) {
    start = data.size();
    return false;
  }
  m_zmodemSeen.clear();
  start = std::max<qsizetype>(0, at - (seen.size() - data.size()));
  return true;
}

///////////////////////////////////////////////////////////////////////////////
// showReceived
//
// Pass bytes to the terminal and update the view: the last block of the
// document is always the line being written.

void
CFrmRs232Session::showReceived(const QByteArray& data)
{
  m_terminal.feed(data);
  if (m_terminal.takeClear()) {
    m_view->clear();
  }
  if (m_terminal.takeBell()) {
    QApplication::beep();
  }

  QScrollBar* bar    = m_view->verticalScrollBar();
  const bool atEnd   = bar->value() >= (bar->maximum() - 2);
  QStringList lines  = m_terminal.takeFinishedLines();
  lines.append(m_terminal.currentLine());

  QTextDocument* doc = m_view->document();
  QTextCursor cursor(doc);
  cursor.beginEditBlock();
  cursor.movePosition(QTextCursor::End);
  cursor.movePosition(QTextCursor::StartOfBlock, QTextCursor::KeepAnchor);
  cursor.insertText(lines.first());
  for (int i = 1; i < lines.size(); i++) {
    cursor.insertBlock();
    cursor.insertText(lines.at(i));
  }
  cursor.endEditBlock();

  // Terminal cursor (unless the user is selecting text)
  if (!m_view->textCursor().hasSelection()) {
    QTextCursor tc(doc->lastBlock());
    tc.movePosition(QTextCursor::Right,
                    QTextCursor::MoveAnchor,
                    std::min(m_terminal.column(), doc->lastBlock().length() - 1));
    m_view->setTextCursor(tc);
  }
  if (atEnd) {
    bar->setValue(bar->maximum());
  }
}

///////////////////////////////////////////////////////////////////////////////
// sendBytes
//

void
CFrmRs232Session::sendBytes(const QByteArray& data)
{
  if (!m_port.isOpen()) {
    explorerstyle::setBadge(m_labelState, explorerstyle::State::Disconnected, tr("Not connected - press Connect"));
    return;
  }
  if (isSending() || isReceiving()) {
    return; // Keys would be mixed into the file transfer
  }
  m_port.write(data);
  m_txCount += static_cast<quint64>(data.size());
  if (m_actLocalEcho->isChecked()) {
    // Enter is shown as a new line whatever it sends
    showReceived((data == enterBytes(m_conn)) ? QByteArray("\r\n") : data);
  }
  updateStatus();
}

///////////////////////////////////////////////////////////////////////////////
// pasteClipboard
//

void
CFrmRs232Session::pasteClipboard(void)
{
  QString text = QApplication::clipboard()->text();
  if (text.isEmpty()) {
    return;
  }
  // Line ends are sent as the Enter key sends them
  text.replace("\r\n", "\n");
  text.replace('\r', '\n');
  const QByteArray enter  = enterBytes(m_conn);
  const QStringList lines = text.split('\n');
  QByteArray data;
  for (int i = 0; i < lines.size(); i++) {
    data.append(lines.at(i).toUtf8());
    if (i + 1 < lines.size()) {
      data.append(enter); // Text ending with a new line also ends with Enter
    }
  }
  sendBytes(data);
}

///////////////////////////////////////////////////////////////////////////////
// clearScreen
//

void
CFrmRs232Session::clearScreen(void)
{
  m_terminal.reset();
  CRs232Terminal::Options options;
  options.addLf = m_actAddLf->isChecked();
  options.addCr = m_actAddCr->isChecked();
  options.hex   = m_actHex->isChecked();
  m_terminal.setOptions(options);
  m_view->clear();
  m_view->setFocus();
}

///////////////////////////////////////////////////////////////////////////////
// sendBreak
//

void
CFrmRs232Session::sendBreak(void)
{
  if (!m_port.isOpen()) {
    return;
  }
  m_port.setBreakEnabled(true);
  QTimer::singleShot(250, this, [this]() {
    if (m_port.isOpen()) {
      m_port.setBreakEnabled(false);
    }
  });
  m_view->setFocus();
}

///////////////////////////////////////////////////////////////////////////////
// updateLines
//
// Modem lines from the device

void
CFrmRs232Session::updateLines(void)
{
  if (!m_port.isOpen()) {
    m_labelLines->clear();
    return;
  }
  const QSerialPort::PinoutSignals pins = m_port.pinoutSignals();
  const QString on  = m_darkTheme ? "#fbbf24" : "#b45309";
  const QString off = m_darkTheme ? "#3f3f3f" : "#d4d4d4";
  QString text;
  const struct
  {
    const char* name;
    QSerialPort::PinoutSignal pin;
  } lines[] = { { "CTS", QSerialPort::ClearToSendSignal },
                { "DSR", QSerialPort::DataSetReadySignal },
                { "DCD", QSerialPort::DataCarrierDetectSignal },
                { "RI", QSerialPort::RingIndicatorSignal } };
  for (const auto& line : lines) {
    text += QString("<span style='color:%1'>&#9679;</span>&nbsp;%2&nbsp;&nbsp;")
              .arg((pins & line.pin) ? on : off, line.name);
  }
  m_labelLines->setText(text);
}

///////////////////////////////////////////////////////////////////////////////
// updateStatus
//

void
CFrmRs232Session::updateStatus(void)
{
  const QString port = QString::fromStdString(m_conn.value("port", std::string()));
  if (m_port.isOpen()) {
    explorerstyle::setBadge(m_labelState,
                            explorerstyle::State::Connected,
                            QString("%1  %2").arg(port, CDlgConnSettingsRs232::describe(m_conn)));
    m_actConnect->setText(tr("Disconnect"));
    m_actConnect->setIcon(QIcon(":/disconnect.png"));
  }
  else {
    explorerstyle::setBadge(m_labelState,
                            explorerstyle::State::Disconnected,
                            tr("%1 closed").arg(port.isEmpty() ? tr("Port") : port));
    m_actConnect->setText(tr("Connect"));
    m_actConnect->setIcon(QIcon(":/connect.png"));
    m_labelLines->clear();
  }
  m_actDtr->setEnabled(m_port.isOpen());
  m_actRts->setEnabled(m_port.isOpen() && (QSerialPort::HardwareControl != m_port.flowControl()));
  m_actBreak->setEnabled(m_port.isOpen());
  // One file transfer at a time
  m_actSendFile->setEnabled((m_port.isOpen() && !isReceiving()) || isSending());
  m_actReceiveFile->setEnabled((m_port.isOpen() && !isSending()) || isReceiving());

  QString count = tr("RX %1  TX %2").arg(m_rxCount).arg(m_txCount);
  if (m_sendTimer.isActive()) {
    count = tr("Sending %1%  ").arg(m_sendData.isEmpty() ? 100 : (100 * m_sendPos / m_sendData.size())) + count;
  }
  const QString sendProtocol = m_xmodemSend.ymodem() ? QString("YMODEM") : QString("XMODEM");
  if ((CXmodemSender::State::Waiting == m_xmodemSend.state()) && (0 == m_xmodemSend.sent()) &&
      (0 == m_xmodemSend.fileIndex())) {
    count = tr("Waiting for the %1 receiver  ").arg(sendProtocol) + count;
  }
  else if (m_xmodemSend.isActive() && m_xmodemSend.ymodem()) {
    count = tr("Sending %1 %2% (file %3 of %4, YMODEM)  ")
              .arg(m_xmodemSend.fileName())
              .arg((0 == m_xmodemSend.size()) ? 100 : (100 * m_xmodemSend.sent() / m_xmodemSend.size()))
              .arg(std::min(m_xmodemSend.fileIndex() + 1, m_xmodemSend.fileCount()))
              .arg(m_xmodemSend.fileCount()) +
            count;
  }
  else if (m_xmodemSend.isActive()) {
    count = tr("Sending %1% (XMODEM%2)  ")
              .arg((0 == m_xmodemSend.size()) ? 100 : (100 * m_xmodemSend.sent() / m_xmodemSend.size()))
              .arg(m_xmodemSend.crcMode() ? (m_xmodemSend.use1k() ? "-1K" : "-CRC") : "") +
            count;
  }
  if ((CXmodemReceiver::State::Starting == m_xmodem.state()) && m_receivedNames.isEmpty()) {
    count = tr("Waiting for the %1 sender  ").arg(m_xmodem.ymodem() ? "YMODEM" : "XMODEM") + count;
  }
  else if ((CXmodemReceiver::State::Starting == m_xmodem.state()) && m_xmodem.ymodem()) {
    count = tr("Waiting for the next file (YMODEM)  ") + count;
  }
  else if (m_xmodem.isActive() && m_xmodem.ymodem()) {
    const CXmodemFile& file = m_xmodem.current();
    count = ((file.size >= 0) ? tr("Receiving %1 %2 of %3 bytes (YMODEM)  ")
                                  .arg(file.name)
                                  .arg(std::min<qint64>(file.data.size(), file.size))
                                  .arg(file.size)
                              : tr("Receiving %1 %2 bytes (YMODEM)  ").arg(file.name).arg(file.data.size())) +
            count;
  }
  else if (CXmodemReceiver::State::Receiving == m_xmodem.state()) {
    count = tr("Receiving %1 bytes (XMODEM%2)  ")
              .arg(m_xmodem.data().size())
              .arg(m_xmodem.crcMode() ? "-CRC" : "") +
            count;
  }
  if (CZmodemSender::State::Waiting == m_zmodemSend.state()) {
    count = tr("Waiting for the ZMODEM receiver  ") + count;
  }
  else if (m_zmodemSend.isActive() && (m_zmodemSend.fileIndex() < m_zmodemSend.fileCount())) {
    count = tr("Sending %1 %2% (file %3 of %4, ZMODEM)  ")
              .arg(m_zmodemSend.fileName())
              .arg((0 == m_zmodemSend.size()) ? 100 : (100 * m_zmodemSend.sent() / m_zmodemSend.size()))
              .arg(m_zmodemSend.fileIndex() + 1)
              .arg(m_zmodemSend.fileCount()) +
            count;
  }
  if (CKermitSender::State::Init == m_kermitSend.state()) {
    count = tr("Waiting for the Kermit receiver  ") + count;
  }
  else if (m_kermitSend.isActive() && (m_kermitSend.fileIndex() < m_kermitSend.fileCount())) {
    count = tr("Sending %1 %2% (file %3 of %4, Kermit)  ")
              .arg(m_kermitSend.fileName())
              .arg((0 == m_kermitSend.size()) ? 100 : (100 * m_kermitSend.sent() / m_kermitSend.size()))
              .arg(m_kermitSend.fileIndex() + 1)
              .arg(m_kermitSend.fileCount()) +
            count;
  }
  if (m_kermit.isActive() && m_kermit.inFile()) {
    const CXmodemFile& file = m_kermit.current();
    count = ((file.size >= 0) ? tr("Receiving %1 %2 of %3 bytes (Kermit)  ")
                                  .arg(file.name)
                                  .arg(file.data.size())
                                  .arg(file.size)
                              : tr("Receiving %1 %2 bytes (Kermit)  ").arg(file.name).arg(file.data.size())) +
            count;
  }
  else if (m_kermit.isActive()) {
    count = (m_receivedNames.isEmpty() ? tr("Waiting for the Kermit sender  ")
                                       : tr("Waiting for the next file (Kermit)  ")) +
            count;
  }
  if (CZmodemReceiver::State::Receiving == m_zmodem.state()) {
    const CXmodemFile& file = m_zmodem.current();
    count = ((file.size >= 0) ? tr("Receiving %1 %2 of %3 bytes (ZMODEM)  ")
                                  .arg(file.name)
                                  .arg(file.data.size())
                                  .arg(file.size)
                              : tr("Receiving %1 %2 bytes (ZMODEM)  ").arg(file.name).arg(file.data.size())) +
            count;
  }
  else if (m_zmodem.isActive()) {
    count = (m_receivedNames.isEmpty() ? tr("Waiting for the ZMODEM sender  ")
                                       : tr("Waiting for the next file (ZMODEM)  ")) +
            count;
  }
  // The result of the last transfer stays until the next one starts
  if (isSending() || isReceiving()) {
    m_transferMessage.clear();
  }
  else if (!m_transferMessage.isEmpty()) {
    count = m_transferMessage + "  " + count;
  }
  if (m_capture.isOpen()) {
    count = tr("Capturing to %1  ").arg(QFileInfo(m_capture.fileName()).fileName()) + count;
  }
  m_labelCount->setText(count);
}

///////////////////////////////////////////////////////////////////////////////
// toggleCapture
//

void
CFrmRs232Session::toggleCapture(void)
{
  if (m_capture.isOpen()) {
    m_capture.close();
    QSignalBlocker block(m_actCapture);
    m_actCapture->setChecked(false);
    updateStatus();
    return;
  }

  const QString path = QFileDialog::getSaveFileName(this,
                                                    tr("Capture to file"),
                                                    QString(),
                                                    tr("Capture files (*.cap *.log *.txt);;All files (*)"),
                                                    nullptr,
                                                    QFileDialog::DontConfirmOverwrite);
  QSignalBlocker block(m_actCapture);
  if (path.isEmpty()) {
    m_actCapture->setChecked(false);
    return;
  }
  m_capture.setFileName(path);
  if (!m_capture.open(QIODevice::WriteOnly | QIODevice::Append)) {
    m_actCapture->setChecked(false);
    explorerstyle::setBadge(m_labelState,
                            explorerstyle::State::Error,
                            tr("Cannot open %1: %2").arg(path, m_capture.errorString()));
    return;
  }
  m_actCapture->setChecked(true);
  updateStatus();
  m_view->setFocus();
}

///////////////////////////////////////////////////////////////////////////////
// Send file
//

void
CFrmRs232Session::toggleSendFile(void)
{
  if (m_sendTimer.isActive()) {
    stopSendFile(tr("File transfer stopped"));
    return;
  }
  if (m_xmodemSend.isActive()) {
    writePort(m_xmodemSend.cancel());
    finishSendXmodem();
    return;
  }
  if (m_zmodemSend.isActive()) {
    writePort(m_zmodemSend.cancel());
    finishZmodemSend();
    return;
  }
  if (m_kermitSend.isActive()) {
    writePort(m_kermitSend.cancel());
    finishKermitSend();
    return;
  }

  QSignalBlocker block(m_actSendFile);
  m_actSendFile->setChecked(false);
  if (!m_port.isOpen() || isReceiving()) {
    return;
  }
  if (!readSendFile(tr("Send file"), m_sendData)) {
    return;
  }
  m_sendPos = 0;
  m_actSendFile->setChecked(true);
  m_sendTimer.start();
  updateStatus();
}

void
CFrmRs232Session::sendFileChunk(void)
{
  if (!m_port.isOpen()) {
    stopSendFile(tr("File transfer stopped: the port was closed"));
    return;
  }
  // Keep only a little in the port's write buffer
  if (m_port.bytesToWrite() > SEND_CHUNK * 4) {
    return;
  }
  const QByteArray chunk = m_sendData.mid(m_sendPos, SEND_CHUNK);
  m_port.write(chunk);
  m_sendPos += chunk.size();
  m_txCount += static_cast<quint64>(chunk.size());
  if (m_sendPos >= m_sendData.size()) {
    stopSendFile(tr("File sent (%1 bytes)").arg(m_sendData.size()));
    return;
  }
  updateStatus();
}

void
CFrmRs232Session::stopSendFile(const QString& message)
{
  m_sendTimer.stop();
  m_sendData.clear();
  m_sendPos = 0;
  {
    QSignalBlocker block(m_actSendFile);
    m_actSendFile->setChecked(false);
  }
  m_transferMessage = message; // Shown until the next transfer
  updateStatus();
}

///////////////////////////////////////////////////////////////////////////////
// readSendFile
//
// Ask for a file to send and read it (false if none or it cannot be read).
// name gets the file name without the path.

bool
CFrmRs232Session::readSendFile(const QString& title, QByteArray& data, QString* name)
{
  const QString path = QFileDialog::getOpenFileName(this, title);
  if (path.isEmpty()) {
    return false;
  }
  QFile file(path);
  if (file.size() > MAX_SEND_FILE) {
    explorerstyle::setBadge(m_labelState, explorerstyle::State::Error, tr("The file is larger than 64 MB"));
    return false;
  }
  if (!file.open(QIODevice::ReadOnly)) {
    explorerstyle::setBadge(m_labelState,
                            explorerstyle::State::Error,
                            tr("Cannot open %1: %2").arg(path, file.errorString()));
    return false;
  }
  data = file.readAll();
  if (nullptr != name) {
    *name = QFileInfo(path).fileName();
  }
  return true;
}

///////////////////////////////////////////////////////////////////////////////
// Send file (XMODEM)
//

void
CFrmRs232Session::sendFileXmodem(bool use1k)
{
  if (!m_port.isOpen() || isSending() || isReceiving()) {
    return;
  }
  QByteArray data;
  QString name;
  if (!readSendFile(use1k ? tr("Send file with XMODEM-1K") : tr("Send file with XMODEM"), data, &name)) {
    return;
  }
  // The file dialog may have taken a while
  if (!m_port.isOpen() || isSending() || isReceiving()) {
    return;
  }
  m_xmodemSendName = name;
  m_xmodemSend.start(data, use1k);
  {
    QSignalBlocker block(m_actSendFile);
    m_actSendFile->setChecked(true);
  }
  m_xmodemTimer.start();
  updateStatus();
  m_view->setFocus();
}

///////////////////////////////////////////////////////////////////////////////
// readSendFiles
//
// Ask for files to send and read them (false if none or one cannot be read).
// The receiver gets the names without the path.

bool
CFrmRs232Session::readSendFiles(const QString& title, QList<CXmodemFile>& files)
{
  const QStringList paths = QFileDialog::getOpenFileNames(this, title);
  if (paths.isEmpty()) {
    return false;
  }
  files.clear();
  for (const QString& path : paths) {
    QFile file(path);
    if (file.size() > MAX_SEND_FILE) {
      explorerstyle::setBadge(m_labelState,
                              explorerstyle::State::Error,
                              tr("%1 is larger than 64 MB").arg(QFileInfo(path).fileName()));
      return false;
    }
    if (!file.open(QIODevice::ReadOnly)) {
      explorerstyle::setBadge(m_labelState,
                              explorerstyle::State::Error,
                              tr("Cannot open %1: %2").arg(path, file.errorString()));
      return false;
    }
    CXmodemFile item;
    item.name = QFileInfo(path).fileName();
    item.data = file.readAll();
    files.append(item);
  }
  return true;
}

void
CFrmRs232Session::sendFilesYmodem(void)
{
  if (!m_port.isOpen() || isSending() || isReceiving()) {
    return;
  }
  QList<CXmodemFile> files;
  if (!readSendFiles(tr("Send files with YMODEM"), files)) {
    return;
  }
  // The file dialog may have taken a while
  if (!m_port.isOpen() || isSending() || isReceiving()) {
    return;
  }
  m_xmodemSend.startYmodem(files);
  {
    QSignalBlocker block(m_actSendFile);
    m_actSendFile->setChecked(true);
  }
  m_xmodemTimer.start();
  updateStatus();
  m_view->setFocus();
}

///////////////////////////////////////////////////////////////////////////////
// ZMODEM
//

void
CFrmRs232Session::sendFilesZmodem(void)
{
  if (!m_port.isOpen() || isSending() || isReceiving()) {
    return;
  }
  QList<CXmodemFile> files;
  if (!readSendFiles(tr("Send files with ZMODEM"), files)) {
    return;
  }
  if (!m_port.isOpen() || isSending() || isReceiving()) {
    return;
  }
  writePort(m_zmodemSend.start(files)); // "rz" and ZRQINIT: starts rz on a shell
  {
    QSignalBlocker block(m_actSendFile);
    m_actSendFile->setChecked(true);
  }
  m_xmodemTimer.start();
  m_zmodemPump.start();
  updateStatus();
  m_view->setFocus();
}

/// Keep the port fed while ZMODEM streams data
void
CFrmRs232Session::zmodemPump(void)
{
  if (!m_zmodemSend.isActive()) {
    m_zmodemPump.stop();
    return;
  }
  if (m_zmodemSend.wantsToSend() && m_port.isOpen() && (m_port.bytesToWrite() < 16384)) {
    writePort(m_zmodemSend.pull(8192));
  }
}

void
CFrmRs232Session::receiveFilesZmodem(bool automatic)
{
  m_zmodemAutoPending = false;
  {
    QSignalBlocker block(m_actReceiveFile);
    m_actReceiveFile->setChecked(false);
  }
  if (!m_port.isOpen() || isSending() || isReceiving()) {
    return;
  }
  const QString dir = QFileDialog::getExistingDirectory(
    this, automatic ? tr("The device sends files with ZMODEM: save them in") : tr("Receive files with ZMODEM into"));
  const QFileInfo info(dir);
  if (dir.isEmpty() || !info.isDir() || !info.isWritable()) {
    if (!dir.isEmpty()) {
      explorerstyle::setBadge(m_labelState, explorerstyle::State::Error, tr("Cannot write to %1").arg(dir));
    }
    if (automatic) {
      writePort(CZmodemCodec::cancelSequence()); // Tell the sender we do not want them
    }
    return;
  }
  if (!m_port.isOpen() || isSending() || isReceiving()) {
    return;
  }
  m_receiveDir = dir;
  m_receivedNames.clear();
  m_receiveErrors.clear();
  {
    QSignalBlocker block(m_actReceiveFile);
    m_actReceiveFile->setChecked(true);
  }
  writePort(m_zmodem.start()); // ZRINIT: the sender goes on
  m_xmodemTimer.start();
  updateStatus();
  m_view->setFocus();
}

void
CFrmRs232Session::finishZmodemReceive(void)
{
  m_xmodemTimer.stop();
  saveReceivedFiles(m_zmodem.takeFiles());
  const QString message = receivedSummary("ZMODEM",
                                          CZmodemReceiver::State::Done == m_zmodem.state(),
                                          m_zmodem.error(),
                                          CZmodemReceiver::State::Cancelled == m_zmodem.state());
  m_zmodem.reset();
  {
    QSignalBlocker block(m_actReceiveFile);
    m_actReceiveFile->setChecked(false);
  }
  m_transferMessage = message; // Shown until the next transfer
  updateStatus();
}

/// The status line message at the end of a receive into m_receiveDir
QString
CFrmRs232Session::receivedSummary(const QString& protocol, bool done, const QString& error, bool cancelled)
{
  const QString dir   = QDir::toNativeSeparators(m_receiveDir);
  const QString saved = m_receivedNames.isEmpty()
                          ? QString()
                          : tr(" (%1 file(s) saved in %2: %3)").arg(m_receivedNames.size()).arg(dir, m_receivedNames.join(", "));
  QString message;
  if (done) {
    message =
      tr("Received %1 file(s) with %2 in %3: %4").arg(m_receivedNames.size()).arg(protocol, dir, m_receivedNames.join(", "));
  }
  else if (!cancelled) {
    message = tr("File transfer failed: %1").arg(error) + saved;
  }
  else {
    message = tr("File transfer stopped") + saved;
  }
  if (!m_receiveErrors.isEmpty()) {
    message += "  " + m_receiveErrors.join("  ");
  }
  return message;
}

///////////////////////////////////////////////////////////////////////////////
// Kermit
//

void
CFrmRs232Session::sendFilesKermit(void)
{
  if (!m_port.isOpen() || isSending() || isReceiving()) {
    return;
  }
  QList<CXmodemFile> files;
  if (!readSendFiles(tr("Send files with Kermit"), files)) {
    return;
  }
  if (!m_port.isOpen() || isSending() || isReceiving()) {
    return;
  }
  writePort(m_kermitSend.start(files));
  {
    QSignalBlocker block(m_actSendFile);
    m_actSendFile->setChecked(true);
  }
  m_xmodemTimer.start();
  updateStatus();
  m_view->setFocus();
}

void
CFrmRs232Session::receiveFilesKermit(bool automatic)
{
  m_kermitAutoPending    = false;
  const QByteArray first = automatic ? m_kermitStart : QByteArray(); // The S packet that was seen
  m_kermitStart.clear();
  {
    QSignalBlocker block(m_actReceiveFile);
    m_actReceiveFile->setChecked(false);
  }
  if (!m_port.isOpen() || isSending() || isReceiving()) {
    return;
  }
  const QString dir = QFileDialog::getExistingDirectory(
    this, automatic ? tr("The device sends files with Kermit: save them in") : tr("Receive files with Kermit into"));
  const QFileInfo info(dir);
  if (dir.isEmpty() || !info.isDir() || !info.isWritable()) {
    if (!dir.isEmpty()) {
      explorerstyle::setBadge(m_labelState, explorerstyle::State::Error, tr("Cannot write to %1").arg(dir));
    }
    if (automatic) {
      // Tell the sender we do not want the files (E packet, before anything is agreed)
      writePort(CKermit().packet(0, 'E', "Cancelled", true));
    }
    return;
  }
  if (!m_port.isOpen() || isSending() || isReceiving()) {
    return;
  }
  m_receiveDir = dir;
  m_receivedNames.clear();
  m_receiveErrors.clear();
  {
    QSignalBlocker block(m_actReceiveFile);
    m_actReceiveFile->setChecked(true);
  }
  writePort(m_kermit.start()); // Nothing: the sender starts
  if (!first.isEmpty()) {
    // Answer the S packet that started it, instead of waiting for the sender to send it again
    writePort(m_kermit.feed(first));
    saveReceivedFiles(m_kermit.takeFiles());
    if (!m_kermit.isActive()) {
      finishKermitReceive();
      return;
    }
  }
  m_xmodemTimer.start();
  updateStatus();
  m_view->setFocus();
}

void
CFrmRs232Session::finishKermitReceive(void)
{
  m_xmodemTimer.stop();
  saveReceivedFiles(m_kermit.takeFiles());
  const QString message = receivedSummary("Kermit",
                                          CKermitReceiver::State::Done == m_kermit.state(),
                                          m_kermit.error(),
                                          CKermitReceiver::State::Cancelled == m_kermit.state());
  m_kermit.reset();
  {
    QSignalBlocker block(m_actReceiveFile);
    m_actReceiveFile->setChecked(false);
  }
  m_transferMessage = message; // Shown until the next transfer
  updateStatus();
}

void
CFrmRs232Session::finishKermitSend(void)
{
  m_xmodemTimer.stop();
  QString message;
  switch (m_kermitSend.state()) {
    case CKermitSender::State::Done:
      message = tr("Sent %1 file(s) with Kermit (%2 bytes)").arg(m_kermitSend.fileCount()).arg(m_kermitSend.totalSize());
      break;
    case CKermitSender::State::Failed:
      message = tr("File transfer failed: %1").arg(m_kermitSend.error());
      break;
    default:
      message = tr("File transfer stopped");
      break;
  }
  m_kermitSend.reset();
  {
    QSignalBlocker block(m_actSendFile);
    m_actSendFile->setChecked(false);
  }
  m_transferMessage = message; // Shown until the next transfer
  updateStatus();
}

void
CFrmRs232Session::finishZmodemSend(void)
{
  m_xmodemTimer.stop();
  m_zmodemPump.stop();
  QString message;
  switch (m_zmodemSend.state()) {
    case CZmodemSender::State::Done:
      message = tr("Sent %1 file(s) with ZMODEM (%2 bytes)").arg(m_zmodemSend.fileCount()).arg(m_zmodemSend.totalSize());
      break;
    case CZmodemSender::State::Failed:
      message = tr("File transfer failed: %1").arg(m_zmodemSend.error());
      break;
    default:
      message = tr("File transfer stopped");
      break;
  }
  m_zmodemSend.reset();
  {
    QSignalBlocker block(m_actSendFile);
    m_actSendFile->setChecked(false);
  }
  m_transferMessage = message; // Shown until the next transfer
  updateStatus();
}

void
CFrmRs232Session::finishSendXmodem(void)
{
  m_xmodemTimer.stop();
  QString message;
  switch (m_xmodemSend.state()) {
    case CXmodemSender::State::Done:
      message = m_xmodemSend.ymodem()
                  ? tr("Sent %1 file(s) with YMODEM (%2 bytes)").arg(m_xmodemSend.fileCount()).arg(m_xmodemSend.totalSize())
                  : tr("File sent: %1 (%2 bytes, XMODEM)").arg(m_xmodemSendName).arg(m_xmodemSend.size());
      break;
    case CXmodemSender::State::Failed:
      message = tr("File transfer failed: %1").arg(m_xmodemSend.error());
      break;
    default:
      message = tr("File transfer stopped");
      break;
  }
  m_xmodemSend.reset();
  {
    QSignalBlocker block(m_actSendFile);
    m_actSendFile->setChecked(false);
  }
  m_transferMessage = message; // Shown until the next transfer
  updateStatus();
}

///////////////////////////////////////////////////////////////////////////////
// writePort
//
// Protocol bytes (not shown, not echoed)

void
CFrmRs232Session::writePort(const QByteArray& data)
{
  if (data.isEmpty() || !m_port.isOpen()) {
    return;
  }
  m_port.write(data);
  m_txCount += static_cast<quint64>(data.size());
}

///////////////////////////////////////////////////////////////////////////////
// Receive file (XMODEM)
//

void
CFrmRs232Session::toggleReceiveFile(void)
{
  if (m_xmodem.isActive()) {
    writePort(m_xmodem.cancel());
    finishReceiveFile();
    return;
  }
  if (m_zmodem.isActive()) {
    writePort(m_zmodem.cancel());
    finishZmodemReceive();
    return;
  }
  if (m_kermit.isActive()) {
    writePort(m_kermit.cancel());
    finishKermitReceive();
    return;
  }
  receiveFile(false);
}

void
CFrmRs232Session::receiveFile(bool ymodem)
{
  QSignalBlocker block(m_actReceiveFile);
  m_actReceiveFile->setChecked(false);
  if (!m_port.isOpen() || isSending() || isReceiving()) {
    return;
  }
  if (ymodem) {
    // YMODEM sends the file names: ask for a folder
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Receive files with YMODEM into"));
    if (dir.isEmpty()) {
      return;
    }
    const QFileInfo info(dir);
    if (!info.isDir() || !info.isWritable()) {
      explorerstyle::setBadge(m_labelState, explorerstyle::State::Error, tr("Cannot write to %1").arg(dir));
      return;
    }
    m_receiveDir = dir;
    m_receivedNames.clear();
    m_receiveErrors.clear();
  }
  else {
    const QString path = QFileDialog::getSaveFileName(this, tr("Receive file (XMODEM)"));
    if (path.isEmpty()) {
      return;
    }
    // Opened now so a file that cannot be written is found before the transfer
    m_receiveFile.setFileName(path);
    if (!m_receiveFile.open(QIODevice::WriteOnly)) {
      explorerstyle::setBadge(m_labelState,
                              explorerstyle::State::Error,
                              tr("Cannot open %1: %2").arg(path, m_receiveFile.errorString()));
      return;
    }
  }
  // The file dialog may have taken a while
  if (!m_port.isOpen() || isSending()) {
    if (m_receiveFile.isOpen()) {
      m_receiveFile.cancelWriting();
      m_receiveFile.commit(); // Closes it without writing
    }
    return;
  }
  m_actReceiveFile->setChecked(true);
  writePort(m_xmodem.start(ymodem));
  m_xmodemTimer.start();
  updateStatus();
  m_view->setFocus();
}

void
CFrmRs232Session::xmodemTick(void)
{
  if (m_kermit.isActive()) {
    writePort(m_kermit.tick(XMODEM_TICK_MS));
    if (m_kermit.isActive()) {
      updateStatus();
    }
    else {
      finishKermitReceive();
    }
    return;
  }
  if (m_kermitSend.isActive()) {
    writePort(m_kermitSend.tick(XMODEM_TICK_MS));
    if (m_kermitSend.isActive()) {
      updateStatus();
    }
    else {
      finishKermitSend();
    }
    return;
  }
  if (m_zmodem.isActive()) {
    writePort(m_zmodem.tick(XMODEM_TICK_MS));
    saveReceivedFiles(m_zmodem.takeFiles());
    if (m_zmodem.isActive()) {
      updateStatus();
    }
    else {
      finishZmodemReceive();
    }
    return;
  }
  if (m_zmodemSend.isActive()) {
    writePort(m_zmodemSend.tick(XMODEM_TICK_MS));
    if (m_zmodemSend.isActive()) {
      updateStatus();
    }
    else {
      finishZmodemSend();
    }
    return;
  }
  if (m_xmodemSend.isActive()) {
    writePort(m_xmodemSend.tick(XMODEM_TICK_MS));
    if (m_xmodemSend.isActive()) {
      updateStatus();
    }
    else {
      finishSendXmodem();
    }
    return;
  }
  writePort(m_xmodem.tick(XMODEM_TICK_MS));
  saveYmodemFiles();
  if (m_xmodem.isActive()) {
    updateStatus();
  }
  else {
    finishReceiveFile(); // Shows the result in the status line
  }
}

void
CFrmRs232Session::finishReceiveFile(void)
{
  m_xmodemTimer.stop();
  QString message;
  if (m_xmodem.ymodem()) {
    saveYmodemFiles();
    const QString saved = m_receivedNames.isEmpty()
                            ? QString()
                            : tr(" (%1 file(s) saved in %2: %3)")
                                .arg(m_receivedNames.size())
                                .arg(QDir::toNativeSeparators(m_receiveDir), m_receivedNames.join(", "));
    switch (m_xmodem.state()) {
      case CXmodemReceiver::State::Done:
        message = tr("Received %1 file(s) with YMODEM in %2: %3")
                    .arg(m_receivedNames.size())
                    .arg(QDir::toNativeSeparators(m_receiveDir), m_receivedNames.join(", "));
        break;
      case CXmodemReceiver::State::Failed:
        message = tr("File transfer failed: %1").arg(m_xmodem.error()) + saved;
        break;
      default:
        message = tr("File transfer stopped") + saved;
        break;
    }
    if (!m_receiveErrors.isEmpty()) {
      message += "  " + m_receiveErrors.join("  ");
    }
    m_xmodem.reset();
    {
      QSignalBlocker block(m_actReceiveFile);
      m_actReceiveFile->setChecked(false);
    }
    m_transferMessage = message; // Shown until the next transfer
    updateStatus();
    return;
  }

  const QString name = QFileInfo(m_receiveFile.fileName()).fileName();
  switch (m_xmodem.state()) {
    case CXmodemReceiver::State::Done:
      m_receiveFile.write(m_xmodem.data());
      if (m_receiveFile.commit()) {
        message = tr("File received: %1 (%2 bytes)").arg(name).arg(m_xmodem.data().size());
      }
      else {
        message = tr("Cannot save %1: %2").arg(name, m_receiveFile.errorString());
      }
      break;
    case CXmodemReceiver::State::Failed:
      m_receiveFile.cancelWriting();
      message = tr("File transfer failed: %1").arg(m_xmodem.error());
      break;
    default:
      m_receiveFile.cancelWriting();
      message = tr("File transfer stopped");
      break;
  }
  if (m_receiveFile.isOpen()) {
    m_receiveFile.commit(); // Closes it; nothing is written after cancelWriting()
  }
  m_xmodem.reset();
  {
    QSignalBlocker block(m_actReceiveFile);
    m_actReceiveFile->setChecked(false);
  }
  m_transferMessage = message; // Shown until the next transfer
  updateStatus();
}

///////////////////////////////////////////////////////////////////////////////
// saveYmodemFiles
//
// Save the files a YMODEM receive has finished, in m_receiveDir. The sender
// names them: only the name is used (no folders), and an existing file is
// not overwritten ("name (1).ext" is used instead).

void
CFrmRs232Session::saveYmodemFiles(void)
{
  if (m_xmodem.ymodem()) {
    saveReceivedFiles(m_xmodem.takeFiles());
  }
}

void
CFrmRs232Session::saveReceivedFiles(const QList<CXmodemFile>& files)
{
  const QDir dir(m_receiveDir);
  for (const CXmodemFile& file : files) {
    QString name = QFileInfo(QString(file.name).replace('\\', '/')).fileName();
    if (name.isEmpty() || ("." == name) || (".." == name)) {
      name = "received.bin";
    }
    QString path = dir.filePath(name);
    for (int i = 1; QFileInfo::exists(path); i++) {
      const QFileInfo info(name);
      const QString suffix = info.completeSuffix().isEmpty() ? QString() : "." + info.completeSuffix();
      path                 = dir.filePath(QString("%1 (%2)%3").arg(info.baseName()).arg(i).arg(suffix));
    }
    QSaveFile out(path);
    if (out.open(QIODevice::WriteOnly) && (out.write(file.data) == file.data.size()) && out.commit()) {
      m_receivedNames.append(QFileInfo(path).fileName());
    }
    else {
      m_receiveErrors.append(tr("Cannot save %1: %2").arg(name, out.errorString()));
    }
  }
}

///////////////////////////////////////////////////////////////////////////////
// portSettings
//
// For this window only; edit the connection in the main window to keep them

void
CFrmRs232Session::portSettings(void)
{
  CDlgConnSettingsRs232 dlg(this);
  dlg.setJson(&m_conn);
  if (QDialog::Accepted != dlg.exec()) {
    return;
  }
  const bool wasOpen = m_port.isOpen();
  if (wasOpen) {
    closePort();
  }
  m_conn = dlg.getJson();
  applyConnection();
  if (wasOpen && openPort()) {
    updateStatus();
  }
  m_view->setFocus();
}

///////////////////////////////////////////////////////////////////////////////
// Theme
//

void
CFrmRs232Session::applyTheme(void)
{
  static const QString tmpl = QStringLiteral(R"(
    CFrmRs232Session, QDialog, QWidget { background-color: @bg@; color: @fg@; }
    QToolBar { background-color: @panel@; border: 1px solid @line@; border-radius: 6px; padding: 2px; spacing: 1px; }
    QToolBar::separator { background-color: @line@; width: 1px; margin: 4px 5px; }
    QToolBar QToolButton { background: transparent; color: @fg@; border: 1px solid transparent; border-radius: 4px;
      padding: 3px 6px; }
    QToolBar QToolButton:hover { background-color: @line@; border-color: @border@; }
    QToolBar QToolButton:pressed { background-color: @border@; }
    QToolBar QToolButton:checked { background-color: @selbg@; border-color: @accent@; color: @accent@; }
    QToolBar QToolButton:disabled { color: @border@; }
    QToolBar QToolButton#qt_toolbar_ext_button { padding: 0px; border-radius: 3px; }
    QToolBar QToolButton[popupMode="1"] { padding-right: 16px; }
    QToolBar QToolButton::menu-button { background: transparent; border: none; border-left: 1px solid @line@; width: 14px; }
    QToolBar QToolButton::menu-button:hover { background-color: @line@; }
    QToolBar QWidget#toolbarSpacer { background: transparent; }
    QPlainTextEdit { background-color: @term@; color: @termfg@; border: 1px solid @line@; border-radius: 12px;
      padding: 6px; selection-background-color: @selbg@; selection-color: @accent@; }
    QMenu { background-color: @panel@; color: @fg@; border: 1px solid @line@; }
    QMenu::item:selected { background-color: @line@; }
    QLabel { background: transparent; }
    QScrollBar:vertical { background: @panel@; width: 10px; margin: 2px; border: none; }
    QScrollBar:horizontal { background: @panel@; height: 10px; margin: 2px; border: none; }
    QScrollBar::handle { background: @border@; border-radius: 3px; min-height: 24px; min-width: 24px; }
    QScrollBar::handle:hover { background: @muted@; }
    QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
    QScrollBar::add-page, QScrollBar::sub-page { background: none; }
    QToolTip { background-color: @panel@; color: @fg@; border: 1px solid @border@; }
  )");
  const QStringList light = { "#f5f5f5", "#ffffff", "#e5e5e5", "#d4d4d4", "#171717", "#737373",
                              "#b45309", "#fef3c7", "#ffffff", "#ffffff", "#171717" };
  const QStringList dark  = { "#0b0b0b", "#141414", "#262626", "#3f3f3f", "#e5e5e5", "#a3a3a3",
                              "#fbbf24", "#3b2f0a", "#111111", "#000000", "#e5e5e5" };
  const QStringList names = { "@bg@",     "@panel@",  "@line@",  "@border@", "@fg@",    "@muted@",
                              "@accent@", "@selbg@", "@onacc@", "@term@",   "@termfg@" };
  const QStringList& colors = m_darkTheme ? dark : light;
  QString sheet             = tmpl;
  for (int i = 0; i < names.size(); ++i) {
    sheet.replace(names.at(i), colors.at(i));
  }
  setStyleSheet(explorerstyle::styleSheet() + sheet);
  if (nullptr != m_actTheme) {
    m_actTheme->setText(m_darkTheme ? tr("Light theme") : tr("Dark theme"));
  }
  updateLines();
}

void
CFrmRs232Session::toggleTheme(void)
{
  m_darkTheme = !m_darkTheme;
  vscpworks_setConnectionTheme(m_conn, m_darkTheme);
  emit connectionThemeChanged(vscpworks_connectionUuid(m_conn), m_darkTheme);
  applyTheme();
  m_view->setFocus();
}

void
CFrmRs232Session::showHelp(void)
{
  QDesktopServices::openUrl(QUrl("https://grodansparadis.github.io/vscp-works-qt/#/rs232_window"));
}
