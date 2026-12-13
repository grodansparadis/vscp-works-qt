// cdlgconnsettingsrawcan.cpp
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
#include <pch.h>
#endif

#include "cdlgconnsettingsrawcan.h"
#include "cdlgconnsettingscanal.h"

#include <vscp-client-base.h>

#include <QCanBus>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QIntValidator>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

namespace {

using rawcan::IF_CANAL;
using rawcan::IF_QTCAN;

/// Default Qt CAN bus plugin for a new connection
QString
defaultPlugin(const QStringList& plugins)
{
#if defined(Q_OS_LINUX)
  const QStringList preferred = { "socketcan", "peakcan", "virtualcan" };
#elif defined(Q_OS_WIN)
  const QStringList preferred = { "peakcan", "vectorcan", "systeccan", "tinycan", "virtualcan" };
#else
  const QStringList preferred = { "peakcan", "virtualcan" };
#endif
  for (const QString& name : preferred) {
    if (plugins.contains(name)) {
      return name;
    }
  }
  return plugins.isEmpty() ? QString() : plugins.first();
}

/// Bit rate combo: 0 is "keep the interface's setting"
void
fillBitrates(QComboBox* combo, const QList<int>& rates, const QString& keepText)
{
  combo->setEditable(true);
  combo->setValidator(new QIntValidator(0, 20000000, combo));
  combo->addItem(keepText, 0);
  for (int rate : rates) {
    combo->addItem(QString::number(rate), rate);
  }
}

int
bitrate(const QComboBox* combo)
{
  const int idx = combo->currentIndex();
  if ((idx >= 0) && (combo->currentText() == combo->itemText(idx))) {
    return combo->itemData(idx).toInt();
  }
  return combo->currentText().trimmed().toInt();
}

void
setBitrate(QComboBox* combo, int rate)
{
  const int idx = combo->findData(rate);
  if (idx >= 0) {
    combo->setCurrentIndex(idx);
  }
  else {
    combo->setEditText(QString::number(rate));
  }
}

/// Flags as typed: decimal or 0x hex
bool
parseFlags(const QString& text, uint32_t& flags)
{
  const QString t = text.trimmed();
  if (t.isEmpty()) {
    flags = 0;
    return true;
  }
  bool ok = false;
  const qulonglong value = t.startsWith("0x", Qt::CaseInsensitive) ? t.mid(2).toULongLong(&ok, 16) : t.toULongLong(&ok, 10);
  if (!ok || (value > 0xFFFFFFFFULL)) {
    return false;
  }
  flags = static_cast<uint32_t>(value);
  return true;
}

} // namespace

///////////////////////////////////////////////////////////////////////////////
// CDlgConnSettingsRawCan
//

CDlgConnSettingsRawCan::CDlgConnSettingsRawCan(QWidget* parent)
  : QDialog(parent)
{
  setWindowTitle(tr("Raw CAN connection"));

  m_editName = new QLineEdit(this);

  m_comboInterface = new QComboBox(this);
  m_comboInterface->addItem(tr("Qt CAN bus plugin"), QString::fromLatin1(IF_QTCAN));
  m_comboInterface->addItem(tr("CANAL driver"), QString::fromLatin1(IF_CANAL));
  m_comboInterface->setToolTip(tr("A Qt CAN bus plugin (SocketCAN, PEAK, SYS TEC, Tiny-CAN, Vector, virtual CAN...) "
                                  "or a CANAL (VSCP Level I) driver"));

  // --- Qt CAN bus plugin ---------------------------------------------------

  m_comboPlugin = new QComboBox(this);
  for (const QString& plugin : QCanBus::instance()->plugins()) {
    m_comboPlugin->addItem(plugin, plugin);
  }
  m_comboPlugin->setToolTip(tr("The Qt CAN bus plugins found in this installation"));

  m_comboDevice = new QComboBox(this);
  m_comboDevice->setEditable(true);
  m_comboDevice->setMinimumContentsLength(24);
  QPushButton* btnRefresh = new QPushButton(tr("Refresh"), this);
  btnRefresh->setToolTip(tr("Look for interfaces again"));
  connect(btnRefresh, &QPushButton::clicked, this, &CDlgConnSettingsRawCan::refreshDevices);
  QHBoxLayout* deviceRow = new QHBoxLayout;
  deviceRow->addWidget(m_comboDevice, 1);
  deviceRow->addWidget(btnRefresh);

  m_labelHint = new QLabel(this);
  m_labelHint->setWordWrap(true);

  m_comboBitrate = new QComboBox(this);
  fillBitrates(m_comboBitrate,
               { 10000, 20000, 50000, 100000, 125000, 250000, 500000, 800000, 1000000 },
               tr("Interface setting"));
  m_comboBitrate->setToolTip(tr("Nominal bit rate in bit/s. \"Interface setting\" leaves the bit rate as it is "
                                "(for SocketCAN set it with \"ip link\")."));

  m_chkCanFd = new QCheckBox(tr("CAN FD"), this);
  m_chkCanFd->setToolTip(tr("Send and receive CAN FD frames (the interface must support CAN FD)"));

  m_comboDataBitrate = new QComboBox(this);
  fillBitrates(m_comboDataBitrate, { 1000000, 2000000, 4000000, 5000000, 8000000, 10000000 }, tr("Interface setting"));
  m_comboDataBitrate->setToolTip(tr("CAN FD data phase bit rate in bit/s"));
  connect(m_chkCanFd, &QCheckBox::toggled, m_comboDataBitrate, &QWidget::setEnabled);
  m_comboDataBitrate->setEnabled(false);

  m_chkReceiveOwn = new QCheckBox(tr("Receive own frames"), this);
  m_chkReceiveOwn->setToolTip(tr("Frames sent from this window also come back as received frames"));

  QWidget* pageQt      = new QWidget(this);
  QFormLayout* formQt  = new QFormLayout(pageQt);
  formQt->setContentsMargins(0, 0, 0, 0);
  formQt->addRow(tr("Plugin:"), m_comboPlugin);
  formQt->addRow(tr("Interface:"), deviceRow);
  formQt->addRow(QString(), m_labelHint);
  formQt->addRow(tr("Bit rate:"), m_comboBitrate);
  formQt->addRow(QString(), m_chkCanFd);
  formQt->addRow(tr("Data bit rate:"), m_comboDataBitrate);
  formQt->addRow(QString(), m_chkReceiveOwn);

  // --- CANAL driver ----------------------------------------------------------

  m_editPath = new QLineEdit(this);
  m_editPath->setToolTip(tr("Path to the CANAL driver (.dll on Windows, .so on Linux, .dylib on macOS)"));
  QPushButton* btnBrowse = new QPushButton(tr("Browse..."), this);
  connect(btnBrowse, &QPushButton::clicked, this, &CDlgConnSettingsRawCan::browseDriver);
  QHBoxLayout* pathRow = new QHBoxLayout;
  pathRow->addWidget(m_editPath, 1);
  pathRow->addWidget(btnBrowse);

  m_editConfig = new QLineEdit(this);
  m_editConfig->setToolTip(tr("Configuration string for the driver (see the driver's documentation)"));

  m_editFlags = new QLineEdit(this);
  m_editFlags->setToolTip(tr("Driver flags, decimal or hex (0x...)"));
  m_editFlags->setText("0");

  QPushButton* btnCanal = new QPushButton(tr("Driver settings, test and wizard..."), this);
  btnCanal->setToolTip(tr("Open the CANAL driver dialog: test the driver and set the configuration "
                          "string and flags with the driver's wizard"));
  connect(btnCanal, &QPushButton::clicked, this, &CDlgConnSettingsRawCan::canalSettings);

  QWidget* pageCanal       = new QWidget(this);
  QFormLayout* formCanal   = new QFormLayout(pageCanal);
  formCanal->setContentsMargins(0, 0, 0, 0);
  formCanal->addRow(tr("Driver:"), pathRow);
  formCanal->addRow(tr("Configuration:"), m_editConfig);
  formCanal->addRow(tr("Flags:"), m_editFlags);
  formCanal->addRow(QString(), btnCanal);

  m_stack = new QStackedWidget(this);
  m_stack->addWidget(pageQt);
  m_stack->addWidget(pageCanal);

  QGroupBox* ifBox      = new QGroupBox(tr("CAN interface"), this);
  QVBoxLayout* ifLayout = new QVBoxLayout(ifBox);
  QFormLayout* ifForm   = new QFormLayout;
  ifForm->addRow(tr("Use:"), m_comboInterface);
  ifLayout->addLayout(ifForm);
  ifLayout->addWidget(m_stack);

  QFormLayout* nameForm = new QFormLayout;
  nameForm->addRow(tr("Name:"), m_editName);

  QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
  connect(buttons, &QDialogButtonBox::accepted, this, &CDlgConnSettingsRawCan::validateAndAccept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

  QVBoxLayout* layout = new QVBoxLayout(this);
  layout->addLayout(nameForm);
  layout->addWidget(ifBox);
  layout->addStretch(1);
  layout->addWidget(buttons);

  connect(m_comboInterface, qOverload<int>(&QComboBox::currentIndexChanged), this, &CDlgConnSettingsRawCan::onInterfaceChanged);
  connect(m_comboPlugin, qOverload<int>(&QComboBox::currentIndexChanged), this, &CDlgConnSettingsRawCan::onPluginChanged);

  // Defaults for a new connection
  const int idx = m_comboPlugin->findData(defaultPlugin(QCanBus::instance()->plugins()));
  if (idx >= 0) {
    m_comboPlugin->setCurrentIndex(idx);
  }
  m_chkReceiveOwn->setChecked(true);
  onPluginChanged(m_comboPlugin->currentIndex());
  onInterfaceChanged(0);
  resize(560, sizeHint().height());
}

CDlgConnSettingsRawCan::~CDlgConnSettingsRawCan() {}

///////////////////////////////////////////////////////////////////////////////
// setInitialFocus / getName
//

void
CDlgConnSettingsRawCan::setInitialFocus(void)
{
  m_editName->setFocus();
}

QString
CDlgConnSettingsRawCan::getName(void)
{
  return m_editName->text().trimmed();
}

///////////////////////////////////////////////////////////////////////////////
// onInterfaceChanged
//

void
CDlgConnSettingsRawCan::onInterfaceChanged(int index)
{
  m_stack->setCurrentIndex((IF_CANAL == m_comboInterface->itemData(index).toString()) ? 1 : 0);
}

///////////////////////////////////////////////////////////////////////////////
// onPluginChanged
//

void
CDlgConnSettingsRawCan::onPluginChanged(int /*index*/)
{
  m_labelHint->setText(rawcan::deviceHint(pluginName()));
  refreshDevices();
}

///////////////////////////////////////////////////////////////////////////////
// pluginName / deviceName
//

QString
CDlgConnSettingsRawCan::pluginName(void) const
{
  return m_comboPlugin->currentData().toString();
}

QString
CDlgConnSettingsRawCan::deviceName(void) const
{
  const int idx = m_comboDevice->currentIndex();
  if ((idx >= 0) && (m_comboDevice->currentText() == m_comboDevice->itemText(idx))) {
    return m_comboDevice->itemData(idx).toString();
  }
  return m_comboDevice->currentText().trimmed();
}

///////////////////////////////////////////////////////////////////////////////
// refreshDevices
//

void
CDlgConnSettingsRawCan::refreshDevices(void)
{
  const QString current = deviceName();
  m_comboDevice->clear();

  const QString plugin = pluginName();
  if (!plugin.isEmpty()) {
    QString err;
    const QList<QCanBusDeviceInfo> devices = QCanBus::instance()->availableDevices(plugin, &err);
    for (const QCanBusDeviceInfo& info : devices) {
      QString text = info.name();
      if (!info.description().isEmpty()) {
        text += QString(" - %1").arg(info.description());
      }
      if (info.hasFlexibleDataRate()) {
        text += tr(" (CAN FD)");
      }
      if (info.isVirtual()) {
        text += tr(" (virtual)");
      }
      m_comboDevice->addItem(text, info.name());
    }
  }

  if (!current.isEmpty()) {
    const int idx = m_comboDevice->findData(current);
    if (idx >= 0) {
      m_comboDevice->setCurrentIndex(idx);
    }
    else {
      m_comboDevice->setEditText(current);
    }
  }
}

///////////////////////////////////////////////////////////////////////////////
// browseDriver
//

void
CDlgConnSettingsRawCan::browseDriver(void)
{
#if defined(Q_OS_WIN)
  const QString filter = tr("CANAL drivers (*.dll);;All files (*)");
#elif defined(Q_OS_MACOS)
  const QString filter = tr("CANAL drivers (*.dylib *.so);;All files (*)");
#else
  const QString filter = tr("CANAL drivers (*.so *.so.*);;All files (*)");
#endif
  const QString start = m_editPath->text().trimmed().isEmpty() ? QString() : QFileInfo(m_editPath->text().trimmed()).absolutePath();
  const QString path  = QFileDialog::getOpenFileName(this, tr("Select a CANAL driver"), start, filter);
  if (!path.isEmpty()) {
    m_editPath->setText(QDir::toNativeSeparators(path));
  }
}

///////////////////////////////////////////////////////////////////////////////
// canalSettings
//
// The CANAL connection dialog has the driver test and the driver's
// configuration wizard. Only the path, configuration and flags are taken back.

void
CDlgConnSettingsRawCan::canalSettings(void)
{
  uint32_t flags = 0;
  parseFlags(m_editFlags->text(), flags);

  json canal;
  canal["type"]   = static_cast<int>(CVscpClient::connType::CANAL);
  canal["name"]   = getName().isEmpty() ? tr("Raw CAN").toStdString() : getName().toStdString();
  canal["path"]   = m_editPath->text().trimmed().toStdString();
  canal["config"] = m_editConfig->text().toStdString();
  canal["flags"]  = flags;

  CDlgConnSettingsCanal dlg(this);
  dlg.setJson(&canal);
  if (QDialog::Accepted == dlg.exec()) {
    m_editPath->setText(dlg.getPath());
    m_editConfig->setText(dlg.getConfig());
    m_editFlags->setText(QString::number(dlg.getFlags()));
  }
}

///////////////////////////////////////////////////////////////////////////////
// validateAndAccept
//

void
CDlgConnSettingsRawCan::validateAndAccept(void)
{
  if (getName().isEmpty()) {
    QMessageBox::warning(this, windowTitle(), tr("A connection needs a name."));
    return;
  }

  if (IF_CANAL == m_comboInterface->currentData().toString()) {
    if (m_editPath->text().trimmed().isEmpty()) {
      QMessageBox::warning(this, windowTitle(), tr("Select a CANAL driver."));
      return;
    }
    uint32_t flags;
    if (!parseFlags(m_editFlags->text(), flags)) {
      QMessageBox::warning(this, windowTitle(), tr("The flags must be a number, decimal or hex (0x...)."));
      return;
    }
  }
  else {
    if (pluginName().isEmpty()) {
      QMessageBox::warning(this, windowTitle(), tr("No Qt CAN bus plugin is installed."));
      return;
    }
    if (deviceName().isEmpty()) {
      QMessageBox::warning(this, windowTitle(), tr("Select or enter an interface."));
      return;
    }
    if (bitrate(m_comboBitrate) < 0 || bitrate(m_comboDataBitrate) < 0) {
      QMessageBox::warning(this, windowTitle(), tr("Enter a valid bit rate."));
      return;
    }
  }
  accept();
}

///////////////////////////////////////////////////////////////////////////////
// getJson
//

json
CDlgConnSettingsRawCan::getJson(void)
{
  m_conn.erase("raw");
  m_conn["type"] = VSCPWORKS_CONNTYPE_RAWCAN;
  m_conn["name"] = getName().toStdString();

  const QString iface = m_comboInterface->currentData().toString();
  m_conn["interface"] = iface.toStdString();

  // Both sets of fields are kept so switching back keeps the settings
  m_conn["plugin"]      = pluginName().toStdString();
  m_conn["device"]      = deviceName().toStdString();
  m_conn["bitrate"]     = bitrate(m_comboBitrate);
  m_conn["canfd"]       = m_chkCanFd->isChecked();
  m_conn["databitrate"] = bitrate(m_comboDataBitrate);
  m_conn["receiveown"]  = m_chkReceiveOwn->isChecked();

  uint32_t flags = 0;
  parseFlags(m_editFlags->text(), flags);
  m_conn["path"]   = m_editPath->text().trimmed().toStdString();
  m_conn["config"] = m_editConfig->text().toStdString();
  m_conn["flags"]  = flags;
  return m_conn;
}

///////////////////////////////////////////////////////////////////////////////
// setJson
//

void
CDlgConnSettingsRawCan::setJson(const json* pobj)
{
  if (nullptr == pobj) {
    return;
  }
  m_conn = *pobj;
  rawcan::migrateLegacy(m_conn);

  m_editName->setText(QString::fromStdString(m_conn.value("name", std::string())));

  const QString plugin = QString::fromStdString(m_conn.value("plugin", std::string()));
  if (!plugin.isEmpty()) {
    int idx = m_comboPlugin->findData(plugin);
    if (idx < 0) {
      // Not installed here: keep the setting
      m_comboPlugin->addItem(tr("%1 (not installed)").arg(plugin), plugin);
      idx = m_comboPlugin->count() - 1;
    }
    m_comboPlugin->setCurrentIndex(idx);
  }
  onPluginChanged(m_comboPlugin->currentIndex());

  const QString device = QString::fromStdString(m_conn.value("device", std::string()));
  const int didx       = m_comboDevice->findData(device);
  if (didx >= 0) {
    m_comboDevice->setCurrentIndex(didx);
  }
  else {
    m_comboDevice->setEditText(device);
  }

  setBitrate(m_comboBitrate, m_conn.value("bitrate", 0));
  m_chkCanFd->setChecked(m_conn.value("canfd", false));
  setBitrate(m_comboDataBitrate, m_conn.value("databitrate", 0));
  m_chkReceiveOwn->setChecked(m_conn.value("receiveown", true));

  m_editPath->setText(QString::fromStdString(m_conn.value("path", std::string())));
  m_editConfig->setText(QString::fromStdString(m_conn.value("config", std::string())));
  if (m_conn.contains("flags") && m_conn["flags"].is_number()) {
    m_editFlags->setText(QString::number(m_conn["flags"].get<uint32_t>()));
  }

  const int iidx = m_comboInterface->findData(QString::fromStdString(m_conn.value("interface", std::string(IF_QTCAN))));
  m_comboInterface->setCurrentIndex((iidx >= 0) ? iidx : 0);
  onInterfaceChanged(m_comboInterface->currentIndex());
}

