# CAN raw explorer (CAN frame session)

The CAN raw explorer works with plain CAN frames instead of VSCP events. Use it to look at all traffic on a CAN bus, also traffic that is not VSCP, and to send arbitrary standard, extended or CAN FD frames. The CAN interface is a Qt CAN bus plugin (SocketCAN, PEAK, SYS TEC, Tiny-CAN, Vector, Qt's virtual CAN bus...) or a CANAL driver, see [Raw CAN](connection_rawcan.md). It is available on Windows, Linux and macOS.

## Opening the window

There are three ways to open a CAN raw explorer window:

- Double-click a raw CAN connection, or right-click it and select `CAN frame session`.
- Right-click on the **Raw CAN Connections** item in the connection tree and select `Add new raw CAN connection...`, or choose **Raw CAN** in the `File/New connection...` dialog. See [Raw CAN](connection_rawcan.md) for the settings.
- Select `CAN frame session...` in the main window **File** menu or on the toolbar. With no raw CAN connection selected a new one is made first.
- On Linux, right-click a **Socketcan** connection and select `CAN raw explorer`. The connection can then be copied to the raw CAN connections.

The window title shows the CAN interface that is used, for example `CAN frame session - socketcan can0`, `CAN frame session - peakcan usb0` or `CAN frame session - CANAL vscpl1drv-peak`.

## Connecting

The window attempts to open the CAN interface when it appears. Use `Connect` to retry or reconnect; the action changes to `Disconnect` while the interface is open. The badge at the right of the toolbar shows the connection state: green when connected, amber when paused, grey when disconnected and red after an error.

`Pause` stops new frames from being added to the display without closing the interface. Selecting a frame also pauses the log so it stays available while you inspect it. Press `Resume` or clear the selection to continue. `Clear` (or `Frame/Clear receive log`) empties the receive log.

## Appearance

The toolbar theme action switches between dark and light themes. It displays `Light theme` while the dark theme is active and `Dark theme` while the light theme is active. The selected theme is saved with the connection. New connections use the default in [settings](settings.md?id=general).

## Views

Use the `View` combo box to select how received frames are presented.

### Frame log

Every received or transmitted frame is listed with these columns:

| Column | Content |
| ------ | ------- |
| TIME | Time when the frame was received or sent. |
| DIR | Direction: `RX` (received) or `TX` (transmitted). |
| ID | The CAN identifier. |
| DLC | Payload length in bytes. |
| DATA | Payload as hex bytes, or `<empty>`. |
| TYPE | Identifier format (`STD` or `EXT`) and frame type (`Data` or `Remote`). |

Hold the mouse over a row to see the frame ID, payload and flags, including CAN FD, BRS and ESI. The direction is color-coded.

**Time difference between frames** - Select two or more frames in the log. The status badge then shows the time difference (`Δt`, in µs) between the first and the last of the selected frames.

### ID statistics

Shows one row for each CAN identifier seen on the bus:

| Column | Content |
| ------ | ------- |
| ID | The CAN identifier. |
| Received | Number of frames received with this identifier. |
| Δt last (ms) | Time since the previous frame with this identifier. |
| Δt avg (ms) | Average time between frames with this identifier. |
| Data | Last payload received for this identifier. |

This view is useful to find out how often nodes send frames and to spot nodes that are silent or chatty.

## Sending frames

The `Send frame` group (toggle it with `Frame/Show send frame`) is used to transmit a frame.

- **Frame ID** - Decimal (`291`) or hexadecimal (`0x123`).
- **Payload** - Either hex bytes (`11 22 33` or `112233`) or comma separated values where every value can be written in decimal, hex (`0x11`), octal (`0o10`) or binary (`0b11`), for example `0x11,0o10,0b11,4`.
- **Extended ID (29-bit)** - Use an extended identifier. Standard identifiers are limited to `0x7FF` and extended identifiers to `0x1FFFFFFF`.
- **CAN FD** - Send a CAN FD frame. Valid payload lengths are 0-8, 12, 16, 20, 24, 32, 48 or 64 bytes. A standard CAN frame can hold 0-8 bytes.
- **Bitrate switch (BRS)** and **Error state indicator (ESI)** - CAN FD flags.
- **Remote request** - Send a remote request frame (not allowed for CAN FD).

Press `Send` to transmit the frame. Input is validated before sending and you get a message telling what is wrong if a value is out of range.

## Saved frames

Frames you send often can be saved as named templates in the `Saved frames` group (toggle it with `Frame/Show saved frames`).

- Selecting a template copies it into the send group so it can be inspected or modified before it is sent.
- `Save current` (or `Frame/Save current frame`) - Store the frame currently entered in the send group under a name you choose.
- `Load selected` (or `Frame/Send selected frame`) - Load the selected template into the send group and send it.
- `Delete` (or `Frame/Delete selected frame`) - Remove the selected template.
- `Frame/Save frames to disk` and `Frame/Reload saved frames` - Store/reload the template list.

Templates are saved automatically when they are added or deleted and are loaded when the window opens. They are stored per CAN interface in the application settings, so `can0` and `vcan0` have separate lists.

## ID filters

Select `Frame/ID filters...` to open the CAN ID filter dialog. Add one or more ranges (`From ID` - `To ID`) and check `Use` for the ranges that should be active. Only frames with an identifier inside an active range are shown. Use `Add range` and `Remove selected` to edit the list.

## Help

The `Help` button opens this page.
