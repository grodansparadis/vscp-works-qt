# Raw RS-232

A raw RS-232 connection is a serial port opened as a terminal, like `minicom` or `screen`. Use it to talk to a device's console, a bootloader prompt or a modem, or to see what a node sends on its serial line. No VSCP protocol is used: you see the bytes the device sends and the device gets the keys you type.

Raw RS-232 connections are opened in their own [RS-232 terminal](rs232_window.md) window. The session, configuration, node scan and bootloader windows are not available for them.

## Add a connection

Right-click **Raw RS-232 Connections** in the connection tree and select `Add new raw RS-232 connection...`, choose **Raw RS-232** in the new connection dialog, or select `RS-232 terminal...` in the **File** menu (which also opens the terminal window).

### Port

| Field | Value |
| ----- | ----- |
| Name | A name for the connection. |
| Port | The serial port. The list shows the ports found now (`Refresh` looks again); any name can also be typed in, e.g. `/dev/ttyUSB0`, `/dev/ttyACM0`, `/dev/serial/by-id/...` on Linux, `/dev/cu.usbserial-...` on macOS or `COM3` on Windows. |
| Baud rate | Bits per second, 115200 by default. Rates not in the list can be typed in if the port supports them. |
| Data bits | 5, 6, 7 or 8 (default 8). |
| Parity | None (default), even, odd, mark or space. |
| Stop bits | 1 (default), 1.5 or 2. |
| Flow control | None (default), hardware (RTS/CTS) or software (XON/XOFF). |

### Terminal

| Field | Value |
| ----- | ----- |
| Enter sends | CR (default, as minicom), LF or CR LF. |
| Backspace sends | BS (0x08, default) or DEL (0x7F). |
| Add linefeed | A received CR also starts a new line (for devices that end lines with CR only). |
| Add carriage return | A received LF also returns to the start of the line (on by default). Most microcontrollers end lines with LF only; without this the next line starts in the column where the last one ended, as on a real terminal. |
| Local echo | Show what you type. For devices that do not echo the characters they receive. |
| Hex display | Show received bytes as hex, 16 per line, followed by the printable characters. |

On Linux your user must be allowed to use the serial port, usually by being a member of the `dialout` group (`sudo usermod -aG dialout $USER`, then log in again).

## Edit, remove, clone, export

These work as for other connections, see [Edit a connection](connection_tcpip.md#edit-a-connection). Exported raw RS-232 connections contain no secrets.

[filename](./bottom_copyright.md ':include')
