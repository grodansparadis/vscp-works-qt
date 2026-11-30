// rs232_session_regressions.cpp
//
// Raw RS-232 terminal window against a virtual serial port pair (socat).
// Skipped (exit code 77) when socat is not installed.
//

#include "../src/cfrmrs232session.cpp"

#include <QApplication>
#include <QElapsedTimer>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

#include <cstdio>
#include <cstdlib>
#include <functional>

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

bool
waitFor(const std::function<bool()>& condition, int ms = 3000)
{
  QElapsedTimer timer;
  timer.start();
  while (timer.elapsed() < ms) {
    QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    if (condition()) {
      return true;
    }
    QTest::qWait(10);
  }
  return condition();
}

/// Read what the window sent until it has at least size bytes
QByteArray
readPeer(QSerialPort& peer, int size)
{
  QByteArray data;
  waitFor([&]() {
    peer.waitForReadyRead(10);
    data += peer.readAll();
    return data.size() >= size;
  });
  return data;
}

QAction*
action(QWidget* window, const QString& text)
{
  for (QAction* act : window->findChildren<QAction*>()) {
    if (act->text() == text) {
      return act;
    }
  }
  return nullptr;
}

bool
statusContains(QWidget* window, const QString& text)
{
  for (QLabel* label : window->findChildren<QLabel*>()) {
    if (label->text().contains(text)) {
      return true;
    }
  }
  return false;
}

/// Fill in the next file dialog with path and accept it (tries until it closes)
void
answerFileDialog(const QString& path)
{
  QTimer* timer = new QTimer;
  timer->setInterval(50);
  QObject::connect(timer, &QTimer::timeout, [timer, path]() {
    bool open = false;
    for (QWidget* widget : QApplication::topLevelWidgets()) {
      QFileDialog* dialog = qobject_cast<QFileDialog*>(widget);
      if ((nullptr != dialog) && dialog->isVisible()) {
        open = true;
        // Type the path as a user would (Qt's own dialog, see AA_DontUseNativeDialogs)
        QLineEdit* name = dialog->findChild<QLineEdit*>("fileNameEdit");
        if (nullptr != name) {
          name->setText(path);
        }
        QMetaObject::invokeMethod(dialog, "accept", Qt::QueuedConnection);
      }
    }
    if (!open && timer->property("seen").toBool()) {
      timer->stop();
      timer->deleteLater();
    }
    timer->setProperty("seen", timer->property("seen").toBool() || open);
  });
  timer->start();
}

} // namespace

int
main(int argc, char* argv[])
{
  qputenv("QT_QPA_PLATFORM", "offscreen");
  QApplication::setAttribute(Qt::AA_DontUseNativeDialogs); // File dialogs the test can answer
  QApplication app(argc, argv);

  const QString socat = QStandardPaths::findExecutable("socat");
  if (socat.isEmpty()) {
    std::printf("SKIP socat not found\n");
    return 77;
  }

  QTemporaryDir dir;
  const QString windowSide = dir.filePath("window");
  const QString peerSide   = dir.filePath("peer");
  QProcess pair;
  pair.start(socat,
             { QString("pty,raw,echo=0,link=%1").arg(windowSide), QString("pty,raw,echo=0,link=%1").arg(peerSide) });
  if (!waitFor([&]() { return QFileInfo::exists(windowSide) && QFileInfo::exists(peerSide); })) {
    std::printf("SKIP socat could not create a serial port pair\n");
    return 77;
  }

  QSerialPort peer(peerSide);
  peer.setBaudRate(115200);
  check(peer.open(QIODevice::ReadWrite), "The test side of the pair opens");

  json conn = { { "type", VSCPWORKS_CONNTYPE_RS232 },
                { "name", "test" },
                { "uuid", "rs232-test" },
                { "port", windowSide.toStdString() },
                { "baudrate", 115200 },
                { "enter", "cr" },
                { "addcr", true } };
  {
    CFrmRs232Session window(nullptr, &conn);
    window.show();
    CRs232TerminalView* view = window.findChild<CRs232TerminalView*>();
    check(nullptr != view, "The window has a terminal view");
    check(waitFor([&]() { return statusContains(&window, "115200 8N1"); }), "The port opens at start");

    // Received text is shown
    peer.write("hello\r\nwor");
    peer.write("ld\n");
    peer.flush();
    check(waitFor([&]() { return view->toPlainText().startsWith("hello\nworld\n"); }), "Received lines are shown");

    // Keys are sent as on a terminal
    view->setFocus();
    QTest::keyClicks(view, "ab");
    QTest::keyClick(view, Qt::Key_Return);
#ifdef Q_OS_MACOS
    QTest::keyClick(view, Qt::Key_C, Qt::MetaModifier);
#else
    QTest::keyClick(view, Qt::Key_C, Qt::ControlModifier);
#endif
    QTest::keyClick(view, Qt::Key_Up);
    QTest::keyClick(view, Qt::Key_Backspace);
    const QByteArray sent = readPeer(peer, 8);
    check(sent == QByteArray("ab\r\x03\x1b[A\x08"), "Keys are sent: text, CR, Ctrl+C, arrow, BS");

    // Local echo
    QAction* echo = action(&window, "Echo");
    check(nullptr != echo, "The Echo action exists");
    if (nullptr != echo) {
      echo->trigger();
      QTest::keyClicks(view, "xyz");
      check(waitFor([&]() { return view->toPlainText().contains("xyz"); }), "Local echo shows typed text");
      check(readPeer(peer, 3) == "xyz", "Echoed text is still sent");
    }

    // XMODEM receive from sx (lrzsz), when it is installed
    const QString sx = QStandardPaths::findExecutable("sx");
    QAction* receive = action(&window, "Receive file");
    check(nullptr != receive, "The Receive file action exists");
    if (!sx.isEmpty() && (nullptr != receive)) {
      peer.close(); // sx talks to the device side now
      QByteArray content;
      for (int i = 0; i < 3000; i++) {
        content.append(static_cast<char>((i * 7) & 0xff));
      }
      QFile source(dir.filePath("send.bin"));
      source.open(QIODevice::WriteOnly);
      source.write(content);
      source.close();

      for (const bool big : { false, true }) {
        const QString target = dir.filePath(big ? "received-1k.bin" : "received.bin");
        answerFileDialog(target);
        receive->trigger(); // Returns when the dialog is answered
        check(receive->isChecked(), "Receive file is on while receiving");

        QProcess sender;
        sender.start("sh",
                     { "-c",
                       QString("exec '%1' %2 '%3' <'%4' >'%4'")
                         .arg(sx, big ? "-k" : "", source.fileName(), peerSide) });
        // The window answers in the event loop, so do not block it
        check(waitFor([&]() { return QProcess::NotRunning == sender.state(); }, 20000) &&
                (0 == sender.exitCode()),
              "sx sends the file");
        if ((QProcess::NotRunning != sender.state()) || (0 != sender.exitCode())) {
          std::fprintf(stderr, "sx: %s\n", sender.readAllStandardError().constData());
        }
        if (QProcess::NotRunning != sender.state()) {
          sender.kill();
          sender.waitForFinished(1000);
        }
        check(waitFor([&]() { return !receive->isChecked(); }, 5000), "The receive ends");

        QFile result(target);
        result.open(QIODevice::ReadOnly);
        const QByteArray got = result.readAll();
        check(got.startsWith(content), big ? "XMODEM-1K: the file is received" : "XMODEM: the file is received");
        check(got.mid(content.size()).count(char(0x1a)) == (got.size() - content.size()),
              "Only padding follows the file");
        check(statusContains(&window, "File received"), "The status line says the file was received");
      }
      check(peer.open(QIODevice::ReadWrite), "The test side opens again");
    }

    // The device goes away
    peer.close();
    pair.kill();
    pair.waitForFinished(3000);
    QTest::keyClicks(view, "q"); // Writing to the dead port also reports it
    check(waitFor([&]() { return statusContains(&window, "lost") || statusContains(&window, "closed"); }, 5000),
          "A lost port is reported");
  }

  // A port that does not exist
  {
    json missing   = conn;
    missing["port"] = dir.filePath("no-such-port").toStdString();
    CFrmRs232Session window(nullptr, &missing);
    window.show();
    check(waitFor([&]() { return statusContains(&window, "Cannot open"); }), "A missing port is reported");
  }

  if (failures) {
    std::fprintf(stderr, "%d failure(s)\n", failures);
    return EXIT_FAILURE;
  }
  std::printf("PASS rs232 session 0 failure(s)\n");
  return EXIT_SUCCESS;
}
