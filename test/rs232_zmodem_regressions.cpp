// rs232_zmodem_regressions.cpp
//
// ZMODEM of the raw RS-232 window (no serial port needed): framing against
// bytes lrzsz sends, and our sender against our receiver, also with damage.
//

#include "../src/rs232zmodem.h"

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

using Z = CZmodemCodec;

QByteArray
pattern(int size, int seed)
{
  QByteArray data;
  for (int i = 0; i < size; i++) {
    data.append(static_cast<char>((i * 7 + seed + (i >> 8)) & 0xff));
  }
  return data;
}

/// All byte values, and the ones ZMODEM escapes in every position
QByteArray
nastyBytes(void)
{
  QByteArray data;
  for (int i = 0; i < 256; i++) {
    data.append(static_cast<char>(i));
  }
  data.append("@\r@\x8d\x18\x18\x18\x18\x18\x11\x13\x91\x93\x10\x90*\x18" "B", 19);
  return data;
}

/*!
  Run our sender against our receiver. damage(direction, bytes) may change
  the bytes on the way (direction 0: to the receiver). Returns the files
  the receiver got.
*/
QList<CXmodemFile>
loopback(CZmodemSender& tx,
         CZmodemReceiver& rx,
         const QList<CXmodemFile>& files,
         const std::function<void(int, QByteArray&)>& damage = nullptr)
{
  QList<CXmodemFile> received;
  QByteArray toRx = tx.start(files);
  QByteArray toTx = rx.start();
  for (int round = 0; (round < 200000) && (tx.isActive() || rx.isActive()); round++) {
    toRx += tx.pull(4096);
    if (damage) {
      damage(0, toRx);
      damage(1, toTx);
    }
    const QByteArray fromRx = rx.feed(toRx);
    const QByteArray fromTx = tx.feed(toTx);
    received += rx.takeFiles();
    toRx = fromTx;
    toTx = fromRx;
    if (toRx.isEmpty() && toTx.isEmpty() && !tx.wantsToSend()) {
      // Nobody has anything to say: let time pass
      toRx = tx.tick(500);
      toTx = rx.tick(500);
    }
  }
  received += rx.takeFiles();
  return received;
}

bool
sameFiles(const QList<CXmodemFile>& a, const QList<CXmodemFile>& b)
{
  if (a.size() != b.size()) {
    return false;
  }
  for (int i = 0; i < a.size(); i++) {
    if ((a.at(i).name != b.at(i).name) || (a.at(i).data != b.at(i).data)) {
      return false;
    }
  }
  return true;
}

} // namespace

int
main()
{
  // ------------------------------------------------------------ CRC and frames

  check(0xcbf43926u == Z::crc32("123456789", 9), "CRC-32 of 123456789 is 0xCBF43926");

  {
    Z codec;
    // Exactly what lrzsz sends (captured from sz and rz)
    check(QByteArray("**\x18" "B00000000000000\r\x8a\x11") == codec.hexHeader(Z::ZRQINIT, 0), "ZRQINIT as sz sends it");
    const quint32 flags = Z::CANFDX | Z::CANOVIO | Z::CANFC32;
    check(QByteArray("**\x18" "B0100000023be50\r\x8a\x11") == codec.hexHeader(Z::ZRINIT, flags << 24),
          "ZRINIT as rz sends it");
    check(!codec.hexHeader(Z::ZFIN, 0).endsWith('\x11') && !codec.hexHeader(Z::ZACK, 5).endsWith('\x11'),
          "No XON after ZFIN and ZACK");
    check((QByteArray(10, 0x18) + QByteArray(10, '\b')) == Z::cancelSequence(), "Cancel as lrzsz sends it");
  }

  // Headers and subpackets decode to what was encoded, with every byte value
  for (const bool escapeCtl : { false, true }) {
    for (const bool crc32 : { false, true }) {
      Z enc;
      Z dec;
      enc.setEscapeControl(escapeCtl);
      const QByteArray data = nastyBytes();
      QByteArray wire       = enc.hexHeader(Z::ZRPOS, 0x12345678) + enc.binHeader(Z::ZDATA, 0x89abcdef, crc32) +
                        enc.subpacket(data, Z::ZCRCG, crc32) + enc.subpacket(data.left(3), Z::ZCRCE, crc32) +
                        enc.binHeader(Z::ZEOF, 259, crc32);
      if (escapeCtl) {
        bool clean = true;
        for (int i = 0; i < wire.size(); i++) {
          const quint8 b = static_cast<quint8>(wire.at(i));
          // Binary part: control characters only as ZDLE (hex header has CR LF XON)
          if ((i > 22) && !(b & 0x60) && (0x18 != b)) {
            clean = false;
          }
        }
        check(clean, "ESCCTL: no control characters in binary frames");
      }
      dec.feed(wire);
      const QList<Z::Event> events = dec.takeEvents();
      const bool ok = (5 == events.size()) && (Z::ZRPOS == events.value(0).type) &&
                      (0x12345678 == events.value(0).arg) && (Z::ZDATA == events.value(1).type) &&
                      (0x89abcdefu == events.value(1).arg) && (crc32 == events.value(1).crc32) &&
                      (data == events.value(2).data) && events.value(2).ok && (Z::ZCRCG == events.value(2).end) &&
                      (data.left(3) == events.value(3).data) && (Z::ZCRCE == events.value(3).end) &&
                      (Z::ZEOF == events.value(4).type) && (259 == events.value(4).arg);
      char text[80];
      std::snprintf(text, sizeof(text), "Frames round trip (crc32 %d, escape control %d)", crc32, escapeCtl);
      check(ok, text);
    }
  }

  // Damage is found; XON/XOFF in the stream are dropped; 5 CAN cancel
  {
    Z enc;
    Z dec;
    QByteArray wire = enc.binHeader(Z::ZDATA, 0, true) + enc.subpacket("hello world", Z::ZCRCE, true);
    QByteArray bad  = wire;
    bad[bad.indexOf("hello") + 1] = 'E';
    dec.feed(bad);
    QList<Z::Event> events = dec.takeEvents();
    check((2 == events.size()) && !events.value(1).ok, "A damaged subpacket is reported");

    QByteArray flow = wire;
    flow.insert(flow.indexOf("hello") + 2, "\x11\x13");
    dec.feed(flow);
    events = dec.takeEvents();
    check((2 == events.size()) && events.value(1).ok && ("hello world" == events.value(1).data),
          "XON/XOFF inside data are dropped");

    QByteArray badHeader = enc.hexHeader(Z::ZRPOS, 100);
    badHeader[6]         = '7';
    dec.feed(badHeader);
    check(dec.takeEvents().isEmpty(), "A hex header with a bad CRC is dropped");

    dec.feed(Z::cancelSequence());
    events = dec.takeEvents();
    check((1 == events.size()) && (Z::Event::Kind::Cancel == events.value(0).kind), "Five CAN cancel");
  }

  // ------------------------------------------------------------ Receiver

  // As sz talks: rz\r, ZRQINIT, ZFILE, ZDATA with ZCRCQ, ZEOF, ZFIN, OO
  {
    CZmodemReceiver rx;
    Z sz;
    const QByteArray zrinit = rx.start();
    check(zrinit.startsWith("**\x18" "B01"), "The receiver starts with ZRINIT");
    check(zrinit == rx.feed(QByteArray("rz\r") + sz.hexHeader(Z::ZRQINIT, 0)), "ZRQINIT is answered with ZRINIT");

    QByteArray info("data.bin");
    info.append('\0');
    info.append("10 14712734055 100644 0 1 10");
    info.append('\0');
    const QByteArray zrpos = rx.feed(sz.binHeader(Z::ZFILE, 0, true) + sz.subpacket(info, Z::ZCRCW, true));
    check(sz.hexHeader(Z::ZRPOS, 0) == zrpos, "ZFILE is answered with ZRPOS 0");
    check(("data.bin" == rx.current().name) && (10 == rx.current().size), "Name and size from ZFILE");

    const QByteArray ack =
      rx.feed(sz.binHeader(Z::ZDATA, 0, true) + sz.subpacket("01234", Z::ZCRCQ, true) + sz.subpacket("56789", Z::ZCRCE, true));
    check(sz.hexHeader(Z::ZACK, 5) == ack, "ZCRCQ is answered with ZACK and the position");
    check(rx.feed(sz.binHeader(Z::ZEOF, 9, true)).isEmpty(), "A ZEOF at the wrong position is ignored");
    check(zrinit == rx.feed(sz.binHeader(Z::ZEOF, 10, true)), "ZEOF is answered with ZRINIT");
    const QList<CXmodemFile> files = rx.takeFiles();
    check((1 == files.size()) && ("0123456789" == files.value(0).data), "The file is received");
    check(sz.hexHeader(Z::ZFIN, 0) == rx.feed(sz.hexHeader(Z::ZFIN, 0)), "ZFIN is answered with ZFIN");
    check(rx.isActive(), "Waiting for OO");
    rx.feed("OO");
    check(CZmodemReceiver::State::Done == rx.state(), "Done after OO");
  }

  // Damaged data: ZRPOS from the last good position; data at the wrong position
  {
    CZmodemReceiver rx;
    Z sz;
    rx.start();
    QByteArray info("x");
    info.append('\0');
    info.append("8");
    info.append('\0');
    rx.feed(sz.binHeader(Z::ZFILE, 0, false) + sz.subpacket(info, Z::ZCRCW, false));
    rx.feed(sz.binHeader(Z::ZDATA, 0, false) + sz.subpacket("abcd", Z::ZCRCG, false));
    QByteArray bad = sz.subpacket("efgh", Z::ZCRCE, false);
    bad[0]         = 'X';
    check(sz.hexHeader(Z::ZRPOS, 4) == rx.feed(bad), "A damaged subpacket asks for the data from position 4");
    check(sz.hexHeader(Z::ZRPOS, 4) == rx.feed(sz.binHeader(Z::ZDATA, 2, false)),
          "ZDATA at another position asks for ours");
    rx.feed(sz.binHeader(Z::ZDATA, 4, false) + sz.subpacket("efgh", Z::ZCRCE, false) + sz.binHeader(Z::ZEOF, 8, false));
    check("abcdefgh" == rx.takeFiles().value(0).data, "The file is right after the damage");
    check(rx.tick(CZmodemReceiver::START_INTERVAL_MS).startsWith("**\x18" "B01"), "ZRINIT again while waiting");
    check((Z::cancelSequence() == rx.cancel()) && (CZmodemReceiver::State::Cancelled == rx.state()),
          "cancel() sends the cancel sequence");
  }

  // ------------------------------------------------------------ Sender to receiver

  {
    QList<CXmodemFile> files;
    for (const int size : { 0, 1, 1023, 1024, 1025, 100000 }) {
      CXmodemFile file;
      file.name = QString("file-%1.bin").arg(size);
      file.data = pattern(size, size);
      files.append(file);
    }
    files[1].data = nastyBytes();
    files[2].name = QString::fromUtf8("r\xc3\xa4ksm\xc3\xb6rg\xc3\xa5s.txt");

    CZmodemSender tx;
    CZmodemReceiver rx;
    const QList<CXmodemFile> got = loopback(tx, rx, files);
    check((CZmodemSender::State::Done == tx.state()) && (CZmodemReceiver::State::Done == rx.state()),
          "Sender and receiver finish");
    check(sameFiles(files, got), "Every file arrives exactly");
    check(tx.crc32(), "CRC-32 is used");

    // Damage: flip bytes now and then in both directions
    CZmodemSender tx2;
    CZmodemReceiver rx2;
    int count = 0;
    const QList<CXmodemFile> got2 = loopback(tx2, rx2, files, [&count](int, QByteArray& bytes) {
      if (!bytes.isEmpty() && (0 == (++count % 7))) {
        bytes[bytes.size() / 2] = static_cast<char>(bytes.at(bytes.size() / 2) ^ 0x5a);
      }
    });
    check(sameFiles(files, got2), "Every file arrives exactly with damage on the line");

    // Lost data: drop a chunk once
    CZmodemSender tx3;
    CZmodemReceiver rx3;
    bool dropped                  = false;
    const QList<CXmodemFile> got3 = loopback(tx3, rx3, files, [&dropped](int direction, QByteArray& bytes) {
      if ((0 == direction) && !dropped && (bytes.size() > 3000)) {
        bytes.remove(1000, 1500);
        dropped = true;
      }
    });
    check(dropped && sameFiles(files, got3), "Lost data is sent again from the receiver's position");
  }

  // Sender: small receiver buffer (ZCRCW and ZACK), ZSKIP, receiver cancel
  {
    CZmodemSender tx;
    Z rz;
    CXmodemFile a;
    a.name = "a";
    a.data = pattern(3000, 1);
    CXmodemFile b;
    b.name = "b";
    b.data = "bee";
    tx.start({ a, b });
    const quint32 flags = Z::CANFDX | Z::CANOVIO;
    QByteArray out      = tx.feed(rz.hexHeader(Z::ZRINIT, (flags << 24) | 512)); // CRC-16, 512 byte buffer
    check(!tx.crc32() && out.startsWith(QByteArray("*\x18" "A\x04", 4)), "ZFILE with CRC-16 for a CRC-16 receiver");
    tx.feed(rz.hexHeader(Z::ZRPOS, 0));
    QByteArray data = tx.pull(100000);
    check(!tx.wantsToSend(), "With a buffer size the sender waits after ZCRCW");
    Z dec;
    dec.feed(data);
    QList<Z::Event> events = dec.takeEvents();
    check((2 == events.size()) && (512 == events.value(1).data.size()) && (Z::ZCRCW == events.value(1).end),
          "Subpackets of the receiver's buffer size, ending with ZCRCW");
    tx.feed(rz.hexHeader(Z::ZACK, 512));
    check(tx.wantsToSend(), "ZACK lets the sender go on");
    check(tx.tick(CZmodemSender::REPLY_TIMEOUT_MS).isEmpty(), "Nothing to resend while streaming");

    out = tx.feed(rz.hexHeader(Z::ZSKIP, 0));
    dec.feed(out);
    events = dec.takeEvents();
    check((2 == events.size()) && (Z::ZFILE == events.value(0).type) && events.value(1).data.startsWith("b"),
          "ZSKIP goes on with the next file");

    tx.feed(Z::cancelSequence());
    check(CZmodemSender::State::Failed == tx.state(), "The receiver's cancel stops the sender");

    CZmodemSender quiet;
    quiet.start({ a });
    check(quiet.tick(CZmodemSender::START_INTERVAL_MS).startsWith("**\x18" "B00"), "ZRQINIT again while waiting");
    for (int i = 0; (i < 100) && quiet.isActive(); i++) {
      quiet.tick(CZmodemSender::START_INTERVAL_MS);
    }
    check(CZmodemSender::State::Failed == quiet.state(), "Gives up when no receiver starts");
  }

  if (failures) {
    std::fprintf(stderr, "%d failure(s)\n", failures);
    return EXIT_FAILURE;
  }
  std::printf("PASS rs232 zmodem 0 failure(s)\n");
  return EXIT_SUCCESS;
}
