# RS-232 terminal

The RS-232 terminal window is a serial terminal in the style of `minicom`: what the device sends is shown in the window and every key you type is sent to the device. It is opened from a [raw RS-232 connection](connection_rs232.md): double-click the connection, right-click it and select `RS-232 terminal`, or select `RS-232 terminal...` in the **File** menu.

The port is opened when the window opens.

## Typing

Every key goes to the port, as in minicom:

| Key | Sends |
| --- | ----- |
| Text | The characters (UTF-8) |
| Enter | CR, LF or CR LF, as set for the connection |
| Backspace | BS (0x08) or DEL (0x7F), as set for the connection |
| Tab, Esc | 0x09, 0x1B |
| Ctrl+A ... Ctrl+Z | 0x01 ... 0x1A (Ctrl+C sends 0x03 to the device) |
| Ctrl+[ \ ] ^ _ and Ctrl+Space | 0x1B 0x1C 0x1D 0x1E 0x1F and 0x00 |
| Arrow keys | ESC [A, ESC [B, ESC [C, ESC [D (VT100) |
| Home, End | ESC [H, ESC [F |
| Insert, Delete, Page Up, Page Down | ESC [2~, ESC [3~, ESC [5~, ESC [6~ |

On macOS the Control key, not Command, makes the control characters.

Copy and paste use **Ctrl+Shift+C** and **Ctrl+Shift+V** (or the right-click menu), as in most terminals, because Ctrl+C belongs to the device. Pasted text is sent with each line ending as the Enter key sends it. **Shift+Page Up** and **Shift+Page Down** scroll the window.

## What is shown

Received text is shown like a simple terminal: CR returns to the start of the line (text written then overwrites it), LF starts a new line, backspace moves left, tab goes to the next multiple of 8 and BEL beeps. Form feed and the ANSI clear screen sequence clear the window. Of the ANSI/VT100 escape sequences, cursor left/right and erase in line are applied; colors, cursor up/down and other sequences are left out, because the window scrolls instead of being a fixed screen. Text is UTF-8.

The window keeps the last 10000 lines.

## Toolbar

The toolbar works like the toolbars in the other windows: flat buttons that light up when the mouse is over them, and the on/off buttons (Echo, Hex, Add LF, Add CR, DTR, RTS, Capture) are highlighted while they are on. If the window is too narrow for all buttons, the rest are under **»** at the right end of the toolbar.

| Button | What it does |
| ------ | ------------ |
| Connect / Disconnect | Open or close the port. |
| Clear | Clear the window. |
| Echo | Local echo: show what you type (for devices that do not echo). |
| Hex | Show received bytes as hex, 16 per line, followed by the printable characters. |
| Add LF | A received CR also starts a new line. |
| Add CR | A received LF also returns to the start of the line. |
| DTR, RTS | Set or clear the modem control lines. Both are set when the port opens; RTS is controlled by the port when hardware flow control is used. |
| Break | Send a break (250 ms). |
| Capture | Save everything received to a file. The raw bytes are appended to the file you choose. Click again to stop. |
| Send file | Click to send a file as it is, without a transfer protocol (up to 64 MB). The arrow next to it also offers **Send file with XMODEM...**, **Send file with XMODEM-1K...**, **Send files with YMODEM...**, **Send files with ZMODEM...** and **Send files with Kermit...**, see [Sending files](#sending-files-xmodem-and-ymodem), [ZMODEM](#zmodem) and [Kermit](#kermit). The progress is shown in the status line; click again to stop. |
| Receive file | Click to receive a file with XMODEM. The arrow next to it also offers **Receive files with YMODEM...**, **Receive files with ZMODEM...** and **Receive files with Kermit...**. See [Receiving files](#receiving-files-xmodem-and-ymodem), [ZMODEM](#zmodem) and [Kermit](#kermit). Click again to stop. |
| Settings (gear) | Change the port and terminal settings for this window. Edit the connection to keep them. |
| Dark theme / Light theme | Switch the window between the dark and light theme. The choice is remembered for the connection, and the default for new connections is set in the main settings. |
| Help (i) | This page (F1). |

The Echo, Hex, Add LF and Add CR buttons change this window only. Their defaults come from the connection.

## Sending files (XMODEM and YMODEM)

Use the arrow next to **Send file** and select **Send file with XMODEM...**, **Send file with XMODEM-1K...** or **Send files with YMODEM...**, choose the file (or files, for YMODEM), and then start the receiver on the device (for example `rx file` or `rb` on a Linux device, or the "receive XMODEM/YMODEM" command of a bootloader). The window waits up to a minute for the receiver to start.

- The receiver chooses CRC (it sends `C`) or the old 8 bit checksum (it sends NAK); both work.
- **XMODEM-1K** sends 1024 byte blocks, which is faster. They are only used when the receiver asked for CRC, and the end of the file goes in 128 byte blocks. Use plain **XMODEM** for receivers that do not know 1K blocks.
- Blocks the receiver does not accept, or does not answer within 10 seconds, are sent again. After ten errors in a row the transfer is stopped.
- The last block is padded with 0x1A (Ctrl+Z), as XMODEM has no file length.
- While the file is sent, what the device sends is not shown or captured, and what you type is not sent. Click **Send file** to stop.
- Files of up to 64 MB can be sent.

**YMODEM** sends one or more files in one go, with their names and sizes, so the receiver saves each file under its own name and with its exact size (no padding). It always uses CRC and 1024 byte blocks. Only the file name is sent, not the folder. The status line shows which file is being sent (for example `file 2 of 3`). After the last file the window tells the receiver that the batch is over; if the receiver does not answer that within 2 seconds the transfer still counts as done, because every file was acknowledged already.

## Receiving files (XMODEM and YMODEM)

**Receive file** receives a file from the device with XMODEM. Press it, choose where to save the file, and then start the sender on the device (for example `sx file` on a Linux device, or the "send XMODEM" command of a bootloader or data logger). The order does not matter: the window asks the sender to start every 3 seconds for a minute.

- XMODEM-CRC, XMODEM-1K (1024 byte blocks) and XMODEM with the old 8 bit checksum all work. The window asks for CRC first and falls back to checksum after three tries, as most receivers do.
- Damaged blocks are asked for again. After ten errors in a row, or a block out of order, the transfer is stopped.
- While the file is received, received bytes are not shown or captured, and what you type is not sent.
- The status line shows the bytes received so far, and when it is over, `File received` with the size, or why it failed. The file is only written when the whole transfer succeeded.
- Files of up to 64 MB can be received.

XMODEM has no file length, so the last block is padded to 128 or 1024 bytes, usually with 0x1A (Ctrl+Z). The padding is kept in the saved file, as `rx` and minicom do.

**Receive files with YMODEM...** (the arrow next to **Receive file**) receives one or more files with YMODEM (for example from `sb file1 file2`). Choose the folder to save them in; the sender gives the names.

Unlike ZMODEM and Kermit, an XMODEM or YMODEM receive does not start by itself: the sender sends nothing until the receiver asks it to start, so there is nothing for the window to notice. Start the receive here first (or within a minute of starting the sender). lrzsz `sb` is an exception of sorts: after waiting about 20 seconds it sends a ZMODEM start, the window then starts a ZMODEM receive by itself, and `sb` sends the files with ZMODEM.

- Each file is saved under the name the sender gave, without any folders in it, as soon as it is complete. A file that is already there is not overwritten: the new one gets ` (1)`, ` (2)` ... added to its name.
- Files are cut to the size the sender gave, so there is no padding.
- YMODEM always uses CRC; 128 and 1024 byte blocks both work.
- The status line shows the file being received and how much of it has arrived, and at the end the names of the files that were saved. If the transfer fails, the files that were complete before it failed are kept.

## ZMODEM

ZMODEM is the fastest of the protocols and the one `sz` and `rz` (lrzsz) use by default. It sends one or more files with their names and exact sizes, streams the data without waiting for each block to be acknowledged, uses CRC-32, and when data is damaged the receiver asks for it again from the last good position.

**Receiving.** Run `sz file1 file2` on the device. The window notices the start of the transfer by itself and asks for the folder to save the files in, as minicom does; press Cancel to refuse the files (the sender is told to stop). You can also start it with **Receive files with ZMODEM...** (the arrow next to **Receive file**) before or after running `sz`.

- Each file is saved under the name the sender gave, without any folders in it, as soon as it is complete. A file that is already there is not overwritten: the new one gets ` (1)`, ` (2)` ... added to its name.
- If the transfer fails, the files that were complete before it failed are kept.
- Files of up to 64 MB are received; a larger file is skipped and the next one is received.

**Sending.** Select **Send files with ZMODEM...** (the arrow next to **Send file**) and choose the files. The window sends `rz` followed by Enter first, so on a device with a shell the receiver starts by itself; otherwise start `rz` (or the "receive ZMODEM" command of the device) yourself within a minute.

- CRC-32 is used when the receiver can, else CRC-16. When the receiver says it has a small buffer, the data is sent in pieces of that size and each piece waits for the receiver's answer.
- Only the file name is sent, not the folder. Files of up to 64 MB can be sent.

While a ZMODEM transfer runs, what the device sends is not shown or captured and what you type is not sent. Click **Send file** or **Receive file** to stop it; the other side is told to stop too.

## Kermit

Kermit works over almost any line, also 7 bit lines and lines that cannot pass control characters, because every packet is printable text. It sends one or more files with their names. Both sides agree on what to use when the transfer starts: the window asks for a CRC check, long packets (up to 4000 bytes, much faster than the classic 94), repeat counts for runs of the same byte, and attribute packets; a simple Kermit that knows none of these still works, with the basic settings.

**Receiving.** Start the sender on the device, for example `kermit -s file1 file2` (C-Kermit) or `gkermit -s file` (G-Kermit). As with ZMODEM, the window notices the start of the transfer by itself (the sender's first packet, an S packet with a correct check) and asks for the folder to save the files in; press Cancel to refuse them (the sender is told to stop). You can also select **Receive files with Kermit...** (the arrow next to **Receive file**) and choose the folder first. Files are saved as for YMODEM and ZMODEM: under the sender's name, never overwriting an existing file, and files that were complete before a failure are kept. Kermit programs send names in upper case by default ("common form", for example `BIG.BIN`); such a name is saved in lower case (`big.bin`), as C-Kermit does. A name with lower case letters in it is saved as it is.

**Sending.** Select **Send files with Kermit...** (the arrow next to **Send file**), choose the files, and start the receiver on the device, for example `kermit -r` or `gkermit -r`, within a minute. When the receiver takes attribute packets (C-Kermit and G-Kermit do), each file is announced as binary with its size, so it is stored exactly as it is. A receiver that does not take them uses its own setting: set it to binary (for example `set file type binary`) or text files may get their line ends changed.

- Each packet waits for the other side's answer; damaged or lost packets are sent again (after 5 seconds without an answer), and after ten tries in a row the transfer is stopped.
- Click **Send file** or **Receive file** to stop; the other side gets an error packet and stops too.

## Status line

The status line shows the port and its settings (for example `/dev/ttyUSB0  115200 8N1`), the modem lines from the device (CTS, DSR, DCD and RI, lit when set), and the number of bytes received and sent. During a file transfer it shows its progress, and afterwards the result (for example `Received 2 file(s) with Kermit in ...`), which stays until the next transfer starts. If the device is unplugged the port is closed and `Port lost` is shown; press **Connect** when it is back.

[filename](./bottom_copyright.md ':include')
