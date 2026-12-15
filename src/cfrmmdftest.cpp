// cfrmmdftest.cpp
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

#include "cfrmmdftest.h"

#include "vscpworks.h"

#include <vscp.h>

#include <nlohmann/json.hpp>

#include <QAbstractItemView>
#include <QApplication>
#include <QCheckBox>
#include <QDesktopServices>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShortcut>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QXmlStreamReader>

#include <spdlog/sinks/callback_sink.h>
#include <spdlog/spdlog.h>

#include <algorithm>
#include <fstream>
#include <map>
#include <mutex>

///////////////////////////////////////////////////////////////////////////////
// CTor
//

CFrmMdfTest::CFrmMdfTest(QWidget* parent, const QString& location)
  : QDialog(parent)
  , m_bLoaded(false)
  , m_bParsed(false)
{
  setWindowTitle(tr("MDF validation test tool"));
  resize(1050, 780);
  setupUi();
  addStepRows();
  m_editLocation->setText(location);
}

CFrmMdfTest::~CFrmMdfTest() {}

///////////////////////////////////////////////////////////////////////////////
// setupUi
//

void
CFrmMdfTest::setupUi()
{
  // Same look as the VSCP Link protocol test
  setStyleSheet(
    "QDialog { background-color: #f7fbff; }"
    "QPushButton { background-color: #d9ecff; border: 1px solid #8fb7e8; border-radius: 4px; padding: 4px 8px; }"
    "QPushButton:hover { background-color: #c8e3ff; }"
    "QHeaderView::section { background-color: #d4e9ff; color: #0b3f76; font-weight: bold; "
    "  border: 1px solid #a9c9eb; padding: 4px; }"
    "QTableWidget { background-color: #ffffff; alternate-background-color: #f3f9ff; gridline-color: #c6dbef; }"
    "QTableWidget::item:selected { background-color: #ffe9a8; color: #1d3557; }");

  QVBoxLayout* mainLayout = new QVBoxLayout(this);
  mainLayout->addWidget(new QLabel(tr("Validate a module description file (MDF) step by step: from a file, or from "
                                      "a URL (\"http://\" may be left out, as nodes store it)."),
                                   this));

  QHBoxLayout* locLayout = new QHBoxLayout();
  locLayout->addWidget(new QLabel(tr("MDF:"), this));
  m_editLocation = new QLineEdit(this);
  m_editLocation->setPlaceholderText(tr("/path/to/file.json, or eurosource.se/smp1_0.json"));
  locLayout->addWidget(m_editLocation, 1);
  m_btnBrowse = new QPushButton(tr("Browse..."), this);
  locLayout->addWidget(m_btnBrowse);
  mainLayout->addLayout(locLayout);

  m_chkLinks = new QCheckBox(tr("Check that the file links (manuals, firmware, pictures, ...) answer"), this);
  m_chkLinks->setChecked(true);
  mainLayout->addWidget(m_chkLinks);

  m_stepTable = new QTableWidget(this);
  m_stepTable->setColumnCount(4);
  m_stepTable->setHorizontalHeaderLabels(QStringList() << tr("Step") << tr("Check") << tr("Result")
                                                       << tr("Details"));
  m_stepTable->horizontalHeader()->setStretchLastSection(true);
  m_stepTable->setColumnWidth(0, 48);
  m_stepTable->setColumnWidth(1, 300);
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
  connect(helpButton, &QPushButton::clicked, this, &CFrmMdfTest::showHelp);
  QShortcut* helpShortcut = new QShortcut(QKeySequence(Qt::Key_F1), this, SLOT(showHelp()));
  helpShortcut->setAutoRepeat(false);
  mainLayout->addLayout(buttonLayout);

  m_logEdit = new QPlainTextEdit(this);
  m_logEdit->setReadOnly(true);
  QFont mono("Monospace");
  mono.setStyleHint(QFont::TypeWriter);
  m_logEdit->setFont(mono);
  mainLayout->addWidget(m_logEdit, 2);

  connect(m_btnBrowse, &QPushButton::clicked, this, &CFrmMdfTest::browse);
  connect(m_runStepButton, &QPushButton::clicked, this, &CFrmMdfTest::runSelectedStep);
  connect(m_runAllButton, &QPushButton::clicked, this, &CFrmMdfTest::runAllSteps);
  connect(m_clearLogButton, &QPushButton::clicked, this, &CFrmMdfTest::clearLog);
  connect(m_editLocation, &QLineEdit::textChanged, this, [this]() {
    m_bLoaded = m_bParsed = false;
    resetStepResults();
  });
}

void
CFrmMdfTest::addStepRows()
{
  const QStringList checks = { tr("Load the MDF"),
                               tr("Syntax (JSON or XML)"),
                               tr("Parse"),
                               tr("Parser warnings and errors"),
                               tr("Module information"),
                               tr("Registers"),
                               tr("Remote variables"),
                               tr("Decision matrix"),
                               tr("Events"),
                               tr("File entries"),
                               tr("File links answer") };

  m_stepTable->setRowCount(checks.size());
  for (int i = 0; i < checks.size(); ++i) {
    QTableWidgetItem* stepItem = new QTableWidgetItem(QString::number(i + 1));
    stepItem->setBackground(QColor(242, 248, 255));
    stepItem->setForeground(QBrush(QColor(33, 64, 98)));
    m_stepTable->setItem(i, 0, stepItem);

    QTableWidgetItem* checkItem = new QTableWidgetItem(checks.at(i));
    QFont font                  = checkItem->font();
    font.setBold(true);
    checkItem->setFont(font);
    checkItem->setBackground(QColor(227, 240, 255));
    checkItem->setForeground(QBrush(QColor(18, 63, 110)));
    m_stepTable->setItem(i, 1, checkItem);
    setStepResult(i, StepResult::NotRun, tr("Not run"));
  }
  m_stepTable->selectRow(0);
}

void
CFrmMdfTest::setStepResult(int row, StepResult result, const QString& details)
{
  QString statusText = tr("Not run");
  QColor statusColor(50, 50, 50);
  switch (result) {
    case StepResult::Pass:
      statusText  = tr("PASS");
      statusColor = QColor(0, 130, 0);
      break;
    case StepResult::Fail:
      statusText  = tr("FAIL");
      statusColor = QColor(160, 0, 0);
      break;
    case StepResult::Skipped:
      statusText  = tr("SKIP");
      statusColor = QColor(160, 105, 0);
      break;
    case StepResult::Warning:
      statusText  = tr("WARN");
      statusColor = QColor(190, 110, 0);
      break;
    default:
      break;
  }

  QTableWidgetItem* statusItem = new QTableWidgetItem(statusText);
  statusItem->setForeground(QBrush(statusColor));
  m_stepTable->setItem(row, 2, statusItem);
  m_stepTable->setItem(row, 3, new QTableWidgetItem(details));
}

void
CFrmMdfTest::resetStepResults()
{
  for (int i = 0; i < m_stepTable->rowCount(); ++i) {
    setStepResult(i, StepResult::NotRun, tr("Not run"));
  }
}

void
CFrmMdfTest::appendLog(const QString& text)
{
  m_logEdit->appendPlainText(text);
  QApplication::processEvents();
}

void
CFrmMdfTest::clearLog()
{
  m_logEdit->clear();
}

void
CFrmMdfTest::showHelp(void)
{
  QDesktopServices::openUrl(QUrl("https://grodansparadis.github.io/vscp-works-qt/#/mdftest_window"));
}

void
CFrmMdfTest::browse()
{
  QString path = QFileDialog::getOpenFileName(this,
                                              tr("MDF to validate"),
                                              QFileInfo(m_editLocation->text()).absolutePath(),
                                              tr("MDF (*.json *.xml *.mdf);;All files (*)"));
  if (!path.isEmpty()) {
    m_editLocation->setText(path);
  }
}

///////////////////////////////////////////////////////////////////////////////
// Run
//

void
CFrmMdfTest::runSelectedStep()
{
  QModelIndexList selectedRows = m_stepTable->selectionModel()->selectedRows();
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
CFrmMdfTest::runAllSteps()
{
  resetStepResults();
  m_bLoaded = m_bParsed = false;
  appendLog(tr("=== Validate %1 ===").arg(m_editLocation->text()));

  int cntFail = 0, cntWarn = 0;
  for (int row = 0; row < m_stepTable->rowCount(); ++row) {
    if (!runStepByRow(row)) {
      // Without a parsed MDF the other checks can't run
      if (row <= STEP_PARSE) {
        appendLog(tr("Stopped at step %1.").arg(row + 1));
        return;
      }
    }
    QString result = m_stepTable->item(row, 2)->text();
    cntFail += (tr("FAIL") == result) ? 1 : 0;
    cntWarn += (tr("WARN") == result) ? 1 : 0;
  }
  appendLog(tr("=== Done: %1 failed, %2 with warnings ===").arg(cntFail).arg(cntWarn));
}

bool
CFrmMdfTest::runStepByRow(int row)
{
  QString details;
  StepResult result = StepResult::Fail;

  m_stepTable->selectRow(row);
  appendLog(tr("--- Step %1: %2").arg(row + 1).arg(m_stepTable->item(row, 1)->text()));

  QElapsedTimer timer;
  timer.start();
  QApplication::setOverrideCursor(Qt::WaitCursor);

  switch (row) {
    case STEP_LOAD:
      result = stepLoad(details);
      break;
    case STEP_SYNTAX:
      result = stepSyntax(details);
      break;
    case STEP_PARSE:
      result = stepParse(details);
      break;
    case STEP_PARSER_MESSAGES:
      result = stepParserMessages(details);
      break;
    case STEP_MODULE:
      result = stepModule(details);
      break;
    case STEP_REGISTERS:
      result = stepRegisters(details);
      break;
    case STEP_REMOTE_VARS:
      result = stepRemoteVariables(details);
      break;
    case STEP_DMATRIX:
      result = stepDecisionMatrix(details);
      break;
    case STEP_EVENTS:
      result = stepEvents(details);
      break;
    case STEP_FILES:
      result = stepFiles(details);
      break;
    case STEP_LINKS:
      result = stepLinks(details);
      break;
    default:
      details = tr("Unknown step");
      break;
  }

  QApplication::restoreOverrideCursor();

  setStepResult(row, result, details);
  QString tag = (StepResult::Pass == result)      ? tr("PASS")
                : (StepResult::Warning == result) ? tr("WARN")
                : (StepResult::Skipped == result) ? tr("SKIP")
                                                  : tr("FAIL");
  appendLog(tr("%1: %2 (%3 ms)").arg(tag).arg(details).arg(timer.elapsed()));
  return (StepResult::Fail != result);
}

bool
CFrmMdfTest::requireParsed(QString& details)
{
  if (!m_bParsed) {
    details = tr("Parse the MDF first.");
    return false;
  }
  return true;
}

///////////////////////////////////////////////////////////////////////////////
// Steps
//

CFrmMdfTest::StepResult
CFrmMdfTest::stepLoad(QString& details)
{
  m_bLoaded = m_bParsed = false;

  QString location = m_editLocation->text().trimmed();
  if (location.isEmpty()) {
    details = tr("Give a file or a URL.");
    return StepResult::Fail;
  }

  // A local file is used as it is
  QFileInfo fi(location.startsWith("file://") ? QUrl(location).toLocalFile() : location);
  if (fi.exists() && fi.isFile()) {
    m_path    = fi.absoluteFilePath().toStdString();
    m_bLoaded = true;
    details   = tr("File %1, %2 bytes.").arg(fi.absoluteFilePath()).arg(fi.size());
    return StepResult::Pass;
  }

  // Else a URL, as VSCP Works downloads it from a node's location
  std::string name;
  for (QChar c : location) {
    name += ((c == '/') || (c == '\\') || (c == ':')) ? '_' : c.toLatin1();
  }
  m_path = QStandardPaths::writableLocation(QStandardPaths::TempLocation).toStdString() + "/mdftest_" + name;
  CURLcode rv = CMDF::downLoadMDF(location.toStdString(), m_path);
  if (CURLE_OK != rv) {
    details = tr("Neither a file nor a URL that could be downloaded (curl rv=%1).").arg(static_cast<int>(rv));
    return StepResult::Fail;
  }

  m_bLoaded = true;
  details   = tr("Downloaded %1 bytes to %2.").arg(QFileInfo(m_path.c_str()).size()).arg(m_path.c_str());
  return StepResult::Pass;
}

CFrmMdfTest::StepResult
CFrmMdfTest::stepSyntax(QString& details)
{
  if (!m_bLoaded) {
    details = tr("Load the MDF first.");
    return StepResult::Fail;
  }

  QFile file(m_path.c_str());
  if (!file.open(QIODevice::ReadOnly)) {
    details = tr("Can't open %1.").arg(m_path.c_str());
    return StepResult::Fail;
  }
  QByteArray content = file.readAll();
  QByteArray start   = content.trimmed().left(1);

  if ("{" == start) {
    try {
      auto j = nlohmann::json::parse(content.toStdString());
      if (!j.contains("module")) {
        details = tr("Valid JSON, but no \"module\" object at the top.");
        return StepResult::Fail;
      }
    }
    catch (const nlohmann::json::parse_error& ex) {
      // Line and column from the byte offset
      size_t pos = std::min<size_t>(ex.byte, content.size());
      int line = 1, col = 1;
      for (size_t i = 0; (i + 1) < pos; i++) {
        if ('\n' == content[static_cast<int>(i)]) {
          line++;
          col = 1;
        }
        else {
          col++;
        }
      }
      details = tr("JSON syntax error at line %1, column %2: %3").arg(line).arg(col).arg(ex.what());
      return StepResult::Fail;
    }
    details = tr("Valid JSON with a \"module\" object.");
    return StepResult::Pass;
  }

  if ("<" == start) {
    QXmlStreamReader xml(content);
    while (!xml.atEnd()) {
      xml.readNext();
    }
    if (xml.hasError()) {
      details = tr("XML error at line %1, column %2: %3")
                  .arg(xml.lineNumber())
                  .arg(xml.columnNumber())
                  .arg(xml.errorString());
      return StepResult::Fail;
    }
    details = tr("Well-formed XML.");
    return StepResult::Pass;
  }

  details = tr("Neither JSON nor XML (starts with \"%1\"): an error page instead of the MDF?")
              .arg(QString::fromUtf8(content.trimmed().left(40)));
  return StepResult::Fail;
}

CFrmMdfTest::StepResult
CFrmMdfTest::stepParse(QString& details)
{
  m_bParsed = false;
  m_parserMessages.clear();
  m_regBytes.clear();
  if (!m_bLoaded) {
    details = tr("Load the MDF first.");
    return StepResult::Fail;
  }

  // Collect the parser's warnings and errors: while it parses, a synchronous
  // logger with the normal sinks and one that keeps the messages is the
  // default logger
  std::mutex mutexMessages;
  QStringList messages;
  auto collect = std::make_shared<spdlog::sinks::callback_sink_mt>([&](const spdlog::details::log_msg& msg) {
    std::lock_guard<std::mutex> lock(mutexMessages);
    messages << QString("[%1] %2")
                  .arg(QString::fromUtf8(spdlog::level::to_string_view(msg.level).data(),
                                         static_cast<int>(spdlog::level::to_string_view(msg.level).size())))
                  .arg(QString::fromUtf8(msg.payload.data(), static_cast<int>(msg.payload.size())));
  });
  collect->set_level(spdlog::level::warn);

  std::shared_ptr<spdlog::logger> original = spdlog::default_logger();
  std::vector<spdlog::sink_ptr> sinks      = original->sinks();
  sinks.push_back(collect);
  auto collecting = std::make_shared<spdlog::logger>("mdftest", sinks.begin(), sinks.end());
  collecting->set_level(std::min(original->level(), spdlog::level::warn));
  spdlog::set_default_logger(collecting);

  m_mdf.reset(new CMDF());
  int rv = VSCP_ERROR_ERROR;
  QString exception;
  try {
    rv = m_mdf->parseMDF(m_path);
  }
  catch (const std::exception& ex) {
    exception = ex.what();
  }
  catch (...) {
    exception = tr("unknown exception");
  }

  spdlog::set_default_logger(original);
  {
    std::lock_guard<std::mutex> lock(mutexMessages);
    m_parserMessages = messages;
  }

  if (!exception.isEmpty()) {
    details = tr("The parser threw: %1").arg(exception);
    return StepResult::Fail;
  }
  if (VSCP_ERROR_SUCCESS != rv) {
    details = tr("The parser failed (rv=%1); its messages are in the next step.").arg(rv);
    for (const QString& msg : m_parserMessages) {
      appendLog(msg);
    }
    return StepResult::Fail;
  }

  // Every register byte, for the checks of remote variables and the DM
  for (CMDF_Register* preg : *m_mdf->getRegisterObjList()) {
    if (nullptr == preg) {
      continue;
    }
    // Block registers are listed a byte at a time
    uint32_t span = (MDF_REG_TYPE_BLOCK == preg->getType()) ? 1 : std::max<uint32_t>(1, preg->getSpan());
    for (uint32_t i = 0; i < span; i++) {
      m_regBytes.insert((static_cast<uint64_t>(preg->getPage()) << 32) | (preg->getOffset() + i));
    }
  }

  m_bParsed = true;
  details   = tr("Parsed: %1 registers, %2 remote variables, %3 events.")
              .arg(m_mdf->getRegisterObjList()->size())
              .arg(m_mdf->getRemoteVariableList()->size())
              .arg(m_mdf->getEventList()->size());
  return StepResult::Pass;
}

CFrmMdfTest::StepResult
CFrmMdfTest::stepParserMessages(QString& details)
{
  if (!m_bLoaded) {
    details = tr("Load and parse the MDF first.");
    return StepResult::Fail;
  }

  int cntErrors = 0;
  for (const QString& msg : m_parserMessages) {
    appendLog(msg);
    if (!msg.startsWith("[warning]")) {
      cntErrors++;
    }
  }

  if (m_parserMessages.isEmpty()) {
    details = tr("No warnings or errors from the parser.");
    return StepResult::Pass;
  }

  details = tr("%1 errors, %2 warnings from the parser (in the log). First: %3")
              .arg(cntErrors)
              .arg(m_parserMessages.size() - cntErrors)
              .arg(m_parserMessages.first());
  return cntErrors ? StepResult::Fail : StepResult::Warning;
}

CFrmMdfTest::StepResult
CFrmMdfTest::stepModule(QString& details)
{
  if (!requireParsed(details)) {
    return StepResult::Fail;
  }

  appendLog(tr("Name:         %1").arg(m_mdf->getModuleName().c_str()));
  appendLog(tr("Model:        %1").arg(m_mdf->getModuleModel().c_str()));
  appendLog(tr("Version:      %1").arg(m_mdf->getModuleVersion().c_str()));
  appendLog(tr("Changed:      %1").arg(m_mdf->getModuleChangeDate().c_str()));
  appendLog(tr("Level:        %1").arg((VSCP_LEVEL2 == m_mdf->getModuleLevel()) ? "II" : "I"));
  appendLog(tr("Buffer size:  %1").arg(m_mdf->getModuleBufferSize()));
  appendLog(tr("Manufacturer: %1").arg(m_mdf->getManufacturerName().c_str()));
  appendLog(tr("Description:  %1").arg(QString(m_mdf->getModuleDescription().c_str()).left(200)));

  QStringList missing;
  if (m_mdf->getModuleName().empty()) {
    missing << tr("name");
  }
  if (m_mdf->getModuleModel().empty()) {
    missing << tr("model");
  }
  if (m_mdf->getModuleVersion().empty()) {
    missing << tr("version");
  }
  if (m_mdf->getModuleChangeDate().empty()) {
    missing << tr("changed date");
  }
  if (m_mdf->getManufacturerName().empty()) {
    missing << tr("manufacturer");
  }
  if (0 == m_mdf->getModuleDescriptionSize()) {
    missing << tr("description");
  }

  if (m_mdf->getModuleName().empty()) {
    details = tr("No module name. Missing: %1.").arg(missing.join(", "));
    return StepResult::Fail;
  }
  if (!missing.isEmpty()) {
    details = tr("'%1', missing: %2.").arg(m_mdf->getModuleName().c_str()).arg(missing.join(", "));
    return StepResult::Warning;
  }
  details = tr("'%1' %2, level %3.")
              .arg(m_mdf->getModuleName().c_str())
              .arg(m_mdf->getModuleVersion().c_str())
              .arg((VSCP_LEVEL2 == m_mdf->getModuleLevel()) ? "II" : "I");
  return StepResult::Pass;
}

CFrmMdfTest::StepResult
CFrmMdfTest::stepRegisters(QString& details)
{
  if (!requireParsed(details)) {
    return StepResult::Fail;
  }

  const bool bLevel2 = (VSCP_LEVEL2 == m_mdf->getModuleLevel());
  QStringList errors, warnings;
  std::map<uint64_t, QString> owner; // register byte -> register name
  int cnt = 0;

  for (CMDF_Register* preg : *m_mdf->getRegisterObjList()) {
    if (nullptr == preg) {
      continue;
    }
    cnt++;
    QString name = preg->getName().c_str();
    QString where = QString("%1:0x%2").arg(preg->getPage()).arg(preg->getOffset(), 0, 16);
    if (name.isEmpty()) {
      warnings << tr("register at %1 has no name").arg(where);
      name = where;
    }

    // Level I: user registers are 0x00-0x7F on a page
    if (!bLevel2 && (preg->getOffset() > 0x7f)) {
      errors << tr("%1: offset 0x%2 is outside the Level I user registers (0x00-0x7F)")
                  .arg(name)
                  .arg(preg->getOffset(), 0, 16);
    }
    // Level II: user registers below the standard registers
    if (bLevel2 && (preg->getOffset() >= 0xffff0000)) {
      errors << tr("%1: offset 0x%2 is in the reserved/standard register space").arg(name).arg(preg->getOffset(), 0, 16);
    }
    if (bLevel2 && (0 != preg->getPage())) {
      warnings << tr("%1: page %2 (a Level II node has no pages)").arg(name).arg(preg->getPage());
    }

    // Overlap: block registers are listed a byte at a time
    uint32_t span = (MDF_REG_TYPE_BLOCK == preg->getType()) ? 1 : std::max<uint32_t>(1, preg->getSpan());
    for (uint32_t i = 0; i < span; i++) {
      uint64_t key = (static_cast<uint64_t>(preg->getPage()) << 32) | (preg->getOffset() + i);
      auto it      = owner.find(key);
      if ((it != owner.end()) && (MDF_REG_TYPE_BLOCK != preg->getType())) {
        errors << tr("%1 and %2 both use register %3:0x%4")
                    .arg(it->second)
                    .arg(name)
                    .arg(preg->getPage())
                    .arg(preg->getOffset() + i, 0, 16);
        break;
      }
      owner[key] = name;
    }

    // Default within min/max (one byte registers)
    uint8_t def;
    if ((1 == span) && preg->getDefault(def) && ((def < preg->getMin()) || (def > preg->getMax()))) {
      warnings << tr("%1: default %2 outside min/max %3-%4").arg(name).arg(def).arg(preg->getMin()).arg(preg->getMax());
    }
    if (MDF_REG_ACCESS_NONE == preg->getAccess()) {
      warnings << tr("%1: no access (neither read nor write)").arg(name);
    }
  }

  for (const QString& str : errors) {
    appendLog(tr("ERROR %1").arg(str));
  }
  for (const QString& str : warnings) {
    appendLog(tr("WARN  %1").arg(str));
  }

  if (0 == cnt) {
    details = tr("The MDF describes no registers.");
    return StepResult::Warning;
  }
  if (!errors.isEmpty()) {
    details = tr("%1 registers, %2 errors, %3 warnings. First: %4").arg(cnt).arg(errors.size()).arg(warnings.size()).arg(errors.first());
    return StepResult::Fail;
  }
  if (!warnings.isEmpty()) {
    details = tr("%1 registers, %2 warnings. First: %3").arg(cnt).arg(warnings.size()).arg(warnings.first());
    return StepResult::Warning;
  }
  details = tr("%1 registers, no overlaps, within the register space.").arg(cnt);
  return StepResult::Pass;
}

bool
CFrmMdfTest::isRegisterByte(uint16_t page, uint32_t offset) const
{
  return m_regBytes.count((static_cast<uint64_t>(page) << 32) | offset) > 0;
}

CFrmMdfTest::StepResult
CFrmMdfTest::stepRemoteVariables(QString& details)
{
  if (!requireParsed(details)) {
    return StepResult::Fail;
  }

  QStringList errors, warnings;
  std::set<QString> names;
  int cnt = 0;
  for (CMDF_RemoteVariable* pvar : *m_mdf->getRemoteVariableList()) {
    if (nullptr == pvar) {
      continue;
    }
    cnt++;
    QString name = pvar->getName().c_str();
    if (name.isEmpty()) {
      warnings << tr("remote variable at %1:0x%2 has no name").arg(pvar->getPage()).arg(pvar->getOffset(), 0, 16);
    }
    else if (names.count(name)) {
      warnings << tr("two remote variables are called %1").arg(name);
    }
    names.insert(name);

    // Its bytes must be registers the MDF describes
    uint16_t bytes = std::max<uint16_t>(1, pvar->getTypeByteCount());
    for (uint16_t i = 0; i < bytes; i++) {
      if (!isRegisterByte(pvar->getPage(), pvar->getOffset() + i)) {
        errors << tr("%1: register %2:0x%3 (byte %4 of %5) is not described in the registers")
                    .arg(name)
                    .arg(pvar->getPage())
                    .arg(pvar->getOffset() + i, 0, 16)
                    .arg(i)
                    .arg(bytes);
        break;
      }
    }
  }

  for (const QString& str : errors) {
    appendLog(tr("ERROR %1").arg(str));
  }
  for (const QString& str : warnings) {
    appendLog(tr("WARN  %1").arg(str));
  }

  if (!errors.isEmpty()) {
    details = tr("%1 remote variables, %2 errors. First: %3").arg(cnt).arg(errors.size()).arg(errors.first());
    return StepResult::Fail;
  }
  if (!warnings.isEmpty()) {
    details = tr("%1 remote variables, %2 warnings. First: %3").arg(cnt).arg(warnings.size()).arg(warnings.first());
    return StepResult::Warning;
  }
  details = tr("%1 remote variables, all on described registers.").arg(cnt);
  return StepResult::Pass;
}

CFrmMdfTest::StepResult
CFrmMdfTest::stepDecisionMatrix(QString& details)
{
  if (!requireParsed(details)) {
    return StepResult::Fail;
  }

  CMDF_DecisionMatrix* pdm = m_mdf->getDM();
  if ((nullptr == pdm) || (0 == pdm->getRowCount())) {
    details = tr("No decision matrix.");
    return StepResult::Pass;
  }

  const bool bLevel2 = (VSCP_LEVEL2 == m_mdf->getModuleLevel());
  uint32_t size      = static_cast<uint32_t>(pdm->getRowCount()) * pdm->getRowSize();
  appendLog(tr("Rows %1 x %2 bytes at %3:0x%4, %5 actions")
              .arg(pdm->getRowCount())
              .arg(pdm->getRowSize())
              .arg(pdm->getStartPage())
              .arg(pdm->getStartOffset(), 0, 16)
              .arg(pdm->getActionList()->size()));

  if (0 == pdm->getRowSize()) {
    details = tr("%1 rows of size 0.").arg(pdm->getRowCount());
    return StepResult::Fail;
  }
  if (!bLevel2 && ((pdm->getStartOffset() + size) > 0x80)) {
    details = tr("The matrix (0x%1 + %2 bytes) goes past the Level I user registers.")
                .arg(pdm->getStartOffset(), 0, 16)
                .arg(size);
    return StepResult::Fail;
  }
  if (pdm->getActionList()->empty()) {
    details = tr("%1 rows, but no actions.").arg(pdm->getRowCount());
    return StepResult::Warning;
  }

  details = tr("%1 rows x %2 bytes, %3 actions.").arg(pdm->getRowCount()).arg(pdm->getRowSize()).arg(pdm->getActionList()->size());
  return StepResult::Pass;
}

CFrmMdfTest::StepResult
CFrmMdfTest::stepEvents(QString& details)
{
  if (!requireParsed(details)) {
    return StepResult::Fail;
  }

  vscpworks* pworks = (vscpworks*)QCoreApplication::instance();
  QStringList warnings;
  int cnt = 0;
  for (CMDF_Event* pev : *m_mdf->getEventList()) {
    if (nullptr == pev) {
      continue;
    }
    cnt++;
    auto itClass  = pworks->m_mapVscpClassToToken.find(static_cast<uint16_t>(pev->getClass()));
    QString token = (itClass != pworks->m_mapVscpClassToToken.end()) ? itClass->second : QString();
    QString type  = pworks->getShortTypeToken(static_cast<uint16_t>(pev->getClass()), static_cast<uint16_t>(pev->getType()));
    appendLog(QString("%1  class %2 %3, type %4 %5")
                .arg(QString(pev->getName().c_str()), -32)
                .arg(pev->getClass())
                .arg(token)
                .arg(pev->getType())
                .arg(type));
    if (pev->getName().empty()) {
      warnings << tr("event class %1 type %2 has no name").arg(pev->getClass()).arg(pev->getType());
    }
    if (token.isEmpty()) {
      warnings << tr("%1: class %2 is not a known VSCP class").arg(pev->getName().c_str()).arg(pev->getClass());
    }
  }

  if (0 == cnt) {
    details = tr("The MDF lists no events.");
    return StepResult::Warning;
  }
  if (!warnings.isEmpty()) {
    for (const QString& str : warnings) {
      appendLog(tr("WARN  %1").arg(str));
    }
    details = tr("%1 events, %2 warnings. First: %3").arg(cnt).arg(warnings.size()).arg(warnings.first());
    return StepResult::Warning;
  }
  details = tr("%1 events, all of known classes.").arg(cnt);
  return StepResult::Pass;
}

QList<QPair<QString, QString>>
CFrmMdfTest::fileUrls(void)
{
  QList<QPair<QString, QString>> list;
  for (auto* p : *m_mdf->getManualObjList()) {
    list << qMakePair(tr("Manual %1").arg(p->getName().c_str()), QString(p->getUrl().c_str()));
  }
  for (auto* p : *m_mdf->getFirmwareObjList()) {
    list << qMakePair(tr("Firmware %1").arg(p->getName().c_str()), QString(p->getUrl().c_str()));
  }
  for (auto* p : *m_mdf->getPictureObjList()) {
    list << qMakePair(tr("Picture %1").arg(p->getName().c_str()), QString(p->getUrl().c_str()));
  }
  for (auto* p : *m_mdf->getVideoObjList()) {
    list << qMakePair(tr("Video %1").arg(p->getName().c_str()), QString(p->getUrl().c_str()));
  }
  for (auto* p : *m_mdf->getDriverObjList()) {
    list << qMakePair(tr("Driver %1").arg(p->getName().c_str()), QString(p->getUrl().c_str()));
  }
  for (auto* p : *m_mdf->getSetupObjList()) {
    list << qMakePair(tr("Setup %1").arg(p->getName().c_str()), QString(p->getUrl().c_str()));
  }
  return list;
}

CFrmMdfTest::StepResult
CFrmMdfTest::stepFiles(QString& details)
{
  if (!requireParsed(details)) {
    return StepResult::Fail;
  }

  QStringList warnings;
  QList<QPair<QString, QString>> files = fileUrls();
  for (const auto& file : files) {
    appendLog(QString("%1  %2").arg(file.first, -40).arg(file.second));
    QUrl url(file.second);
    if (file.second.isEmpty()) {
      warnings << tr("%1 has no URL").arg(file.first);
    }
    else if (!url.isValid() || url.scheme().isEmpty()) {
      warnings << tr("%1: '%2' is not a full URL").arg(file.first).arg(file.second);
    }
  }
  for (auto* p : *m_mdf->getFirmwareObjList()) {
    if (p->getMd5().empty() || (0 == p->getSize())) {
      warnings << tr("Firmware %1: no md5sum or size").arg(p->getName().c_str());
    }
  }

  if (files.isEmpty()) {
    details = tr("No file entries (manual, firmware, ...).");
    return StepResult::Warning;
  }
  if (!warnings.isEmpty()) {
    for (const QString& str : warnings) {
      appendLog(tr("WARN  %1").arg(str));
    }
    details = tr("%1 file entries, %2 warnings. First: %3").arg(files.size()).arg(warnings.size()).arg(warnings.first());
    return StepResult::Warning;
  }
  details = tr("%1 file entries, all with full URLs.").arg(files.size());
  return StepResult::Pass;
}

CFrmMdfTest::StepResult
CFrmMdfTest::stepLinks(QString& details)
{
  if (!m_chkLinks->isChecked()) {
    details = tr("Link check not selected.");
    return StepResult::Skipped;
  }
  if (!requireParsed(details)) {
    return StepResult::Fail;
  }

  QNetworkAccessManager manager;
  QStringList failed;
  int cnt = 0;
  for (const auto& file : fileUrls()) {
    QUrl url(file.second);
    if (!url.isValid() || url.scheme().isEmpty()) {
      continue;
    }
    cnt++;

    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply* reply = manager.head(request);
    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    timer.start(10000);
    loop.exec();

    int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    QString result;
    if (!reply->isFinished()) {
      reply->abort();
      result = tr("no answer in 10 s");
    }
    else if (QNetworkReply::NoError != reply->error()) {
      result = tr("%1 (HTTP %2)").arg(reply->errorString()).arg(status);
    }
    reply->deleteLater();

    appendLog(QString("%1  %2").arg(result.isEmpty() ? tr("OK  ") : tr("FAIL"), -4).arg(file.second) +
              (result.isEmpty() ? QString() : QString("  %1").arg(result)));
    if (!result.isEmpty()) {
      failed << tr("%1: %2").arg(file.first).arg(result);
    }
  }

  if (0 == cnt) {
    details = tr("No links to check.");
    return StepResult::Skipped;
  }
  if (!failed.isEmpty()) {
    details = tr("%1 of %2 links fail. First: %3").arg(failed.size()).arg(cnt).arg(failed.first());
    return StepResult::Fail;
  }
  details = tr("All %1 links answer.").arg(cnt);
  return StepResult::Pass;
}
