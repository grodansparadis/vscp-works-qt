// sessiontheme.h
//
// The dark and light theme of a session window, shared with the windows it
// opens (the realtime measurement windows).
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

#ifndef SESSIONTHEME_H
#define SESSIONTHEME_H

#include <QApplication>
#include <QColor>
#include <QPalette>
#include <QString>

/// The palette of a session window in the dark (or light) theme
inline QPalette
vscpworks_themePalette(bool dark)
{
  QPalette themePalette = QApplication::palette();
  if (dark) {
    themePalette.setColor(QPalette::Window, QColor("#0b0b0b"));
    themePalette.setColor(QPalette::WindowText, QColor("#e5e5e5"));
    themePalette.setColor(QPalette::Base, QColor("#141414"));
    themePalette.setColor(QPalette::AlternateBase, QColor("#1d1d1d"));
    themePalette.setColor(QPalette::Text, QColor("#e5e5e5"));
    themePalette.setColor(QPalette::Button, QColor("#262626"));
    themePalette.setColor(QPalette::ButtonText, QColor("#e5e5e5"));
    themePalette.setColor(QPalette::Mid, QColor("#3f3f3f"));
    themePalette.setColor(QPalette::Midlight, QColor("#262626"));
    themePalette.setColor(QPalette::Highlight, QColor("#3b2f0a"));
    themePalette.setColor(QPalette::HighlightedText, QColor("#fef08a"));
    themePalette.setColor(QPalette::ToolTipBase, QColor("#141414"));
    themePalette.setColor(QPalette::ToolTipText, QColor("#e5e5e5"));
  }
  return themePalette;
}

/// The style sheet of a session window in the dark theme (empty for light)
inline QString
vscpworks_themeStyleSheet(bool dark)
{
  QString style;
  if (dark) {
    style = QStringLiteral(R"(
      QDialog, QWidget { background-color: #0b0b0b; color: #e5e5e5; }
      QMenuBar { background-color: #0b0b0b; color: #e5e5e5; }
      QMenuBar::item:selected, QMenu::item:selected { background-color: #3f3f3f; }
      QMenu { background-color: #141414; color: #e5e5e5; border: 1px solid #3f3f3f; }
      QToolBar { background-color: #0b0b0b; color: #e5e5e5; }
      QGroupBox { background-color: #141414; color: #e5e5e5; border: 1px solid #3f3f3f; }
      QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox, QTextBrowser {
        background-color: #141414; color: #e5e5e5; border: 1px solid #3f3f3f;
      }
      QComboBox QAbstractItemView { background-color: #141414; color: #e5e5e5; }
      QPushButton, QToolButton { background-color: #262626; color: #e5e5e5; border: 1px solid #3f3f3f; }
      QPushButton:hover, QToolButton:hover { background-color: #3f3f3f; }
      QTableWidget {
        background-color: #141414; alternate-background-color: #1d1d1d; color: #e5e5e5;
        gridline-color: #3f3f3f; selection-background-color: #3b2f0a; selection-color: #fef08a;
      }
      QHeaderView::section { background-color: #0b0b0b; color: #a3a3a3; border: 1px solid #3f3f3f; }
      QCheckBox { color: #e5e5e5; }
      QLCDNumber { color: #fbbf24; }
      QProgressBar { background-color: #141414; border: 1px solid #3f3f3f; border-radius: 3px; }
      QProgressBar::chunk { background-color: #fbbf24; }
    )");
  }
  return style;
}

#endif
