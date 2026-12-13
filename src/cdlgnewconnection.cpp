// cdlgnewconnection.cpp
//
// This file is part of the VSCP (https://www.vscp.org)
//
// The MIT License (MIT)
//
// Copyright (C) 2000-2026 Ake Hedman, Grodans Paradis AB
// <info@grodansparadis.com>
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

#ifdef WIN32
#include <pch.h>
#endif

#include "cdlgnewconnection.h"
#include "cdlgconnsettingsble.h"
#include "cdlgconnsettingsrs232.h"
#include "mainwindow.h"
#include "ui_cdlgnewconnection.h"
#include <QDesktopServices>
#include <QShortcut>
#include <QUrl>

#include <QApplication>
#include <QClipboard>
#include <QFile>
#include <QFileDialog>
#include <QMessageBox>

#include <spdlog/async.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>

///////////////////////////////////////////////////////////////////////////////
// CTor
//

CDlgNewConnection::CDlgNewConnection(QWidget* parent)
  : QDialog(parent)
  , ui(new Ui::CDlgNewConnection)
  , m_selected_type(CVscpClient::connType::NONE)
  , m_import_requested(false)
{
  ui->setupUi(this);

  // Help button and F1 open the manual
  QShortcut* helpShortcut = new QShortcut(QKeySequence(Qt::Key_F1), this, SLOT(showHelp()));
  helpShortcut->setAutoRepeat(false);
  connect(ui->buttonBox, &QDialogButtonBox::helpRequested, this, &CDlgNewConnection::showHelp);

  // Hook to row clicked
  connect(ui->listWidgetConnectionTypes, &QListWidget::itemClicked, this, &CDlgNewConnection::onClicked);

  connect(ui->pushButtonImportClipboard, &QPushButton::clicked, this, &CDlgNewConnection::importFromClipboard);
  connect(ui->pushButtonImportFile, &QPushButton::clicked, this, &CDlgNewConnection::importFromFile);

  // Hook to row double clicked
  connect(ui->listWidgetConnectionTypes, &QListWidget::itemDoubleClicked, this, &CDlgNewConnection::onDoubleClicked);

  addConnectionItems();
}

///////////////////////////////////////////////////////////////////////////////
// DTor
//

CDlgNewConnection::~CDlgNewConnection()
{
  delete ui;
}

///////////////////////////////////////////////////////////////////////////////
// addConnectionItems
//

void
CDlgNewConnection::addConnectionItems(void)
{

  const QIcon iconCanal      = QIcon::fromTheme("network-transmit-receive", QIcon(":add.png"));
  QListWidgetItem* itemCanal = new QListWidgetItem(iconCanal, QString::fromUtf8("CANAL"), nullptr, static_cast<int>(CVscpClient::connType::CANAL));
  ui->listWidgetConnectionTypes->addItem(itemCanal);
  itemCanal->setToolTip("VSCP over CANAL (CAN Abstraction Layer)");

#if defined(__linux__)
  const QIcon iconSocketcan      = QIcon::fromTheme("network-transmit-receive", QIcon(":add.png"));
  QListWidgetItem* itemSocketcan = new QListWidgetItem(iconSocketcan, QString::fromUtf8("Socketcan"), nullptr, static_cast<int>(CVscpClient::connType::SOCKETCAN));
  ui->listWidgetConnectionTypes->addItem(itemSocketcan);
  itemSocketcan->setToolTip("VSCP over socketcan");

#endif

  const QIcon iconRawCan      = QIcon::fromTheme("network-transmit-receive", QIcon(":add.png"));
  QListWidgetItem* itemRawCan =
    new QListWidgetItem(iconRawCan, QString::fromUtf8("Raw CAN"), nullptr, VSCPWORKS_NEWCONN_RAWCAN);
  itemRawCan->setToolTip(tr("Raw CAN frame session (any CAN and CAN FD frames, not only VSCP) through a "
                            "Qt CAN bus plugin (SocketCAN, PEAK, SYS TEC, Tiny-CAN, Vector, virtual CAN...) "
                            "or a CANAL driver"));
  ui->listWidgetConnectionTypes->addItem(itemRawCan);

  const QIcon iconTcpIp      = QIcon::fromTheme("network-transmit-receive", QIcon(":add.png"));
  QListWidgetItem* itemTcpIp = new QListWidgetItem(iconTcpIp, QString::fromUtf8("TCP/IP"), nullptr, static_cast<int>(CVscpClient::connType::TCPIP));
  ui->listWidgetConnectionTypes->addItem(itemTcpIp);
  itemTcpIp->setToolTip("VSCP over tcp/ip");

  const QIcon iconMqtt      = QIcon::fromTheme("network-transmit-receive", QIcon(":add.png"));
  QListWidgetItem* itemMqtt = new QListWidgetItem(iconMqtt, QString::fromUtf8("MQTT"), nullptr, static_cast<int>(CVscpClient::connType::MQTT));
  ui->listWidgetConnectionTypes->addItem(itemMqtt);
  itemMqtt->setToolTip("VSCP over MQTT");

  QListWidgetItem* itemRawMqtt =
    new QListWidgetItem(iconMqtt, QString::fromUtf8("Raw MQTT"), nullptr, VSCPWORKS_NEWCONN_RAWMQTT);
  itemRawMqtt->setToolTip(tr("MQTT explorer: any topics and payloads, not only VSCP"));
  ui->listWidgetConnectionTypes->addItem(itemRawMqtt);

  const QIcon iconWs1      = QIcon::fromTheme("network-transmit-receive", QIcon(":add.png"));
  QListWidgetItem* itemWs1 = new QListWidgetItem(iconWs1, QString::fromUtf8("Websocket WS1"), nullptr, static_cast<int>(CVscpClient::connType::WS1));
  ui->listWidgetConnectionTypes->addItem(itemWs1);
  itemWs1->setToolTip("VSCP over websocket protocol ws1");

  const QIcon iconWs2      = QIcon::fromTheme("network-transmit-receive", QIcon(":add.png"));
  QListWidgetItem* itemWs2 = new QListWidgetItem(iconWs2, QString::fromUtf8("Websocket WS2"), nullptr, static_cast<int>(CVscpClient::connType::WS2));
  ui->listWidgetConnectionTypes->addItem(itemWs2);
  itemWs2->setToolTip("VSCP over websocket protocol ws2");

  const QIcon iconUdp      = QIcon::fromTheme("network-transmit-receive", QIcon(":add.png"));
  QListWidgetItem* itemUdp = new QListWidgetItem(iconUdp, QString::fromUtf8("UDP"), nullptr, static_cast<int>(CVscpClient::connType::UDP));
  ui->listWidgetConnectionTypes->addItem(itemUdp);
  itemUdp->setToolTip("VSCP over UDP");

  const QIcon iconMulticast      = QIcon::fromTheme("network-transmit-receive", QIcon(":add.png"));
  QListWidgetItem* itemMulticast = new QListWidgetItem(iconMulticast, QString::fromUtf8("Multicast"), nullptr, static_cast<int>(CVscpClient::connType::MULTICAST));
  ui->listWidgetConnectionTypes->addItem(itemMulticast);
  itemMulticast->setToolTip("VSCP over Multicast");

  const QIcon iconLevel2      = QIcon::fromTheme("network-transmit-receive", QIcon(":add.png"));
  QListWidgetItem* itemLevel2 = new QListWidgetItem(iconLevel2, QString::fromUtf8("Level II driver"), nullptr, static_cast<int>(CVscpClient::connType::LEVEL2));
  ui->listWidgetConnectionTypes->addItem(itemLevel2);
  itemLevel2->setToolTip("Load and use a VSCP Level II driver (vscpl2drv-*)");

  // Bluetooth LE (handled by VSCP Works, see cdlgconnsettingsble.h)
  QListWidgetItem* itemBle = new QListWidgetItem(iconLevel2, QString::fromUtf8("Bluetooth LE"), nullptr, VSCPWORKS_CONNTYPE_BLE);
  itemBle->setToolTip(tr("VSCP over Bluetooth LE: E1/A2/F1 advertising and the G1 GATT service"));
  ui->listWidgetConnectionTypes->addItem(itemBle);

  // Raw RS-232 terminal (handled by VSCP Works, see cdlgconnsettingsrs232.h)
  QListWidgetItem* itemRs232 =
    new QListWidgetItem(iconLevel2, QString::fromUtf8("Raw RS-232"), nullptr, VSCPWORKS_CONNTYPE_RS232);
  itemRs232->setToolTip(tr("Serial port terminal (like minicom), no VSCP protocol"));
  ui->listWidgetConnectionTypes->addItem(itemRs232);
}

///////////////////////////////////////////////////////////////////////////////
// onClicked
//

void
CDlgNewConnection::onClicked(QListWidgetItem* item)
{
  m_selected_type = static_cast<CVscpClient::connType>(item->type());
}

///////////////////////////////////////////////////////////////////////////////
// onDoubleClicked
//

void
CDlgNewConnection::onDoubleClicked(QListWidgetItem* item)
{
  m_selected_type = static_cast<CVscpClient::connType>(item->type());
  accept();
}

///////////////////////////////////////////////////////////////////////////////
// getSelectedType
//

CVscpClient::connType
CDlgNewConnection::getSelectedType(void)
{
  return m_selected_type;
}

///////////////////////////////////////////////////////////////////////////////
// importRequested
//

bool
CDlgNewConnection::importRequested(void) const
{
  return m_import_requested;
}

///////////////////////////////////////////////////////////////////////////////
// importFromClipboard
//

void
CDlgNewConnection::importFromClipboard(void)
{
#ifndef QT_NO_CLIPBOARD
  MainWindow* mainWindow = qobject_cast<MainWindow*>(parent());
  if (nullptr == mainWindow) {
    QMessageBox::warning(this,
                         tr("Connections"),
                         tr("Unable to import connection data from the parent window."),
                         QMessageBox::Ok);
    return;
  }

  const QString text = QApplication::clipboard()->text().trimmed();
  if (text.isEmpty()) {
    QMessageBox::information(this,
                             tr("Connections"),
                             tr("Clipboard does not contain any connection data."),
                             QMessageBox::Ok);
    return;
  }

  if (mainWindow->importConnectionDataFromText(text)) {
    m_import_requested = true;
    accept();
  }
#endif
}

///////////////////////////////////////////////////////////////////////////////
// importFromFile
//

void
CDlgNewConnection::importFromFile(void)
{
  MainWindow* mainWindow = qobject_cast<MainWindow*>(parent());
  if (nullptr == mainWindow) {
    QMessageBox::warning(this,
                         tr("Connections"),
                         tr("Unable to import connection data from the parent window."),
                         QMessageBox::Ok);
    return;
  }

  const QString fileName = QFileDialog::getOpenFileName(
    this,
    tr("Import connection data"),
    QString(),
    tr("Connection data (*.json *.xml);;JSON files (*.json);;XML files (*.xml);;All files (*.*)"));
  if (fileName.isEmpty()) {
    return;
  }

  QFile file(fileName);
  if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
    QMessageBox::warning(this,
                         tr("Connections"),
                         tr("Failed to read connection data from file."),
                         QMessageBox::Ok);
    return;
  }

  if (mainWindow->importConnectionDataFromText(QString::fromUtf8(file.readAll()))) {
    m_import_requested = true;
    accept();
  }
}

///////////////////////////////////////////////////////////////////////////////
// showHelp
//
// Open the manual page for this dialog
//

void
CDlgNewConnection::showHelp(void)
{
  QString link = "https://grodansparadis.github.io/vscp-works-qt/#/connections";
  QDesktopServices::openUrl(QUrl(link));
}
