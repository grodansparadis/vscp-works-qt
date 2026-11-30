// rs232_kermit_regressions.cpp
//
// Kermit of the raw RS-232 window (no serial port needed): packets and
// checks, parameter negotiation, a classic (basic) Kermit on the other
// side, and our sender against our receiver, also with damage.
//

#include "../src/rs232kermit.h"

#include <cstdio>
#include <cstdlib>
#include <functional>
#include <utility>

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

/// A Kermit with nothing agreed: type 1 check, '#' prefix only, short packets
class Basic : public CKermit
{
public:
  using CKermit::takeInit;
};

QByteArray
pattern(int size, int seed)
{
  QByteArray data;
  for (int i = 0; i < size; i++) {
    // Runs of equal bytes now and then, for the repeat prefix
    data.append(static_cast<char>(((i / ((i % 300 < 40) ? 16 : 1)) * 7 + seed) & 0xff));
  }
  return data;
}

QByteArray
allBytes(void)
{
  QByteArray data;
  for (int i = 0; i < 256; i++) {
    data.append(static_cast<char>(i));
  }
  data.append("##~~~~~&&&\x01\x01\x01\x01\r\n\x7f\xff\x80\xa3", 22);
  return data;
}

/// Run our sender against our receiver; damage(direction, bytes) may change bytes
QList<CXmodemFile>
loopback(CKermitSender& tx,
         CKermitReceiver& rx,
         const QList<CXmodemFile>& files,
         const std::function<void(int, QByteArray&)>& damage = nullptr)
{
  QList<CXmodemFile> received;
  rx.start();
  QByteArray toRx = tx.start(files);
  QByteArray toTx;
  for (int round = 0; (round < 100000) && (tx.isActive() || rx.isActive()); round++) {
    if (damage) {
      damage(0, toRx);
      damage(1, toTx);
    }
    const QByteArray fromRx = rx.feed(toRx);
    const QByteArray fromTx = tx.feed(toTx);
    received += rx.takeFiles();
    toTx = fromRx;
    toRx = fromTx;
    if (toRx.isEmpty() && toTx.isEmpty()) {
      toRx = tx.tick(CKermit::TIMEOUT_MS);
      toTx = rx.tick(CKermit::TIMEOUT_MS);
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
  // ------------------------------------------------------------ Checks and packets

  check(0x2189 == CKermit::crc16Kermit("123456789", 9), "CRC-16/KERMIT of 123456789 is 0x2189");

  {
    Basic k;
    // LEN '#' SEQ ' ' TYPE 'Y': sum 156, check tochar((156 + 2) & 63) = '>'
    check(QByteArray("\x01# Y>\r") == k.packet(0, 'Y', QByteArray(), true), "An empty ACK as the protocol manual gives it");
    check(QByteArray(1, CKermit::tochar(30)) == CKermit::check1("# Y"), "Type 1 check");
    const QByteArray c3 = CKermit::check3("123456789");
    check((3 == c3.size()) && (CKermit::tochar(0x2) == c3.at(0)) && (CKermit::tochar(0x06) == c3.at(1)) &&
            (CKermit::tochar(0x09) == c3.at(2)),
          "Type 3 check: CRC in three characters (0x2189 = 2, 06, 09)");
  }

  // Negotiation: two of us agree on CRC, repeat counts and long packets
  {
    Basic a;
    Basic b;
    b.takeInit(a.initData());
    b.useAgreedCheck();
    check(3 == b.checkType(), "Two of us agree on the CRC check");
    check(b.maxData() > 1000, "Two of us agree on long packets");

    // A classic Kermit: "~* @-#N1": 94, 10 s, no padding, CR, '#', no 8th bit prefix, type 1
    Basic c;
    c.takeInit("~* @-#N1");
    c.useAgreedCheck();
    check((1 == c.checkType()) && (91 == c.maxData()), "A classic Kermit: type 1 check, short packets");
    int used                 = 0;
    const QByteArray encoded = c.encode(QByteArray(10, 'x'), 0, 100, used);
    check(QByteArray(10, 'x') == encoded, "No repeat counts unless both use them");
  }

  // Data: every byte value through encode and decode, with and without prefixes
  for (const QByteArray& init : { QByteArray("~* @-#Y3~\""), QByteArray("~* @-#&1"), QByteArray("~* @-#N1") }) {
    Basic k;
    k.takeInit(init);
    k.useAgreedCheck();
    const QByteArray data = allBytes();
    QByteArray all;
    int from = 0;
    bool printable = true;
    while (from < data.size()) {
      int used                 = 0;
      const QByteArray encoded = k.encode(data, from, 50, used);
      for (const char c : encoded) {
        printable = printable && (static_cast<quint8>(c) >= 32) && (127 != static_cast<quint8>(c) );
      }
      QByteArray decoded;
      check(k.decode(encoded, decoded), "Encoded data decodes");
      all.append(decoded);
      from += used;
      if (0 == used) {
        break;
      }
    }
    check(data == all, "Every byte value through encode and decode");
    check(printable, "Encoded data has no control characters");
  }

  // Packets: long, damaged, cut off, with noise around them
  {
    Basic a;
    Basic b;
    b.takeInit(a.initData());
    b.useAgreedCheck();
    a.takeInit(b.initData());
    a.useAgreedCheck();
    const QByteArray big(1500, 'k');
    const QByteArray longPacket = a.packet(5, 'D', big);
    check(' ' == longPacket.at(1), "A long packet has LEN ' '");
    CKermit::Packet p;
    b.addBytes(QByteArray("noise\r\n") + longPacket + "echo");
    check(b.nextPacket(p, false) && (5 == p.seq) && ('D' == p.type) && (big == p.data), "A long packet is read");

    QByteArray damaged = a.packet(6, 'D', "hello");
    damaged[6]         = 'X';
    b.addBytes(damaged);
    check(!b.nextPacket(p, false) && (1 == b.takeBadPackets()), "A damaged packet is counted and dropped");

    const QByteArray good = a.packet(7, 'D', "world");
    b.addBytes(good.left(6) + good);
    check(b.nextPacket(p, false) && (7 == p.seq) && ("world" == p.data), "A packet cut off by a new one");

    // C-Kermit leaves safe control characters unprefixed: they are data
    const QByteArray raw("tab\there\x02\x1b", 10);
    b.addBytes(a.packet(8, 'D', raw));
    QByteArray decoded;
    check(b.nextPacket(p, false) && (8 == p.seq) && b.decode(p.data, decoded) && (raw == decoded),
          "Unprefixed control characters in a packet are data");
  }

  // ------------------------------------------------------------ Receiver and a classic sender

  {
    CKermitReceiver rx;
    Basic s; // Type 1, '#' only, short packets
    check(rx.start().isEmpty(), "The receiver waits for the sender");
    check(rx.tick(CKermit::TIMEOUT_MS) == s.packet(0, 'N', QByteArray(), true), "NAK 0 while waiting");
    const QByteArray ackS = rx.feed(s.packet(0, 'S', "~* @-#N1", true));
    CKermit::Packet p;
    Basic reader;
    reader.addBytes(ackS);
    check(reader.nextPacket(p, true) && ('Y' == p.type) && (0 == p.seq) && (13 == p.data.size()),
          "S is ACKed with the receiver's parameters");
    int used = 0;
    check(!rx.feed(s.packet(1, 'F', s.encode("notes.txt", 0, 80, used))).isEmpty(), "F is ACKed");
    check("notes.txt" == rx.current().name, "The file name from F");
    const QByteArray text("line one\r\nline two\r\n");
    const QByteArray d2 = s.packet(2, 'D', s.encode(text, 0, 80, used));
    check(!rx.feed(d2).isEmpty(), "D is ACKed");
    check(!rx.feed(d2).isEmpty() && (text == rx.current().data), "A repeated D is ACKed again, not stored twice");
    QByteArray bad = s.packet(3, 'D', "more");
    bad[5]         = '!';
    check(rx.feed(bad) == s.packet(3, 'N', QByteArray()), "A damaged D is NAKed");
    rx.feed(s.packet(3, 'Z', QByteArray()));
    const QList<CXmodemFile> files = rx.takeFiles();
    check((1 == files.size()) && (text == files.value(0).data), "Z ends the file");
    rx.feed(s.packet(4, 'B', QByteArray()));
    check(CKermitReceiver::State::Done == rx.state(), "B ends the transfer");
  }

  // Names in common form (upper case) are stored in lower case, others as they are
  {
    for (const auto& names : { std::pair<const char*, const char*>{ "BIG.BIN", "big.bin" },
                               std::pair<const char*, const char*>{ "ReadMe.TXT", "ReadMe.TXT" } }) {
      CKermitReceiver rx;
      Basic s;
      rx.start();
      rx.feed(s.packet(0, 'S', "~* @-#N1", true));
      rx.feed(s.packet(1, 'F', names.first));
      check(names.second == rx.current().name, "File name case as C-Kermit stores it");
    }
  }

  // ------------------------------------------------------------ Sender and a classic receiver

  {
    CKermitSender tx;
    Basic r;
    CXmodemFile file;
    file.name = "a.bin";
    file.data = allBytes();
    const QByteArray s = tx.start({ file });
    CKermit::Packet p;
    r.addBytes(s);
    check(r.nextPacket(p, true) && ('S' == p.type), "The sender starts with S");
    r.addBytes(tx.feed(r.packet(0, 'Y', "~* @-#N1", true)));
    check(r.nextPacket(p, false) && ('F' == p.type) && (1 == p.seq), "Then F with the type 1 check");
    r.addBytes(tx.feed(r.packet(1, 'Y', QByteArray())));
    QByteArray got;
    int seq = 2;
    while (r.nextPacket(p, false) && ('D' == p.type)) {
      check(p.data.size() <= 91, "Short packets for a classic receiver");
      QByteArray part;
      r.decode(p.data, part);
      got.append(part);
      r.addBytes(tx.feed(r.packet(seq++, 'Y', QByteArray())));
    }
    check(file.data == got, "The file arrives in D packets");
    check('Z' == p.type, "Z after the data");
    r.addBytes(tx.feed(r.packet(seq++, 'Y', QByteArray())));
    check(r.nextPacket(p, false) && ('B' == p.type), "B after the last file");
    tx.feed(r.packet(seq, 'Y', QByteArray()));
    check(CKermitSender::State::Done == tx.state(), "Done when B is ACKed");
  }

  // Attributes: offered by a full Kermit, the sender announces binary and the size
  {
    CKermitSender tx;
    CKermitReceiver rx;
    CXmodemFile file;
    file.name = "bin.dat";
    file.data = QByteArray("\r\n\r\n", 4);
    rx.start();
    QByteArray toRx = tx.start({ file });
    QByteArray toTx = rx.feed(toRx);           // ACK of S
    toRx            = tx.feed(toTx);           // F
    toTx            = rx.feed(toRx);           // ACK
    toRx            = tx.feed(toTx);           // A
    Basic peek;
    peek.takeInit(peek.initData());
    peek.useAgreedCheck();
    CKermit::Packet p;
    peek.addBytes(toRx);
    QByteArray attr;
    check(peek.nextPacket(p, false) && ('A' == p.type) && peek.decode(p.data, attr), "An A packet follows F");
    check(attr.contains("\"\x22" "B8") && attr.contains("1!4"), "A says binary and the size");
    rx.feed(toRx);
    check(4 == rx.current().size, "The receiver takes the size from A");

    // B not answered: done anyway after the timeout
    CKermitSender quiet;
    Basic r;
    CXmodemFile empty;
    empty.name = "e";
    quiet.start({ empty });
    quiet.feed(r.packet(0, 'Y', "~* @-#N1", true)); // F
    quiet.feed(r.packet(1, 'Y', QByteArray()));      // Z
    quiet.feed(r.packet(2, 'Y', QByteArray()));      // B
    check(CKermitSender::State::Break == quiet.state(), "B sent");
    quiet.tick(CKermit::TIMEOUT_MS);
    check(CKermitSender::State::Done == quiet.state(), "Done when B is not answered");
  }

  // Sender: NAK sends again, NAK of the next packet counts as ACK, skip a file, E from the receiver
  {
    CKermitSender tx;
    Basic r;
    CXmodemFile a;
    a.name = "a";
    a.data = "aaa";
    CXmodemFile b;
    b.name = "b";
    b.data = "bbb";
    tx.start({ a, b });
    const QByteArray f = tx.feed(r.packet(0, 'Y', "~* @-#N1", true));
    check(f == tx.feed(r.packet(1, 'N', QByteArray())), "NAK sends the packet again");
    const QByteArray d = tx.feed(r.packet(2, 'N', QByteArray()));
    CKermit::Packet p;
    r.addBytes(d);
    check(r.nextPacket(p, false) && ('D' == p.type), "NAK of the next packet counts as ACK");
    r.addBytes(tx.feed(r.packet(2, 'Y', "X")));
    check(r.nextPacket(p, false) && ('Z' == p.type) && ("D" == p.data), "ACK with X skips the file (Z with D)");
    r.addBytes(tx.feed(r.packet(3, 'Y', QByteArray())));
    check(r.nextPacket(p, false) && ('F' == p.type), "Then the next file");
    tx.feed(r.packet(4, 'E', "Disk full"));
    check((CKermitSender::State::Failed == tx.state()) && tx.error().contains("Disk full"),
          "E from the receiver stops the sender");
  }

  // ------------------------------------------------------------ Sender to receiver

  {
    QList<CXmodemFile> files;
    for (const int size : { 0, 1, 90, 91, 92, 5000, 100000 }) {
      CXmodemFile file;
      file.name = QString("file-%1.bin").arg(size);
      file.data = pattern(size, size);
      files.append(file);
    }
    files[1].data = allBytes();
    files[2].name = QString::fromUtf8("r\xc3\xa4ksm\xc3\xb6rg\xc3\xa5s.txt");

    CKermitSender tx;
    CKermitReceiver rx;
    const QList<CXmodemFile> got = loopback(tx, rx, files);
    check((CKermitSender::State::Done == tx.state()) && (CKermitReceiver::State::Done == rx.state()),
          "Sender and receiver finish");
    check(sameFiles(files, got), "Every file arrives exactly");

    CKermitSender tx2;
    CKermitReceiver rx2;
    int count                     = 0;
    const QList<CXmodemFile> got2 = loopback(tx2, rx2, files, [&count](int, QByteArray& bytes) {
      if (!bytes.isEmpty() && (0 == (++count % 5))) {
        bytes[bytes.size() / 2] = static_cast<char>(bytes.at(bytes.size() / 2) ^ 0x21);
      }
    });
    check(sameFiles(files, got2), "Every file arrives exactly with damage on the line");

    CKermitSender tx3;
    CKermitReceiver rx3;
    int lost                      = 0;
    const QList<CXmodemFile> got3 = loopback(tx3, rx3, files, [&lost](int direction, QByteArray& bytes) {
      if (!bytes.isEmpty() && (0 == (++lost % 9))) {
        bytes.clear(); // A packet (or an ACK) gets lost
      }
      (void)direction;
    });
    check(sameFiles(files, got3), "Every file arrives exactly when packets get lost");
  }

  // Cancel
  {
    CKermitReceiver rx;
    rx.start();
    Basic s;
    rx.feed(s.packet(0, 'S', "~* @-#N1", true));
    const QByteArray e = rx.cancel();
    CKermit::Packet p;
    s.addBytes(e);
    check(s.nextPacket(p, false) && ('E' == p.type) && (CKermitReceiver::State::Cancelled == rx.state()),
          "cancel() sends an E packet");
  }

  if (failures) {
    std::fprintf(stderr, "%d failure(s)\n", failures);
    return EXIT_FAILURE;
  }
  std::printf("PASS rs232 kermit 0 failure(s)\n");
  return EXIT_SUCCESS;
}
