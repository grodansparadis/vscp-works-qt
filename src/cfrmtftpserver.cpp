// cfrmtftpserver.cpp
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

#include "cfrmtftpserver.h"

#include "vscpworks.h"

#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QNetworkInterface>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QShortcut>
#include <QSpinBox>
#include <QSplitter>
#include <QTableWidget>
#include <QUrl>
#include <QVBoxLayout>

namespace {

enum Col { COL_TIME = 0, COL_CLIENT, COL_FILE, COL_DIR, COL_SIZE, COL_PROGRESS, COL_SPEED, COL_RESULT, COL_COUNT };

QString
sizeText(qint64 n)
{
  if (n < 0) {
    return QStringLiteral("–");
  }
  if (n < 10 * 1024) {
    return QString::number(n) + " B";
  }
  if (n < 10 * 1024 * 1024) {
    return QString::number(n / 1024.0, 'f', 1) + " kB";
  }
  return QString::number(n / 1024.0 / 1024.0, 'f', 1) + " MB";
}

QString
defaultFolder()
{
  vscpworks* pworks = static_cast<vscpworks*>(QCoreApplication::instance());
  QString base      = pworks ? pworks->m_shareFolder : QDir::homePath();
  return QDir(base).filePath("tftp");
}

} // namespace

CFrmTftpServer::CFrmTftpServer(QWidget* parent)
  : QDialog(parent)
{
  setWindowTitle(tr("TFTP server"));
  resize(980, 640);
  m_server = new CTftpServer(this);
  connect(m_server, &CTftpServer::transferStarted, this, &CFrmTftpServer::onStarted);
  connect(m_server, &CTftpServer::transferProgress, this, &CFrmTftpServer::onProgress);
  connect(m_server, &CTftpServer::transferFinished, this, &CFrmTftpServer::onFinished);
  connect(m_server, &CTftpServer::logMessage, this, &CFrmTftpServer::onLog);

  QVBoxLayout* main = new QVBoxLayout(this);

  // ---- settings
  QGroupBox* box   = new QGroupBox(tr("Server"), this);
  QFormLayout* form = new QFormLayout(box);

  QHBoxLayout* folderRow = new QHBoxLayout;
  m_editFolder           = new QLineEdit(box);
  m_editFolder->setToolTip(tr("The files in this folder and its subfolders can be loaded by the clients"));
  QPushButton* btnBrowse = new QPushButton(tr("Browse..."), box);
  QPushButton* btnOpen   = new QPushButton(tr("Open folder"), box);
  folderRow->addWidget(m_editFolder, 1);
  folderRow->addWidget(btnBrowse);
  folderRow->addWidget(btnOpen);
  form->addRow(tr("Folder"), folderRow);
  connect(btnBrowse, &QPushButton::clicked, this, &CFrmTftpServer::browse);
  connect(btnOpen, &QPushButton::clicked, this, &CFrmTftpServer::openFolder);

  QHBoxLayout* netRow = new QHBoxLayout;
  m_comboAddress      = new QComboBox(box);
  m_comboAddress->setToolTip(tr("This computer only, all network interfaces, or one interface"));
  m_spinPort = new QSpinBox(box);
  m_spinPort->setRange(1, 65535);
  m_spinPort->setToolTip(tr("69 is the TFTP port that clients use unless told otherwise"));
  netRow->addWidget(m_comboAddress, 1);
  netRow->addWidget(new QLabel(tr("Port"), box));
  netRow->addWidget(m_spinPort);
  form->addRow(tr("Listen on"), netRow);
  fillAddresses();

  QHBoxLayout* upRow = new QHBoxLayout;
  m_chkWrite         = new QCheckBox(tr("Allow uploads"), box);
  m_chkWrite->setToolTip(tr("Let clients write files to the folder (TFTP has no login: anyone who can reach the port can)"));
  m_chkOverwrite = new QCheckBox(tr("Uploads may replace files"), box);
  m_spinMaxUpload = new QSpinBox(box);
  m_spinMaxUpload->setRange(1, 4096);
  m_spinMaxUpload->setSuffix(" MB");
  m_spinMaxUpload->setToolTip(tr("The largest file a client may upload"));
  upRow->addWidget(m_chkWrite);
  upRow->addWidget(m_chkOverwrite);
  upRow->addWidget(new QLabel(tr("Largest upload"), box));
  upRow->addWidget(m_spinMaxUpload);
  upRow->addStretch(1);
  form->addRow(tr("Uploads"), upRow);
  connect(m_chkWrite, &QCheckBox::toggled, m_chkOverwrite, &QWidget::setEnabled);
  connect(m_chkWrite, &QCheckBox::toggled, m_spinMaxUpload, &QWidget::setEnabled);

  QHBoxLayout* timeRow = new QHBoxLayout;
  m_spinTimeout        = new QSpinBox(box);
  m_spinTimeout->setRange(1, 255);
  m_spinTimeout->setSuffix(" s");
  m_spinTimeout->setToolTip(tr("Time before a packet is sent again (a client can ask for another with the timeout option)"));
  m_spinRetries = new QSpinBox(box);
  m_spinRetries->setRange(0, 50);
  m_spinRetries->setToolTip(tr("Times a packet is sent again before the transfer is given up"));
  timeRow->addWidget(m_spinTimeout);
  timeRow->addWidget(new QLabel(tr("Retries"), box));
  timeRow->addWidget(m_spinRetries);
  timeRow->addStretch(1);
  form->addRow(tr("Timeout"), timeRow);

  main->addWidget(box);
  m_settingsWidgets = { m_editFolder, btnBrowse, m_comboAddress, m_spinPort, m_chkWrite, m_chkOverwrite,
                        m_spinMaxUpload, m_spinTimeout, m_spinRetries };

  QHBoxLayout* buttons = new QHBoxLayout;
  m_btnStart           = new QPushButton(tr("Start"), this);
  m_btnStart->setDefault(true);
  m_labelState = new QLabel(this);
  m_labelState->setTextInteractionFlags(Qt::TextSelectableByMouse);
  QPushButton* btnClear = new QPushButton(tr("Clear list"), this);
  QPushButton* btnHelp  = new QPushButton(tr("Help"), this);
  buttons->addWidget(m_btnStart);
  buttons->addWidget(m_labelState, 1);
  buttons->addWidget(btnClear);
  buttons->addWidget(btnHelp);
  main->addLayout(buttons);
  connect(m_btnStart, &QPushButton::clicked, this, &CFrmTftpServer::startStop);
  connect(btnHelp, &QPushButton::clicked, this, &CFrmTftpServer::showHelp);
  QShortcut* help = new QShortcut(QKeySequence(Qt::Key_F1), this);
  connect(help, &QShortcut::activated, this, &CFrmTftpServer::showHelp);

  // ---- transfers and log
  QSplitter* split = new QSplitter(Qt::Vertical, this);
  m_table          = new QTableWidget(0, COL_COUNT, split);
  m_table->setHorizontalHeaderLabels(
    { tr("Time"), tr("Client"), tr("File"), tr("Direction"), tr("Size"), tr("Progress"), tr("Speed"), tr("Result") });
  m_table->verticalHeader()->hide();
  m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
  m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
  m_table->horizontalHeader()->setSectionResizeMode(COL_FILE, QHeaderView::Stretch);
  m_table->horizontalHeader()->setSectionResizeMode(COL_RESULT, QHeaderView::Stretch);
  m_table->setColumnWidth(COL_PROGRESS, 160);
  m_log = new QPlainTextEdit(split);
  m_log->setReadOnly(true);
  m_log->setMaximumBlockCount(5000);
  QFont mono("Monospace");
  mono.setStyleHint(QFont::TypeWriter);
  m_log->setFont(mono);
  split->setStretchFactor(0, 3);
  split->setStretchFactor(1, 1);
  main->addWidget(split, 1);
  connect(btnClear, &QPushButton::clicked, this, [this]() {
    for (int r = m_table->rowCount() - 1; r >= 0; r--) {
      if (!m_rows.values().contains(r)) {
        m_table->removeRow(r);
      }
    }
    // rows of running transfers stay; renumber them
    QHash<int, int> rows;
    for (int r = 0; r < m_table->rowCount(); r++) {
      rows[m_table->item(r, COL_TIME)->data(Qt::UserRole).toInt()] = r;
    }
    m_rows = rows;
    m_log->clear();
  });

  loadSettings();
  updateState();
}

CFrmTftpServer::~CFrmTftpServer()
{
  m_server->stop();
}

void
CFrmTftpServer::fillAddresses()
{
  m_comboAddress->clear();
  m_comboAddress->addItem(tr("This computer only (127.0.0.1)"), "127.0.0.1");
  m_comboAddress->addItem(tr("All network interfaces (0.0.0.0)"), "0.0.0.0");
  for (const QNetworkInterface& nif : QNetworkInterface::allInterfaces()) {
    if (!(nif.flags() & QNetworkInterface::IsUp) || (nif.flags() & QNetworkInterface::IsLoopBack)) {
      continue;
    }
    for (const QNetworkAddressEntry& e : nif.addressEntries()) {
      if (e.ip().protocol() == QAbstractSocket::IPv4Protocol) {
        m_comboAddress->addItem(e.ip().toString() + " (" + nif.humanReadableName() + ")", e.ip().toString());
      }
    }
  }
}

void
CFrmTftpServer::loadSettings()
{
  QSettings s;
  s.beginGroup("tftpserver");
  m_editFolder->setText(s.value("folder", defaultFolder()).toString());
  const QString addr = s.value("address", "127.0.0.1").toString();
  int i              = m_comboAddress->findData(addr);
  if (i < 0) {
    m_comboAddress->addItem(addr, addr); // an interface that is not up now
    i = m_comboAddress->count() - 1;
  }
  m_comboAddress->setCurrentIndex(i);
  m_spinPort->setValue(s.value("port", 69).toInt());
  m_chkWrite->setChecked(s.value("allowWrite", false).toBool());
  m_chkOverwrite->setChecked(s.value("allowOverwrite", false).toBool());
  m_spinMaxUpload->setValue(s.value("maxUploadMB", 64).toInt());
  m_spinTimeout->setValue(s.value("timeout", 3).toInt());
  m_spinRetries->setValue(s.value("retries", 5).toInt());
  m_chkOverwrite->setEnabled(m_chkWrite->isChecked());
  m_spinMaxUpload->setEnabled(m_chkWrite->isChecked());
  s.endGroup();
}

void
CFrmTftpServer::saveSettings()
{
  QSettings s;
  s.beginGroup("tftpserver");
  s.setValue("folder", m_editFolder->text());
  s.setValue("address", m_comboAddress->currentData().toString());
  s.setValue("port", m_spinPort->value());
  s.setValue("allowWrite", m_chkWrite->isChecked());
  s.setValue("allowOverwrite", m_chkOverwrite->isChecked());
  s.setValue("maxUploadMB", m_spinMaxUpload->value());
  s.setValue("timeout", m_spinTimeout->value());
  s.setValue("retries", m_spinRetries->value());
  s.endGroup();
}

void
CFrmTftpServer::updateState()
{
  const bool running = m_server->isRunning();
  m_btnStart->setText(running ? tr("Stop") : tr("Start"));
  for (QWidget* w : m_settingsWidgets) {
    w->setEnabled(!running);
  }
  if (!running) {
    m_chkOverwrite->setEnabled(m_chkWrite->isChecked());
    m_spinMaxUpload->setEnabled(m_chkWrite->isChecked());
  }
  if (running) {
    const QString addr = m_comboAddress->currentData().toString();
    m_labelState->setText(tr("Running on %1, port %2%3")
                            .arg(addr == "0.0.0.0" ? tr("all network interfaces") : addr)
                            .arg(m_server->port())
                            .arg(m_chkWrite->isChecked() ? tr(", uploads allowed") : QString()));
  }
  else if (m_labelState->text().isEmpty() || m_labelState->text().startsWith(tr("Running"))) {
    m_labelState->setText(tr("Stopped"));
  }
}

void
CFrmTftpServer::startStop()
{
  if (m_server->isRunning()) {
    if (m_server->activeTransfers() > 0 &&
        QMessageBox::question(this, tr("TFTP server"), tr("Transfers are running. Stop them and the server?")) !=
          QMessageBox::Yes) {
      return;
    }
    m_server->stop();
    m_labelState->clear();
    updateState();
    return;
  }

  const QString folder = m_editFolder->text().trimmed();
  if (!folder.isEmpty() && !QDir(folder).exists()) {
    if (QMessageBox::question(this, tr("TFTP server"), tr("The folder %1 does not exist. Make it?").arg(folder)) !=
          QMessageBox::Yes ||
        !QDir().mkpath(folder)) {
      return;
    }
  }

  CTftpServer::Settings s;
  s.rootFolder     = folder;
  s.address        = QHostAddress(m_comboAddress->currentData().toString());
  s.port           = quint16(m_spinPort->value());
  s.allowWrite     = m_chkWrite->isChecked();
  s.allowOverwrite = m_chkOverwrite->isChecked();
  s.maxUploadSize  = qint64(m_spinMaxUpload->value()) * 1024 * 1024;
  s.timeout        = m_spinTimeout->value();
  s.retries        = m_spinRetries->value();
  saveSettings();
  if (!m_server->start(s)) {
    m_labelState->setText(tr("Could not start: %1").arg(m_server->errorString()));
    onLog(tr("Could not start: %1").arg(m_server->errorString()));
    QMessageBox::warning(this, tr("TFTP server"), tr("The server could not start.\n\n%1").arg(m_server->errorString()));
  }
  updateState();
}

void
CFrmTftpServer::browse()
{
  const QString d = QFileDialog::getExistingDirectory(this, tr("Folder to serve"), m_editFolder->text());
  if (!d.isEmpty()) {
    m_editFolder->setText(QDir::toNativeSeparators(d));
  }
}

void
CFrmTftpServer::openFolder()
{
  const QString folder = m_editFolder->text().trimmed();
  if (!folder.isEmpty()) {
    QDir().mkpath(folder);
    QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
  }
}

void
CFrmTftpServer::showHelp()
{
  QDesktopServices::openUrl(QUrl("https://grodansparadis.github.io/vscp-works-qt/#/tftp_server"));
}

void
CFrmTftpServer::onStarted(int id, const QString& peer, const QString& file, CTftpServer::Direction dir, qint64 size)
{
  const int r = m_table->rowCount();
  m_table->insertRow(r);
  auto item = [&](int col, const QString& text) {
    QTableWidgetItem* it = new QTableWidgetItem(text);
    m_table->setItem(r, col, it);
    return it;
  };
  item(COL_TIME, QDateTime::currentDateTime().toString("HH:mm:ss"))->setData(Qt::UserRole, id);
  item(COL_CLIENT, peer);
  item(COL_FILE, file);
  item(COL_DIR, dir == CTftpServer::Direction::Read ? tr("Download ↓") : tr("Upload ↑"));
  item(COL_SIZE, sizeText(size));
  item(COL_SPEED, QString());
  item(COL_RESULT, tr("Running"));
  QProgressBar* bar = new QProgressBar(m_table);
  bar->setRange(0, size > 0 ? 1000 : 0); // busy indicator when the size is not known
  bar->setTextVisible(size > 0);
  m_table->setCellWidget(r, COL_PROGRESS, bar);
  m_rows[id]  = r;
  m_sizes[id] = size;
  m_table->scrollToBottom();
}

void
CFrmTftpServer::onProgress(int id, qint64 bytes)
{
  if (!m_rows.contains(id)) {
    return;
  }
  const int r         = m_rows[id];
  const qint64 size   = m_sizes.value(id, -1);
  QProgressBar* bar = qobject_cast<QProgressBar*>(m_table->cellWidget(r, COL_PROGRESS));
  if (bar && size > 0) {
    bar->setValue(int(qMin<qint64>(1000, bytes * 1000 / size)));
  }
  if (size <= 0) {
    m_table->item(r, COL_SIZE)->setText(sizeText(bytes));
  }
}

void
CFrmTftpServer::onFinished(int id, bool ok, const QString& message, qint64 bytes, qint64 ms)
{
  if (!m_rows.contains(id)) {
    return;
  }
  const int r = m_rows.take(id);
  m_sizes.remove(id);
  m_table->removeCellWidget(r, COL_PROGRESS);
  QTableWidgetItem* prog = new QTableWidgetItem(ok ? QStringLiteral("100 %") : QString());
  m_table->setItem(r, COL_PROGRESS, prog);
  m_table->item(r, COL_SIZE)->setText(sizeText(bytes));
  const double s = qMax<qint64>(ms, 1) / 1000.0;
  m_table->item(r, COL_SPEED)->setText(bytes > 0 ? QString::number(bytes / 1024.0 / s, 'f', 1) + " kB/s" : QString());
  QTableWidgetItem* res = m_table->item(r, COL_RESULT);
  res->setText(ok ? tr("Done in %1 s").arg(s, 0, 'f', 2) : message);
  res->setForeground(ok ? QColor(46, 158, 79) : QColor(217, 48, 44));
}

void
CFrmTftpServer::onLog(const QString& text)
{
  m_log->appendPlainText(QDateTime::currentDateTime().toString("HH:mm:ss.zzz") + "  " + text);
}

void
CFrmTftpServer::closeEvent(QCloseEvent* ev)
{
  if (m_server->activeTransfers() > 0 &&
      QMessageBox::question(this, tr("TFTP server"), tr("Transfers are running. Stop them and close the server?")) !=
        QMessageBox::Yes) {
    ev->ignore();
    return;
  }
  m_server->stop();
  saveSettings();
  ev->accept();
}
