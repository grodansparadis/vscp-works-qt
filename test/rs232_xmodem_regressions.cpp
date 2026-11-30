// rs232_xmodem_regressions.cpp
//
// XMODEM receive of the raw RS-232 window (no serial port needed)
//

#include "../src/rs232xmodem.h"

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

using X = CXmodemReceiver;

const QByteArray ACK(1, X::ACK);
const QByteArray NAK(1, X::NAK);
const QByteArray CANCEL(3, X::CAN);

/// A block as a sender makes it
QByteArray
block(quint8 number, const QByteArray& payload, bool crc, bool big = false)
{
  const int size = big ? 1024 : 128;
  QByteArray data = payload.left(size);
  data.append(QByteArray(size - data.size(), 0x1a)); // Padding
  QByteArray out;
  out.append(big ? X::STX : X::SOH);
  out.append(static_cast<char>(number));
  out.append(static_cast<char>(0xff - number));
  out.append(data);
  if (crc) {
    const quint16 c = X::crc16(data.constData(), data.size());
    out.append(static_cast<char>(c >> 8));
    out.append(static_cast<char>(c & 0xff));
  }
  else {
    quint8 sum = 0;
    for (char ch : data) {
      sum = static_cast<quint8>(sum + static_cast<quint8>(ch));
    }
    out.append(static_cast<char>(sum));
  }
  return out;
}

QByteArray
pattern(int size, int seed)
{
  QByteArray data;
  for (int i = 0; i < size; i++) {
    data.append(static_cast<char>((i * 7 + seed) & 0xff));
  }
  return data;
}

/// Run a sender against our receiver; returns false if it does not finish
bool
loopback(CXmodemSender& tx, X& rx, const QByteArray& data, bool use1k, bool checksumOnly = false)
{
  tx.start(data, use1k);
  QByteArray toSender = rx.start();
  if (checksumOnly) {
    // The receiver gave up on CRC: three 'C' went unanswered, then NAK
    for (int i = 0; i < X::CRC_TRIES; i++) {
      toSender = rx.tick(X::START_INTERVAL_MS);
    }
  }
  for (int round = 0; round < 100000; round++) {
    const QByteArray toReceiver = tx.feed(toSender);
    toSender                    = rx.feed(toReceiver);
    if (!tx.isActive() && !rx.isActive()) {
      return true;
    }
    if (toSender.isEmpty() && toReceiver.isEmpty()) {
      return false; // Nobody has anything to say
    }
  }
  return false;
}

} // namespace

int
main()
{
  // CRC-16/XMODEM check value
  check(0x31c3 == X::crc16("123456789", 9), "CRC-16/XMODEM of 123456789 is 0x31C3");

  // CRC mode, two blocks, block split between reads
  {
    X rx;
    check(QByteArray(1, 'C') == rx.start(), "Start asks for CRC mode");
    check(X::State::Starting == rx.state(), "Starting after start()");
    const QByteArray b1 = block(1, pattern(128, 1), true);
    check(rx.feed(b1.left(50)).isEmpty(), "Half a block: no reply yet");
    check(ACK == rx.feed(b1.mid(50)), "A whole block is ACKed");
    check(X::State::Receiving == rx.state(), "Receiving after the first block");
    check(ACK == rx.feed(block(2, "end", true)), "Second block ACKed");
    check(ACK == rx.feed(QByteArray(1, X::EOT)), "EOT is ACKed");
    check(X::State::Done == rx.state(), "Done after EOT");
    QByteArray expected = pattern(128, 1) + "end";
    expected.append(QByteArray(125, 0x1a));
    check(expected == rx.data(), "Data is the blocks (with padding)");
    check(2 == rx.blocks(), "Two blocks");
  }

  // XMODEM-1K mixed with 128 byte blocks, and text before the first block
  {
    X rx;
    rx.start();
    check(rx.feed("Give your local XMODEM receive command now.\r\n").isEmpty(), "Text before the transfer is ignored");
    check(ACK == rx.feed(block(1, pattern(1024, 3), true, true)), "1K block ACKed");
    check(ACK == rx.feed(block(2, pattern(10, 4), true)), "128 byte block after a 1K block ACKed");
    rx.feed(QByteArray(1, X::EOT));
    check((1024 + 128) == rx.data().size() && rx.data().startsWith(pattern(1024, 3)), "1K and 128 byte blocks");
  }

  // Bad CRC, bad block number complement, duplicate block
  {
    X rx;
    rx.start();
    QByteArray bad = block(1, "abc", true);
    bad[10]        = bad[10] ^ 0x01;
    check(NAK == rx.feed(bad), "A block with a bad CRC is NAKed");
    QByteArray badNumber = block(1, "abc", true);
    badNumber[2]         = 0x00;
    check(NAK == rx.feed(badNumber), "A block with a bad number complement is NAKed");
    check(ACK == rx.feed(block(1, "abc", true)), "The block sent again is ACKed");
    check(ACK == rx.feed(block(1, "abc", true)), "A repeated block (lost ACK) is ACKed");
    check(128 == rx.data().size(), "A repeated block is not stored twice");
    check(ACK == rx.feed(block(2, "def", true)), "The next block is ACKed");
    check(CANCEL == rx.feed(block(5, "xyz", true)), "A block out of sequence cancels");
    check(X::State::Failed == rx.state(), "Failed after a sequence error");
  }

  // The sender only knows checksum mode: three 'C', then NAK
  {
    X rx;
    rx.start();
    check(rx.tick(X::START_INTERVAL_MS - 1).isEmpty(), "Nothing sent before the start interval");
    check(QByteArray(1, 'C') == rx.tick(1), "Second 'C'");
    check(QByteArray(1, 'C') == rx.tick(X::START_INTERVAL_MS), "Third 'C'");
    check(NAK == rx.tick(X::START_INTERVAL_MS), "Then NAK for checksum mode");
    check(!rx.crcMode(), "Checksum mode after the fallback");
    check(ACK == rx.feed(block(1, "checksum", false)), "Checksum block ACKed");
    rx.feed(QByteArray(1, X::EOT));
    check(rx.data().startsWith("checksum"), "Checksum mode data");
  }

  // No sender
  {
    X rx;
    rx.start();
    QByteArray sent;
    for (int i = 0; (i < 100) && rx.isActive(); i++) {
      sent += rx.tick(X::START_INTERVAL_MS);
    }
    check(X::State::Failed == rx.state(), "Gives up when nobody sends");
    check(sent.endsWith(CANCEL), "Cancels when giving up");
  }

  // Timeouts while receiving
  {
    X rx;
    rx.start();
    rx.feed(block(1, "a", true));
    const QByteArray half = block(2, "b", true).left(20);
    rx.feed(half);
    check(NAK == rx.tick(X::BYTE_TIMEOUT_MS), "A block that stops half way is NAKed");
    check(NAK == rx.tick(X::BLOCK_TIMEOUT_MS), "Silence is NAKed");
    check(ACK == rx.feed(block(2, "b", true)), "The block sent again after a timeout is ACKed");
    for (int i = 0; (i < 20) && rx.isActive(); i++) {
      rx.tick(X::BLOCK_TIMEOUT_MS);
    }
    check(X::State::Failed == rx.state(), "Gives up after too many errors");
  }

  // Cancel by the sender and by the user
  {
    X rx;
    rx.start();
    rx.feed(block(1, "a", true));
    check(rx.feed(QByteArray(2, X::CAN)).isEmpty() && (X::State::Failed == rx.state()),
          "Two CAN from the sender stop the transfer");

    X rx2;
    rx2.start();
    rx2.feed(block(1, "a", true));
    check(CANCEL == rx2.cancel(), "cancel() sends CAN");
    check(X::State::Cancelled == rx2.state(), "Cancelled after cancel()");
    check(rx2.feed(block(2, "b", true)).isEmpty(), "Nothing is answered after a cancel");
  }

  // Block number wraps from 255 to 0
  {
    X rx;
    rx.start();
    bool ok = true;
    for (int i = 1; i <= 300; i++) {
      ok = ok && (ACK == rx.feed(block(static_cast<quint8>(i), pattern(5, i), true)));
    }
    check(ok, "Block numbers wrap after 255");
    check(300 * 128 == rx.data().size(), "300 blocks received");
  }

  // ---------------------------------------------------------------- Sender

  // Sender to receiver: CRC, 1K, checksum, sizes around block boundaries
  for (const int size : { 1, 127, 128, 129, 896, 897, 1024, 1025, 5000, 40000 }) {
    for (const int mode : { 0, 1, 2 }) { // CRC, 1K, checksum
      CXmodemSender tx;
      X rx;
      const QByteArray data = pattern(size, size);
      const bool ok         = loopback(tx, rx, data, 1 == mode, 2 == mode);
      char text[100];
      std::snprintf(text, sizeof(text), "Loopback %d bytes mode %d", size, mode);
      check(ok && (CXmodemSender::State::Done == tx.state()) && (X::State::Done == rx.state()), text);
      check(rx.data().startsWith(data) &&
              (rx.data().mid(size).count(char(0x1a)) == (rx.data().size() - size)),
            text);
      check((2 != mode) || !rx.crcMode(), "The checksum fallback is used");
    }
  }

  // Block sizes: 1K while more than 896 bytes are left, never in checksum mode
  {
    CXmodemSender tx;
    tx.start(pattern(1100, 1), true);
    const QByteArray first = tx.feed("C");
    check((1029 == first.size()) && (X::STX == first.at(0)), "1100 bytes: first block is 1K");
    const QByteArray second = tx.feed(ACK);
    check((133 == second.size()) && (X::SOH == second.at(0)), "76 bytes left: 128 byte block");
    check(QByteArray(1, X::EOT) == tx.feed(ACK), "Then EOT");
  }
  {
    CXmodemSender tx;
    tx.start(pattern(2000, 1), true);
    const QByteArray first = tx.feed(NAK);
    check(!tx.crcMode(), "NAK at the start selects checksum mode");
    check((132 == first.size()) && (X::SOH == first.at(0)), "1K is not used with checksum");
  }

  // Text before the receiver starts, NAK and timeout resend, EOT NAKed once
  {
    CXmodemSender tx;
    tx.start(pattern(100, 2), false);
    check(tx.feed("Ready to receive\r\n").isEmpty(), "Text before the start request is ignored");
    const QByteArray b1 = tx.feed("C");
    check(133 == b1.size(), "Block 1 after 'C'");
    check(tx.feed("C").isEmpty(), "A late 'C' does not resend");
    check(b1 == tx.feed(NAK), "NAK resends the block");
    check(tx.tick(CXmodemSender::REPLY_TIMEOUT_MS - 1).isEmpty(), "Nothing before the reply timeout");
    check(b1 == tx.tick(1), "The block is resent after the reply timeout");
    check(QByteArray(1, X::EOT) == tx.feed(ACK), "EOT after the last block");
    check(QByteArray(1, X::EOT) == tx.feed(NAK), "EOT again after a NAK");
    check(tx.feed(ACK).isEmpty() && (CXmodemSender::State::Done == tx.state()), "Done when EOT is ACKed");
    check(100 == tx.sent(), "All bytes sent");
  }

  // Empty file, no receiver, too many errors, cancels
  {
    CXmodemSender tx;
    tx.start(QByteArray(), false);
    check(QByteArray(1, X::EOT) == tx.feed("C"), "An empty file is just EOT");

    CXmodemSender quiet;
    quiet.start(pattern(10, 1), false);
    check(CANCEL == quiet.tick(CXmodemSender::START_TIMEOUT_MS), "Gives up when the receiver does not start");
    check(CXmodemSender::State::Failed == quiet.state(), "Failed when the receiver does not start");

    CXmodemSender nak;
    nak.start(pattern(10, 1), false);
    nak.feed("C");
    QByteArray last;
    for (int i = 0; (i < 20) && nak.isActive(); i++) {
      last = nak.feed(NAK);
    }
    check((CXmodemSender::State::Failed == nak.state()) && (CANCEL == last), "Gives up after too many NAKs");

    CXmodemSender byReceiver;
    byReceiver.start(pattern(10, 1), false);
    byReceiver.feed("C");
    byReceiver.feed(QByteArray(2, X::CAN));
    check(CXmodemSender::State::Failed == byReceiver.state(), "Two CAN from the receiver stop the transfer");

    CXmodemSender byUser;
    byUser.start(pattern(10, 1), false);
    check(CANCEL == byUser.cancel(), "cancel() sends CAN");
    check(byUser.feed("C").isEmpty(), "Nothing is sent after a cancel");
  }

  if (failures) {
    std::fprintf(stderr, "%d failure(s)\n", failures);
    return EXIT_FAILURE;
  }
  std::printf("PASS rs232 xmodem 0 failure(s)\n");
  return EXIT_SUCCESS;
}
