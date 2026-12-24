// cfrmtftpserver.h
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

#ifndef CFRMTFTPSERVER_H
#define CFRMTFTPSERVER_H

#include "tftpserver.h"

#include <QDialog>
#include <QHash>

QT_BEGIN_NAMESPACE
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;
QT_END_NAMESPACE

/*!
  The TFTP server window (Tools/TFTP server...): the folder to serve, the
  address and port, uploads, and a list of the transfers with their
  progress. The server runs while the window is open.
*/
class CFrmTftpServer : public QDialog {
  Q_OBJECT

public:
  explicit CFrmTftpServer(QWidget* parent = nullptr);
  ~CFrmTftpServer();

protected:
  void closeEvent(QCloseEvent* ev) override;
  /// Esc closes the window (and asks first if transfers are running)
  void reject() override { close(); }

private slots:
  void startStop();
  void browse();
  void openFolder();
  void showHelp();
  void onStarted(int id, const QString& peer, const QString& file, CTftpServer::Direction dir, qint64 size);
  void onProgress(int id, qint64 bytes);
  void onFinished(int id, bool ok, const QString& message, qint64 bytes, qint64 ms);
  void onLog(const QString& text);

private:
  void loadSettings();
  void saveSettings();
  void updateState();
  void fillAddresses();

  CTftpServer* m_server = nullptr;

  QLineEdit* m_editFolder   = nullptr;
  QComboBox* m_comboAddress = nullptr;
  QSpinBox* m_spinPort      = nullptr;
  QCheckBox* m_chkWrite     = nullptr;
  QCheckBox* m_chkOverwrite = nullptr;
  QSpinBox* m_spinTimeout   = nullptr;
  QSpinBox* m_spinRetries   = nullptr;
  QSpinBox* m_spinMaxUpload = nullptr;
  QPushButton* m_btnStart   = nullptr;
  QLabel* m_labelState      = nullptr;
  QTableWidget* m_table     = nullptr;
  QPlainTextEdit* m_log     = nullptr;
  QList<QWidget*> m_settingsWidgets; // disabled while the server runs

  QHash<int, int> m_rows;     // transfer id -> table row
  QHash<int, qint64> m_sizes; // transfer id -> size (-1 unknown)
};

#endif // CFRMTFTPSERVER_H
