// rs232terminal.cpp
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

#include "rs232terminal.h"

#include <algorithm>

///////////////////////////////////////////////////////////////////////////////
// reset
//

void
CRs232Terminal::reset(void)
{
  m_finished.clear();
  m_line.clear();
  m_col      = 0;
  m_bell     = false;
  m_clear    = false;
  m_esc      = Esc::None;
  m_oscEsc   = false;
  m_csiParams.clear();
  m_text.clear();
  m_utf8     = QStringDecoder(QStringDecoder::Utf8);
  m_hexCount = 0;
  m_hexAscii.clear();
}

///////////////////////////////////////////////////////////////////////////////
// setOptions
//

void
CRs232Terminal::setOptions(const Options& options)
{
  if (options.hex != m_options.hex) {
    // Start the new mode on a line of its own
    flushText();
    if (m_options.hex && m_hexCount) {
      finishHexLine();
    }
    else if (!m_line.isEmpty()) {
      newLine();
    }
    m_col = 0;
  }
  m_options = options;
}

///////////////////////////////////////////////////////////////////////////////
// takeFinishedLines / takeBell / takeClear
//

QStringList
CRs232Terminal::takeFinishedLines(void)
{
  QStringList lines;
  lines.swap(m_finished);
  return lines;
}

bool
CRs232Terminal::takeBell(void)
{
  bool bell = m_bell;
  m_bell    = false;
  return bell;
}

bool
CRs232Terminal::takeClear(void)
{
  bool clear = m_clear;
  m_clear    = false;
  return clear;
}

///////////////////////////////////////////////////////////////////////////////
// feed
//

void
CRs232Terminal::feed(const QByteArray& data)
{
  if (m_options.hex) {
    feedHex(data);
    return;
  }

  for (const char c : data) {
    const unsigned char b = static_cast<unsigned char>(c);

    switch (m_esc) {
      case Esc::Escape:
        if ('[' == c) {
          m_esc = Esc::Csi;
          m_csiParams.clear();
        }
        else if (']' == c) {
          m_esc    = Esc::Osc;
          m_oscEsc = false;
        }
        else {
          if ('c' == c) {
            clearScreen(); // ESC c: reset terminal
          }
          m_esc = Esc::None; // Other two-byte sequences are skipped
        }
        continue;

      case Esc::Csi:
        if ((b >= 0x40) && (b <= 0x7e)) {
          csi(c);
          m_esc = Esc::None;
        }
        else if (m_csiParams.size() < 32) {
          m_csiParams.append(c);
        }
        else {
          m_esc = Esc::None; // Not a sequence we know, give up
        }
        continue;

      case Esc::Osc:
        // Ends with BEL or ESC backslash
        if (0x07 == b || (m_oscEsc && '\\' == c)) {
          m_esc = Esc::None;
        }
        m_oscEsc = (0x1b == b);
        continue;

      case Esc::None:
        break;
    }

    if ((b >= 0x20) && (0x7f != b)) {
      m_text.append(c); // Printable (or part of a UTF-8 character)
      continue;
    }

    flushText();
    switch (b) {
      case 0x0d: // CR
        m_col = 0;
        if (m_options.addLf) {
          newLine();
        }
        break;

      case 0x0a: // LF
        if (m_options.addCr) {
          m_col = 0;
        }
        newLine();
        break;

      case 0x08: // BS
        if (m_col > 0) {
          m_col--;
        }
        break;

      case 0x09: // TAB
        m_col = std::min(MAX_LINE - 1, (m_col / 8 + 1) * 8);
        break;

      case 0x07: // BEL
        m_bell = true;
        break;

      case 0x0c: // FF
        clearScreen();
        break;

      case 0x1b: // ESC
        m_esc = Esc::Escape;
        break;

      default: // Other control characters are not shown
        break;
    }
  }
  flushText();
}

///////////////////////////////////////////////////////////////////////////////
// flushText
//
// Decode printable bytes. The decoder keeps a character split between two
// reads until the rest arrives.

void
CRs232Terminal::flushText(void)
{
  if (m_text.isEmpty()) {
    return;
  }
  const QString text = m_utf8.decode(m_text);
  m_text.clear();
  for (const QChar ch : text) {
    putChar(ch);
  }
}

///////////////////////////////////////////////////////////////////////////////
// putChar
//

void
CRs232Terminal::putChar(QChar ch)
{
  if (m_col >= MAX_LINE) {
    // Wrap very long lines
    m_col = 0;
    newLine();
  }
  if (m_col < m_line.size()) {
    m_line[m_col] = ch; // Overwrite (after CR or cursor left)
  }
  else {
    if (m_col > m_line.size()) {
      m_line.append(QString(m_col - m_line.size(), QChar(' ')));
    }
    m_line.append(ch);
  }
  m_col++;
}

///////////////////////////////////////////////////////////////////////////////
// newLine
//

void
CRs232Terminal::newLine(void)
{
  m_finished.append(m_line);
  m_line.clear(); // The column is kept, writing there pads with spaces
}

///////////////////////////////////////////////////////////////////////////////
// clearScreen
//

void
CRs232Terminal::clearScreen(void)
{
  m_finished.clear();
  m_line.clear();
  m_col   = 0;
  m_clear = true;
}

///////////////////////////////////////////////////////////////////////////////
// csi
//
// ESC [ params final

void
CRs232Terminal::csi(char final)
{
  // First numeric parameter (missing = 0)
  int n = 0;
  for (const char c : m_csiParams) {
    if (c < '0' || c > '9') {
      break;
    }
    n = std::min(9999, n * 10 + (c - '0'));
  }
  const int count = (0 == n) ? 1 : n;

  switch (final) {
    case 'C': // Cursor right
      m_col = std::min(MAX_LINE - 1, m_col + count);
      break;

    case 'D': // Cursor left
      m_col = std::max(0, m_col - count);
      break;

    case 'G': // Cursor to column
      m_col = std::min(MAX_LINE - 1, count - 1);
      break;

    case 'K': // Erase in line
      if (0 == n) {
        m_line.truncate(m_col); // To the end
      }
      else if (1 == n) {
        for (int i = 0; i <= m_col && i < m_line.size(); i++) {
          m_line[i] = ' '; // From the start
        }
      }
      else {
        m_line.clear(); // Whole line
      }
      break;

    case 'J': // Erase in display
      if ((2 == n) || (3 == n)) {
        clearScreen();
      }
      else if (0 == n) {
        m_line.truncate(m_col); // Below the cursor: only this line is left
      }
      break;

    default: // Colors (m), cursor up/down, modes ... have no meaning here
      break;
  }
}

///////////////////////////////////////////////////////////////////////////////
// Hex mode
//

void
CRs232Terminal::feedHex(const QByteArray& data)
{
  for (const char c : data) {
    const unsigned char b = static_cast<unsigned char>(c);
    if (m_hexCount) {
      m_line.append(' ');
    }
    m_line.append(QString("%1").arg(b, 2, 16, QChar('0')).toUpper());
    m_hexAscii.append(((b >= 0x20) && (b < 0x7f)) ? QChar(c) : QChar('.'));
    m_col = m_line.size();
    if (++m_hexCount >= HEX_PER_LINE) {
      finishHexLine();
    }
  }
}

void
CRs232Terminal::finishHexLine(void)
{
  // Pad so the characters line up
  const int width = HEX_PER_LINE * 3 - 1;
  if (m_line.size() < width) {
    m_line.append(QString(width - m_line.size(), QChar(' ')));
  }
  m_line.append("  ");
  m_line.append(m_hexAscii);
  newLine();
  m_hexAscii.clear();
  m_hexCount = 0;
  m_col      = 0;
}
