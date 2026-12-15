// cfrmregistertest.h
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

#ifndef CFRMREGISTERTEST_H
#define CFRMREGISTERTEST_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <vscp-client-base.h>

#include <guid.h>
#include <mdf.h>
#include <register.h>

#include <QDialog>
#include <QVector>

#include <atomic>
#include <memory>

QT_BEGIN_NAMESPACE
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QRadioButton;
class QSpinBox;
class QTableWidget;
QT_END_NAMESPACE

/*!
  Step-by-step test of register access to a node: the standard registers,
  then the MDF the node points at and the device registers it describes.
  Laid out as the VSCP Link protocol test. The node is addressed as the node
  configuration window does: a full Level II node by its GUID, a Level I node
  by its nickname on an interface.
*/
class CFrmRegisterTest : public QDialog {
  Q_OBJECT

public:
  CFrmRegisterTest(QWidget* parent, json* pconn);
  ~CFrmRegisterTest();

private slots:
  void showHelp(void);
  void onConnectionSelectionChanged(int index);
  void runSelectedStep();
  void runAllSteps();
  void clearLog();
  void selectGuid();

private:
  enum class StepResult { NotRun = 0, Pass, Fail, Skipped };

  enum Step {
    STEP_INIT = 0,
    STEP_CONNECT,
    STEP_READ_GUID,
    STEP_READ_STDREGS,
    STEP_CHECK_STDREGS,
    STEP_WRITE_READBACK,
    STEP_DOWNLOAD_MDF,
    STEP_PARSE_MDF,
    STEP_READ_USERREGS,
    STEP_CHECK_USERREGS,
    STEP_REMOTE_VARS,
    STEP_DISCONNECT,
    STEP_COUNT
  };

  bool runStepByRow(int row);
  bool stepInitializeClient(QString& details);
  bool stepConnect(QString& details);
  bool stepReadGuid(QString& details);
  bool stepReadStandardRegisters(QString& details);
  bool stepCheckStandardRegisters(QString& details);
  bool stepWriteReadBack(QString& details, bool& skipped);
  bool stepDownloadMdf(QString& details);
  bool stepParseMdf(QString& details);
  bool stepReadUserRegisters(QString& details);
  bool stepCheckUserRegisters(QString& details);
  bool stepRemoteVariables(QString& details);
  bool stepDisconnect(QString& details);

  /// Node and interface GUIDs from the addressing settings
  bool getNodeGuids(cguid& guidNode, cguid& guidInterface, QString& details);
  bool isFullLevel2(void) const;
  uint32_t timeout(void) const;
  bool requireConnected(QString& details);

  bool resetClient();
  void loadAvailableConnections(const QString& preferredUuid);
  void applySelectedConnection(int index);
  void resetStepResults();
  void setupUi();
  void addStepRows();
  void setStepResult(int row, StepResult result, const QString& details);
  void appendLog(const QString& text);

  json m_connObject;
  CVscpClient::connType m_connType;
  CVscpClient* m_vscpClient;
  QVector<json> m_connections;
  std::atomic<uint32_t> m_cntEvents; // Events the receive callback got

  // State from the steps
  std::unique_ptr<CStandardRegisters> m_stdregs;
  std::unique_ptr<CUserRegisters> m_userregs;
  std::unique_ptr<CMDF> m_mdf;
  bool m_bStdRegsRead;
  bool m_bMdfDownloaded;
  bool m_bMdfParsed;
  bool m_bUserRegsRead;
  std::string m_mdfPath;

  QComboBox* m_connectionCombo;
  QLabel* m_connInfoLabel;
  QRadioButton* m_radioLevel2;
  QRadioButton* m_radioLevel1;
  QLineEdit* m_editNodeGuid;
  QPushButton* m_btnSetGuid;
  QLineEdit* m_editInterfaceGuid;
  QSpinBox* m_spinNickname;
  QSpinBox* m_spinTimeout;
  QCheckBox* m_chkWriteTest;
  QTableWidget* m_stepTable;
  QPlainTextEdit* m_logEdit;
  QPushButton* m_runStepButton;
  QPushButton* m_runAllButton;
  QPushButton* m_clearLogButton;
};

#endif // CFRMREGISTERTEST_H
