// cfrmrawcansession.cpp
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

#include "cfrmrawcansession.h"
#include "canalcanbusdevice.h"
#include "rawcanconn.h"
#include "explorerstyle.h"
#include "vscpworks.h"
#include <QSettings>

#include <QDateTime>
#include <QDesktopServices>
#include <QFileInfo>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QMap>
#include <QMenu>
#include <QMessageBox>
#include <QSignalBlocker>
#include <QTimer>
#include <QUrl>
#include <QSize>
#include <QVBoxLayout>
#include <QtSerialBus/QCanBus>

namespace {

/// Bit rate setting from the connection, 0 if none
int
connBitrate(const json& conn, const char* key)
{
  return (conn.contains(key) && conn[key].is_number_integer()) ? conn[key].get<int>() : 0;
}

} // namespace

///////////////////////////////////////////////////////////////////////////////
// createRawCanDevice
//
// The CAN bus device for a raw CAN connection: a Qt CAN bus plugin or a
// CANAL driver. Returns nullptr and sets err on failure.

QCanBusDevice*
createRawCanDevice(const json& conn, QString& err)
{
  const std::string iface = conn.value("interface", std::string("qtcan"));

  if ("canal" == iface) {
    const QString path   = QString::fromStdString(conn.value("path", std::string()));
    const QString config = QString::fromStdString(conn.value("config", std::string()));
    const quint32 flags  = (conn.contains("flags") && conn["flags"].is_number()) ? conn["flags"].get<uint32_t>() : 0;
    if (path.isEmpty()) {
      err = QObject::tr("No CANAL driver is set for this connection.");
      return nullptr;
    }
    return new CanalCanBusDevice(path, config, flags);
  }

  const QString plugin = QString::fromStdString(conn.value("plugin", std::string("socketcan")));
  const QString device = QString::fromStdString(conn.value("device", std::string()));
  if (device.isEmpty()) {
    err = QObject::tr("No CAN interface is configured for this connection.");
    return nullptr;
  }
  if (!QCanBus::instance()->plugins().contains(plugin)) {
    err = QObject::tr("The Qt CAN bus plugin \"%1\" is not installed. Installed plugins: %2")
            .arg(plugin, QCanBus::instance()->plugins().join(", "));
    return nullptr;
  }

  QString errorString;
  QCanBusDevice* dev = QCanBus::instance()->createDevice(plugin, device, &errorString);
  if (nullptr == dev) {
    err = QObject::tr("Failed to create the %1 CAN device %2: %3")
            .arg(plugin, device, errorString.isEmpty() ? QObject::tr("unknown error") : errorString);
    return nullptr;
  }

  // Only what is set: plugins reject keys they do not know
  const int rate = connBitrate(conn, "bitrate");
  if (rate > 0) {
    dev->setConfigurationParameter(QCanBusDevice::BitRateKey, rate);
  }
  if (conn.value("canfd", false)) {
    dev->setConfigurationParameter(QCanBusDevice::CanFdKey, true);
    const int dataRate = connBitrate(conn, "databitrate");
    if (dataRate > 0) {
      dev->setConfigurationParameter(QCanBusDevice::DataBitRateKey, dataRate);
    }
  }
  if (conn.value("receiveown", false)) {
    dev->setConfigurationParameter(QCanBusDevice::ReceiveOwnKey, true);
  }
  return dev;
}

// ----------------------------------------------------------------------------

CFrmRawCanSession::CFrmRawCanSession(QWidget* parent, json* pconn)
  : QDialog(parent)
  , m_canDevice(nullptr)
  , m_autoConnectAttempted(false)
  , m_paused(false)
  , m_statusLabel(nullptr)
  , m_countersLabel(nullptr)
  , m_actToggleTheme(nullptr)
  , m_darkTheme(true)
  , m_comboViewMode(nullptr)
  , m_tableIdFilters(nullptr)
  , m_stackViews(nullptr)
  , m_idFilterDialog(nullptr)
  , m_sendFrameBox(nullptr)
  , m_templatesBox(nullptr)
  , m_editFrameId(nullptr)
  , m_editPayload(nullptr)
  , m_chkExtended(nullptr)
  , m_chkFd(nullptr)
  , m_chkBitrateSwitch(nullptr)
  , m_chkErrorStateIndicator(nullptr)
  , m_chkRemoteRequest(nullptr)
  , m_btnSend(nullptr)
  , m_btnAddFilter(nullptr)
  , m_btnRemoveFilter(nullptr)
  , m_treeFrames(nullptr)
  , m_tableSummary(nullptr)
  , m_treeTemplates(nullptr)
  , m_lastClickedFrameItem(nullptr)
  , m_menuBar(nullptr)
  , m_toolBar(nullptr)
  , m_actSaveCurrentFrame(nullptr)
  , m_actSendSelectedFrame(nullptr)
  , m_actDeleteSelectedFrame(nullptr)
  , m_actClearFrames(nullptr)
  , m_actLoadFromDisk(nullptr)
  , m_actSaveToDisk(nullptr)
  , m_actShowIdFilters(nullptr)
  , m_actToggleSendFrame(nullptr)
  , m_actToggleSavedFrames(nullptr)
  , m_actPause(nullptr)
  , m_actConnect(nullptr)
  , m_actClearLog(nullptr)
  , m_actHelp(nullptr)
{
  if (nullptr != pconn) {
    m_connObject = *pconn;
  }
  m_darkTheme = vscpworks_connectionDarkTheme(
    m_connObject,
    QCoreApplication::instance()->property("defaultDarkTheme").toBool());

  rawcan::migrateLegacy(m_connObject);
  if (m_connObject.is_object() && m_connObject.contains("type")) {
    m_interfaceName = rawcan::describe(m_connObject);
  }

  m_templateKey = rawcan::templateKey(m_connObject);
  setupUi();
  loadTemplatesFromDisk();
  refreshTemplatesView();
  setConnectedState(false);
}

CFrmRawCanSession::~CFrmRawCanSession()
{
  saveTemplatesToDisk();
  if (nullptr != m_canDevice) {
    m_canDevice->disconnectDevice();
    delete m_canDevice;
    m_canDevice = nullptr;
  }
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::showEvent(QShowEvent* event)
{
  QDialog::showEvent(event);
  if (!m_autoConnectAttempted && (nullptr == m_canDevice)) {
    m_autoConnectAttempted = true;
    QTimer::singleShot(0, this, &CFrmRawCanSession::connectOrDisconnect);
  }
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::applyTheme()
{
  static const QString tmpl = QStringLiteral(R"(
    CFrmRawCanSession, QDialog, QWidget { background-color: @bg@; color: @fg@; }
    QToolBar { background-color: @panel@; border: 1px solid @line@; border-radius: 14px; padding: 8px; spacing: 8px; }
    QToolButton { background: transparent; color: @fg@; border: 1px solid @border@; border-radius: 16px; padding: 6px 16px; }
    QToolButton:hover { border-color: @accent@; }
    QToolButton:checked { color: @accent@; border-color: @accent@; }
    QToolButton[explorerRole="primary"] { background-color: @pri@; color: @onacc@; border: none; font-weight: 600; }
    QMenuBar { background-color: @bg@; color: @fg@; }
    QMenuBar::item:selected, QMenu::item:selected { background-color: @line@; }
    QMenu { background-color: @panel@; color: @fg@; border: 1px solid @line@; }
    QGroupBox { background-color: @panel@; border: 1px solid @line@; border-radius: 12px; margin-top: 14px; padding: 10px; }
    QGroupBox::title { subcontrol-origin: margin; left: 14px; color: @muted@; }
    QLineEdit, QComboBox, QPlainTextEdit { background-color: @bg@; color: @fg@; border: 1px solid @border@; border-radius: 8px; padding: 4px 8px; }
    QPushButton { background: transparent; color: @fg@; border: 1px solid @border@; border-radius: 16px; padding: 6px 16px; }
    QPushButton:hover { border-color: @accent@; }
    QPushButton[explorerRole="primary"] { background-color: @accent@; color: @onacc@; border: none; font-weight: 600; }
    QTreeWidget, QTableWidget { background-color: @panel@; alternate-background-color: @panel@; color: @fg@;
      border: 1px solid @line@; border-radius: 12px; gridline-color: @line@; outline: 0; }
    QTreeWidget::item { padding: 4px 2px; border-bottom: 1px solid @line@; }
    QTreeWidget::item:selected, QTableWidget::item:selected { background-color: @selbg@; color: @accent@; }
    QHeaderView::section { background-color: @panel@; color: @muted@; border: none; padding: 6px 4px; font-size: 11px; font-weight: 600; }
    QLabel[explorerRole="trace"] { color: @muted@; font-size: 11px; font-weight: 600; padding: 2px 4px; }
  )");
  const QStringList light = { "#f5f5f5", "#ffffff", "#e5e5e5", "#d4d4d4", "#171717", "#737373", "#b45309", "#fef3c7", "#fecaca", "#ffffff" };
  const QStringList dark  = { "#0b0b0b", "#141414", "#262626", "#3f3f3f", "#e5e5e5", "#a3a3a3", "#fbbf24", "#3b2f0a", "#fecaca", "#111111" };
  const QStringList names = { "@bg@", "@panel@", "@line@", "@border@", "@fg@", "@muted@", "@accent@", "@selbg@", "@pri@", "@onacc@" };
  const QStringList& colors = m_darkTheme ? dark : light;
  QString sheet = tmpl;
  for (int i = 0; i < names.size(); ++i) {
    sheet.replace(names.at(i), colors.at(i));
  }
  setStyleSheet(explorerstyle::styleSheet() + sheet);
  if (nullptr != m_actToggleTheme) {
    m_actToggleTheme->setText(m_darkTheme ? tr("Light theme") : tr("Dark theme"));
  }
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::toggleTheme()
{
  const QSignalBlocker blocker(m_treeFrames);
  QList<int> selectedRows;
  for (auto* item : m_treeFrames->selectedItems()) {
    selectedRows.append(m_treeFrames->indexOfTopLevelItem(item));
  }
  m_darkTheme = !m_darkTheme;
  vscpworks_setConnectionTheme(m_connObject, m_darkTheme);
  emit connectionThemeChanged(vscpworks_connectionUuid(m_connObject), m_darkTheme);
  applyTheme();
  refreshViews();
  for (int row : selectedRows) {
    if (auto* item = m_treeFrames->topLevelItem(row)) {
      item->setSelected(true);
    }
  }
  updateStatusLabel();
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::setupUi()
{
  setWindowTitle(tr("CAN frame session - %1")
                   .arg(m_interfaceName.isEmpty() ? tr("Unknown device") : m_interfaceName));
  resize(1250, 780);
  setMinimumSize(980, 620);
  applyTheme();

  QVBoxLayout* mainLayout = new QVBoxLayout(this);
  mainLayout->setContentsMargins(14, 8, 14, 14);
  mainLayout->setSpacing(10);

  m_menuBar = new QMenuBar(this);
  mainLayout->setMenuBar(m_menuBar);

  QMenu* fileMenu = m_menuBar->addMenu(tr("&Frame"));
  m_actSaveCurrentFrame = fileMenu->addAction(tr("Save current frame"));
  m_actSendSelectedFrame = fileMenu->addAction(tr("Send selected frame"));
  m_actDeleteSelectedFrame = fileMenu->addAction(tr("Delete selected frame"));
  fileMenu->addSeparator();
  m_actClearFrames = fileMenu->addAction(tr("Clear receive log"));
  fileMenu->addSeparator();
  m_actLoadFromDisk = fileMenu->addAction(tr("Reload saved frames"));
  m_actSaveToDisk = fileMenu->addAction(tr("Save frames to disk"));

  m_actShowIdFilters = fileMenu->addAction(tr("ID filters..."));
  m_actShowIdFilters->setToolTip(tr("Open the ID filter dialog"));
  fileMenu->addSeparator();
  m_actToggleSendFrame = fileMenu->addAction(tr("Show send frame"));
  m_actToggleSendFrame->setCheckable(true);
  m_actToggleSendFrame->setChecked(true);
  m_actToggleSavedFrames = fileMenu->addAction(tr("Show saved frames"));
  m_actToggleSavedFrames->setCheckable(true);
  m_actToggleSavedFrames->setChecked(true);

  // One toolbar: connection, receive log, view, status and help
  m_toolBar = new QToolBar(tr("Raw CAN"), this);
  m_toolBar->setMovable(false);
  m_toolBar->setFloatable(false);
  m_toolBar->setToolButtonStyle(Qt::ToolButtonTextOnly);

  m_actConnect = m_toolBar->addAction(tr("Connect"));
  m_actConnect->setToolTip(tr("Connect to or disconnect from the CAN interface"));
  m_actPause = m_toolBar->addAction(tr("Pause"));
  m_actPause->setCheckable(true);
  m_actPause->setToolTip(tr("Pause or resume the receive log"));
  m_actClearLog = m_toolBar->addAction(tr("Clear"));
  m_actClearLog->setToolTip(tr("Clear the receive log"));
  m_toolBar->addSeparator();

  m_comboViewMode = new QComboBox(this);
  m_comboViewMode->addItem(tr("Frame log"));
  m_comboViewMode->addItem(tr("ID statistics"));
  m_toolBar->addWidget(new QLabel(tr("View "), this));
  m_toolBar->addWidget(m_comboViewMode);
  m_toolBar->addSeparator();
  m_actToggleTheme = m_toolBar->addAction(QString());
  m_actToggleTheme->setToolTip(tr("Switch between dark and light theme"));
  connect(m_actToggleTheme, &QAction::triggered, this, &CFrmRawCanSession::toggleTheme);

  QWidget* spacer = new QWidget(this);
  spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
  m_toolBar->addWidget(spacer);

  m_countersLabel = new QLabel(this);
  m_countersLabel->setTextFormat(Qt::RichText);
  m_toolBar->addWidget(m_countersLabel);

  m_statusLabel = new QLabel(this);
  m_statusLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
  explorerstyle::makeBadge(m_statusLabel);
  m_toolBar->addWidget(m_statusLabel);
  m_toolBar->addSeparator();

  m_actHelp = m_toolBar->addAction(tr("Help"));
  m_actHelp->setToolTip(tr("Open the manual (F1)"));
  m_actHelp->setShortcut(QKeySequence(Qt::Key_F1));
  m_actHelp->setShortcutContext(Qt::WindowShortcut);
  explorerstyle::setPrimary(m_toolBar, m_actConnect);
  applyTheme();
  mainLayout->addWidget(m_toolBar);

  QLabel* traceTitle = new QLabel(tr("TRACE  ·  chronological"), this);
  traceTitle->setProperty("explorerRole", "trace");
  mainLayout->addWidget(traceTitle);

  m_stackViews = new QStackedWidget(this);

  m_treeFrames = new QTreeWidget(m_stackViews);
  m_treeFrames->setAlternatingRowColors(false);
  m_treeFrames->setColumnCount(6);
  m_treeFrames->setSelectionMode(QAbstractItemView::ExtendedSelection);
  m_treeFrames->setSelectionBehavior(QAbstractItemView::SelectRows);
  m_treeFrames->setHeaderLabels(QStringList() << tr("TIME") << tr("DIR") << tr("ID") << tr("DLC") << tr("DATA") << tr("TYPE"));
  m_treeFrames->setUniformRowHeights(true);
  m_treeFrames->setEditTriggers(QAbstractItemView::NoEditTriggers);
  m_treeFrames->setRootIsDecorated(false);
  m_treeFrames->setAllColumnsShowFocus(true);
  m_treeFrames->setIndentation(0);
  m_treeFrames->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
  m_treeFrames->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
  m_treeFrames->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
  m_treeFrames->header()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
  m_treeFrames->header()->setSectionResizeMode(4, QHeaderView::Stretch);
  m_treeFrames->header()->setSectionResizeMode(5, QHeaderView::ResizeToContents);
  m_stackViews->addWidget(m_treeFrames);

  m_tableSummary = new QTableWidget(m_stackViews);
  m_tableSummary->setColumnCount(5);
  m_tableSummary->setAlternatingRowColors(false);
  m_tableSummary->setSelectionBehavior(QAbstractItemView::SelectRows);
  m_tableSummary->setEditTriggers(QAbstractItemView::NoEditTriggers);
  m_tableSummary->setHorizontalHeaderLabels(
    QStringList() << tr("ID")
                  << tr("Received")
                  << tr("Δt last (ms)")
                  << tr("Δt avg (ms)")
                  << tr("Data"));
  m_tableSummary->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
  m_tableSummary->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
  m_tableSummary->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
  m_tableSummary->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
  m_tableSummary->horizontalHeader()->setStretchLastSection(true);
  m_stackViews->addWidget(m_tableSummary);

  mainLayout->addWidget(m_stackViews, 1);

  QVBoxLayout* bottomLayout = new QVBoxLayout;
  bottomLayout->setSpacing(10);
  m_sendFrameBox = new QGroupBox(tr("Send frame"), this);
  QGridLayout* sendLayout = new QGridLayout(m_sendFrameBox);

  m_editFrameId = new QLineEdit(m_sendFrameBox);
  m_editFrameId->setPlaceholderText(tr("0x123 or 291"));
  m_editPayload = new QLineEdit(m_sendFrameBox);
  m_editPayload->setPlaceholderText(
    tr("Hex bytes: 11 22 33 or 112233, or CSV values: 0x11,0o10,0b11,4"));

  m_chkExtended            = new QCheckBox(tr("Extended ID (29-bit)"), m_sendFrameBox);
  m_chkFd                  = new QCheckBox(tr("CAN FD"), m_sendFrameBox);
  m_chkBitrateSwitch       = new QCheckBox(tr("Bitrate switch (BRS)"), m_sendFrameBox);
  m_chkErrorStateIndicator = new QCheckBox(tr("Error state indicator (ESI)"), m_sendFrameBox);
  m_chkRemoteRequest       = new QCheckBox(tr("Remote request"), m_sendFrameBox);

  m_btnSend = new QPushButton(tr("Send"), m_sendFrameBox);
  explorerstyle::setPrimary(m_btnSend);

  m_editFrameId->setFont(explorerstyle::monospaceFont());
  m_editFrameId->setMaximumWidth(200);
  m_editPayload->setFont(explorerstyle::monospaceFont());

  sendLayout->setHorizontalSpacing(10);
  sendLayout->setVerticalSpacing(10);
  sendLayout->addWidget(new QLabel(tr("Frame ID"), m_sendFrameBox), 0, 0);
  sendLayout->addWidget(m_editFrameId, 0, 1);
  sendLayout->addWidget(new QLabel(tr("Payload"), m_sendFrameBox), 0, 2);
  sendLayout->addWidget(m_editPayload, 0, 3);
  sendLayout->setColumnStretch(3, 1);

  QHBoxLayout* flagsLayout = new QHBoxLayout;
  flagsLayout->setSpacing(16);
  flagsLayout->addWidget(m_chkExtended);
  flagsLayout->addWidget(m_chkRemoteRequest);
  flagsLayout->addWidget(m_chkFd);
  flagsLayout->addWidget(m_chkBitrateSwitch);
  flagsLayout->addWidget(m_chkErrorStateIndicator);
  flagsLayout->addStretch(1);
  sendLayout->addLayout(flagsLayout, 1, 0, 1, 4);

  QHBoxLayout* sendButtonLayout = new QHBoxLayout;
  sendButtonLayout->addStretch(1);
  sendButtonLayout->addWidget(m_btnSend);
  sendLayout->addLayout(sendButtonLayout, 2, 0, 1, 4);
  sendLayout->setRowStretch(3, 1);

  m_templatesBox = new QGroupBox(tr("Saved frames"), this);
  QVBoxLayout* templatesLayout = new QVBoxLayout(m_templatesBox);
  m_treeTemplates = new QTreeWidget(m_templatesBox);
  m_treeTemplates->setColumnCount(2);
  m_treeTemplates->setHeaderLabels(QStringList() << tr("Name") << tr("Frame"));
  m_treeTemplates->setAlternatingRowColors(true);
  m_treeTemplates->setUniformRowHeights(true);
  m_treeTemplates->setEditTriggers(QAbstractItemView::NoEditTriggers);
  m_treeTemplates->setSelectionMode(QAbstractItemView::SingleSelection);
  templatesLayout->addWidget(m_treeTemplates);
  QHBoxLayout* templateButtons = new QHBoxLayout;
  QPushButton* btnSaveTemplate = new QPushButton(tr("Save current"), m_templatesBox);
  QPushButton* btnLoadTemplate = new QPushButton(tr("Load selected"), m_templatesBox);
  QPushButton* btnDeleteTemplate = new QPushButton(tr("Delete"), m_templatesBox);
  templateButtons->addWidget(btnSaveTemplate);
  templateButtons->addWidget(btnLoadTemplate);
  templateButtons->addWidget(btnDeleteTemplate);
  templatesLayout->addLayout(templateButtons);

  QSplitter* bottomSplitter = new QSplitter(Qt::Horizontal, this);
  bottomSplitter->setChildrenCollapsible(false);
  bottomSplitter->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
  bottomSplitter->addWidget(m_sendFrameBox);
  bottomSplitter->addWidget(m_templatesBox);
  bottomSplitter->setStretchFactor(0, 1);
  bottomSplitter->setStretchFactor(1, 1);
  bottomLayout->addWidget(bottomSplitter);
  mainLayout->addLayout(bottomLayout);

  connect(m_actConnect, &QAction::triggered, this, &CFrmRawCanSession::connectOrDisconnect);
  connect(m_treeFrames, &QTreeWidget::itemSelectionChanged, this, &CFrmRawCanSession::onFrameSelectionChanged);
  connect(m_treeFrames, &QTreeWidget::itemClicked, this, &CFrmRawCanSession::onFrameItemClicked);
  connect(m_btnSend, &QPushButton::clicked, this, &CFrmRawCanSession::sendFrame);
  connect(m_actClearLog, &QAction::triggered, this, &CFrmRawCanSession::clearLog);
  connect(m_actHelp, &QAction::triggered, this, &CFrmRawCanSession::showHelp);
  connect(m_comboViewMode, qOverload<int>(&QComboBox::currentIndexChanged), this, &CFrmRawCanSession::onViewModeChanged);
  connect(m_actShowIdFilters, &QAction::triggered, this, &CFrmRawCanSession::showIdFiltersDialog);
  connect(m_actToggleSendFrame, &QAction::toggled, this, &CFrmRawCanSession::setSendFrameVisible);
  connect(m_actToggleSavedFrames, &QAction::toggled, this, &CFrmRawCanSession::setSavedFramesVisible);
  connect(m_actPause, &QAction::toggled, this, &CFrmRawCanSession::setPaused);
  connect(m_actSaveCurrentFrame, &QAction::triggered, this, &CFrmRawCanSession::saveCurrentFrameAsTemplate);
  connect(m_actSendSelectedFrame, &QAction::triggered, this, &CFrmRawCanSession::sendSelectedTemplate);
  connect(m_actDeleteSelectedFrame, &QAction::triggered, this, &CFrmRawCanSession::deleteSelectedTemplate);
  connect(m_actClearFrames, &QAction::triggered, this, &CFrmRawCanSession::clearLog);
  connect(m_actLoadFromDisk, &QAction::triggered, this, &CFrmRawCanSession::loadTemplatesFromDisk);
  connect(m_actSaveToDisk, &QAction::triggered, this, &CFrmRawCanSession::saveTemplatesToDisk);
  connect(btnSaveTemplate, &QPushButton::clicked, this, &CFrmRawCanSession::saveCurrentFrameAsTemplate);
  connect(btnLoadTemplate, &QPushButton::clicked, this, &CFrmRawCanSession::sendSelectedTemplate);
  connect(btnDeleteTemplate, &QPushButton::clicked, this, &CFrmRawCanSession::deleteSelectedTemplate);
  connect(m_treeTemplates, &QTreeWidget::itemSelectionChanged, this, &CFrmRawCanSession::onTemplateSelectionChanged);

  addIdFilter();
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::connectOrDisconnect()
{
  if (nullptr != m_canDevice) {
    m_canDevice->disconnectDevice();
    delete m_canDevice;
    m_canDevice = nullptr;
    setConnectedState(false);
    return;
  }

  QString err;
  m_canDevice = createRawCanDevice(m_connObject, err);
  if (nullptr == m_canDevice) {
    QMessageBox::warning(this, tr("VSCP Works"), err, QMessageBox::Ok);
    setConnectedState(false);
    return;
  }
  m_canDevice->setParent(this);

  connect(m_canDevice, &QCanBusDevice::framesReceived, this, &CFrmRawCanSession::processReceivedFrames);
  connect(m_canDevice, &QCanBusDevice::errorOccurred, this, &CFrmRawCanSession::processError);

  if (!m_canDevice->connectDevice() || (QCanBusDevice::ConnectedState != m_canDevice->state() &&
                                         QCanBusDevice::ConnectingState != m_canDevice->state())) {
    QMessageBox::warning(this,
                         tr("VSCP Works"),
                         tr("Failed to connect to interface %1: %2")
                           .arg(m_interfaceName)
                           .arg(m_canDevice->errorString()),
                         QMessageBox::Ok);
    delete m_canDevice;
    m_canDevice = nullptr;
    setConnectedState(false);
    return;
  }

  setConnectedState(true);
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::sendFrame()
{
  if (nullptr == m_canDevice) {
    QMessageBox::warning(this,
                         tr("VSCP Works"),
                         tr("Not connected to a CAN interface."),
                         QMessageBox::Ok);
    return;
  }

  uint32_t frameId = 0;
  if (!parseFrameId(frameId)) {
    return;
  }

  QByteArray payload;
  if (!parsePayload(payload)) {
    return;
  }

  if (!m_chkExtended->isChecked() && (frameId > 0x7FFU)) {
    QMessageBox::warning(this,
                         tr("VSCP Works"),
                         tr("Standard CAN identifiers are limited to 0x7FF."),
                         QMessageBox::Ok);
    return;
  }

  if (m_chkExtended->isChecked() && (frameId > 0x1FFFFFFFU)) {
    QMessageBox::warning(this,
                         tr("VSCP Works"),
                         tr("Extended CAN identifiers are limited to 0x1FFFFFFF."),
                         QMessageBox::Ok);
    return;
  }

  if (m_chkFd->isChecked()) {
    const int size = payload.size();
    const bool validFdSize = (size <= 8) || (size == 12) || (size == 16) || (size == 20) ||
                             (size == 24) || (size == 32) || (size == 48) || (size == 64);
    if (!validFdSize) {
      QMessageBox::warning(this,
                           tr("VSCP Works"),
                           tr("CAN FD payload length must be 0-8, 12, 16, 20, 24, 32, 48 or 64 bytes."),
                           QMessageBox::Ok);
      return;
    }
  }
  else if (payload.size() > 8) {
    QMessageBox::warning(this,
                         tr("VSCP Works"),
                         tr("Standard CAN payload length must be 0-8 bytes."),
                         QMessageBox::Ok);
    return;
  }

  if (m_chkFd->isChecked() && m_chkRemoteRequest->isChecked()) {
    QMessageBox::warning(this,
                         tr("VSCP Works"),
                         tr("Remote request frames are not supported for CAN FD."),
                         QMessageBox::Ok);
    return;
  }

  QCanBusFrame frame(frameId, payload);
  frame.setExtendedFrameFormat(m_chkExtended->isChecked());
  frame.setFlexibleDataRateFormat(m_chkFd->isChecked());
  frame.setBitrateSwitch(m_chkBitrateSwitch->isChecked());
  frame.setErrorStateIndicator(m_chkErrorStateIndicator->isChecked());
  frame.setFrameType(m_chkRemoteRequest->isChecked()
                       ? QCanBusFrame::RemoteRequestFrame
                       : QCanBusFrame::DataFrame);

  if (!m_canDevice->writeFrame(frame)) {
    QMessageBox::warning(this,
                         tr("VSCP Works"),
                         tr("Failed to send frame: %1").arg(m_canDevice->errorString()),
                         QMessageBox::Ok);
    return;
  }

  appendFrame(frame, FrameDirection::Tx);
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::processReceivedFrames()
{
  if (m_paused) {
    return;
  }

  while ((nullptr != m_canDevice) && m_canDevice->framesAvailable()) {
    appendFrame(m_canDevice->readFrame(), FrameDirection::Rx);
  }
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::processError(QCanBusDevice::CanBusError error)
{
  if ((nullptr == m_canDevice) || (QCanBusDevice::NoError == error)) {
    return;
  }

  explorerstyle::setBadge(m_statusLabel,
                          explorerstyle::State::Error,
                          tr("Error: %1").arg(m_canDevice->errorString()));
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::clearLog()
{
  m_frameHistory.clear();
  m_treeFrames->clear();
  m_tableSummary->setRowCount(0);
  updateFrameCounters();
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::showHelp()
{
  const QString link = "https://grodansparadis.github.io/vscp-works-qt/#/rawcan_window";
  QDesktopServices::openUrl(QUrl(link));
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::onViewModeChanged(int index)
{
  m_stackViews->setCurrentIndex(index);
  refreshViews();
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::addIdFilter()
{
  if (nullptr == m_tableIdFilters) {
    return;
  }

  const QSignalBlocker blocker(m_tableIdFilters);

  const int row = m_tableIdFilters->rowCount();
  m_tableIdFilters->insertRow(row);

  QTableWidgetItem* useItem = new QTableWidgetItem;
  useItem->setFlags(useItem->flags() | Qt::ItemIsUserCheckable);
  useItem->setCheckState(Qt::Unchecked);
  m_tableIdFilters->setItem(row, 0, useItem);

  m_tableIdFilters->setItem(row, 1, new QTableWidgetItem("0x000"));
  m_tableIdFilters->setItem(row, 2, new QTableWidgetItem("0x7FF"));

  refreshFilterModelFromTable();
  refreshViews();
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::removeSelectedIdFilter()
{
  if (nullptr == m_tableIdFilters) {
    return;
  }

  const int row = m_tableIdFilters->currentRow();
  if (row < 0) {
    return;
  }

  m_tableIdFilters->removeRow(row);
  refreshFilterModelFromTable();
  refreshViews();
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::onFilterTableChanged(QTableWidgetItem* item)
{
  Q_UNUSED(item);
  refreshFilterModelFromTable();
  refreshViews();
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::showIdFiltersDialog()
{
  if (nullptr != m_idFilterDialog) {
    m_idFilterDialog->raise();
    m_idFilterDialog->activateWindow();
    return;
  }

  QDialog* dialog = new QDialog(this);
  dialog->setAttribute(Qt::WA_DeleteOnClose);
  dialog->setWindowTitle(tr("CAN ID filters"));
  dialog->resize(420, 260);
  m_idFilterDialog = dialog;

  QVBoxLayout* layout = new QVBoxLayout(dialog);
  m_tableIdFilters = new QTableWidget(dialog);
  m_tableIdFilters->setColumnCount(3);
  m_tableIdFilters->setHorizontalHeaderLabels(QStringList() << tr("Use") << tr("From ID") << tr("To ID"));
  m_tableIdFilters->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
  m_tableIdFilters->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
  m_tableIdFilters->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
  m_tableIdFilters->setSelectionBehavior(QAbstractItemView::SelectRows);
  m_tableIdFilters->setAlternatingRowColors(true);
  layout->addWidget(m_tableIdFilters);

  QHBoxLayout* buttonsLayout = new QHBoxLayout;
  m_btnAddFilter = new QPushButton(tr("Add range"), dialog);
  m_btnRemoveFilter = new QPushButton(tr("Remove selected"), dialog);
  QPushButton* btnClose = new QPushButton(tr("Close"), dialog);
  buttonsLayout->addWidget(m_btnAddFilter);
  buttonsLayout->addWidget(m_btnRemoveFilter);
  buttonsLayout->addStretch(1);
  buttonsLayout->addWidget(btnClose);
  layout->addLayout(buttonsLayout);

  connect(m_btnAddFilter, &QPushButton::clicked, this, &CFrmRawCanSession::addIdFilter);
  connect(m_btnRemoveFilter, &QPushButton::clicked, this, &CFrmRawCanSession::removeSelectedIdFilter);
  connect(m_tableIdFilters, &QTableWidget::itemChanged, this, &CFrmRawCanSession::onFilterTableChanged);
  connect(btnClose, &QPushButton::clicked, dialog, &QDialog::accept);
  connect(dialog, &QDialog::finished, this, [this, dialog](int) {
    if (m_idFilterDialog == dialog) {
      refreshFilterModelFromTable();
      refreshViews();
      m_idFilterDialog = nullptr;
      m_tableIdFilters = nullptr;
      m_btnAddFilter = nullptr;
      m_btnRemoveFilter = nullptr;
    }
  });

  populateFilterTableFromModel();
  if (m_tableIdFilters->rowCount() == 0) {
    addIdFilter();
  }
  dialog->show();
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::setSendFrameVisible(bool visible)
{
  if (nullptr != m_sendFrameBox) {
    m_sendFrameBox->setVisible(visible);
  }
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::setSavedFramesVisible(bool visible)
{
  if (nullptr != m_templatesBox) {
    m_templatesBox->setVisible(visible);
  }
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::appendFrame(const QCanBusFrame& frame, FrameDirection direction)
{
  FrameRecord rec;
  rec.timestamp = QDateTime::currentDateTime();
  rec.direction = direction;
  rec.frame     = frame;
  m_frameHistory.push_back(rec);

  refreshViews();
}

void
CFrmRawCanSession::saveCurrentFrameAsTemplate()
{
  bool ok = false;
  QString name = QInputDialog::getText(this,
                                        tr("Save frame"),
                                        tr("Template name"),
                                        QLineEdit::Normal,
                                        QString(),
                                        &ok);
  if (!ok || name.trimmed().isEmpty()) {
    return;
  }

  SavedFrameTemplate templateItem;
  templateItem.name = name.trimmed();
  templateItem.frameId = m_editFrameId->text().trimmed();
  templateItem.payload = m_editPayload->text().trimmed();
  templateItem.extended = m_chkExtended->isChecked();
  templateItem.fd = m_chkFd->isChecked();
  templateItem.bitrateSwitch = m_chkBitrateSwitch->isChecked();
  templateItem.errorStateIndicator = m_chkErrorStateIndicator->isChecked();
  templateItem.remoteRequest = m_chkRemoteRequest->isChecked();

  m_savedTemplates.push_back(templateItem);
  refreshTemplatesView();
  saveTemplatesToDisk();
}

void
CFrmRawCanSession::deleteSelectedTemplate()
{
  const auto selectedItems = m_treeTemplates->selectedItems();
  if (selectedItems.isEmpty()) {
    return;
  }

  const int selectedIndex = m_treeTemplates->indexOfTopLevelItem(selectedItems.first());
  if (selectedIndex < 0) {
    return;
  }

  m_savedTemplates.removeAt(selectedIndex);
  refreshTemplatesView();
  saveTemplatesToDisk();
}

void
CFrmRawCanSession::clearTemplates()
{
  m_savedTemplates.clear();
  refreshTemplatesView();
  saveTemplatesToDisk();
}

void
CFrmRawCanSession::sendSelectedTemplate()
{
  const auto selectedItems = m_treeTemplates->selectedItems();
  if (selectedItems.isEmpty()) {
    return;
  }

  const int index = m_treeTemplates->indexOfTopLevelItem(selectedItems.first());
  if (index < 0 || index >= m_savedTemplates.size()) {
    return;
  }

  applyTemplateToInputs(m_savedTemplates.at(index));
  sendFrame();
}

void
CFrmRawCanSession::loadTemplatesFromDisk()
{
  const QString settingsKey = QStringLiteral("rawcan/templates/%1").arg(m_templateKey.isEmpty() ? QStringLiteral("default") : m_templateKey);
  QSettings settings;
  const int count = settings.value(settingsKey + "/count", 0).toInt();
  m_savedTemplates.clear();
  for (int i = 0; i < count; ++i) {
    SavedFrameTemplate item;
    item.name = settings.value(QStringLiteral("%1/%2/name").arg(settingsKey).arg(i), QString()).toString();
    item.frameId = settings.value(QStringLiteral("%1/%2/frameId").arg(settingsKey).arg(i), QString()).toString();
    item.payload = settings.value(QStringLiteral("%1/%2/payload").arg(settingsKey).arg(i), QString()).toString();
    item.extended = settings.value(QStringLiteral("%1/%2/extended").arg(settingsKey).arg(i), false).toBool();
    item.fd = settings.value(QStringLiteral("%1/%2/fd").arg(settingsKey).arg(i), false).toBool();
    item.bitrateSwitch = settings.value(QStringLiteral("%1/%2/bitrateSwitch").arg(settingsKey).arg(i), false).toBool();
    item.errorStateIndicator = settings.value(QStringLiteral("%1/%2/errorStateIndicator").arg(settingsKey).arg(i), false).toBool();
    item.remoteRequest = settings.value(QStringLiteral("%1/%2/remoteRequest").arg(settingsKey).arg(i), false).toBool();
    if (!item.name.isEmpty()) {
      m_savedTemplates.push_back(item);
    }
  }
  refreshTemplatesView();
}

void
CFrmRawCanSession::saveTemplatesToDisk()
{
  const QString settingsKey = QStringLiteral("rawcan/templates/%1").arg(m_templateKey.isEmpty() ? QStringLiteral("default") : m_templateKey);
  QSettings settings;
  settings.remove(settingsKey);
  settings.setValue(settingsKey + "/count", m_savedTemplates.size());
  for (int i = 0; i < m_savedTemplates.size(); ++i) {
    const SavedFrameTemplate& item = m_savedTemplates.at(i);
    settings.setValue(QStringLiteral("%1/%2/name").arg(settingsKey).arg(i), item.name);
    settings.setValue(QStringLiteral("%1/%2/frameId").arg(settingsKey).arg(i), item.frameId);
    settings.setValue(QStringLiteral("%1/%2/payload").arg(settingsKey).arg(i), item.payload);
    settings.setValue(QStringLiteral("%1/%2/extended").arg(settingsKey).arg(i), item.extended);
    settings.setValue(QStringLiteral("%1/%2/fd").arg(settingsKey).arg(i), item.fd);
    settings.setValue(QStringLiteral("%1/%2/bitrateSwitch").arg(settingsKey).arg(i), item.bitrateSwitch);
    settings.setValue(QStringLiteral("%1/%2/errorStateIndicator").arg(settingsKey).arg(i), item.errorStateIndicator);
    settings.setValue(QStringLiteral("%1/%2/remoteRequest").arg(settingsKey).arg(i), item.remoteRequest);
  }
}

void
CFrmRawCanSession::refreshTemplatesView()
{
  m_treeTemplates->clear();
  for (const SavedFrameTemplate& item : m_savedTemplates) {
    QTreeWidgetItem* treeItem = new QTreeWidgetItem(m_treeTemplates);
    treeItem->setText(0, item.name);
    treeItem->setText(1, QStringLiteral("%1 %2").arg(item.frameId).arg(item.payload));
    treeItem->setToolTip(0, tr("ID: %1\nPayload: %2").arg(item.frameId).arg(item.payload));
  }
}

void
CFrmRawCanSession::applyTemplateToInputs(const SavedFrameTemplate& templateItem)
{
  m_editFrameId->setText(templateItem.frameId);
  m_editPayload->setText(templateItem.payload);
  m_chkExtended->setChecked(templateItem.extended);
  m_chkFd->setChecked(templateItem.fd);
  m_chkBitrateSwitch->setChecked(templateItem.bitrateSwitch);
  m_chkErrorStateIndicator->setChecked(templateItem.errorStateIndicator);
  m_chkRemoteRequest->setChecked(templateItem.remoteRequest);
}

void
CFrmRawCanSession::onTemplateSelectionChanged()
{
  const auto selectedItems = m_treeTemplates->selectedItems();
  if (selectedItems.isEmpty()) {
    return;
  }

  const int index = m_treeTemplates->indexOfTopLevelItem(selectedItems.first());
  if (index < 0 || index >= m_savedTemplates.size()) {
    return;
  }

  applyTemplateToInputs(m_savedTemplates.at(index));
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::refreshViews()
{
  updateFrameCounters();
  if (m_stackViews->currentWidget() == m_treeFrames) {
    refreshFrameView();
  }
  else {
    refreshSummaryView();
  }
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::refreshFrameView()
{
  const int previousTopIndex = m_treeFrames->topLevelItemCount();
  m_treeFrames->clear();

  const QFont monoFont = explorerstyle::monospaceFont();
  int visibleIndex = 0;
  for (const FrameRecord& rec : m_frameHistory) {
    if (!isFrameVisibleByFilter(rec.frame)) {
      continue;
    }

    const QString frameTypeText = (QCanBusFrame::RemoteRequestFrame == rec.frame.frameType())
                                    ? tr("Remote")
                                    : tr("Data");
    const QString payloadPreview = formatPayload(rec.frame.payload());
    const QString compactPayload = (payloadPreview.size() > 64) ? payloadPreview.left(64) + QStringLiteral("…") : payloadPreview;
    const QString mainRowText = tr("%1 %2 | %3 | %4 | DLC %5 | %6")
                                  .arg(directionText(rec.direction))
                                  .arg(rec.timestamp.toString(QStringLiteral("yyyy-MM-dd hh:mm:ss.zzz")))
                                  .arg(frameTypeText)
                                  .arg(rec.frame.hasExtendedFrameFormat() ? tr("EXT") : tr("STD"))
                                  .arg(rec.frame.payload().size())
                                  .arg(compactPayload.isEmpty() ? tr("<empty>") : compactPayload);

    QTreeWidgetItem* frameItem = new QTreeWidgetItem(m_treeFrames);
    const QString idText = formatId(rec.frame.frameId(), rec.frame.hasExtendedFrameFormat());
    frameItem->setData(0, Qt::UserRole, visibleIndex);
    frameItem->setText(0, rec.timestamp.toString(QStringLiteral("hh:mm:ss.zzz")));
    frameItem->setText(1, directionText(rec.direction));
    frameItem->setText(2, idText);
    frameItem->setText(3, QString::number(rec.frame.payload().size()));
    frameItem->setText(4, compactPayload);
    frameItem->setText(5, QStringLiteral("%1 %2").arg(rec.frame.hasExtendedFrameFormat() ? tr("EXT") : tr("STD"), frameTypeText));
    frameItem->setFont(0, monoFont);
    frameItem->setFont(2, monoFont);
    frameItem->setFont(4, monoFont);
    frameItem->setForeground(0, QColor(m_darkTheme ? "#a3a3a3" : "#737373"));
    frameItem->setForeground(1, FrameDirection::Tx == rec.direction ? QColor(m_darkTheme ? "#67e8f9" : "#0e7490") : QColor(m_darkTheme ? "#86efac" : "#15803d"));
    frameItem->setForeground(5, QColor(m_darkTheme ? "#a3a3a3" : "#737373"));
    frameItem->setToolTip(0, tr("Frame ID: %1\nPayload: %2\nFlags: %3")
                                 .arg(idText)
                                 .arg(formatPayload(rec.frame.payload()))
                                 .arg(frameFlagsToString(rec.frame)));

    ++visibleIndex;
  }

  if (m_treeFrames->selectedItems().isEmpty() && (m_treeFrames->topLevelItemCount() > 0)) {
    const int lastRow = m_treeFrames->topLevelItemCount() - 1;
    m_treeFrames->scrollToItem(m_treeFrames->topLevelItem(lastRow), QAbstractItemView::PositionAtBottom);
  }

  updateStatusLabel();
}

void
CFrmRawCanSession::updateFrameCounters()
{
  int stdCount = 0, extCount = 0, txCount = 0, errCount = 0;
  for (const FrameRecord& rec : m_frameHistory) {
    if (!isFrameVisibleByFilter(rec.frame)) {
      continue;
    }
    if (rec.direction == FrameDirection::Tx) {
      ++txCount;
    }
    if (QCanBusFrame::ErrorFrame == rec.frame.frameType()) {
      ++errCount;
    }
    else if (rec.frame.hasExtendedFrameFormat()) {
      ++extCount;
    }
    else {
      ++stdCount;
    }
  }

  m_countersLabel->setText(
    QStringLiteral("<span style='color:%5'><b>STD</b></span> %1 &nbsp;"
                   "<span style='color:%6'><b>EXT</b></span> %2 &nbsp;"
                   "<span style='color:%7'><b>TX</b></span> %3 &nbsp;"
                   "<span style='color:%8'><b>ERR</b></span> %4")
      .arg(stdCount).arg(extCount).arg(txCount).arg(errCount)
      .arg(m_darkTheme ? "#86efac" : "#15803d", m_darkTheme ? "#fbbf24" : "#b45309",
           m_darkTheme ? "#67e8f9" : "#0e7490", m_darkTheme ? "#fca5a5" : "#b91c1c"));
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::refreshSummaryView()
{
  struct SummaryData {
    bool extended;
    uint32_t id;
    int receivedCount;
    qint64 lastGapMs;
    qint64 sumGapMs;
    int gapCount;
    bool hasPrevious;
    QDateTime previousTs;
    QByteArray lastPayload;
  };

  m_tableSummary->setRowCount(0);
  QMap<QString, SummaryData> summaryMap;

  for (const FrameRecord& rec : m_frameHistory) {
    if (FrameDirection::Rx != rec.direction) {
      continue;
    }
    if (!isFrameVisibleByFilter(rec.frame)) {
      continue;
    }

    const bool extended = rec.frame.hasExtendedFrameFormat();
    const uint32_t id   = rec.frame.frameId();
    const QString key   = QString("%1:%2").arg(extended ? "E" : "S").arg(id);

    if (!summaryMap.contains(key)) {
      SummaryData data;
      data.extended     = extended;
      data.id           = id;
      data.receivedCount = 0;
      data.lastGapMs    = -1;
      data.sumGapMs     = 0;
      data.gapCount     = 0;
      data.hasPrevious  = false;
      data.lastPayload  = rec.frame.payload();
      summaryMap.insert(key, data);
    }

    SummaryData data = summaryMap.value(key);
    data.receivedCount++;
    data.lastPayload = rec.frame.payload();

    if (data.hasPrevious) {
      const qint64 gap = data.previousTs.msecsTo(rec.timestamp);
      data.lastGapMs   = gap;
      data.sumGapMs += gap;
      data.gapCount++;
    }

    data.hasPrevious = true;
    data.previousTs  = rec.timestamp;

    summaryMap.insert(key, data);
  }

  for (auto it = summaryMap.constBegin(); it != summaryMap.constEnd(); ++it) {
    const SummaryData data = it.value();
    const int row          = m_tableSummary->rowCount();
    m_tableSummary->insertRow(row);

    const QString avgGap =
      (data.gapCount > 0) ? QString::number(static_cast<double>(data.sumGapMs) / data.gapCount, 'f', 1) : "-";

    m_tableSummary->setItem(row, 0, new QTableWidgetItem(formatId(data.id, data.extended)));
    m_tableSummary->setItem(row, 1, new QTableWidgetItem(QString::number(data.receivedCount)));
    m_tableSummary->setItem(row, 2, new QTableWidgetItem((data.lastGapMs >= 0) ? QString::number(data.lastGapMs) : "-"));
    m_tableSummary->setItem(row, 3, new QTableWidgetItem(avgGap));
    m_tableSummary->setItem(row, 4, new QTableWidgetItem(formatPayload(data.lastPayload)));
    m_tableSummary->item(row, 0)->setFont(explorerstyle::monospaceFont());
    m_tableSummary->item(row, 4)->setFont(explorerstyle::monospaceFont());
  }
}

// ----------------------------------------------------------------------------

QString
CFrmRawCanSession::directionText(FrameDirection direction) const
{
  switch (direction) {
    case FrameDirection::Tx:
      return tr("TX");
    case FrameDirection::Rx:
      return tr("RX");
    default:
      return tr("?");
  }
}

// ----------------------------------------------------------------------------

QColor
CFrmRawCanSession::rowBackgroundColorForDirection(FrameDirection direction) const
{
  if (FrameDirection::Tx == direction) {
    return QColor(235, 244, 255);
  }
  if (FrameDirection::Rx == direction) {
    return QColor(236, 248, 236);
  }

  return QColor(Qt::white);
}

// ----------------------------------------------------------------------------

QColor
CFrmRawCanSession::rowForegroundColorForDirection(FrameDirection direction) const
{
  if (FrameDirection::Tx == direction) {
    return QColor(13, 71, 161);
  }
  if (FrameDirection::Rx == direction) {
    return QColor(27, 94, 32);
  }

  return QColor(Qt::black);
}

// ----------------------------------------------------------------------------

QColor
CFrmRawCanSession::frameTypeBackgroundColor(const QCanBusFrame& frame) const
{
  if (QCanBusFrame::RemoteRequestFrame == frame.frameType()) {
    return QColor(243, 229, 245);
  }
  if (frame.hasErrorStateIndicator()) {
    return QColor(255, 235, 238);
  }
  if (frame.hasBitrateSwitch()) {
    return QColor(224, 247, 250);
  }
  if (frame.hasFlexibleDataRateFormat()) {
    return QColor(227, 242, 253);
  }

  return QColor(250, 250, 250);
}

// ----------------------------------------------------------------------------

QColor
CFrmRawCanSession::frameTypeForegroundColor(const QCanBusFrame& frame) const
{
  if (QCanBusFrame::RemoteRequestFrame == frame.frameType()) {
    return QColor(74, 20, 140);
  }
  if (frame.hasErrorStateIndicator()) {
    return QColor(183, 28, 28);
  }
  if (frame.hasBitrateSwitch()) {
    return QColor(0, 96, 100);
  }
  if (frame.hasFlexibleDataRateFormat()) {
    return QColor(13, 71, 161);
  }

  return QColor(33, 33, 33);
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::refreshFilterModelFromTable()
{
  if (nullptr == m_tableIdFilters) {
    return;
  }

  m_idFilters.clear();

  for (int row = 0; row < m_tableIdFilters->rowCount(); ++row) {
    QTableWidgetItem* useItem  = m_tableIdFilters->item(row, 0);
    QTableWidgetItem* fromItem = m_tableIdFilters->item(row, 1);
    QTableWidgetItem* toItem   = m_tableIdFilters->item(row, 2);
    if ((nullptr == useItem) || (nullptr == fromItem) || (nullptr == toItem)) {
      continue;
    }

    uint32_t idFrom = 0;
    uint32_t idTo   = 0;
    if (!parseIdValue(fromItem->text(), idFrom) || !parseIdValue(toItem->text(), idTo)) {
      continue;
    }
    if (idFrom > idTo) {
      continue;
    }

    IdFilterRange r;
    r.enabled = (Qt::Checked == useItem->checkState());
    r.idFrom  = idFrom;
    r.idTo    = idTo;
    m_idFilters.push_back(r);
  }
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::populateFilterTableFromModel()
{
  if (nullptr == m_tableIdFilters) {
    return;
  }

  const QSignalBlocker blocker(m_tableIdFilters);
  m_tableIdFilters->setRowCount(0);

  for (const IdFilterRange& filter : m_idFilters) {
    const int row = m_tableIdFilters->rowCount();
    m_tableIdFilters->insertRow(row);

    QTableWidgetItem* useItem = new QTableWidgetItem;
    useItem->setFlags(useItem->flags() | Qt::ItemIsUserCheckable);
    useItem->setCheckState(filter.enabled ? Qt::Checked : Qt::Unchecked);
    m_tableIdFilters->setItem(row, 0, useItem);

    m_tableIdFilters->setItem(row, 1, new QTableWidgetItem(QString("0x%1").arg(filter.idFrom, 3, 16, QChar('0')).toUpper()));
    m_tableIdFilters->setItem(row, 2, new QTableWidgetItem(QString("0x%1").arg(filter.idTo, 3, 16, QChar('0')).toUpper()));
  }
}

// ----------------------------------------------------------------------------

bool
CFrmRawCanSession::isFrameVisibleByFilter(const QCanBusFrame& frame) const
{
  bool hasEnabledFilter = false;
  for (const IdFilterRange& r : m_idFilters) {
    if (!r.enabled) {
      continue;
    }
    hasEnabledFilter = true;
    if ((frame.frameId() >= r.idFrom) && (frame.frameId() <= r.idTo)) {
      return true;
    }
  }

  return !hasEnabledFilter;
}

// ----------------------------------------------------------------------------

QString
CFrmRawCanSession::formatId(uint32_t id, bool extended) const
{
  return extended ? QString("0x%1").arg(id, 8, 16, QChar('0')).toUpper() : QString("0x%1").arg(id, 3, 16, QChar('0')).toUpper();
}

// ----------------------------------------------------------------------------

bool
CFrmRawCanSession::parseIdValue(const QString& value, uint32_t& id) const
{
  QString str = value.trimmed();
  if (str.isEmpty()) {
    return false;
  }

  int base = 10;
  if (str.startsWith("0x", Qt::CaseInsensitive)) {
    str  = str.mid(2);
    base = 16;
  }
  else if (str.startsWith("0b", Qt::CaseInsensitive)) {
    str  = str.mid(2);
    base = 2;
  }
  else if (str.startsWith("0o", Qt::CaseInsensitive)) {
    str  = str.mid(2);
    base = 8;
  }

  bool ok            = false;
  const uint64_t val = str.toULongLong(&ok, base);
  if (!ok || (val > 0x1FFFFFFFU)) {
    return false;
  }

  id = static_cast<uint32_t>(val);
  return true;
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::updateStatusLabel()
{
  QString text;
  explorerstyle::State state = explorerstyle::State::Disconnected;
  if (nullptr != m_canDevice) {
    text  = m_paused ? tr("Paused - %1").arg(m_interfaceName) : tr("Connected - %1").arg(m_interfaceName);
    state = m_paused ? explorerstyle::State::Paused : explorerstyle::State::Connected;
  }
  else {
    text = tr("Disconnected");
  }

  if ((nullptr != m_treeFrames) && (m_treeFrames->selectedItems().size() >= 2)) {
    QList<QTreeWidgetItem*> selectedItems = m_treeFrames->selectedItems();
    QVector<qint64> selectedIndices;
    selectedIndices.reserve(selectedItems.size());
    for (QTreeWidgetItem* item : selectedItems) {
      const QVariant indexData = item->data(0, Qt::UserRole);
      const int index = indexData.isValid() ? indexData.toInt() : -1;
      if (index >= 0 && index < m_frameHistory.size()) {
        selectedIndices.push_back(index);
      }
    }

    if (selectedIndices.size() >= 2) {
      std::sort(selectedIndices.begin(), selectedIndices.end());
      const qint64 firstIndex = selectedIndices.first();
      const qint64 lastIndex = selectedIndices.last();
      const qint64 deltaUs = qAbs(m_frameHistory.at(firstIndex).timestamp.msecsTo(m_frameHistory.at(lastIndex).timestamp)) * 1000;
      text = tr("%1 | Δt %2 µs").arg(text).arg(deltaUs);
    }
  }

  explorerstyle::setBadge(m_statusLabel, state, text);
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::setConnectedState(bool connected)
{
  Q_UNUSED(connected);
  m_btnSend->setEnabled(nullptr != m_canDevice);
  m_actConnect->setText(nullptr != m_canDevice ? tr("Disconnect") : tr("Connect"));
  updateStatusLabel();
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::setPaused(bool paused)
{
  m_paused = paused;
  if (nullptr != m_actPause) {
    m_actPause->setText(paused ? tr("Resume") : tr("Pause"));
    m_actPause->setChecked(paused);
  }
  setConnectedState(nullptr != m_canDevice);
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::onFrameSelectionChanged()
{
  const bool hasSelection = !m_treeFrames->selectedItems().isEmpty();
  const bool shouldPause = hasSelection;
  if (m_paused != shouldPause) {
    setPaused(shouldPause);
  }
  else {
    updateStatusLabel();
  }
}

// ----------------------------------------------------------------------------

void
CFrmRawCanSession::onFrameItemClicked(QTreeWidgetItem* item, int column)
{
  Q_UNUSED(column);
  if (nullptr == item) {
    m_lastClickedFrameItem = nullptr;
    return;
  }

  const QList<QTreeWidgetItem*> selectedItems = m_treeFrames->selectedItems();
  const bool sameItemClickedAgain = (m_lastClickedFrameItem == item);
  const bool isAlreadySelected = selectedItems.contains(item) && (selectedItems.size() == 1);
  m_lastClickedFrameItem = item;

  if (sameItemClickedAgain && isAlreadySelected) {
    m_treeFrames->clearSelection();
  }
}

// ----------------------------------------------------------------------------

bool
CFrmRawCanSession::parseFrameId(uint32_t& id)
{
  const QString str = m_editFrameId->text().trimmed();
  if (str.isEmpty()) {
    QMessageBox::warning(this, tr("VSCP Works"), tr("Frame ID is required."), QMessageBox::Ok);
    return false;
  }

  if (!parseIdValue(str, id)) {
    QMessageBox::warning(this,
                         tr("VSCP Works"),
                         tr("Frame ID is not a valid number."),
                         QMessageBox::Ok);
    return false;
  }
  return true;
}

// ----------------------------------------------------------------------------

bool
CFrmRawCanSession::parsePayload(QByteArray& payload)
{
  auto parseByteToken = [](const QString& input, uint32_t& value) -> bool {
    QString token = input.trimmed();
    if (token.isEmpty()) {
      return false;
    }

    int base = 10;
    if (token.startsWith("0x", Qt::CaseInsensitive)) {
      token = token.mid(2);
      base  = 16;
    }
    else if (token.startsWith("0o", Qt::CaseInsensitive)) {
      token = token.mid(2);
      base  = 8;
    }
    else if (token.startsWith("0b", Qt::CaseInsensitive) || token.startsWith("ob", Qt::CaseInsensitive)) {
      token = token.mid(2);
      base  = 2;
    }

    bool ok            = false;
    const uint64_t val = token.toULongLong(&ok, base);
    if (!ok || (val > 0xFFU)) {
      return false;
    }

    value = static_cast<uint32_t>(val);
    return true;
  };

  payload.clear();
  QString str = m_editPayload->text().trimmed();
  if (str.isEmpty()) {
    return true;
  }

  if (str.contains(",")) {
    const QStringList parts = str.split(",", Qt::SkipEmptyParts);
    for (const QString& part : parts) {
      uint32_t value = 0;
      if (!parseByteToken(part, value)) {
        QMessageBox::warning(this,
                             tr("VSCP Works"),
                             tr("Payload contains invalid comma-separated value: %1").arg(part.trimmed()),
                             QMessageBox::Ok);
        return false;
      }
      payload.append(static_cast<char>(value));
    }
    return true;
  }

  str.replace(",", " ");
  str.replace("-", " ");
  const QStringList parts = str.split(" ", Qt::SkipEmptyParts);

  if (parts.size() > 1) {
    for (const QString& part : parts) {
      bool ok      = false;
      const int bt = part.toInt(&ok, 16);
      if (!ok || bt < 0 || bt > 255) {
        QMessageBox::warning(this,
                             tr("VSCP Works"),
                             tr("Payload contains invalid hex byte: %1").arg(part),
                             QMessageBox::Ok);
        return false;
      }
      payload.append(static_cast<char>(bt));
    }
    return true;
  }

  str.remove("0x");
  str.remove("0X");
  str.remove(" ");

  if (str.length() % 2) {
    QMessageBox::warning(this,
                         tr("VSCP Works"),
                         tr("Payload must contain an even number of hex digits."),
                         QMessageBox::Ok);
    return false;
  }

  const QByteArray data = QByteArray::fromHex(str.toLatin1());
  if ((str.length() > 0) && data.isEmpty()) {
    QMessageBox::warning(this,
                         tr("VSCP Works"),
                         tr("Failed to parse payload as hexadecimal data."),
                         QMessageBox::Ok);
    return false;
  }

  payload = data;
  return true;
}

// ----------------------------------------------------------------------------

QString
CFrmRawCanSession::formatPayload(const QByteArray& payload) const
{
  return QString(payload.toHex(' ')).toUpper();
}

// ----------------------------------------------------------------------------

QString
CFrmRawCanSession::frameFlagsToString(const QCanBusFrame& frame) const
{
  QStringList flags;
  if (frame.hasFlexibleDataRateFormat()) {
    flags << tr("FD");
  }
  if (frame.hasBitrateSwitch()) {
    flags << tr("BRS");
  }
  if (frame.hasErrorStateIndicator()) {
    flags << tr("ESI");
  }
  return flags.join("|");
}

