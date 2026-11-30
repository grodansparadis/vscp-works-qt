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
| Send file | Send a file as it is, without a transfer protocol (up to 64 MB). The progress is shown in the status line; click again to stop. |
| Port settings | Change the port and terminal settings for this window. Edit the connection to keep them. |
| Dark theme / Light theme | Switch the window's theme (remembered for the connection). |
| Help | This page (F1). |

The Echo, Hex, Add LF and Add CR buttons change this window only. Their defaults come from the connection.

## Status line

The status line shows the port and its settings (for example `/dev/ttyUSB0  115200 8N1`), the modem lines from the device (CTS, DSR, DCD and RI, lit when set), and the number of bytes received and sent. If the device is unplugged the port is closed and `Port lost` is shown; press **Connect** when it is back.

[filename](./bottom_copyright.md ':include')
