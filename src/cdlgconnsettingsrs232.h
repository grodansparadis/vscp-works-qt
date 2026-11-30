// cdlgconnsettingsrs232.h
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

#ifndef CDLGCONNSETTINGSRS232_H
#define CDLGCONNSETTINGSRS232_H

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QLineEdit>

#include <nlohmann/json.hpp>
using json = nlohmann::json;

/*!
  Connection type number of raw RS-232 connections. They are handled by VSCP
  Works itself (a terminal window, no CVscpClient), so the number is outside
  the CVscpClient::connType range (Bluetooth LE is 100).
*/
constexpr int VSCPWORKS_CONNTYPE_RS232 = 101;

/*!
  Connection object fields

    type          VSCPWORKS_CONNTYPE_RS232
    name, uuid    as for every connection
    port          Serial port, e.g. "/dev/ttyUSB0" or "COM3"
    baudrate      Bits per second, e.g. 115200 (any rate the port supports)
    databits      5, 6, 7 or 8
    parity        "none", "even", "odd", "mark" or "space"
    stopbits      "1", "1.5" or "2"
    flowcontrol   "none", "hardware" (RTS/CTS) or "software" (XON/XOFF)
    enter         What Enter sends: "cr", "lf" or "crlf"
    backspace     What Backspace sends: "bs" (0x08) or "del" (0x7F)
    addlf         A received CR also starts a new line
    addcr         A received LF also moves to the start of the line
    localecho     Show typed characters (for devices that do not echo)
    hex           Show received bytes as hex
*/
class CDlgConnSettingsRs232 : public QDialog
{
  Q_OBJECT

public:
  explicit CDlgConnSettingsRs232(QWidget* parent = nullptr);
  ~CDlgConnSettingsRs232();

  void setInitialFocus(void);

  /// Connection name
  QString getName(void);

  /// Connection object from the dialog
  json getJson(void);

  /// Fill the dialog from a connection object
  void setJson(const json* pobj);

  /// Settings line, e.g. "115200 8N1"
  static QString describe(const json& conn);

private slots:
  void refreshPorts(void);
  void validateAndAccept(void);

private:
  /// The selected or typed port name
  QString portName(void) const;

  json m_conn;

  QLineEdit* m_editName;
  QComboBox* m_comboPort;
  QComboBox* m_comboBaud;
  QComboBox* m_comboDataBits;
  QComboBox* m_comboParity;
  QComboBox* m_comboStopBits;
  QComboBox* m_comboFlow;
  QComboBox* m_comboEnter;
  QComboBox* m_comboBackspace;
  QCheckBox* m_chkAddLf;
  QCheckBox* m_chkAddCr;
  QCheckBox* m_chkLocalEcho;
  QCheckBox* m_chkHex;
};

#endif // CDLGCONNSETTINGSRS232_H
