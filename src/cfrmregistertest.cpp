// cfrmregistertest.cpp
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

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#ifdef WIN32
#include <pch.h>
#endif

#include "cfrmregistertest.h"

#include "cdlgknownguid.h"
#include "vscpworks.h"

#include <vscp-client-canal.h>
#include <vscp-client-level2.h>
#include <vscp-client-mqtt.h>
#include <vscp-client-multicast.h>
#if defined(__linux__)
#include <vscp-client-socketcan.h>
#endif
#include <vscp-client-tcp.h>
#include <vscp-client-udp.h>
#include <vscp-client-ws1.h>
#include <vscp-client-ws2.h>
#include <vscphelper.h>

#include <QAbstractItemView>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QElapsedTimer>
#include <QFile>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QUrl>
#include <QVBoxLayout>

#include <spdlog/spdlog.h>

#include <algorithm>
#include <set>

static QString
connTypeName(int type);

///////////////////////////////////////////////////////////////////////////////
// CTor
//

CFrmRegisterTest::CFrmRegisterTest(QWidget* parent, json* pconn)
  : QDialog(parent)
  , m_connType(CVscpClient::connType::NONE)
  , m_vscpClient(nullptr)
  , m_cntEvents(0)
  , m_bStdRegsRead(false)
  , m_bMdfDownloaded(false)
  , m_bMdfParsed(false)
  , m_bUserRegsRead(false)
{
  setWindowTitle(tr("Register read test tool"));
  resize(1050, 800);

  QString preferredUuid;
  if ((nullptr != pconn) && pconn->contains("uuid") && (*pconn)["uuid"].is_string()) {
    preferredUuid = (*pconn)["uuid"].get<std::string>().c_str();
  }

  setupUi();
  addStepRows();
  loadAvailableConnections(preferredUuid);
}

CFrmRegisterTest::~CFrmRegisterTest()
{
  resetClient();
}

///////////////////////////////////////////////////////////////////////////////
// setupUi
//

void
CFrmRegisterTest::setupUi()
{
  // Same look as the VSCP Link protocol test
  setStyleSheet(
    "QDialog { background-color: #f7fbff; }"
    "QGroupBox { border: 1px solid #9ec5ff; border-radius: 6px; margin-top: 10px; "
    "  background-color: #eef6ff; }"
    "QGroupBox::title { subcontrol-origin: margin; left: 8px; color: #0b5394; font-weight: bold; }"
    "QPushButton { background-color: #d9ecff; border: 1px solid #8fb7e8; border-radius: 4px; padding: 4px 8px; }"
    "QPushButton:hover { background-color: #c8e3ff; }"
    "QHeaderView::section { background-color: #d4e9ff; color: #0b3f76; font-weight: bold; "
    "  border: 1px solid #a9c9eb; padding: 4px; }"
    "QTableWidget { background-color: #ffffff; alternate-background-color: #f3f9ff; gridline-color: #c6dbef; }"
    "QTableWidget::item:selected { background-color: #ffe9a8; color: #1d3557; }");

  QVBoxLayout* mainLayout = new QVBoxLayout(this);
  mainLayout->addWidget(new QLabel(tr("Read the standard registers of a node step by step, then the MDF it "
                                      "points at and the device registers the MDF describes."),
                                   this));

  QHBoxLayout* connLayout = new QHBoxLayout();
  connLayout->addWidget(new QLabel(tr("Connection:"), this));
  m_connectionCombo = new QComboBox(this);
  connLayout->addWidget(m_connectionCombo, 1);
  mainLayout->addLayout(connLayout);

  m_connInfoLabel = new QLabel("-", this);
  m_connInfoLabel->setWordWrap(true);
  mainLayout->addWidget(m_connInfoLabel);

  // Addressing, as in the node configuration window
  QGroupBox* nodeGroup    = new QGroupBox(tr("Node"), this);
  QFormLayout* nodeLayout = new QFormLayout(nodeGroup);

  m_radioLevel2 = new QRadioButton(tr("Full Level II: the node by its GUID"), nodeGroup);
  m_radioLevel1 = new QRadioButton(tr("Level I: the node by its nickname on an interface"), nodeGroup);
  QHBoxLayout* modeLayout = new QHBoxLayout();
  modeLayout->addWidget(m_radioLevel2);
  modeLayout->addWidget(m_radioLevel1);
  modeLayout->addStretch(1);
  nodeLayout->addRow(tr("Addressing:"), modeLayout);

  m_editNodeGuid = new QLineEdit(nodeGroup);
  m_editNodeGuid->setPlaceholderText("FF:FF:FF:FF:FF:FF:FF:FE:00:00:00:00:00:00:00:00");
  m_btnSetGuid = new QPushButton(tr("Set GUID..."), nodeGroup);
  QHBoxLayout* guidLayout = new QHBoxLayout();
  guidLayout->addWidget(m_editNodeGuid, 1);
  guidLayout->addWidget(m_btnSetGuid);
  nodeLayout->addRow(tr("Node GUID:"), guidLayout);

  m_editInterfaceGuid = new QLineEdit(nodeGroup);
  m_editInterfaceGuid->setPlaceholderText("00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00");
  nodeLayout->addRow(tr("Interface GUID (Level I):"), m_editInterfaceGuid);
  m_spinNickname = new QSpinBox(nodeGroup);
  m_spinNickname->setRange(0, 0xff);
  m_spinNickname->setValue(1);
  nodeLayout->addRow(tr("Nickname (Level I):"), m_spinNickname);

  m_spinTimeout = new QSpinBox(nodeGroup);
  m_spinTimeout->setRange(100, 60000);
  m_spinTimeout->setSuffix(tr(" ms"));
  vscpworks* pworks = (vscpworks*)QCoreApplication::instance();
  m_spinTimeout->setValue(static_cast<int>(pworks->m_config_timeout));
  nodeLayout->addRow(tr("Timeout per request:"), m_spinTimeout);

  m_chkWriteTest = new QCheckBox(tr("Write test: write user id byte 0 and read it back, then write the old value back"),
                                 nodeGroup);
  nodeLayout->addRow(QString(), m_chkWriteTest);
  mainLayout->addWidget(nodeGroup);

  auto updateMode = [this]() {
    bool l2 = m_radioLevel2->isChecked();
    m_editNodeGuid->setEnabled(l2);
    m_btnSetGuid->setEnabled(l2);
    m_editInterfaceGuid->setEnabled(!l2);
    m_spinNickname->setEnabled(!l2);
  };
  connect(m_radioLevel2, &QRadioButton::toggled, this, updateMode);
  m_radioLevel2->setChecked(true);
  updateMode();

  m_stepTable = new QTableWidget(this);
  m_stepTable->setColumnCount(4);
  m_stepTable->setHorizontalHeaderLabels(QStringList() << tr("Step") << tr("Command") << tr("Result")
                                                       << tr("Details"));
  m_stepTable->horizontalHeader()->setStretchLastSection(true);
  m_stepTable->setColumnWidth(0, 48);
  m_stepTable->setColumnWidth(1, 340);
  m_stepTable->setColumnWidth(2, 90);
  m_stepTable->setSelectionBehavior(QAbstractItemView::SelectRows);
  m_stepTable->setSelectionMode(QAbstractItemView::ExtendedSelection);
  m_stepTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
  m_stepTable->verticalHeader()->setVisible(false);
  m_stepTable->setAlternatingRowColors(true);
  mainLayout->addWidget(m_stepTable, 3);

  QHBoxLayout* buttonLayout = new QHBoxLayout();
  m_runStepButton  = new QPushButton(tr("Run selected steps"), this);
  m_runAllButton   = new QPushButton(tr("Run all steps"), this);
  m_clearLogButton = new QPushButton(tr("Clear log"), this);
  buttonLayout->addWidget(m_runStepButton);
  buttonLayout->addWidget(m_runAllButton);
  buttonLayout->addStretch(1);
  buttonLayout->addWidget(m_clearLogButton);

  QPushButton* helpButton = new QPushButton(tr("Help"), this);
  helpButton->setToolTip(tr("Open the manual (F1)"));
  buttonLayout->addWidget(helpButton);
  connect(helpButton, &QPushButton::clicked, this, &CFrmRegisterTest::showHelp);
  QShortcut* helpShortcut = new QShortcut(QKeySequence(Qt::Key_F1), this, SLOT(showHelp()));
  helpShortcut->setAutoRepeat(false);
  mainLayout->addLayout(buttonLayout);

  m_logEdit = new QPlainTextEdit(this);
  m_logEdit->setReadOnly(true);
  QFont mono("Monospace");
  mono.setStyleHint(QFont::TypeWriter);
  m_logEdit->setFont(mono);
  mainLayout->addWidget(m_logEdit, 2);

  connect(m_connectionCombo,
          QOverload<int>::of(&QComboBox::currentIndexChanged),
          this,
          &CFrmRegisterTest::onConnectionSelectionChanged);
  connect(m_btnSetGuid, &QPushButton::clicked, this, &CFrmRegisterTest::selectGuid);
  connect(m_runStepButton, &QPushButton::clicked, this, &CFrmRegisterTest::runSelectedStep);
  connect(m_runAllButton, &QPushButton::clicked, this, &CFrmRegisterTest::runAllSteps);
  connect(m_clearLogButton, &QPushButton::clicked, this, &CFrmRegisterTest::clearLog);
}

///////////////////////////////////////////////////////////////////////////////
// addStepRows
//

void
CFrmRegisterTest::addStepRows()
{
  const QStringList commands = { tr("Initialize client"),
                                 tr("Connect"),
                                 tr("Read the GUID standard register"),
                                 tr("Read all standard registers"),
                                 tr("Check standard register content"),
                                 tr("Write and read back a register (optional)"),
                                 tr("Download the MDF the node points at"),
                                 tr("Parse the MDF"),
                                 tr("Read the device registers the MDF describes"),
                                 tr("Check the device registers"),
                                 tr("Read remote variables"),
                                 tr("Disconnect") };

  m_stepTable->setRowCount(commands.size());
  for (int i = 0; i < commands.size(); ++i) {
    QTableWidgetItem* stepItem = new QTableWidgetItem(QString::number(i + 1));
    stepItem->setBackground(QColor(242, 248, 255));
    stepItem->setForeground(QBrush(QColor(33, 64, 98)));
    m_stepTable->setItem(i, 0, stepItem);

    QTableWidgetItem* commandItem = new QTableWidgetItem(commands.at(i));
    QFont commandFont             = commandItem->font();
    commandFont.setBold(true);
    commandItem->setFont(commandFont);
    commandItem->setBackground(QColor(227, 240, 255));
    commandItem->setForeground(QBrush(QColor(18, 63, 110)));
    m_stepTable->setItem(i, 1, commandItem);
    setStepResult(i, StepResult::NotRun, tr("Not run"));
  }

  m_stepTable->selectRow(0);
}

///////////////////////////////////////////////////////////////////////////////
// setStepResult
//

void
CFrmRegisterTest::setStepResult(int row, StepResult result, const QString& details)
{
  QString statusText = tr("Not run");
  QColor statusColor(50, 50, 50);

  if (StepResult::Pass == result) {
    statusText  = tr("PASS");
    statusColor = QColor(0, 130, 0);
  }
  else if (StepResult::Fail == result) {
    statusText  = tr("FAIL");
    statusColor = QColor(160, 0, 0);
  }
  else if (StepResult::Skipped == result) {
    statusText  = tr("SKIP");
    statusColor = QColor(160, 105, 0);
  }

  QTableWidgetItem* statusItem = new QTableWidgetItem(statusText);
  statusItem->setForeground(QBrush(statusColor));
  m_stepTable->setItem(row, 2, statusItem);
  m_stepTable->setItem(row, 3, new QTableWidgetItem(details));
}

void
CFrmRegisterTest::resetStepResults()
{
  for (int i = 0; i < m_stepTable->rowCount(); ++i) {
    setStepResult(i, StepResult::NotRun, tr("Not run"));
  }
}

void
CFrmRegisterTest::appendLog(const QString& text)
{
  m_logEdit->appendPlainText(text);
  QApplication::processEvents();
}

void
CFrmRegisterTest::clearLog()
{
  m_logEdit->clear();
}

void
CFrmRegisterTest::showHelp(void)
{
  QDesktopServices::openUrl(QUrl("https://grodansparadis.github.io/vscp-works-qt/#/registertest_window"));
}

///////////////////////////////////////////////////////////////////////////////
// Connections
//

void
CFrmRegisterTest::loadAvailableConnections(const QString& preferredUuid)
{
  m_connections.clear();
  QSignalBlocker blocker(m_connectionCombo);
  m_connectionCombo->clear();

  vscpworks* pworks = (vscpworks*)QCoreApplication::instance();
  for (auto it = pworks->m_mapConn.constBegin(); it != pworks->m_mapConn.constEnd(); ++it) {
    const json& conn = it.value();
    if (conn.contains("type") && conn["type"].is_number() &&
        (CVscpClient::connType::NONE != static_cast<CVscpClient::connType>(conn["type"].get<int>()))) {
      m_connections.push_back(conn);
    }
  }
  std::sort(m_connections.begin(), m_connections.end(), [](const json& a, const json& b) {
    return QString(a.value("name", "").c_str()).toLower() < QString(b.value("name", "").c_str()).toLower();
  });

  int selected = m_connections.isEmpty() ? -1 : 0;
  for (int i = 0; i < m_connections.size(); ++i) {
    const json& conn = m_connections.at(i);
    // Name, type and host: several connections may have the same name
    QString text = conn.value("name", std::string("<unnamed>")).c_str();
    QString host = conn.value("host", std::string()).c_str();
    text += QString("  (%1%2)")
              .arg(connTypeName(conn.value("type", 0)))
              .arg(host.isEmpty() ? QString() : QString(", %1").arg(host));
    m_connectionCombo->addItem(text);
    if (!preferredUuid.isEmpty() && (preferredUuid == conn.value("uuid", std::string()).c_str())) {
      selected = i;
    }
  }

  if (selected >= 0) {
    m_connectionCombo->setCurrentIndex(selected);
    applySelectedConnection(selected);
  }
  else {
    appendLog(tr("No connections found. Add a connection in the main window first."));
  }
}

void
CFrmRegisterTest::onConnectionSelectionChanged(int index)
{
  applySelectedConnection(index);
}

void
CFrmRegisterTest::applySelectedConnection(int index)
{
  resetClient();
  m_bStdRegsRead = m_bMdfDownloaded = m_bMdfParsed = m_bUserRegsRead = false;
  resetStepResults();

  if ((index < 0) || (index >= m_connections.size())) {
    m_connObject = json::object();
    m_connType   = CVscpClient::connType::NONE;
    m_connInfoLabel->setText("-");
    return;
  }

  m_connObject = m_connections.at(index);
  m_connType   = static_cast<CVscpClient::connType>(m_connObject["type"].get<int>());

  // Addressing from the connection: Full Level II with the selected
  // interface's GUID (a node lists its own GUID first), as the node
  // configuration window does
  bool bFullL2 = m_connObject.value("bfull-l2", false);
  std::string selected = m_connObject.value("selected-interface", std::string());
  cguid ifguid;
  ifguid.getFromString(selected.substr(0, selected.find(' ')));
  if (bFullL2) {
    m_radioLevel2->setChecked(true);
    if (!ifguid.isNULL()) {
      m_editNodeGuid->setText(ifguid.toString().c_str());
    }
  }
  else {
    m_radioLevel1->setChecked(true);
    m_editInterfaceGuid->setText(ifguid.toString().c_str());
  }

  QString endpoint = m_connObject.value("host", std::string()).c_str();
  m_connInfoLabel->setText(tr("%1%2%3")
                             .arg(connTypeName(static_cast<int>(m_connType)))
                             .arg(endpoint.isEmpty() ? QString() : tr(", %1").arg(endpoint))
                             .arg(bFullL2 ? tr(", full Level II") : QString()));
}

bool
CFrmRegisterTest::resetClient()
{
  if (nullptr == m_vscpClient) {
    return true;
  }
  if (m_vscpClient->isConnected()) {
    m_vscpClient->disconnect();
  }
  delete m_vscpClient;
  m_vscpClient = nullptr;
  return true;
}

void
CFrmRegisterTest::selectGuid()
{
  CDlgKnownGuid dlg(this);
  dlg.setWindowModality(Qt::WindowModal);
  cguid guid;
  guid.getFromString(m_editNodeGuid->text().toStdString());
  dlg.selectByGuid(guid.toString().c_str());
  if (QDialog::Accepted == dlg.exec()) {
    if (dlg.getSelectedGuid(guid)) {
      m_editNodeGuid->setText(guid.toString().c_str());
    }
  }
}

///////////////////////////////////////////////////////////////////////////////
// Helpers
//

bool
CFrmRegisterTest::isFullLevel2(void) const
{
  return m_radioLevel2->isChecked();
}

uint32_t
CFrmRegisterTest::timeout(void) const
{
  return static_cast<uint32_t>(m_spinTimeout->value());
}

bool
CFrmRegisterTest::getNodeGuids(cguid& guidNode, cguid& guidInterface, QString& details)
{
  guidNode.clear();
  guidInterface.clear();

  if (isFullLevel2()) {
    guidNode.getFromString(m_editNodeGuid->text().trimmed().toStdString());
    if (guidNode.isNULL()) {
      details = tr("Full Level II needs the node's GUID (a node lists it first in its interface list).");
      return false;
    }
    return true;
  }

  guidInterface.getFromString(m_editInterfaceGuid->text().trimmed().toStdString());
  guidNode = guidInterface;
  guidNode.setLSB(static_cast<uint8_t>(m_spinNickname->value()));
  return true;
}

bool
CFrmRegisterTest::requireConnected(QString& details)
{
  if ((nullptr != m_vscpClient) && m_vscpClient->isConnected()) {
    return true;
  }

  // A step run on its own connects first, as steps 1 and 2 do
  QString connectDetails;
  if (!stepConnect(connectDetails)) {
    details = tr("Not connected, and connecting failed: %1").arg(connectDetails);
    return false;
  }
  appendLog(tr("Connected first (steps 1 and 2 were not run)."));
  return true;
}

///////////////////////////////////////////////////////////////////////////////
// connTypeName
//
// A short name for a connection type, so connections with the same name
// can be told apart in the connection list
//

static QString
connTypeName(int type)
{
  switch (static_cast<CVscpClient::connType>(type)) {
    case CVscpClient::connType::TCPIP:
      return QObject::tr("TCP/IP");
    case CVscpClient::connType::CANAL:
      return QObject::tr("CANAL");
    case CVscpClient::connType::SOCKETCAN:
      return QObject::tr("SocketCAN");
    case CVscpClient::connType::WS1:
      return QObject::tr("WS1");
    case CVscpClient::connType::WS2:
      return QObject::tr("WS2");
    case CVscpClient::connType::MQTT:
      return QObject::tr("MQTT");
    case CVscpClient::connType::UDP:
      return QObject::tr("UDP");
    case CVscpClient::connType::MULTICAST:
      return QObject::tr("Multicast");
    case CVscpClient::connType::LEVEL2:
      return QObject::tr("Level II driver");
    default:
      return QObject::tr("type %1").arg(type);
  }
}

///////////////////////////////////////////////////////////////////////////////
// Run
//

void
CFrmRegisterTest::runSelectedStep()
{
  QModelIndexList selectedRows = m_stepTable->selectionModel()->selectedRows();
  if (selectedRows.isEmpty()) {
    appendLog(tr("No steps selected."));
    return;
  }

  QList<int> rows;
  for (const QModelIndex& index : selectedRows) {
    rows << index.row();
  }
  std::sort(rows.begin(), rows.end());

  for (int row : rows) {
    if (!runStepByRow(row)) {
      appendLog(tr("Stopped at step %1.").arg(row + 1));
      return;
    }
  }
}

void
CFrmRegisterTest::runAllSteps()
{
  resetStepResults();
  appendLog(tr("=== Run all register test steps ==="));
  for (int row = 0; row < m_stepTable->rowCount(); ++row) {
    if (!runStepByRow(row)) {
      appendLog(tr("Stopped at step %1.").arg(row + 1));
      // Leave the node connection closed
      if ((nullptr != m_vscpClient) && m_vscpClient->isConnected()) {
        m_vscpClient->disconnect();
        appendLog(tr("Disconnected."));
      }
      return;
    }
  }
  appendLog(tr("All register test steps completed."));
}

bool
CFrmRegisterTest::runStepByRow(int row)
{
  QString details;
  bool skipped = false;
  bool ok      = false;

  m_stepTable->selectRow(row);
  appendLog(tr("--- Step %1: %2").arg(row + 1).arg(m_stepTable->item(row, 1)->text()));

  QElapsedTimer timer;
  timer.start();
  QApplication::setOverrideCursor(Qt::WaitCursor);

  switch (row) {
    case STEP_INIT:
      ok = stepInitializeClient(details);
      break;
    case STEP_CONNECT:
      ok = stepConnect(details);
      break;
    case STEP_READ_GUID:
      ok = stepReadGuid(details);
      break;
    case STEP_READ_STDREGS:
      ok = stepReadStandardRegisters(details);
      break;
    case STEP_CHECK_STDREGS:
      ok = stepCheckStandardRegisters(details);
      break;
    case STEP_WRITE_READBACK:
      ok = stepWriteReadBack(details, skipped);
      break;
    case STEP_DOWNLOAD_MDF:
      ok = stepDownloadMdf(details);
      break;
    case STEP_PARSE_MDF:
      ok = stepParseMdf(details);
      break;
    case STEP_READ_USERREGS:
      ok = stepReadUserRegisters(details);
      break;
    case STEP_CHECK_USERREGS:
      ok = stepCheckUserRegisters(details);
      break;
    case STEP_REMOTE_VARS:
      ok = stepRemoteVariables(details);
      break;
    case STEP_DISCONNECT:
      ok = stepDisconnect(details);
      break;
    default:
      details = tr("Unknown step");
      break;
  }

  QApplication::restoreOverrideCursor();

  details += tr(" (%1 ms)").arg(timer.elapsed());
  setStepResult(row, skipped ? StepResult::Skipped : (ok ? StepResult::Pass : StepResult::Fail), details);
  appendLog(tr("%1: %2").arg(skipped ? tr("SKIP") : (ok ? tr("PASS") : tr("FAIL"))).arg(details));
  return ok || skipped;
}

///////////////////////////////////////////////////////////////////////////////
// Steps
//

bool
CFrmRegisterTest::stepInitializeClient(QString& details)
{
  resetClient();
  m_bStdRegsRead = m_bMdfDownloaded = m_bMdfParsed = m_bUserRegsRead = false;

  switch (m_connType) {
    case CVscpClient::connType::TCPIP:
      m_vscpClient = new vscpClientTcp();
      break;
    case CVscpClient::connType::CANAL:
      m_vscpClient = new vscpClientCanal();
      break;
    case CVscpClient::connType::LEVEL2:
      m_vscpClient = new vscpClientLevel2();
      break;
#if defined(__linux__)
    case CVscpClient::connType::SOCKETCAN:
      m_vscpClient = new vscpClientSocketCan();
      break;
#endif
    case CVscpClient::connType::WS1:
      m_vscpClient = new vscpClientWs1();
      break;
    case CVscpClient::connType::WS2:
      m_vscpClient = new vscpClientWs2();
      break;
    case CVscpClient::connType::MQTT:
      m_vscpClient = new vscpClientMqtt();
      break;
    case CVscpClient::connType::UDP:
      m_vscpClient = new vscpClientUdp();
      break;
    case CVscpClient::connType::MULTICAST:
      m_vscpClient = new vscpClientMulticast();
      break;
    default:
      details = tr("No connection selected, or a connection type this test does not support.");
      return false;
  }

  if (!m_vscpClient->initFromJson(m_connObject.dump())) {
    resetClient();
    details = tr("Failed to initialize the client from the connection settings.");
    return false;
  }
  if (CVscpClient::connType::TCPIP == m_connType) {
    vscpworks_applyTcpipTimeouts(m_vscpClient, m_connObject);
  }

  // A receive callback, as the node configuration window sets one: the
  // register answers must reach the register functions all the same
  m_cntEvents = 0;
  m_vscpClient->setCallbackEv([this](vscpEvent& /*ev*/, void* /*pobj*/) { m_cntEvents++; }, this);

  details = tr("Client initialized (receive callback set, as in the node configuration).");
  return true;
}

bool
CFrmRegisterTest::stepConnect(QString& details)
{
  if (nullptr == m_vscpClient) {
    if (!stepInitializeClient(details)) {
      return false;
    }
  }
  if (m_vscpClient->isConnected()) {
    details = tr("Already connected.");
    return true;
  }

  int rv = m_vscpClient->connect();
  if ((VSCP_ERROR_SUCCESS != rv) || !m_vscpClient->isConnected()) {
    details = tr("Connect failed (rv=%1). A node may allow few connections: close other windows using it.").arg(rv);
    return false;
  }

  details = tr("Connected.");
  return true;
}

bool
CFrmRegisterTest::stepReadGuid(QString& details)
{
  if (!requireConnected(details)) {
    return false;
  }

  cguid guidNode, guidInterface;
  if (!getNodeGuids(guidNode, guidInterface, details)) {
    return false;
  }

  std::string strGuid;
  if (isFullLevel2()) {
    // Level II standard registers: 0xFFFFFF80 + Level I offset
    std::map<uint32_t, uint8_t> values;
    int rv = vscp_readLevel2RegisterBlock(*m_vscpClient, guidNode, 0xFFFFFFD0, 16, values, nullptr, timeout());
    if (VSCP_ERROR_SUCCESS != rv) {
      details = tr("No answer from %1 (rv=%2). Is it a full Level II node, and is the GUID its own?")
                  .arg(guidNode.toString().c_str())
                  .arg(rv);
      return false;
    }
    cguid read;
    for (int i = 0; i < 16; i++) {
      read.setAt(i, values[0xFFFFFFD0 + i]);
    }
    strGuid = read.toString();
    if (!(read == guidNode)) {
      details = tr("The node answered with GUID %1, not %2.").arg(strGuid.c_str()).arg(guidNode.toString().c_str());
      return false;
    }
  }
  else {
    cguid read;
    for (int i = 0; i < 16; i++) {
      uint8_t value = 0;
      int rv        = vscp_readLevel1Register(*m_vscpClient,
                                       guidNode,
                                       guidInterface,
                                       0,
                                       static_cast<uint8_t>(0xD0 + i),
                                       value,
                                       timeout());
      if (VSCP_ERROR_SUCCESS != rv) {
        details = tr("No answer from nickname %1 for register 0x%2 (rv=%3).")
                    .arg(m_spinNickname->value())
                    .arg(0xD0 + i, 2, 16, QChar('0'))
                    .arg(rv);
        return false;
      }
      read.setAt(i, value);
    }
    strGuid = read.toString();
  }

  details = tr("GUID %1").arg(strGuid.c_str());
  return true;
}

bool
CFrmRegisterTest::stepReadStandardRegisters(QString& details)
{
  if (!requireConnected(details)) {
    return false;
  }

  cguid guidNode, guidInterface;
  if (!getNodeGuids(guidNode, guidInterface, details)) {
    return false;
  }

  m_stdregs.reset(new CStandardRegisters(isFullLevel2() ? VSCP_LEVEL2 : VSCP_LEVEL1));
  int rv = isFullLevel2() ? m_stdregs->initLevel2(*m_vscpClient, guidNode, nullptr, timeout())
                          : m_stdregs->init(*m_vscpClient, guidNode, guidInterface, nullptr, timeout());
  if (VSCP_ERROR_SUCCESS != rv) {
    m_bStdRegsRead = false;
    details        = tr("Failed to read the standard registers (rv=%1).").arg(rv);
    if (VSCP_ERROR_TIMEOUT == rv) {
      details += tr(" No answer: wrong address, or the node does not answer register reads.");
    }
    return false;
  }

  m_bStdRegsRead = true;

  // Dump, 16 registers a line
  for (int line = 0x80; line < 0x100; line += 16) {
    QString str = QString("%1:").arg(isFullLevel2() ? (0xFFFFFF00 + line) : line, isFullLevel2() ? 8 : 2, 16, QChar('0'));
    for (int i = 0; i < 16; i++) {
      str += QString(" %1").arg(m_stdregs->getReg(line + i), 2, 16, QChar('0'));
    }
    appendLog(str.toUpper());
  }

  details = tr("128 standard registers read (%1 events seen by the receive callback).").arg(m_cntEvents.load());
  return true;
}

bool
CFrmRegisterTest::stepCheckStandardRegisters(QString& details)
{
  if (!m_bStdRegsRead) {
    details = tr("Read the standard registers first.");
    return false;
  }

  QStringList problems;

  cguid guid;
  m_stdregs->getGUID(guid);
  appendLog(tr("GUID:              %1").arg(guid.toString().c_str()));
  appendLog(tr("VSCP version:      %1.%2").arg(m_stdregs->getReg(0x81)).arg(m_stdregs->getReg(0x82)));
  appendLog(tr("Firmware version:  %1").arg(m_stdregs->getFirmwareVersionString().c_str()));
  appendLog(tr("Firmware code:     %1").arg(m_stdregs->getFirmwareDeviceCode()));
  appendLog(tr("Bootloader:        %1").arg(m_stdregs->getBootloaderAlgorithm()));
  appendLog(tr("Nickname:          %1").arg(m_stdregs->getNickname()));
  appendLog(tr("Pages:             %1").arg(m_stdregs->getNumberOfRegisterPages()));
  appendLog(tr("Family code:       0x%1").arg(m_stdregs->getStandardDeviceFamilyCode(), 8, 16, QChar('0')));

  std::string url = m_stdregs->getMDF();
  appendLog(tr("MDF location:      %1").arg(url.c_str()));

  if (guid.isNULL()) {
    problems << tr("the GUID registers are all zero");
  }
  if (isFullLevel2()) {
    cguid guidNode, guidInterface;
    QString dummy;
    getNodeGuids(guidNode, guidInterface, dummy);
    if (!(guid == guidNode)) {
      problems << tr("the GUID registers (%1) are not the GUID the node is addressed with").arg(guid.toString().c_str());
    }
  }
  if (url.empty()) {
    problems << tr("no MDF location (registers 0xE0-0xFF)");
  }
  for (char c : url) {
    if (!isprint(static_cast<unsigned char>(c))) {
      problems << tr("the MDF location has characters that are not printable");
      break;
    }
  }
  if (0 == m_stdregs->getReg(0x81)) {
    problems << tr("VSCP major version is 0");
  }

  if (problems.isEmpty()) {
    details = tr("Content OK. MDF at '%1'.").arg(url.c_str());
    return true;
  }

  details = tr("Problems: %1.").arg(problems.join("; "));
  return false;
}

bool
CFrmRegisterTest::stepWriteReadBack(QString& details, bool& skipped)
{
  if (!m_chkWriteTest->isChecked()) {
    skipped = true;
    details = tr("Write test not selected.");
    return true;
  }
  if (!requireConnected(details)) {
    return false;
  }

  cguid guidNode, guidInterface;
  if (!getNodeGuids(guidNode, guidInterface, details)) {
    return false;
  }

  // User id byte 0: standard register 0x84, writable on every node
  const uint32_t reg = isFullLevel2() ? 0xFFFFFF84 : 0x84;
  auto readReg       = [&](uint8_t& value) {
    return isFullLevel2()
             ? vscp_readLevel2Register(*m_vscpClient, guidNode, reg, value, timeout())
             : vscp_readLevel1Register(*m_vscpClient, guidNode, guidInterface, 0, static_cast<uint8_t>(reg), value, timeout());
  };
  auto writeReg = [&](uint8_t value) {
    return isFullLevel2()
             ? vscp_writeLevel2Register(*m_vscpClient, guidNode, reg, value, timeout())
             : vscp_writeLevel1Register(*m_vscpClient, guidNode, guidInterface, 0, static_cast<uint8_t>(reg), value, timeout());
  };

  uint8_t oldValue = 0;
  int rv           = readReg(oldValue);
  if (VSCP_ERROR_SUCCESS != rv) {
    details = tr("Failed to read user id byte 0 (rv=%1).").arg(rv);
    return false;
  }

  uint8_t testValue = oldValue ^ 0xA5;
  rv                = writeReg(testValue);
  uint8_t readBack  = 0;
  int rvRead        = (VSCP_ERROR_SUCCESS == rv) ? readReg(readBack) : rv;

  // The old value back whatever happened
  int rvRestore = writeReg(oldValue);

  if (VSCP_ERROR_SUCCESS != rv) {
    details = tr("Failed to write user id byte 0 (rv=%1).").arg(rv);
    return false;
  }
  if (VSCP_ERROR_SUCCESS != rvRead) {
    details = tr("Failed to read user id byte 0 back (rv=%1).").arg(rvRead);
    return false;
  }
  if (readBack != testValue) {
    details = tr("Wrote 0x%1, read back 0x%2.").arg(testValue, 2, 16, QChar('0')).arg(readBack, 2, 16, QChar('0'));
    return false;
  }
  if (VSCP_ERROR_SUCCESS != rvRestore) {
    details = tr("Write and read back OK, but writing the old value 0x%1 back failed (rv=%2).")
                .arg(oldValue, 2, 16, QChar('0'))
                .arg(rvRestore);
    return false;
  }

  details = tr("Wrote 0x%1, read it back, wrote the old value 0x%2 back.")
              .arg(testValue, 2, 16, QChar('0'))
              .arg(oldValue, 2, 16, QChar('0'));
  return true;
}

bool
CFrmRegisterTest::stepDownloadMdf(QString& details)
{
  if (!m_bStdRegsRead) {
    details = tr("Read the standard registers first (they hold the MDF location).");
    return false;
  }

  std::string url = m_stdregs->getMDF();
  if (url.empty()) {
    details = tr("The node gives no MDF location.");
    return false;
  }

  std::string name;
  for (char c : url) {
    name += ((c == '/') || (c == '\\') || (c == ':')) ? '_' : c;
  }
  m_mdfPath = QStandardPaths::writableLocation(QStandardPaths::TempLocation).toStdString() + "/registertest_" + name;

  CURLcode rv = CMDF::downLoadMDF(url, m_mdfPath);
  if (CURLE_OK != rv) {
    m_bMdfDownloaded = false;
    details          = tr("Download of '%1' failed (curl rv=%2).").arg(url.c_str()).arg(static_cast<int>(rv));
    return false;
  }

  QFile file(m_mdfPath.c_str());
  qint64 size = file.size();
  QString start;
  if (file.open(QIODevice::ReadOnly)) {
    start = QString::fromUtf8(file.read(200)).trimmed();
  }
  if (!(start.startsWith('{') || start.startsWith('<'))) {
    m_bMdfDownloaded = false;
    details = tr("'%1' gave %2 bytes that are not an MDF (neither JSON nor XML).").arg(url.c_str()).arg(size);
    appendLog(start.left(200));
    return false;
  }

  m_bMdfDownloaded = true;
  details          = tr("%1 bytes from '%2' to %3.").arg(size).arg(url.c_str()).arg(m_mdfPath.c_str());
  return true;
}

bool
CFrmRegisterTest::stepParseMdf(QString& details)
{
  if (!m_bMdfDownloaded) {
    details = tr("Download the MDF first.");
    return false;
  }

  m_mdf.reset(new CMDF());
  int rv = VSCP_ERROR_ERROR;
  try {
    rv = m_mdf->parseMDF(m_mdfPath);
  }
  catch (const std::exception& ex) {
    details = tr("The parser threw: %1").arg(ex.what());
    return false;
  }
  if (VSCP_ERROR_SUCCESS != rv) {
    m_bMdfParsed = false;
    details      = tr("Parse failed (rv=%1). The MDF validation test (Tests menu) tells more.").arg(rv);
    return false;
  }

  m_bMdfParsed = true;
  bool mdfL2   = (VSCP_LEVEL2 == m_mdf->getModuleLevel());
  appendLog(tr("Module:    %1").arg(m_mdf->getModuleName().c_str()));
  appendLog(tr("Model:     %1").arg(m_mdf->getModuleModel().c_str()));
  appendLog(tr("Version:   %1").arg(m_mdf->getModuleVersion().c_str()));
  appendLog(tr("Level:     %1").arg(mdfL2 ? "II" : "I"));
  appendLog(tr("Registers: %1, remote variables: %2, events: %3")
              .arg(m_mdf->getRegisterObjList()->size())
              .arg(m_mdf->getRemoteVariableList()->size())
              .arg(m_mdf->getEventList()->size()));

  if (mdfL2 != isFullLevel2()) {
    details = tr("Parsed, but the MDF says Level %1 and the node is addressed as %2.")
                .arg(mdfL2 ? "II" : "I")
                .arg(isFullLevel2() ? tr("full Level II") : tr("Level I"));
    return false;
  }

  details = tr("'%1', %2 registers.").arg(m_mdf->getModuleName().c_str()).arg(m_mdf->getRegisterObjList()->size());
  return true;
}

bool
CFrmRegisterTest::stepReadUserRegisters(QString& details)
{
  if (!m_bMdfParsed) {
    details = tr("Parse the MDF first.");
    return false;
  }
  if (!requireConnected(details)) {
    return false;
  }

  cguid guidNode, guidInterface;
  if (!getNodeGuids(guidNode, guidInterface, details)) {
    return false;
  }

  m_userregs.reset(new CUserRegisters(isFullLevel2() ? VSCP_LEVEL2 : VSCP_LEVEL1));
  int rv;
  if (isFullLevel2()) {
    rv = m_userregs->initLevel2(*m_vscpClient, guidNode, *m_mdf, nullptr, timeout());
  }
  else {
    std::set<uint16_t> pages;
    m_mdf->getPages(pages);
    rv = m_userregs->init(*m_vscpClient, guidNode, guidInterface, pages, nullptr, timeout());
  }

  if (VSCP_ERROR_SUCCESS != rv) {
    m_bUserRegsRead = false;
    details         = tr("Failed to read the device registers (rv=%1).").arg(rv);
    return false;
  }

  m_bUserRegsRead = true;
  details         = tr("Device registers read.");
  return true;
}

bool
CFrmRegisterTest::stepCheckUserRegisters(QString& details)
{
  if (!m_bUserRegsRead) {
    details = tr("Read the device registers first.");
    return false;
  }

  int cntRegs = 0, cntMissing = 0, cntOutside = 0;
  for (CMDF_Register* preg : *m_mdf->getRegisterObjList()) {
    if (nullptr == preg) {
      continue;
    }
    cntRegs++;
    uint16_t page   = static_cast<uint16_t>(preg->getPage());
    uint32_t offset = preg->getOffset();
    int value       = m_userregs->getReg(offset, page);

    QString line = QString("%1:%2 %3")
                     .arg(page, 4, 16, QChar('0'))
                     .arg(offset, 8, 16, QChar('0'))
                     .arg(QString(preg->getName().c_str()), -32);
    if (value < 0) {
      cntMissing++;
      appendLog(line + tr("  -- not read"));
      continue;
    }
    line += QString("  0x%1 (%2)").arg(value, 2, 16, QChar('0')).arg(value);

    // Min/max are for the whole register (span 1)
    if ((1 == preg->getSpan()) && ((preg->getMin() > 0) || (preg->getMax() < 0xff)) &&
        ((value < preg->getMin()) || (value > preg->getMax()))) {
      cntOutside++;
      line += tr("  outside %1-%2").arg(preg->getMin()).arg(preg->getMax());
    }
    appendLog(line);
  }

  if (cntMissing) {
    details = tr("%1 of %2 MDF registers were not read.").arg(cntMissing).arg(cntRegs);
    return false;
  }

  details = tr("All %1 MDF registers read").arg(cntRegs);
  if (cntOutside) {
    details += tr(", %1 outside their min/max").arg(cntOutside);
  }
  details += ".";
  return true;
}

bool
CFrmRegisterTest::stepRemoteVariables(QString& details)
{
  if (!m_bUserRegsRead) {
    details = tr("Read the device registers first.");
    return false;
  }

  int cnt = 0, cntFailed = 0;
  for (CMDF_RemoteVariable* pvar : *m_mdf->getRemoteVariableList()) {
    if (nullptr == pvar) {
      continue;
    }
    cnt++;
    std::string value;
    int rv = m_userregs->remoteVarFromRegToString(*pvar, value);
    if (VSCP_ERROR_SUCCESS != rv) {
      cntFailed++;
      appendLog(tr("%1 -- failed (rv=%2)").arg(QString(pvar->getName().c_str()), -32).arg(rv));
    }
    else {
      appendLog(QString("%1 = %2").arg(QString(pvar->getName().c_str()), -32).arg(value.c_str()));
    }
  }

  if (cntFailed) {
    details = tr("%1 of %2 remote variables could not be read from the registers.").arg(cntFailed).arg(cnt);
    return false;
  }

  details = tr("%1 remote variables read.").arg(cnt);
  return true;
}

bool
CFrmRegisterTest::stepDisconnect(QString& details)
{
  if ((nullptr == m_vscpClient) || !m_vscpClient->isConnected()) {
    details = tr("Not connected.");
    return true;
  }

  int rv = m_vscpClient->disconnect();
  if (VSCP_ERROR_SUCCESS != rv) {
    details = tr("Disconnect failed (rv=%1).").arg(rv);
    return false;
  }

  details = tr("Disconnected.");
  return true;
}
