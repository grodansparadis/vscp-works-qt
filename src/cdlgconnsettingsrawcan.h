// cdlgconnsettingsrawcan.h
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

#ifndef CDLGCONNSETTINGSRAWCAN_H
#define CDLGCONNSETTINGSRAWCAN_H

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QStackedWidget>

#include "rawcanconn.h"

/*!
  Settings of a raw CAN connection: a Qt CAN bus plugin or a CANAL driver.
  The connection fields are described in rawcanconn.h.
*/
class CDlgConnSettingsRawCan : public QDialog
{
  Q_OBJECT

public:
  explicit CDlgConnSettingsRawCan(QWidget* parent = nullptr);
  ~CDlgConnSettingsRawCan();

  void setInitialFocus(void);

  /// Connection name
  QString getName(void);

  /// Connection object from the dialog
  json getJson(void);

  /// Fill the dialog from a connection object
  void setJson(const json* pobj);

private slots:
  void onInterfaceChanged(int index);
  void onPluginChanged(int index);
  void refreshDevices(void);
  void browseDriver(void);
  void canalSettings(void);
  void validateAndAccept(void);

private:
  /// The selected or typed device name
  QString deviceName(void) const;

  /// Selected plugin name
  QString pluginName(void) const;

  json m_conn;

  QLineEdit* m_editName;
  QComboBox* m_comboInterface;
  QStackedWidget* m_stack;

  // Qt CAN bus plugin
  QComboBox* m_comboPlugin;
  QComboBox* m_comboDevice;
  QLabel* m_labelHint;
  QComboBox* m_comboBitrate;
  QCheckBox* m_chkCanFd;
  QComboBox* m_comboDataBitrate;
  QCheckBox* m_chkReceiveOwn;

  // CANAL driver
  QLineEdit* m_editPath;
  QLineEdit* m_editConfig;
  QLineEdit* m_editFlags;
};

#endif // CDLGCONNSETTINGSRAWCAN_H
