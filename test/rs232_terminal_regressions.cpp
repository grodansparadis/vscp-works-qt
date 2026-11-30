// rs232_terminal_regressions.cpp
//
// Terminal emulation of the raw RS-232 window (no serial port needed)
//

#include "../src/rs232terminal.h"

#include <cstdio>
#include <cstdlib>

namespace {

int failures = 0;

void
check(bool condition, const char* message)
{
  if (!condition) {
    std::fprintf(stderr, "FAIL %s\n", message);
    failures++;
  }
}

/// All lines shown (finished lines and the current one)
QStringList
screen(CRs232Terminal& term)
{
  QStringList lines = term.takeFinishedLines();
  lines.append(term.currentLine());
  return lines;
}

CRs232Terminal
terminal(bool addCr = true, bool addLf = false, bool hex = false)
{
  CRs232Terminal term;
  CRs232Terminal::Options options;
  options.addCr = addCr;
  options.addLf = addLf;
  options.hex   = hex;
  term.setOptions(options);
  return term;
}

} // namespace

int
main()
{
  {
    CRs232Terminal term = terminal();
    term.feed("hello\r\nworld");
    check(screen(term) == QStringList({ "hello", "world" }), "CR LF ends a line");
    check(term.column() == 5, "Column follows the text");
  }
  {
    CRs232Terminal term = terminal(true);
    term.feed("one\ntwo\n");
    check(screen(term) == QStringList({ "one", "two", "" }), "Add CR: a bare LF starts at column 0");
  }
  {
    CRs232Terminal term = terminal(false);
    term.feed("one\ntwo");
    check(screen(term) == QStringList({ "one", "   two" }), "Without add CR a bare LF keeps the column");
  }
  {
    CRs232Terminal term = terminal(true, true);
    term.feed("a\rb\r");
    check(screen(term) == QStringList({ "a", "b", "" }), "Add LF: a bare CR also starts a new line");
  }
  {
    CRs232Terminal term = terminal();
    term.feed("12345\rab");
    check(screen(term) == QStringList({ "ab345" }), "CR then text overwrites the line");
    term.feed("\x1b[K");
    check(term.currentLine() == "ab", "ESC [K erases to the end of the line");
  }
  {
    CRs232Terminal term = terminal();
    term.feed("abc\b\bX");
    check(term.currentLine() == "aXc", "BS moves left, the next character overwrites");
    term.feed("\tY");
    check(term.currentLine() == "aXc     Y", "TAB goes to the next multiple of 8");
  }
  {
    CRs232Terminal term = terminal();
    term.feed("\x1b[1;31mred\x1b[0m text");
    check(term.currentLine() == "red text", "Color sequences are skipped");
    term.feed("\x1b[5D");
    term.feed("T");
    check(term.currentLine() == "redTtext", "ESC [n D moves the cursor left");
    term.feed("\x1b]0;window title\x07!");
    check(term.currentLine() == "redT!ext", "OSC sequences (window title) are skipped");
  }
  {
    CRs232Terminal term = terminal();
    term.feed("old\r\nlines\r\n\x1b[2J\x1b[Hnew");
    check(term.takeClear(), "ESC [2J clears the screen");
    check(screen(term) == QStringList({ "new" }), "Only text after the clear is left");
    term.feed("\f");
    check(term.takeClear(), "FF clears the screen");
    check(!term.takeClear(), "The clear flag is taken once");
  }
  {
    CRs232Terminal term = terminal();
    term.feed("\x07");
    check(term.takeBell() && !term.takeBell(), "BEL rings once");
  }
  {
    CRs232Terminal term = terminal();
    const QByteArray utf8 = QString::fromUtf8("åäö €").toUtf8();
    term.feed(utf8.left(1)); // Split inside the first character
    term.feed(utf8.mid(1, 5));
    term.feed(utf8.mid(6));
    check(term.currentLine() == QString::fromUtf8("åäö €"), "UTF-8 split between reads is decoded");
  }
  {
    CRs232Terminal term = terminal(true, false, true);
    term.feed(QByteArray("AB\r\n\x00\xff", 6));
    check(term.currentLine() == "41 42 0D 0A 00 FF", "Hex mode shows each byte");
    term.feed(QByteArray(10, 'x'));
    const QStringList lines = term.takeFinishedLines();
    check(lines.size() == 1 && lines.first().startsWith("41 42 0D 0A 00 FF 78") &&
            lines.first().endsWith("  AB....xxxxxxxxxx"),
          "16 hex bytes per line, then the printable characters");
  }
  {
    CRs232Terminal term = terminal();
    term.feed(QByteArray(CRs232Terminal::MAX_LINE + 10, 'z'));
    const QStringList lines = screen(term);
    check(lines.size() == 2 && lines.first().size() == CRs232Terminal::MAX_LINE && lines.last().size() == 10,
          "Very long lines are wrapped");
  }

  if (failures) {
    std::fprintf(stderr, "%d failure(s)\n", failures);
    return EXIT_FAILURE;
  }
  std::printf("PASS rs232 terminal 0 failure(s)\n");
  return EXIT_SUCCESS;
}
