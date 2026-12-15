// cfrmmdftest.h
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

#ifndef CFRMMDFTEST_H
#define CFRMMDFTEST_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <mdf.h>

#include <QDialog>
#include <QStringList>

#include <memory>
#include <set>
#include <string>

QT_BEGIN_NAMESPACE
class QCheckBox;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QTableWidget;
QT_END_NAMESPACE

/*!
  Step-by-step validation of an MDF, from a file or a URL: syntax, the
  parser's own warnings, module information, registers, remote variables,
  decision matrix, events and file links. Laid out as the VSCP Link protocol
  test.
*/
class CFrmMdfTest : public QDialog {
  Q_OBJECT

public:
  CFrmMdfTest(QWidget* parent, const QString& location = QString());
  ~CFrmMdfTest();

private slots:
  void showHelp(void);
  void browse();
  void runSelectedStep();
  void runAllSteps();
  void clearLog();

private:
  enum class StepResult { NotRun = 0, Pass, Fail, Skipped, Warning };

  enum Step {
    STEP_LOAD = 0,
    STEP_SYNTAX,
    STEP_PARSE,
    STEP_PARSER_MESSAGES,
    STEP_MODULE,
    STEP_REGISTERS,
    STEP_REMOTE_VARS,
    STEP_DMATRIX,
    STEP_EVENTS,
    STEP_FILES,
    STEP_LINKS,
    STEP_COUNT
  };

  bool runStepByRow(int row);
  StepResult stepLoad(QString& details);
  StepResult stepSyntax(QString& details);
  StepResult stepParse(QString& details);
  StepResult stepParserMessages(QString& details);
  StepResult stepModule(QString& details);
  StepResult stepRegisters(QString& details);
  StepResult stepRemoteVariables(QString& details);
  StepResult stepDecisionMatrix(QString& details);
  StepResult stepEvents(QString& details);
  StepResult stepFiles(QString& details);
  StepResult stepLinks(QString& details);

  /// URLs of all file entries (manuals, firmware, pictures, ...) with a label
  QList<QPair<QString, QString>> fileUrls(void);

  /// Tell if a register byte (page, offset) is described by the MDF
  bool isRegisterByte(uint16_t page, uint32_t offset) const;

  bool requireParsed(QString& details);
  void resetStepResults();
  void setupUi();
  void addStepRows();
  void setStepResult(int row, StepResult result, const QString& details);
  void appendLog(const QString& text);

  std::string m_path;              // Local copy of the MDF
  bool m_bLoaded;                  // Local copy there
  bool m_bParsed;                  // Parsed OK
  std::unique_ptr<CMDF> m_mdf;     // The parsed MDF
  QStringList m_parserMessages;    // Warnings and errors from the parser
  std::set<uint64_t> m_regBytes;   // (page << 32) | offset of every register byte

  QLineEdit* m_editLocation;
  QPushButton* m_btnBrowse;
  QCheckBox* m_chkLinks;
  QTableWidget* m_stepTable;
  QPlainTextEdit* m_logEdit;
  QPushButton* m_runStepButton;
  QPushButton* m_runAllButton;
  QPushButton* m_clearLogButton;
};

#endif // CFRMMDFTEST_H
