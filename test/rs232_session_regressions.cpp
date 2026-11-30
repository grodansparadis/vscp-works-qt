// rs232_session_regressions.cpp
//
// Raw RS-232 terminal window against a virtual serial port pair (socat).
// Skipped (exit code 77) when socat is not installed.
//

#include "../src/cfrmrs232session.cpp"

#include <QApplication>
#include <QDir>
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

/*!
  Start an lrzsz tool (sx, rx, sb, rb) on the test side of the serial port
  pair. It runs behind socat with pipes as stdin and stdout, not on the
  pseudo terminal itself: lrzsz flushes its terminal when it exits, and on a
  pseudo terminal that throws away its last answer (an ACK) before the
  window has read it. (On a real serial port the ACK has left by then.)
  The command must not hold spaces, ':' or ',' in its arguments.
*/
void
startLrzsz(QProcess& process, const QString& socat, const QString& port, const QString& command, bool pty = false)
{
  // pty: the tool gets a terminal of its own as its controlling terminal (the Kermits want one)
  process.start(socat,
                { QString("FILE:%1,raw,echo=0").arg(port),
                  QString("EXEC:%1%2").arg(command, pty ? ",pty,setsid,ctty,raw,echo=0" : "") });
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
      check(source.open(QIODevice::WriteOnly), "A test file can be written");
      source.write(content);
      source.close();

      for (const bool big : { false, true }) {
        const QString target = dir.filePath(big ? "received-1k.bin" : "received.bin");
        answerFileDialog(target);
        receive->trigger(); // Returns when the dialog is answered
        check(receive->isChecked(), "Receive file is on while receiving");

        QProcess sender;
        startLrzsz(sender, socat, peerSide, QString("%1 %2 %3").arg(sx, big ? "-k" : "", source.fileName()));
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
        const QByteArray got = result.open(QIODevice::ReadOnly) ? result.readAll() : QByteArray();
        check(got.startsWith(content), big ? "XMODEM-1K: the file is received" : "XMODEM: the file is received");
        check(got.mid(content.size()).count(char(0x1a)) == (got.size() - content.size()),
              "Only padding follows the file");
        check(statusContains(&window, "File received"), "The status line says the file was received");
      }
      check(peer.open(QIODevice::ReadWrite), "The test side opens again");
    }

    // XMODEM send to rx (lrzsz), when it is installed: checksum, CRC and 1K
    const QString rx = QStandardPaths::findExecutable("rx");
    QAction* sendFile = action(&window, "Send file");
    QAction* sendXmodem = action(&window, "Send file with XMODEM...");
    QAction* sendXmodem1k = action(&window, "Send file with XMODEM-1K...");
    check((nullptr != sendFile) && (nullptr != sendXmodem) && (nullptr != sendXmodem1k),
          "The XMODEM send actions exist");
    if (!rx.isEmpty() && (nullptr != sendFile) && (nullptr != sendXmodem) && (nullptr != sendXmodem1k)) {
      peer.close(); // rx talks to the device side now
      QByteArray content;
      for (int i = 0; i < 5000; i++) {
        content.append(static_cast<char>((i * 13 + 5) & 0xff));
      }
      QFile source(dir.filePath("send-x.bin"));
      check(source.open(QIODevice::WriteOnly), "A test file can be written");
      source.write(content);
      source.close();

      const struct
      {
        QAction* act;
        const char* rxOptions;
        const char* name;
      } modes[] = { { sendXmodem, "-b", "checksum" }, { sendXmodem, "-b -c", "crc" }, { sendXmodem1k, "-b -c", "1k" } };
      for (const auto& mode : modes) {
        // rx only writes plain file names in its working directory
        const QString targetName = QString("rx-%1.bin").arg(mode.name);
        const QString target     = dir.filePath(targetName);
        answerFileDialog(source.fileName());
        mode.act->trigger(); // Returns when the dialog is answered
        check(sendFile->isChecked(), "Send file is on while sending with XMODEM");

        QProcess receiver;
        receiver.setWorkingDirectory(dir.path());
        startLrzsz(receiver, socat, peerSide, QString("%1 -q %2 %3").arg(rx, mode.rxOptions, targetName));
        check(waitFor([&]() { return QProcess::NotRunning == receiver.state(); }, 30000) &&
                (0 == receiver.exitCode()),
              mode.name);
        if ((QProcess::NotRunning != receiver.state()) || (0 != receiver.exitCode())) {
          std::fprintf(stderr, "rx %s: %s\n", mode.name, receiver.readAllStandardError().constData());
        }
        if (QProcess::NotRunning != receiver.state()) {
          receiver.kill();
          receiver.waitForFinished(1000);
        }
        check(waitFor([&]() { return !sendFile->isChecked(); }, 5000), "The XMODEM send ends");

        QFile result(target);
        const QByteArray got = result.open(QIODevice::ReadOnly) ? result.readAll() : QByteArray();
        char text[80];
        std::snprintf(text, sizeof(text), "XMODEM send (%s): rx got the file", mode.name);
        check(got.startsWith(content) &&
                (got.mid(content.size()).count(char(0x1a)) == (got.size() - content.size())),
              text);
        check(statusContains(&window, "File sent"), "The status line says the file was sent");
      }
      check(peer.open(QIODevice::ReadWrite), "The test side opens again after XMODEM send");
    }

    // YMODEM receive from sb and send to rb (lrzsz), when they are installed
    const QString sb = QStandardPaths::findExecutable("sb");
    const QString rb = QStandardPaths::findExecutable("rb");
    QAction* receiveYmodem = action(&window, "Receive files with YMODEM...");
    QAction* sendYmodem    = action(&window, "Send files with YMODEM...");
    check((nullptr != receiveYmodem) && (nullptr != sendYmodem), "The YMODEM actions exist");
    if (!sb.isEmpty() && !rb.isEmpty() && (nullptr != receiveYmodem) && (nullptr != sendYmodem) &&
        (nullptr != receive) && (nullptr != sendFile)) {
      peer.close(); // sb and rb talk to the device side now

      // Two files that do not fill their last block
      QDir base(dir.path());
      base.mkpath("ysrc");
      base.mkpath("yrecv");
      base.mkpath("yrb");
      const QString srcDir  = dir.filePath("ysrc");
      const QString recvDir = dir.filePath("yrecv");
      const QString rbDir   = dir.filePath("yrb");
      QByteArray first, second;
      for (int i = 0; i < 3000; i++) {
        first.append(static_cast<char>((i * 31 + 1) & 0xff));
      }
      for (int i = 0; i < 777; i++) {
        second.append(static_cast<char>((i * 17 + 9) & 0xff));
      }
      const struct
      {
        const char* name;
        QByteArray data;
      } files[] = { { "first.bin", first }, { "second.txt", second } };
      for (const auto& f : files) {
        QFile out(QDir(srcDir).filePath(f.name));
        check(out.open(QIODevice::WriteOnly), "A test file can be written");
        out.write(f.data);
      }
      // A file with the name of the first one is already there: it must be kept
      {
        QFile existing(QDir(recvDir).filePath("first.bin"));
        check(existing.open(QIODevice::WriteOnly), "A test file can be written");
        existing.write("keep me");
      }

      // Receive from sb
      answerFileDialog(recvDir);
      receiveYmodem->trigger();
      check(receive->isChecked(), "Receive file is on while receiving with YMODEM");
      QProcess sender;
      sender.setWorkingDirectory(srcDir);
      startLrzsz(sender, socat, peerSide, QString("%1 -q first.bin second.txt").arg(sb));
      check(waitFor([&]() { return QProcess::NotRunning == sender.state(); }, 30000) && (0 == sender.exitCode()),
            "sb sends two files");
      if ((QProcess::NotRunning != sender.state()) || (0 != sender.exitCode())) {
        std::fprintf(stderr, "sb: %s\n", sender.readAllStandardError().constData());
        sender.kill();
        sender.waitForFinished(1000);
      }
      check(waitFor([&]() { return !receive->isChecked(); }, 5000), "The YMODEM receive ends");
      auto readAll = [](const QString& path) {
        QFile in(path);
        return in.open(QIODevice::ReadOnly) ? in.readAll() : QByteArray();
      };
      check("keep me" == readAll(QDir(recvDir).filePath("first.bin")), "An existing file is not overwritten");
      check(first == readAll(QDir(recvDir).filePath("first (1).bin")), "YMODEM: the first file is received exactly");
      check(second == readAll(QDir(recvDir).filePath("second.txt")), "YMODEM: the second file is received exactly");
      check(statusContains(&window, "Received 2 file(s) with YMODEM"), "The status line lists the received files");

      // Send to rb
      answerFileDialog(QString("\"%1\" \"%2\"")
                         .arg(QDir(srcDir).filePath("first.bin"), QDir(srcDir).filePath("second.txt")));
      sendYmodem->trigger();
      check(sendFile->isChecked(), "Send file is on while sending with YMODEM");
      QProcess receiver;
      receiver.setWorkingDirectory(rbDir);
      startLrzsz(receiver, socat, peerSide, QString("%1 -q").arg(rb));
      check(waitFor([&]() { return QProcess::NotRunning == receiver.state(); }, 30000) && (0 == receiver.exitCode()),
            "rb receives two files");
      if ((QProcess::NotRunning != receiver.state()) || (0 != receiver.exitCode())) {
        std::fprintf(stderr, "rb: %s\n", receiver.readAllStandardError().constData());
        receiver.kill();
        receiver.waitForFinished(1000);
      }
      check(waitFor([&]() { return !sendFile->isChecked(); }, 5000), "The YMODEM send ends");
      check(first == readAll(QDir(rbDir).filePath("first.bin")), "YMODEM send: rb got the first file exactly");
      check(second == readAll(QDir(rbDir).filePath("second.txt")), "YMODEM send: rb got the second file exactly");
      check(statusContains(&window, "Sent 2 file(s) with YMODEM"), "The status line says the files were sent");

      check(peer.open(QIODevice::ReadWrite), "The test side opens again after YMODEM");
    }

    // ZMODEM with sz and rz (lrzsz), when they are installed
    const QString sz = QStandardPaths::findExecutable("sz");
    const QString rz = QStandardPaths::findExecutable("rz");
    QAction* receiveZmodem = action(&window, "Receive files with ZMODEM...");
    QAction* sendZmodem    = action(&window, "Send files with ZMODEM...");
    check((nullptr != receiveZmodem) && (nullptr != sendZmodem), "The ZMODEM actions exist");
    if (!sz.isEmpty() && !rz.isEmpty() && (nullptr != receiveZmodem) && (nullptr != sendZmodem) &&
        (nullptr != receive) && (nullptr != sendFile)) {
      peer.close(); // sz and rz talk to the device side now

      QDir base(dir.path());
      for (const char* sub : { "zsrc", "zrecv", "zauto", "zrz" }) {
        base.mkpath(sub);
      }
      const QString srcDir = dir.filePath("zsrc");
      QByteArray big, small;
      for (int i = 0; i < 70000; i++) {
        big.append(static_cast<char>((i * 29 + (i >> 9)) & 0xff)); // All byte values, ZDLE and XON included
      }
      small = QByteArray("hello zmodem\r\n");
      const struct
      {
        const char* name;
        QByteArray data;
      } files[] = { { "big.bin", big }, { "small.txt", small } };
      for (const auto& f : files) {
        QFile out(QDir(srcDir).filePath(f.name));
        check(out.open(QIODevice::WriteOnly), "A test file can be written");
        out.write(f.data);
      }
      auto readAll = [](const QString& path) {
        QFile in(path);
        return in.open(QIODevice::ReadOnly) ? in.readAll() : QByteArray();
      };
      auto runTool = [&](QProcess& tool, const QString& workDir, const QString& command, const char* what) {
        tool.setWorkingDirectory(workDir);
        startLrzsz(tool, socat, peerSide, command);
        const bool ok = waitFor([&]() { return QProcess::NotRunning == tool.state(); }, 30000);
        check(ok, what);
        if (!ok) {
          tool.kill();
          tool.waitForFinished(1000);
        }
      };

      // Receive from sz, started from the menu
      answerFileDialog(dir.filePath("zrecv"));
      receiveZmodem->trigger();
      check(receive->isChecked(), "Receive file is on while receiving with ZMODEM");
      {
        QProcess tool;
        runTool(tool, srcDir, QString("%1 -q big.bin small.txt").arg(sz), "sz sends two files");
      }
      check(waitFor([&]() { return !receive->isChecked(); }, 5000), "The ZMODEM receive ends");
      check(big == readAll(QDir(dir.filePath("zrecv")).filePath("big.bin")), "ZMODEM: the big file is received exactly");
      check(small == readAll(QDir(dir.filePath("zrecv")).filePath("small.txt")),
            "ZMODEM: the small file is received exactly");
      check(statusContains(&window, "Received 2 file(s) with ZMODEM"), "The status line lists the ZMODEM files");

      // sz on the device starts the receive by itself (the folder is asked for)
      answerFileDialog(dir.filePath("zauto"));
      {
        QProcess tool;
        runTool(tool, srcDir, QString("%1 -q small.txt").arg(sz), "sz sends without Receive being pressed");
      }
      check(waitFor([&]() { return !receive->isChecked(); }, 5000), "The automatic ZMODEM receive ends");
      check(small == readAll(QDir(dir.filePath("zauto")).filePath("small.txt")),
            "ZMODEM auto start: the file is received");
      check(!view->toPlainText().contains("B00000000"), "The ZMODEM start frame is not shown");

      // Send to rz
      answerFileDialog(QString("\"%1\" \"%2\"").arg(QDir(srcDir).filePath("big.bin"), QDir(srcDir).filePath("small.txt")));
      sendZmodem->trigger();
      check(sendFile->isChecked(), "Send file is on while sending with ZMODEM");
      {
        QProcess tool;
        runTool(tool, dir.filePath("zrz"), QString("%1 -q").arg(rz), "rz receives two files");
      }
      check(waitFor([&]() { return !sendFile->isChecked(); }, 5000), "The ZMODEM send ends");
      check(big == readAll(QDir(dir.filePath("zrz")).filePath("big.bin")), "ZMODEM send: rz got the big file exactly");
      check(small == readAll(QDir(dir.filePath("zrz")).filePath("small.txt")),
            "ZMODEM send: rz got the small file exactly");
      check(statusContains(&window, "Sent 2 file(s) with ZMODEM"), "The status line says the ZMODEM files were sent");

      check(peer.open(QIODevice::ReadWrite), "The test side opens again after ZMODEM");
    }

    // Kermit with G-Kermit and C-Kermit, the ones that are installed
    QAction* receiveKermit = action(&window, "Receive files with Kermit...");
    QAction* sendKermit    = action(&window, "Send files with Kermit...");
    check((nullptr != receiveKermit) && (nullptr != sendKermit), "The Kermit actions exist");
    const struct
    {
      const char* program;
      const char* sendOptions;    ///< Before the file names
      const char* receiveOptions;
      bool pty;
    } kermits[] = { { "gkermit", "-q -i -s", "-q -i -r", true }, { "kermit", "-Y -B -q -i -s", "-Y -B -q -i -r", true } };
    // Something that looks like a Kermit S packet but has a bad check starts nothing
    {
      QByteArray fake = CKermit().packet(0, 'S', "~* @-#Y3~", true);
      fake[fake.size() - 2] = static_cast<char>(fake.at(fake.size() - 2) ^ 1);
      peer.write(fake);
      peer.flush();
      QTest::qWait(500);
      bool dialog = false;
      for (QWidget* widget : QApplication::topLevelWidgets()) {
        dialog = dialog || (qobject_cast<QFileDialog*>(widget) && widget->isVisible());
      }
      check(!dialog && !receive->isChecked(), "A damaged S packet does not start a Kermit receive");
    }

    for (const auto& k : kermits) {
      const QString program = QStandardPaths::findExecutable(k.program);
      if (program.isEmpty() || (nullptr == receiveKermit) || (nullptr == sendKermit) || (nullptr == receive) ||
          (nullptr == sendFile)) {
        std::printf("SKIP Kermit with %s: not installed\n", k.program);
        continue;
      }
      peer.close();
      const QString name = QString(k.program);
      QDir base(dir.path());
      const QString srcDir  = dir.filePath(name + "-src");
      const QString recvDir = dir.filePath(name + "-recv");
      const QString toolDir = dir.filePath(name + "-tool");
      base.mkpath(name + "-src");
      base.mkpath(name + "-recv");
      base.mkpath(name + "-tool");
      QByteArray big;
      for (int i = 0; i < 50000; i++) {
        big.append(static_cast<char>((i * 31 + (i >> 7)) & 0xff)); // All byte values, also CR LF
      }
      const QByteArray text("first line\r\nsecond line\n");
      const struct
      {
        const char* name;
        QByteArray data;
      } files[] = { { "big.bin", big }, { "text.txt", text } };
      for (const auto& f : files) {
        QFile out(QDir(srcDir).filePath(f.name));
        check(out.open(QIODevice::WriteOnly), "A test file can be written");
        out.write(f.data);
      }
      auto readAll = [](const QString& path) {
        QFile in(path);
        return in.open(QIODevice::ReadOnly) ? in.readAll() : QByteArray();
      };
      auto run = [&](const QString& workDir, const QString& command, const QString& what) {
        QProcess tool;
        tool.setWorkingDirectory(workDir);
        startLrzsz(tool, socat, peerSide, command, k.pty);
        const bool ok = waitFor([&]() { return QProcess::NotRunning == tool.state(); }, 60000) &&
                        (0 == tool.exitCode());
        check(ok, what.toUtf8().constData());
        if (!ok) {
          std::fprintf(stderr, "%s (exit %d): %s\n", k.program, tool.exitCode(), tool.readAllStandardError().constData());
          tool.kill();
          tool.waitForFinished(1000);
        }
      };

      // Receive from the Kermit program
      answerFileDialog(recvDir);
      receiveKermit->trigger();
      check(receive->isChecked(), "Receive file is on while receiving with Kermit");
      run(srcDir, QString("%1 %2 big.bin text.txt").arg(program, k.sendOptions), name + " sends two files");
      check(waitFor([&]() { return !receive->isChecked(); }, 10000), "The Kermit receive ends");
      check(big == readAll(QDir(recvDir).filePath("big.bin")),
            (name + ": the big file is received exactly").toUtf8().constData());
      check(text == readAll(QDir(recvDir).filePath("text.txt")),
            (name + ": the text file is received exactly").toUtf8().constData());
      if (!statusContains(&window, "Received 2 file(s) with Kermit")) {
        for (QLabel* label : window.findChildren<QLabel*>()) {
          std::fprintf(stderr, "%s status: %s\n", k.program, label->text().toUtf8().constData());
        }
      }
      check(statusContains(&window, "Received 2 file(s) with Kermit"), "The status line lists the Kermit files");

      // Send to the Kermit program
      answerFileDialog(QString("\"%1\" \"%2\"").arg(QDir(srcDir).filePath("big.bin"), QDir(srcDir).filePath("text.txt")));
      sendKermit->trigger();
      check(sendFile->isChecked(), "Send file is on while sending with Kermit");
      run(toolDir, QString("%1 %2").arg(program, k.receiveOptions), name + " receives two files");
      check(waitFor([&]() { return !sendFile->isChecked(); }, 10000), "The Kermit send ends");
      check(big == readAll(QDir(toolDir).filePath("big.bin")),
            (name + ": the big file is sent exactly").toUtf8().constData());
      check(text == readAll(QDir(toolDir).filePath("text.txt")),
            (name + ": the text file is sent exactly").toUtf8().constData());
      check(statusContains(&window, "Sent 2 file(s) with Kermit"), "The status line says the Kermit files were sent");

      // The Kermit program sends without Receive being pressed: the window starts by itself
      const QString autoDir = dir.filePath(name + "-auto");
      base.mkpath(name + "-auto");
      const qsizetype shownBefore = view->toPlainText().size();
      answerFileDialog(autoDir);
      run(srcDir, QString("%1 %2 text.txt").arg(program, k.sendOptions), name + " sends without Receive being pressed");
      check(waitFor([&]() { return !receive->isChecked(); }, 10000), "The automatic Kermit receive ends");
      check(text == readAll(QDir(autoDir).filePath("text.txt")),
            (name + ": Kermit auto start, the file is received").toUtf8().constData());
      check(!view->toPlainText().mid(shownBefore).contains("@-#"), "The Kermit S packet is not shown");

      check(peer.open(QIODevice::ReadWrite), "The test side opens again after Kermit");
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
