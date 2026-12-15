// cdlgnameguids.h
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

#ifndef CDLGNAMEGUIDS_H
#define CDLGNAMEGUIDS_H

#include <QDialog>
#include <QString>

#include <array>
#include <cstdint>
#include <vector>

class QCheckBox;
class QLineEdit;
class QRadioButton;
class QSpinBox;
class QTableWidget;
class QLabel;

/*!
  Give known-GUID names to the GUIDs of several session rows at once.

  The rows are the selected ones or all of them; a GUID pattern picks the
  GUIDs among them ("**" matches any byte, a "*" at the end matches the rest:
  "FF:FF:FF:FF:FF:FF:FF:FE:7C:DF:A1:BD:49:AC:**:**"). Each GUID found, in row
  order and once, gets a name from a template with mustache tags:

    {{n}}        autonumber, from the start value
    {{n:3}}      autonumber with at least 3 digits (zero padded)
    {{guid}}     the whole GUID
    {{guid[i]}}  GUID byte i (0-15) as two hex digits
    {{nickname}} GUID byte 15 in decimal (the nickname of a Level I node)
*/
class CDlgNameGuids : public QDialog {
  Q_OBJECT

public:
  typedef std::array<uint8_t, 16> guid_t;

  /*!
    @param selectedGuids GUIDs of the selected rows, in row order
    @param allGuids GUIDs of all rows, in row order
    @param parent Parent window
  */
  CDlgNameGuids(const std::vector<guid_t> &selectedGuids,
                const std::vector<guid_t> &allGuids,
                QWidget *parent = nullptr);

  /// Tell if a GUID matches a pattern (see the class description)
  static bool matchGuid(const guid_t &guid, const QString &pattern);

  /// Name from the template for a GUID and autonumber
  static QString expandTemplate(const QString &tmpl, const guid_t &guid, int number);

  /// GUID as "FF:FF:...:00"
  static QString guidToString(const guid_t &guid);

private slots:
  void updatePreview(void);
  void accept(void) override;

private:
  /// The GUIDs to name: in scope, matching the pattern, each once
  std::vector<guid_t> matchingGuids(void) const;

  std::vector<guid_t> m_selectedGuids;
  std::vector<guid_t> m_allGuids;

  QRadioButton *m_radioSelected;
  QRadioButton *m_radioAll;
  QLineEdit *m_editPattern;
  QLineEdit *m_editTemplate;
  QSpinBox *m_spinStart;
  QCheckBox *m_chkOverwrite;
  QTableWidget *m_tablePreview;
  QLabel *m_labelCount;
};

#endif // CDLGNAMEGUIDS_H
