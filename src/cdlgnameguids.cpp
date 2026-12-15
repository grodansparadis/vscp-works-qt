// cdlgnameguids.cpp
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

#ifdef WIN32
#include <pch.h>
#endif

#include "vscpworks.h"

#include "cdlgnameguids.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QRadioButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QStringList>
#include <QTableWidget>
#include <QVBoxLayout>

#include <sqlite3.h>
#include <spdlog/spdlog.h>

///////////////////////////////////////////////////////////////////////////////
// CTor
//

CDlgNameGuids::CDlgNameGuids(const std::vector<guid_t> &selectedGuids,
                             const std::vector<guid_t> &allGuids,
                             QWidget *parent)
  : QDialog(parent)
  , m_selectedGuids(selectedGuids)
  , m_allGuids(allGuids)
{
  setWindowTitle(tr("Name GUIDs of several rows"));
  setModal(true);
  resize(760, 520);

  m_radioSelected = new QRadioButton(tr("Selected rows (%1)").arg(selectedGuids.size()));
  m_radioAll      = new QRadioButton(tr("All rows (%1)").arg(allGuids.size()));
  (selectedGuids.size() > 1 ? m_radioSelected : m_radioAll)->setChecked(true);
  m_radioSelected->setEnabled(!selectedGuids.empty());
  QHBoxLayout *scope = new QHBoxLayout;
  scope->addWidget(m_radioSelected);
  scope->addWidget(m_radioAll);
  scope->addStretch();

  // Pattern: the GUID of the first selected row with the last two bytes
  // (the nickname / interface part) open
  m_editPattern = new QLineEdit("*");
  if (!selectedGuids.empty()) {
    QStringList bytes = guidToString(selectedGuids.front()).split(':');
    bytes[14]         = "**";
    bytes[15]         = "**";
    m_editPattern->setText(bytes.join(':'));
  }
  m_editPattern->setToolTip(tr("GUID pattern: \"**\" matches any byte, a \"*\" at the end matches the rest, "
                               "\"*\" alone matches every GUID"));

  m_editTemplate = new QLineEdit(tr("Node {{n}}"));
  m_editTemplate->setToolTip(tr("{{n}} autonumber, {{n:3}} autonumber with three digits, {{guid}} the GUID, "
                                "{{guid[i]}} GUID byte i (0-15) in hex, {{nickname}} GUID byte 15 in decimal"));

  m_spinStart = new QSpinBox;
  m_spinStart->setRange(0, 999999);
  m_spinStart->setValue(1);

  m_chkOverwrite = new QCheckBox(tr("Replace names GUIDs already have"));

  QFormLayout *form = new QFormLayout;
  form->addRow(tr("Rows:"), scope);
  form->addRow(tr("GUID pattern:"), m_editPattern);
  form->addRow(tr("Name template:"), m_editTemplate);
  form->addRow(tr("First number:"), m_spinStart);
  form->addRow(QString(), m_chkOverwrite);

  QLabel *help = new QLabel(tr("Tags: <b>{{n}}</b> autonumber, <b>{{n:3}}</b> with three digits, "
                               "<b>{{guid}}</b>, <b>{{guid[i]}}</b> byte i in hex, <b>{{nickname}}</b> byte 15. "
                               "Each GUID gets one name, in row order."));
  help->setWordWrap(true);

  m_tablePreview = new QTableWidget(0, 3);
  m_tablePreview->setHorizontalHeaderLabels(QStringList() << tr("GUID") << tr("Name now") << tr("New name"));
  m_tablePreview->horizontalHeader()->setStretchLastSection(true);
  m_tablePreview->setColumnWidth(0, 380);
  m_tablePreview->setColumnWidth(1, 150);
  m_tablePreview->setEditTriggers(QAbstractItemView::NoEditTriggers);
  m_tablePreview->setSelectionMode(QAbstractItemView::NoSelection);

  m_labelCount = new QLabel;

  QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  connect(buttons, &QDialogButtonBox::accepted, this, &CDlgNameGuids::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

  QVBoxLayout *layout = new QVBoxLayout(this);
  layout->addLayout(form);
  layout->addWidget(help);
  layout->addWidget(m_tablePreview, 1);
  layout->addWidget(m_labelCount);
  layout->addWidget(buttons);

  connect(m_radioSelected, &QRadioButton::toggled, this, &CDlgNameGuids::updatePreview);
  connect(m_editPattern, &QLineEdit::textChanged, this, &CDlgNameGuids::updatePreview);
  connect(m_editTemplate, &QLineEdit::textChanged, this, &CDlgNameGuids::updatePreview);
  connect(m_spinStart, QOverload<int>::of(&QSpinBox::valueChanged), this, &CDlgNameGuids::updatePreview);
  connect(m_chkOverwrite, &QCheckBox::toggled, this, &CDlgNameGuids::updatePreview);

  updatePreview();
}

///////////////////////////////////////////////////////////////////////////////
// guidToString
//

QString
CDlgNameGuids::guidToString(const guid_t &guid)
{
  QStringList bytes;
  for (uint8_t b : guid) {
    bytes << QString("%1").arg(b, 2, 16, QChar('0')).toUpper();
  }
  return bytes.join(':');
}

///////////////////////////////////////////////////////////////////////////////
// matchGuid
//

bool
CDlgNameGuids::matchGuid(const guid_t &guid, const QString &pattern)
{
  QString pat = pattern.trimmed();
  if (pat.isEmpty() || ("*" == pat)) {
    return true;
  }

  QStringList tokens = pat.split(':');
  bool bRest         = false;
  if ((tokens.size() < 16) && ("*" == tokens.last().trimmed())) {
    tokens.removeLast();
    bRest = true;
  }
  if ((tokens.size() > 16) || ((tokens.size() < 16) && !bRest)) {
    return false;
  }

  for (int i = 0; i < tokens.size(); i++) {
    QString tok = tokens[i].trimmed();
    if (("**" == tok) || ("*" == tok)) {
      continue;
    }
    bool ok;
    uint val = tok.toUInt(&ok, 16);
    if (!ok || (val > 0xff) || (val != guid[i])) {
      return false;
    }
  }

  return true;
}

///////////////////////////////////////////////////////////////////////////////
// expandTemplate
//

QString
CDlgNameGuids::expandTemplate(const QString &tmpl, const guid_t &guid, int number)
{
  static const QRegularExpression rx("\\{\\{\\s*([a-z]+)(?:\\[(\\d+)\\])?(?::(\\d+))?\\s*\\}\\}");

  QString result;
  int last                          = 0;
  QRegularExpressionMatchIterator it = rx.globalMatch(tmpl);
  while (it.hasNext()) {
    QRegularExpressionMatch m = it.next();
    result += tmpl.mid(last, m.capturedStart() - last);
    last = m.capturedEnd();

    QString tag = m.captured(1);
    if ("n" == tag) {
      int width = m.captured(3).isEmpty() ? 0 : m.captured(3).toInt();
      result += QString("%1").arg(number, width, 10, QChar('0'));
    }
    else if (("guid" == tag) && m.captured(2).isEmpty()) {
      result += guidToString(guid);
    }
    else if (("guid" == tag) && (m.captured(2).toInt() < 16)) {
      result += QString("%1").arg(guid[m.captured(2).toInt()], 2, 16, QChar('0')).toUpper();
    }
    else if ("nickname" == tag) {
      result += QString::number(guid[15]);
    }
    else {
      result += m.captured(0); // Unknown tag: left as it is
    }
  }
  result += tmpl.mid(last);

  return result;
}

///////////////////////////////////////////////////////////////////////////////
// matchingGuids
//

std::vector<CDlgNameGuids::guid_t>
CDlgNameGuids::matchingGuids(void) const
{
  const std::vector<guid_t> &rows = m_radioSelected->isChecked() ? m_selectedGuids : m_allGuids;
  std::vector<guid_t> result;
  for (const guid_t &guid : rows) {
    if (!matchGuid(guid, m_editPattern->text())) {
      continue;
    }
    if (std::find(result.begin(), result.end(), guid) == result.end()) {
      result.push_back(guid);
    }
  }
  return result;
}

///////////////////////////////////////////////////////////////////////////////
// updatePreview
//

void
CDlgNameGuids::updatePreview(void)
{
  vscpworks *pworks = (vscpworks *)QCoreApplication::instance();

  std::vector<guid_t> guids = matchingGuids();
  m_tablePreview->setRowCount(static_cast<int>(guids.size()));

  int number   = m_spinStart->value();
  int cntNamed = 0;
  for (size_t i = 0; i < guids.size(); i++) {
    QString strguid = guidToString(guids[i]);

    pworks->m_mutexGuidMap.lock();
    auto itName = pworks->m_mapGuidToSymbolicName.find(strguid);
    QString now = (itName != pworks->m_mapGuidToSymbolicName.end()) ? itName->second : QString();
    pworks->m_mutexGuidMap.unlock();

    QString newName;
    if (now.isEmpty() || m_chkOverwrite->isChecked()) {
      newName = expandTemplate(m_editTemplate->text(), guids[i], number++);
      cntNamed++;
    }

    m_tablePreview->setItem(static_cast<int>(i), 0, new QTableWidgetItem(strguid));
    m_tablePreview->setItem(static_cast<int>(i), 1, new QTableWidgetItem(now));
    m_tablePreview->setItem(static_cast<int>(i), 2, new QTableWidgetItem(newName.isEmpty() ? tr("(kept)") : newName));
  }

  m_labelCount->setText(tr("%1 GUIDs match, %2 get a new name").arg(guids.size()).arg(cntNamed));
}

///////////////////////////////////////////////////////////////////////////////
// accept
//

void
CDlgNameGuids::accept(void)
{
  vscpworks *pworks = (vscpworks *)QCoreApplication::instance();

  std::vector<guid_t> guids = matchingGuids();
  int number                = m_spinStart->value();
  int cntSaved              = 0;

  pworks->m_mutexGuidMap.lock();
  for (const guid_t &guid : guids) {
    QString strguid = guidToString(guid);
    auto itName     = pworks->m_mapGuidToSymbolicName.find(strguid);
    bool bKnown     = (itName != pworks->m_mapGuidToSymbolicName.end());
    if (bKnown && !itName->second.isEmpty() && !m_chkOverwrite->isChecked()) {
      continue;
    }

    QString name = expandTemplate(m_editTemplate->text(), guid, number++);

    // Known GUIDs live in the guid table; values are bound, so a name may
    // hold any character
    const char *sql = bKnown ? "UPDATE guid SET name=?1 WHERE guid=?2;"
                             : "INSERT INTO guid (name, guid, description) VALUES (?1, ?2, '');";
    sqlite3_stmt *stmt = nullptr;
    int rv             = sqlite3_prepare_v2(pworks->m_db_vscp_works, sql, -1, &stmt, nullptr);
    if (SQLITE_OK == rv) {
      std::string strName = name.toStdString();
      std::string strGuid = strguid.toStdString();
      sqlite3_bind_text(stmt, 1, strName.c_str(), -1, SQLITE_TRANSIENT);
      sqlite3_bind_text(stmt, 2, strGuid.c_str(), -1, SQLITE_TRANSIENT);
      rv = sqlite3_step(stmt);
    }
    sqlite3_finalize(stmt);

    if (SQLITE_DONE != rv) {
      QString err = sqlite3_errmsg(pworks->m_db_vscp_works);
      pworks->m_mutexGuidMap.unlock();
      spdlog::error("Name GUIDs: failed to save {0}: {1}", strguid.toStdString(), err.toStdString());
      QMessageBox::warning(this,
                           tr(APPNAME),
                           tr("Failed to save the name of %1 (%2 names saved before it).\n\nError = %3")
                             .arg(strguid)
                             .arg(cntSaved)
                             .arg(err));
      return;
    }

    pworks->m_mapGuidToSymbolicName[strguid] = name;
    cntSaved++;
  }
  pworks->m_mutexGuidMap.unlock();

  spdlog::debug("Name GUIDs: {0} names saved", cntSaved);
  QDialog::accept();
}
