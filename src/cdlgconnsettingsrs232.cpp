// cdlgconnsettingsrs232.cpp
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

#include "cdlgconnsettingsrs232.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QIntValidator>
#include <QMessageBox>
#include <QPushButton>
#include <QSerialPortInfo>
#include <QVBoxLayout>

namespace {

/// Combo box item with a JSON string value
void
addItem(QComboBox* combo, const QString& text, const char* value)
{
  combo->addItem(text, QString::fromLatin1(value));
}

/// Select the item with this value (keeps the current one if not found)
void
selectValue(QComboBox* combo, const json& conn, const char* key)
{
  if (conn.contains(key) && conn[key].is_string()) {
    const int idx = combo->findData(QString::fromStdString(conn[key].get<std::string>()));
    if (idx >= 0) {
      combo->setCurrentIndex(idx);
    }
  }
}

std::string
value(QComboBox* combo)
{
  return combo->currentData().toString().toStdString();
}

} // namespace

///////////////////////////////////////////////////////////////////////////////
// CDlgConnSettingsRs232
//

CDlgConnSettingsRs232::CDlgConnSettingsRs232(QWidget* parent)
  : QDialog(parent)
{
  setWindowTitle(tr("Raw RS-232 connection"));

  m_editName = new QLineEdit(this);

  // Port: the ports found now, or any name typed in
  m_comboPort = new QComboBox(this);
  m_comboPort->setEditable(true);
  m_comboPort->setMinimumContentsLength(24);
  m_comboPort->setToolTip(tr("Serial port, e.g. /dev/ttyUSB0 or COM3"));
  QPushButton* btnRefresh = new QPushButton(tr("Refresh"), this);
  btnRefresh->setToolTip(tr("Look for serial ports again"));
  connect(btnRefresh, &QPushButton::clicked, this, &CDlgConnSettingsRs232::refreshPorts);
  QHBoxLayout* portRow = new QHBoxLayout;
  portRow->addWidget(m_comboPort, 1);
  portRow->addWidget(btnRefresh);

  m_comboBaud = new QComboBox(this);
  m_comboBaud->setEditable(true);
  m_comboBaud->setValidator(new QIntValidator(1, 100000000, m_comboBaud));
  for (int rate : { 300, 1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200, 230400, 460800, 500000,
                    921600, 1000000, 1500000, 2000000, 3000000, 4000000 }) {
    m_comboBaud->addItem(QString::number(rate));
  }
  m_comboBaud->setCurrentText("115200");
  m_comboBaud->setToolTip(tr("Bits per second. Other rates can be typed in if the port supports them."));

  m_comboDataBits = new QComboBox(this);
  for (const char* bits : { "5", "6", "7", "8" }) {
    m_comboDataBits->addItem(bits);
  }
  m_comboDataBits->setCurrentText("8");

  m_comboParity = new QComboBox(this);
  addItem(m_comboParity, tr("None"), "none");
  addItem(m_comboParity, tr("Even"), "even");
  addItem(m_comboParity, tr("Odd"), "odd");
  addItem(m_comboParity, tr("Mark"), "mark");
  addItem(m_comboParity, tr("Space"), "space");

  m_comboStopBits = new QComboBox(this);
  addItem(m_comboStopBits, "1", "1");
  addItem(m_comboStopBits, "1.5", "1.5");
  addItem(m_comboStopBits, "2", "2");

  m_comboFlow = new QComboBox(this);
  addItem(m_comboFlow, tr("None"), "none");
  addItem(m_comboFlow, tr("Hardware (RTS/CTS)"), "hardware");
  addItem(m_comboFlow, tr("Software (XON/XOFF)"), "software");

  QGroupBox* portBox   = new QGroupBox(tr("Port"), this);
  QFormLayout* portForm = new QFormLayout(portBox);
  portForm->addRow(tr("Port:"), portRow);
  portForm->addRow(tr("Baud rate:"), m_comboBaud);
  portForm->addRow(tr("Data bits:"), m_comboDataBits);
  portForm->addRow(tr("Parity:"), m_comboParity);
  portForm->addRow(tr("Stop bits:"), m_comboStopBits);
  portForm->addRow(tr("Flow control:"), m_comboFlow);

  // Terminal
  m_comboEnter = new QComboBox(this);
  addItem(m_comboEnter, tr("CR"), "cr");
  addItem(m_comboEnter, tr("LF"), "lf");
  addItem(m_comboEnter, tr("CR LF"), "crlf");
  m_comboEnter->setToolTip(tr("What the Enter key sends"));

  m_comboBackspace = new QComboBox(this);
  addItem(m_comboBackspace, tr("BS (0x08)"), "bs");
  addItem(m_comboBackspace, tr("DEL (0x7F)"), "del");
  m_comboBackspace->setToolTip(tr("What the Backspace key sends"));

  m_chkAddLf = new QCheckBox(tr("Add linefeed: a received CR also starts a new line"), this);
  m_chkAddCr = new QCheckBox(tr("Add carriage return: a received LF also returns to the start of the line"), this);
  m_chkAddCr->setChecked(true);
  m_chkAddCr->setToolTip(tr("Turn this off to see the output exactly as a terminal would show it "
                            "(text after a bare LF continues in the same column)"));
  m_chkLocalEcho = new QCheckBox(tr("Local echo: show what is typed (for devices that do not echo)"), this);
  m_chkHex       = new QCheckBox(tr("Hex display: show received bytes as hex"), this);

  QGroupBox* termBox    = new QGroupBox(tr("Terminal"), this);
  QFormLayout* termForm = new QFormLayout(termBox);
  termForm->addRow(tr("Enter sends:"), m_comboEnter);
  termForm->addRow(tr("Backspace sends:"), m_comboBackspace);
  termForm->addRow(QString(), m_chkAddLf);
  termForm->addRow(QString(), m_chkAddCr);
  termForm->addRow(QString(), m_chkLocalEcho);
  termForm->addRow(QString(), m_chkHex);

  QFormLayout* nameForm = new QFormLayout;
  nameForm->addRow(tr("Name:"), m_editName);

  QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
  connect(buttons, &QDialogButtonBox::accepted, this, &CDlgConnSettingsRs232::validateAndAccept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

  QVBoxLayout* layout = new QVBoxLayout(this);
  layout->addLayout(nameForm);
  layout->addWidget(portBox);
  layout->addWidget(termBox);
  layout->addWidget(buttons);

  refreshPorts();
}

CDlgConnSettingsRs232::~CDlgConnSettingsRs232() {}

///////////////////////////////////////////////////////////////////////////////
// refreshPorts
//

void
CDlgConnSettingsRs232::refreshPorts(void)
{
  const QString current = m_comboPort->currentText().trimmed();
  m_comboPort->clear();
  for (const QSerialPortInfo& info : QSerialPortInfo::availablePorts()) {
#ifdef WIN32
    const QString name = info.portName();
#else
    const QString name = info.systemLocation();
#endif
    QString text = name;
    const QString detail = info.description().isEmpty() ? info.manufacturer() : info.description();
    if (!detail.isEmpty()) {
      text += QString(" - %1").arg(detail);
    }
    m_comboPort->addItem(text, name);
  }
  if (!current.isEmpty()) {
    const int idx = m_comboPort->findData(current);
    if (idx >= 0) {
      m_comboPort->setCurrentIndex(idx);
    }
    else {
      m_comboPort->setEditText(current);
    }
  }
}

///////////////////////////////////////////////////////////////////////////////
// setInitialFocus / getName
//

void
CDlgConnSettingsRs232::setInitialFocus(void)
{
  m_editName->setFocus();
}

QString
CDlgConnSettingsRs232::getName(void)
{
  return m_editName->text().trimmed();
}

///////////////////////////////////////////////////////////////////////////////
// portName
//
// A port picked from the list has its name as item data (the text also shows
// a description); a typed name is used as it is.

QString
CDlgConnSettingsRs232::portName(void) const
{
  const int idx = m_comboPort->currentIndex();
  if ((idx >= 0) && (m_comboPort->currentText() == m_comboPort->itemText(idx))) {
    return m_comboPort->itemData(idx).toString();
  }
  return m_comboPort->currentText().trimmed();
}

///////////////////////////////////////////////////////////////////////////////
// validateAndAccept
//

void
CDlgConnSettingsRs232::validateAndAccept(void)
{
  if (portName().isEmpty()) {
    QMessageBox::warning(this, windowTitle(), tr("Select or enter a serial port."));
    return;
  }
  if (m_comboBaud->currentText().toInt() <= 0) {
    QMessageBox::warning(this, windowTitle(), tr("Enter a baud rate."));
    return;
  }
  accept();
}

///////////////////////////////////////////////////////////////////////////////
// getJson
//

json
CDlgConnSettingsRs232::getJson(void)
{
  m_conn["type"]        = VSCPWORKS_CONNTYPE_RS232;
  m_conn["name"]        = getName().toStdString();
  m_conn["port"]        = portName().toStdString();
  m_conn["baudrate"]    = m_comboBaud->currentText().toInt();
  m_conn["databits"]    = m_comboDataBits->currentText().toInt();
  m_conn["parity"]      = value(m_comboParity);
  m_conn["stopbits"]    = value(m_comboStopBits);
  m_conn["flowcontrol"] = value(m_comboFlow);
  m_conn["enter"]       = value(m_comboEnter);
  m_conn["backspace"]   = value(m_comboBackspace);
  m_conn["addlf"]       = m_chkAddLf->isChecked();
  m_conn["addcr"]       = m_chkAddCr->isChecked();
  m_conn["localecho"]   = m_chkLocalEcho->isChecked();
  m_conn["hex"]         = m_chkHex->isChecked();
  return m_conn;
}

///////////////////////////////////////////////////////////////////////////////
// setJson
//

void
CDlgConnSettingsRs232::setJson(const json* pobj)
{
  if (nullptr == pobj) {
    return;
  }
  m_conn = *pobj;

  m_editName->setText(QString::fromStdString(m_conn.value("name", std::string())));

  const QString port = QString::fromStdString(m_conn.value("port", std::string()));
  const int idx      = m_comboPort->findData(port);
  if (idx >= 0) {
    m_comboPort->setCurrentIndex(idx);
  }
  else {
    m_comboPort->setEditText(port); // Not present now: keep the setting
  }

  if (m_conn.contains("baudrate") && m_conn["baudrate"].is_number_integer()) {
    m_comboBaud->setCurrentText(QString::number(m_conn["baudrate"].get<int>()));
  }
  if (m_conn.contains("databits") && m_conn["databits"].is_number_integer()) {
    m_comboDataBits->setCurrentText(QString::number(m_conn["databits"].get<int>()));
  }
  selectValue(m_comboParity, m_conn, "parity");
  selectValue(m_comboStopBits, m_conn, "stopbits");
  selectValue(m_comboFlow, m_conn, "flowcontrol");
  selectValue(m_comboEnter, m_conn, "enter");
  selectValue(m_comboBackspace, m_conn, "backspace");
  m_chkAddLf->setChecked(m_conn.value("addlf", false));
  m_chkAddCr->setChecked(m_conn.value("addcr", true));
  m_chkLocalEcho->setChecked(m_conn.value("localecho", false));
  m_chkHex->setChecked(m_conn.value("hex", false));
}

///////////////////////////////////////////////////////////////////////////////
// describe
//

QString
CDlgConnSettingsRs232::describe(const json& conn)
{
  const std::string parity = conn.value("parity", std::string("none"));
  const char p             = parity.empty() ? 'N' : static_cast<char>(toupper(parity[0]));
  QString text             = QString("%1 %2%3%4")
                   .arg(conn.value("baudrate", 115200))
                   .arg(conn.value("databits", 8))
                   .arg(QChar(p))
                   .arg(QString::fromStdString(conn.value("stopbits", std::string("1"))));
  const std::string flow = conn.value("flowcontrol", std::string("none"));
  if ("hardware" == flow) {
    text += " RTS/CTS";
  }
  else if ("software" == flow) {
    text += " XON/XOFF";
  }
  return text;
}
