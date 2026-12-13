// cdlgnewconnection.h
//
// This file is part of the VSCP (https://www.vscp.org)
//
// The MIT License (MIT)
//
// Copyright (C) 2000-2026 Ake Hedman, Grodans Paradis AB
// <info@grodansparadis.com>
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

#ifndef CDLGNEWCONNECTION_H
#define CDLGNEWCONNECTION_H

#include "vscp-client-base.h"

#include <QDialog>
#include <QListWidgetItem>

namespace Ui {
class CDlgNewConnection;
}

/*!
  Selection ids of the raw connection types in the new connection dialog.
  A raw MQTT connection is stored as an MQTT connection with "raw": true.
  A raw CAN connection is stored with its own type, the same number
  (VSCPWORKS_CONNTYPE_RAWCAN, see cdlgconnsettingsrawcan.h). 100 and 101 are
  Bluetooth LE and raw RS-232 (cdlgconnsettingsble.h, cdlgconnsettingsrs232.h).
*/
constexpr int VSCPWORKS_NEWCONN_RAWMQTT = 102;
constexpr int VSCPWORKS_NEWCONN_RAWCAN  = 103;


class CDlgNewConnection : public QDialog
{
    Q_OBJECT

public:
    

public:
    explicit CDlgNewConnection(QWidget *parent = nullptr);
    ~CDlgNewConnection();

    /*!
        Add connection items
    */
    void addConnectionItems(void);

    /*!
        Called when the connection list is clicked
    */
    void onClicked(QListWidgetItem* item);

    /*!
        Called when the connection list is double clicked
    */
    void onDoubleClicked(QListWidgetItem* item);

    /*!
        Return the selected communication type
    */
    CVscpClient::connType getSelectedType(void);

private slots:
  /*!
    Open the manual page for this dialog
  */
  void showHelp(void);

    void importFromClipboard();
    void importFromFile();

public:
    bool importRequested(void) const;

private:

    Ui::CDlgNewConnection *ui;

    void createMenu();
    void createHorizontalGroupBox();
    void createGridGroupBox();
    void createFormGroupBox();

    /*! 
        This variable holds the connection type that 
        the used select
    */
    CVscpClient::connType m_selected_type;
    bool m_import_requested;
};


#endif // CDLGNEWCONNECTION_H
