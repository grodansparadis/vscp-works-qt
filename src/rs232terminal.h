// rs232terminal.h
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

#ifndef RS232TERMINAL_H
#define RS232TERMINAL_H

#include <QByteArray>
#include <QString>
#include <QStringDecoder>
#include <QStringList>

/*!
  Terminal logic of the raw RS-232 window (no widgets, so it can be tested).

  Received bytes are turned into text lines like a simple terminal (as
  minicom shows them in a scrolling window):

    - CR moves to the start of the line, text written then overwrites it
    - LF starts a new line; the column is kept (as on a real terminal) unless
      addCr is set, then LF also does a CR
    - with addLf a received CR also starts a new line
    - BS moves one column left, TAB to the next multiple of 8, BEL rings,
      FF and ESC [2J clear the screen
    - ANSI/VT100 escape sequences: cursor left/right (ESC [n C/D/G),
      erase in line (ESC [K) and clear screen are applied; colors and
      cursor up/down are skipped (they have no meaning in a scrolling view)
    - text is UTF-8, also when a character is split between two reads

  In hex mode every byte is shown as two hex digits, 16 per line, followed
  by the printable characters.
*/
class CRs232Terminal
{
public:
  struct Options
  {
    bool addLf = false; ///< A received CR also starts a new line
    bool addCr = true;  ///< A received LF also moves to the start of the line
    bool hex   = false; ///< Show bytes as hex instead of text
  };

  CRs232Terminal() { reset(); }

  void setOptions(const Options& options);
  const Options& options(void) const { return m_options; }

  /// Process received bytes
  void feed(const QByteArray& data);

  /// Lines completed since the last call, oldest first
  QStringList takeFinishedLines(void);

  /// The line being written (not finished yet)
  const QString& currentLine(void) const { return m_line; }

  /// Cursor column in the current line
  int column(void) const { return m_col; }

  /// True once after a BEL was received
  bool takeBell(void);

  /// True once after the screen was cleared (FF, ESC [2J, ESC c)
  bool takeClear(void);

  /// Forget everything (also the escape and UTF-8 state)
  void reset(void);

  /// Longest line; longer lines are wrapped
  static constexpr int MAX_LINE = 4096;

  /// Hex bytes per line
  static constexpr int HEX_PER_LINE = 16;

private:
  enum class Esc
  {
    None,
    Escape, ///< After ESC
    Csi,    ///< After ESC [
    Osc     ///< After ESC ] (operating system command, skipped)
  };

  void flushText(void);
  void putChar(QChar ch);
  void newLine(void);
  void clearScreen(void);
  void csi(char final);
  void feedHex(const QByteArray& data);
  void finishHexLine(void);

  Options m_options;
  QStringList m_finished;
  QString m_line;
  int m_col;
  bool m_bell;
  bool m_clear;

  Esc m_esc;
  QByteArray m_csiParams;
  bool m_oscEsc;        ///< ESC seen inside OSC (start of ESC \ terminator)
  QByteArray m_text;    ///< Printable bytes not yet decoded
  QStringDecoder m_utf8;

  // Hex mode
  int m_hexCount;
  QString m_hexAscii;
};

#endif // RS232TERMINAL_H
