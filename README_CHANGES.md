# Changes in vscp-works-qt

Every change that goes into a release is listed here, newest release first.
Add each change under **Unreleased** when it is made. When a release is
tagged, rename **Unreleased** to the version and date, and start a new
**Unreleased** section above it.

## v26.12.43 - 2026-12-30

- CI: pushing a version tag makes the release: the tag is checked against `src/version.h` and README_CHANGES.md, the AppImage, Linux installer, Debian, Windows and macOS builds run for it, and the release is published with its changes and downloads, all files and their SHA256SUMS, and the PDF manual (`.github/workflows/release.yml`; run by hand it is a dry run). A tag push no longer starts the AppImage and Debian workflows themselves.

## v26.12.42 - 2026-12-29

- UI designer: a `variable` connection to the VSCP variable driver (vscpl2drv-variable): project variables linked to it show the driver's variables and write what widgets and scripts set (with the driver's users, rights and token), all driver variables can be mirrored with a prefix, and scripts can get, set, create and delete driver variables and ask for timer reports
- Docs: link to the documentation at the top of the README
- vscp library b77097bc: VSCP event dates read from JSON and XML were one month late, and the legacy JSON key `vscpObId` is read
- UI designer: the widget icons are in colour, one colour per category (palette, logic tray, properties header), and the properties pane has a soft background with each property group as a card in its own colour
- Realtime measurement window: it has the dark or light theme of the session window that opened it, and changes with it when the session's theme is switched (also the diagram and the gauge). The GUID's name and the sensor's name, when they are named, are shown in the window's title and source line.
- UI designer: Export makes an Android app (Android Studio project, Kotlin) and an iOS app (Xcode project, Swift) that show the interface full screen with its files in the app, with the VSCP server set in the app, a GitHub Actions workflow and an Android build from the designer when Gradle and the Android SDK are found; also `uidesigner/tools/vscpui-app.js` on the command line
- UI designer: snippets, widgets or a whole page with what they need (custom widgets, connections without passwords, variables), saved in a library or as `.vscpsnip.json` files and added to other projects

## v26.12.35 - 2026-12-25

- Bootloader wizard (VSCP algorithm): after the last block it now sends ACTIVATE NEW IMAGE, so the node checks the image, commits it and restarts. Before, the upload stopped after the last block and the new firmware was never started. Needs the vscp library with the `CBootDevice_VSCP` fixes (also: ENTER BOOT LOADER is sent again when unanswered, a Level I NACK is an error, answers are matched on the nickname).

## v26.12.33 - 2026-12-25

- UI designer samples: a new sample project, *Laboratory* (`science.json`), with the Science widgets (curve fit, histogram, oscilloscope, spectrum, wind rose, heat map), an On click that calls a function, project variables, and an oven sweep run by a Background task.

## v26.12.31 - 2026-12-24

- TFTP server (`Tools/TFTP server...`) for nodes and boot loaders that load firmware or other files over TFTP: serves one folder (subfolders too; names outside it, hidden files and links out of it are refused), on this computer, all interfaces or one interface, port 69 or another. Modes octet and netascii, the options blksize, tsize, timeout and windowsize (RFC 2347, 2348, 2349, 7440), block number rollover for large files, lost packets sent again. Uploads are off by default; when allowed they are written to a temporary file that gets its name when complete, with a size limit and an option to replace files. The window lists the transfers with progress, speed and result, and has a log. New tftpserver.{h,cpp} and cfrmtftpserver.{h,cpp}; docs/tftp_server.md; test tftp_server_regressions
- UI designer widgets follow the widgets of the Node-RED Dashboard 2 more closely. The gauge has the types arc, half, three-quarter, donut, linear, tank, tile and battery, with segments, a needle, a prefix, a suffix and an icon. The chart can draw scatter plots, steps and curves, and set the format of the time axis. The button, button group, switch, slider, input field, label and drop-down have the Node-RED options: icons, colours, layouts, multiple choice, search, clearable fields and "send when". Numbers can be shown in scientific, engineering or SI notation. Statistics has the outputs `stddev` and `median`. A new page, *UI designer widgets*, compares each widget with Node-RED.
- UI designer: new dashboard widgets: Radio buttons, Form, Table, Markdown, Notification, Progress, Spacer, File input, Audio and Pie chart.
- UI designer: new Science widgets: XY plot (with curve fitting), Histogram, Spectrum (FFT with window functions), Polar plot, Heat map, Oscilloscope, and Scientific value.
- UI designer scripting is more like Visual Basic. Every widget has the events load, unload, click, dblClick, mouseDown, mouseUp, mouseMove, mouseEnter, mouseLeave, gotFocus, lostFocus, keyDown, keyUp, keyPress and resize; a script that returns `false` stops the browser's handling. Pages and the app have keyDown, keyUp and resize. The app also has varChange, visibility, network, error and unload.
- UI designer: an **On click** property on every widget. It can show a page, go back, open the menu, call a function (your own, or one of an extension), set or toggle a variable, or open a web address, without code.
- UI designer: `(General)` declarations, for your own functions, which every script and On click can call by name. Scripts that use `await` run in the background. The new `ui.after`, `ui.every`, `ui.sleep`, `ui.waitFor` and `ui.compute` make timers, wait, wait for an event, and run a calculation in a web worker. The Timer widget can run once (one-shot). A new **Background task** widget runs a script again and again, and can be stopped.
- UI designer: project variables (`Settings/Variables`). They are kept not at all, until the tab closes, in the browser, or in a cookie. They can be used in scripts (`ui.vars`), as the data source of a widget, in the data of events (`vars.name`), and in texts (`${vars.name}`).
- UI designer: extensions (`Settings/Extensions`), and two built-in ones. **cookies**: a consent banner with categories and functions for cookies; kept variables wait for consent. **security**: users, roles and PBKDF2 password hashes or PIN codes, pages and widgets that need a role, a login box, logout after a time without use, and a lock after wrong tries. The security extension locks the interface in the browser only. A new page, *UI designer scripting*, describes all of this.

## v26.12.27 - 2026-12-24

- UI designer documentation: a new page, *UI designer samples*, with six sample projects to import (weather station, lighting, heating, energy, security, system monitor; in `docs/uidesigner/samples/`), each with a picture and the events it uses, and recipes for data sources, events to send, scripts, custom widgets and CSS. Corrected in the manual: the Text widget's decimals, the `mqtt` script event (the text is in `value`) and the names in event data
- UI designer: events made from a preset (`0, zone, subzone` and so on) were not sent from the page ("zone is not defined"); `zone`, `subzone` and `index` are now 0 when the widget does not set them, as the event dialog already showed
- UI designer: on a phone or tablet, widgets placed automatically keep their order; a widget could be moved up into a gap above a divider or heading that came before it

## v26.12.25 - 2026-12-24

- UI designer: 24 more widgets. Layout: divider, page link. Display: value tile (value, trend and sparkline), bar gauge, value table, state text, compass, battery, bar chart, web view/camera. Controls: drop-down, stepper, knob, colour picker, keypad, thermostat (sends CLASS1.SETVALUEZONE). Logic: compare, filter (moving average, median, exponential, deadband), rate of change, integrator (for example W to kWh), watchdog, counter, logic gate, schedule
- Installers made with the Qt Installer Framework, built in CI: `vscp-works-qt-<version>-windows-installer.exe` (Program Files, Start menu and desktop shortcuts), `vscp-works-qt-<version>-macos-installer.dmg` (Applications) and `vscp-works-qt-<version>-linux-x86_64-installer.run` (`~/vscp-works-qt` or, as root, `/opt/vscp-works-qt`, with a menu entry), each with a maintenance tool for removing it. The ZIP, tar.gz, AppImage and Debian packages are still made. The unfinished CPack IFW setup (which would have replaced the TGZ package when `binarycreator` was found) is gone; `cmake/package_ifw.cmake` makes the installer from a deployed install tree

## v26.12.22 - 2026-12-23

- UI designer (`File/UI designer...`): design web user interfaces for VSCP in the web browser. VSCP Works serves the designer on 127.0.0.1 (Qt HttpServer, optional at build time). Widgets are dragged from a sidebar onto pages, with previews for phone, tablet and desktop: top and bottom bars, text, labels, HTML, images, indicators, clocks, gauges, charts (uPlot), maps (Leaflet), event logs, buttons, button groups, switches, sliders and input fields, plus logic widgets (statistics, alarm, calculation, timer, variable) and custom widgets. Widgets show values from VSCP events (all measurement codings are decoded) and send events. They talk to VSCP over ws1, ws2 or MQTT over websockets. Scripts run behind widget, page and app events, VB style, with drop-down lists of objects and events. A project has several linked pages. It is exported as a static web site that any web server can serve, as a folder or a ZIP. The preview can be opened to the local network for trying it on a phone

## v26.12.19 - 2026-12-18

- Debian package for Debian 13 trixie (amd64 and arm64), built in CI (workflow "Debian packages") against trixie's Qt 6.8 with `-DVSCPWORKS_PACKAGE_DEB=ON`; named `vscp-works-qt_<version>_<arch>_trixie.deb` for the VSCP apt repository (https://apt.vscp.org). Older releases (bookworm, Ubuntu 22.04/24.04) have no Qt 6.8 and keep using the AppImage
- Linux install: everything installed after the desktop entry (event database, icons, man page) was left out when installing with `DESTDIR` (the AppImage and packages): the icon cache step ended the install script with `return()`

## v26.12.16 - 2026-12-15

- TCP/IP connection, `Get interfaces`: the interface list got a broken extra entry ("type)/( obid=1 rows") from the server's row count line (fixed in vscp). After the list is fetched, the first interface (a node lists its own GUID first) is asked for its GUID standard register: a full Level II node answers, and then `Full Level II` is ticked and its interface selected
- Session window: `Copy GUID to clipboard` in the receive list's pop-up menu; `Name GUIDs of several rows...` gives known-GUID names to the GUIDs of the selected or all rows, filtered by a GUID pattern (`**` any byte), from a mustache template with autonumbering (`{{n}}`, `{{n:3}}`, `{{guid}}`, `{{guid[i]}}`, `{{nickname}}`)
- Realtime measurement windows are on the same level as the session window (they stayed above it) and close with it
- The known-GUID dialog opened from the session window (`Set/edit GUID (sensor)`) and from the configuration window (`Set GUID`), and the add/edit dialogs it opens, are modal to their window; `Set GUID` keeps the GUID when the dialog is cancelled
- Configuration window: `Clear cached MDF` (Operations menu and the register pop-up menu) removes the downloaded MDF copy and the parsed one, so the next update downloads it again
- Tests menu: `Register read test tool` reads the standard registers, the MDF the node points at and the device registers it describes, step by step (Full Level II or Level I addressing, optional write and read-back test); `MDF validation test tool` checks an MDF file or URL step by step: syntax, the parser's own warnings, module information, registers (overlaps, register space, defaults), remote variables, decision matrix, events, file entries and, optionally, that the file links answer
- Register read test tool: the connection list shows the type and host after each name, so connections with the same name can be told apart; a step run on its own connects first instead of failing with "Not connected"
- Configuration window: clicking a file in the MDF tab (manual, firmware, ...) always gave "MDF file item is NULL" (inverted checks)
- MDF firmware entries gave parser warnings for target code, version and size although they were there (fixed in vscp)
- Node configuration over TCP/IP could read no registers ("Failed to init standard registers rv=32"): the TCP/IP client gave the answers only to the window's receive callback. Fixed in vscp (pin moved to d1e6b52), which also fetches an MDF location without a scheme (as nodes store it) over http instead of refusing it
- Node configuration, Full Level II over TCP/IP: the GUID field starts with the GUID of the connection's selected interface (it was empty, so the node was not addressed) and is wide enough for a whole GUID

## v26.12.8 - 2026-12-13

- Raw CAN connections can use a CANAL (VSCP Level I) driver as well as any Qt CAN bus plugin (socketcan, peakcan, systeccan, tinycan, vectorcan, virtualcan, passthrucan), on Windows, Linux and macOS; they were SocketCAN only, on Linux. The settings dialog lists the plugins and the interfaces they find, with bit rate, CAN FD data bit rate and own frames, or takes a CANAL driver with its configuration string and flags (with the driver's wizard). CAN FD frames with CANAL 1.1 drivers. Raw CAN connections from earlier versions are turned into `socketcan` connections. New canalcanbusdevice.{h,cpp} (a CANAL driver as a QCanBusDevice) and rawcanconn.{h,cpp}; docs/connection_rawcan.md; test rawcan_canal_regressions with a loopback CANAL driver. CANAL drivers for PEAK, Vector, SYS TEC, Tiny-CAN and Qt's virtual CAN bus are in the vscpl1drv-peak, -vector, -systeccan, -tinycan and -virtualcan repositories
- The software version is shown in the status bar all the time
- QtKeychain 0.18.0. Passwords saved in the Windows Credential Manager by earlier versions (QtKeychain 0.14) can still be read
- SQLite 3.55.0 (was 3.48.0). The unused common/third_party folder is removed; the libraries that are used come from FetchContent
- The update_build_version test checks the monthly build counter (the counter starts again each month and the display version is YY.MM.N)

## v26.12.0 - 2026-12-01

- Build against vscp v26.12.1.3: the zone of CLASS2.MEASUREMENT_STR and CLASS2.MEASUREMENT_FLOAT events is data byte 1 (`vscp_getMeasurementZone()` gave the subzone)
- RS-232 terminal window: Kermit starts by itself, as ZMODEM does: when a Kermit on the device starts sending (a valid S packet arrives in the terminal), the window asks for the folder and receives the files; Cancel tells the sender to stop. The S packet is not shown, and is answered right away. Tested with G-Kermit and C-Kermit in rs232_session_regressions, also that a damaged S packet starts nothing
- RS-232 terminal window: Kermit. **Send files with Kermit...** and **Receive files with Kermit...** (arrows next to Send file and Receive file) send and receive one or more files with C-Kermit, G-Kermit and other Kermits: CRC check, long packets, repeat counts and attribute packets when the other side has them (files are announced as binary with their size), the basic settings with a simple Kermit. Names in common form (all upper case, as G-Kermit and C-Kermit send them) are saved in lower case, as C-Kermit does. New rs232kermit.{h,cpp}; tests rs232_kermit_regressions (packets and checks as the protocol gives them, negotiation, a classic Kermit on the other side, unprefixed control characters as C-Kermit sends them, sender to receiver with damaged and lost packets) and transfers both ways with G-Kermit and C-Kermit in rs232_session_regressions when they are installed
- RS-232 terminal window: the result of a file transfer stays in the status line until the next transfer; it was overwritten when the device sent anything afterwards
- RS-232 terminal window: ZMODEM. **Send files with ZMODEM...** and **Receive files with ZMODEM...** (arrows next to Send file and Receive file) send and receive one or more files with CRC-32 (CRC-16 if the receiver cannot), streaming, and resume from the last good position after damage. Running `sz` on the device starts the receive by itself (the window asks for the folder), and sending starts with `rz` so a shell starts the receiver. New rs232zmodem.{h,cpp}; tests rs232_zmodem_regressions (frames as lrzsz sends them, sender to receiver with damaged and lost data) and transfers with `sz`/`rz` in rs232_session_regressions
- RS-232 terminal window: YMODEM. **Send files with YMODEM...** (arrow next to Send file) sends one or more files with their names and sizes; **Receive files with YMODEM...** (arrow next to Receive file) receives a batch into a folder, each file under its own name and exact size, without overwriting existing files. Tests in rs232_xmodem_regressions and transfers with `sb`/`rb` (lrzsz) in rs232_session_regressions, which now runs the lrzsz tools behind socat so their last ACK is not lost on the pseudo terminal
- RS-232 terminal window: files can be sent with XMODEM and XMODEM-1K (the arrow next to **Send file**). The receiver chooses CRC or checksum; blocks that are not accepted or not answered are sent again. Tested with rs232_xmodem_regressions (also against the window's own receiver) and transfers to `rx` (lrzsz) in rs232_session_regressions
- New connection dialog (`File/New connection...`): **Raw MQTT** and **Raw CAN** can be chosen there too; they could only be added from the connection tree. The new connection is opened in the MQTT raw explorer or the CAN raw explorer, as when it is added from the tree
- RS-232 terminal window: **Receive file** receives a file with XMODEM (checksum, CRC and 1K blocks; damaged blocks are asked for again, the file is only written when the transfer succeeds). Tests rs232_xmodem_regressions and a transfer from `sx` (lrzsz) in rs232_session_regressions
- RS-232 terminal window: the toolbar uses flat toolbar buttons with icons, as in the other windows, and fits the window, so **Settings**, the **Dark theme/Light theme** button and **Help** are no longer cut off (they were hidden at the default size). Buttons that do not fit are under » at the end of the toolbar
- Session window: the separator between the receive list and the info area, and the one between the receive and transmit sections, can be dragged; their positions are kept for the next session window
- New raw RS-232 connection and RS-232 terminal window, in the style of minicom: every key goes to the serial port (Ctrl+letter, VT100 arrow keys, Enter as CR/LF/CR LF, Backspace as BS/DEL), received text is shown like a terminal (CR, LF, BS, TAB, BEL, clear screen, ANSI cursor left/right and erase line; UTF-8), with local echo, hex display, add LF/CR, DTR/RTS, break, capture to file, send file, modem line status and byte counters. Port settings: port, baud rate, data bits, parity, stop bits, flow control. Docs in docs/connection_rs232.md and docs/rs232_window.md; tests rs232_terminal_regressions and rs232_session_regressions (virtual serial port pair with socat)
- tcp/ip connections can keep the line open: **Reconnect automatically** (first and longest wait, exponential backoff) opens the connection again when it is lost and sends events queued meanwhile, and **TCP keepalive** lets the operating system probe an idle line. Settings in the tcp/ip connection dialog and docs/connection_tcpip.md, stored in the connection as `"reconnect"` and `"keepalive"`. Build against vscp cefee985 (`vscpClientTcp::setReconnect()`/`setKeepAlive()`)
- Build against vscp e41709d83: `vscp_getMsTimeStamp()` no longer freezes on arm64 (Apple Silicon). The clock stood still there, so every timeout in the VSCP clients and register functions waited forever, for example reading registers from a node that does not answer
- Configuration window: websocket (ws1, ws2), UDP and multicast connections get the same node fields as MQTT: a **Level II** check box, a node id for a Level I node and a GUID (with `Set GUID`) for a full Level II node. They had no way to select a node. The window now also connects and disconnects these clients (they were never connected), and no longer sets a receive callback on them, so register responses reach the receive queue
- Configuration window: full Level II configuration. With full Level II (tcp/ip connection setting, or the **Level II** check box for MQTT) the node is addressed with its GUID and the registers are read and written with CLASS2.PROTOCOL read/write register: standard registers at 0xFFFFFF80, user registers, decision matrix rows and remote variables at their MDF offset. `Update` showed "Full level II configuration is not implemented yet". A full Level II tcp/ip connection has no node id field; the window no longer uses it there. Build against vscp 5e7e295e6 (Level II register functions)
- Build against vscp 50a5337c3: measurement unit conversion in the helper (`vscp_convertMeasurementUnit()`, ...) and floating point measurement values read and written MSB first, as the specification says
- TCP/IP: polling (connections with **Poll** set) is fast again. Every poll of an empty receive queue waited the full 2 s response timeout, because the client did not recognize the server's `-OK - No event(s) available` reply, so events arrived late and sending was blocked meanwhile. One poll now takes a round trip (6 ms to a local node). Fixed in the VSCP TCP/IP client; the VSCP pin is updated
- Bluetooth LE window: dark and light theme (toolbar button), saved with the connection like the other session windows
- Bluetooth LE window: new **All advertising** tab that lists the advertising of all devices (manufacturer data, service data, services, names) with a filter and an "only changed data" option, and decodes VSCP frames, iBeacon and Eddystone UID/URL/TLM. New **Advertise** box that sends general legacy advertising (flags, local name, manufacturer data, service data, or raw AD structures) at a chosen interval; on Linux it needs `CAP_NET_ADMIN`. Documentation in docs/ble_window.md
- Bluetooth LE: new **Bluetooth LE session** window and connection type (VSCP over Bluetooth LE, vscp-ble). It receives E1, A2 (authenticated and encrypted, with replay protection that survives restarts), F1 and optionally L0 advertising, shows each event with its trust level, and connects to a node over the G1 GATT service to receive events and send them (HELLO negotiation, pairing, EVENT_RESULT). A2 keys are kept in the system keyring and never exported. Needs Qt Bluetooth; vscp-ble is fetched with FetchContent (pinned). Documentation in docs/connection_ble.md and docs/ble_window.md. `test/ble_session_regressions.cpp` checks the window's decoding with the vscp-ble vectors
- MDF editor: unsaved changes are noticed (the MDF is compared with what was last loaded or saved) and New, Open, Open recent and closing the window ask to save them; they were lost without a question
- MDF editor: saving no longer rewrites the saved file afterwards. The JSON decision matrix rewrite replaced the decision matrix the library wrote with one without action/parameter/bit/value descriptions and with read/write access swapped, and the date rewrite changed dates it guessed the format of (03/04/2025 became 2025-04-03). Both are removed
- MDF editor: saving uses the library's safe save (temporary file, read back and compare, then replace). A failed save leaves the file as it was and tells why; an MDF that would not read back the same in the chosen format (XML can not hold everything JSON can) is only saved after the user agrees
- MDF editor: a file that fails to open leaves the open MDF as it was (it was cleared, and the tree pointed to deleted items) and the error tells what is wrong
- MDF editor: auto save only saves (and makes a backup) when there are changes, and never asks questions
- MDF dialogs: values from the MDF are never changed just by opening a dialog and pressing OK:
  - Register: the type was read and written through the page selector; access "Read Only"/"Write Only" were swapped; the page was set to 0 for Level II modules; span (max 127), min (max 99) were clamped; the default was shown as a number
  - Bit: access labels swapped; default and min were clamped to 99
  - Remote variable: the type list was off by one (a string variable was shown as "block", "string" stored "unknown"); offset was clamped to 99; the bit position was not saved; a page with no register was replaced
  - Event: the type was reset to the first type of the class when the dialog opened; "-" (all classes/types) and classes/types not in the class list could not be shown and were replaced
  - Decision matrix: the module level was used as the decision matrix level (and increased by one on every OK); start page and row size were reset for Level II modules
  - Bootloader: only algorithm 0 could be shown; all algorithm codes of the specification (and any other code) are kept
  - Module, picture, video, manual, firmware, driver, setup: a date that is not a valid ISO date was replaced with the date editor's default; the date text is now kept unless the date is changed. The module buffer size was clamped to 99 and forced to 8 for Level I modules
  - Driver: the OS version was saved as the driver version (and the OS version was not saved)
  - Description/info URL: the language was cut to two letters ("ja-JP" became "ja"), and changing the language to one that has a text replaced that text without asking

## v261117

- Add the VSCP Works version to generated package filenames and CI artifact names, resetting the build counter for each new month
- Retry transient vcpkg download failures in the Windows build dependency setup
- Fixed Windows x64 build failure in cfrmmqttexplorer.cpp by including windows.h before vscphelper.h
- Added a persistent dark/light theme toggle to VSCP session windows
- Persisted session and raw explorer themes with each connection, using the configured default for connections without a theme
- Reduced session-window receive lag under heavy traffic by batching event rendering, limiting each poll pass, and eliminating repeated whole-table row-height work
- Added unencrypted and authenticated-encryption binary protocol probes to the TCP/IP link test tool
- Fix dark theme styling in the MQTT raw explorer, including the plot and native controls
- Build against the latest vscp master (d75d4f5c6)
- Man page vscp-works-qt(1), converted from man/vscp-works-qt.1.md with pandoc and installed in share/man/man1. The old vscpworks man page and scripts are removed
- tcp/ip connections: the saved connect and response timeouts are now used by the session, node scan, configuration, bootloader and link test windows; a new connection starts with a 15000 ms connect timeout (it was 15 ms), and old saved values below 1000 are read as seconds
- Session window: Alt+T only toggles the RX type mark; it was also assigned to "Remove RX comment"
- Manual brought up to date with the software: configuration window, shortcut keys, setup on Linux, macOS and Raspberry Pi, troubleshooting, bootloader wizard, tcp/ip, TLS, MQTT and SocketCAN settings; removed links to pages that did not exist
- F1 opens the help in the CAN raw explorer
- Modern look for the raw CAN and MQTT raw explorer windows: one toolbar with a status badge, card-style panels, a highlighted main action, fixed-width font for ids and data, no duplicated buttons, and colors that follow the desktop theme
- Connection filters can filter on specific events or groups of events: the filter dialog and the CANAL filter wizard now calculate the type filter/mask from the selected events, select their classes, and warn when the filter does not match the selection exactly
- Every dialog has help: a Help button and F1 open the matching manual section; fixed 24 help links that pointed at missing pages, missing sections or localhost
- Fix the CI checksum step: readable SHA256SUMS files, bash 3.2 on macOS, and jobs that run in a subfolder
- Add scripts/download-artifacts.sh to download and verify the newest CI build artifacts
- CI writes a SHA256SUMS-<artifact> checksum file into every uploaded build artifact
- Use vscp e050031: fixes register reads that timed out (6923c0a)
- chore: update build version [version-bump] (c8a372e)
- Make the WS1 and WS2 connections work (9210eb9)
- chore: update build version [version-bump] (5f5bc7d)
- Fixed expat warning (7e68a84)
- Make filters work in the session window and for all transports (fcf4356)
- Make the packages contain their runtime dependencies (5213bff)
- Keep the AppImage file name; note base64 encoding in the keyring docs (d1dff6b)
- Document passwords and keys per platform; keyring fixes (836c7d9)
- Keep connection passwords and keys out of the configuration file (ee1203c)
- Fix TLS certificate verification setting in the MQTT connections (fdbbb0b)
- Fix TLS certificate verification setting in the tcp/ip connection (9188d40)
- Make the application icon show up on Linux desktops (1932e15)
- Pin VSCP to master with the Level II driver client (5c16aa1)
- Add Level II driver connections (da4c601)
- Add binary mode, authenticated encryption and HMAC to connections (b062024)
- Retry Linux package setup in build workflow (95f5cc4)
- Retry transient AppImage package installs (df6eb53)
- Link Windows IP helper libraries (3d50852)
- Fix Windows pthread header ordering (02254a4)
- Build number is now in patch (66d059d)
- Pin Windows build to Windows Server 2022 (c843978)
- Fix Mosquitto include directories for non-Windows builds (18ab2da)
- Initial plan (277e3ae)
- Removed third_party folder (7d9a46a)
- Edited docs (bb86a7c)
- Fix octal month literals in version header and generator (42ea437)
- Initial plan (f2eb08e)
- icons for binary should be set correctly now (530bdfa)
- Changed versioning to CalVer (f5c3b2a)
- Added select and see timediff between messages to raw can (26ab4b3)
- Added badges for mac/appimage (ab4e11a)
- Removed copy selected (38a3884)
- Improved raw MQTT functionality (2fa4837)
- Updated submodule (d368020)
- Simplified raw CAN receive list (e5842b7)
- Rearranged raw CAN display (d36a5a4)
- fix: use linux_arm64 Qt host on arm workflow (d5ac34f)
- Initial plan (9bdb489)
- ci: use Qt 6.8.1 in Linux build workflow (6ca396c)
- Initial plan (7d4d96f)
- Update deps (9175f00)
- Add arm64 Linux CI build (65c46c4)
- Added extra tests (a1d4e24)
- Moved MQTT raw and CAN raw menu items to end (514e2f7)
- Updated measurement view (f5d7729)
- fix: address 5 review comments in cfrmmqttexplorer.cpp (4df574a)
- fix: extend RoleSearchText to include format/QoS/retain in message filter (797d7ca)
- Enhance MQTT raw explorer UX and data tools (75dc42f)
- raw can entry changed (3c1302b)
- ...and 50 earlier commits (see `git log`)

## v0.0.3 - 2026-06-30

- Added icon (55c4402)
- Fix Windows winsock include order in precompiled header (7fd1c87)
- Fix: Spelling (ec29b7f)
- Avoid recursive CI install path by using staging prefix (2476934)
- Fix Windows winsock include order for log viewer build (e25ced3)
- Fix malformed Mosquitto include and pin vcpkg to release 2026.06.01 (343a97c)
- Fix malformed Mosquitto include path in MSVC block (e0b5ffd)
- Potential fix for pull request finding (c309ea8)
- Fix (Windows): Go back to QT 6.9.1 (692570f)
- ADD: Added poll send/receive over tcp/ip (3c505fe)
- vscp now on latest (e679a68)
- Added compile commands (cf4a6a4)
- Harden Windows Qt install and speed up macOS build (426204d)
- test (cb1d5e0)
- Update libwebsockets submodule to v4.5.8 (fetchable tag for CI) (c1a9e0d)
- Updated submodules (3c4f845)
- Add cmake/update_build_version.cmake for CI build version increment (571890d)
- fix: added missing poll switch to tcpip init (21ef433)
- FIX: Build counter (9fb7495)
- Potential fix for pull request finding (ea2808f)
- Potential fix for pull request finding (da7ddb1)
- Use dialog timeouts for TCP/IP test connection (8956cb6)
- Added build counter (b07ad3a)
- Include TCP/IP test error codes in edit dialog (1510293)
- Add log viewer dialog under Help menu (d204847)
- Gate SocketCAN code to Linux for macOS CI build (0eb9969)
- Fix install path duplication that caused recursive nested directories (e49b729)
- Add Windows include path for VSCP getopt header (85d1310)
- Update VSCP submodule for MSVC header compatibility (36e5cf7)
- Use /WX- to treat errors as warnings for Windows build compatibility (7f3ac93)
- Revert Qt5 downgrade - return to Qt6 for proper build (35954ce)
- Downgrade to Qt5.15 to avoid MSVC /permissive- compatibility issues (83ee41d)
- Use CXXFLAGS environment variable to override compiler flags (49bea8a)
- Use /std:c++14 with /permissive- to allow MSVC compilation (75fb18d)
- Disable MSVC errors C3646 and C4430 for third-party code compatibility (ac4d08b)
- Add target_compile_options after link_libraries to override Qt's /permissive- (74ef2fd)
- Use /permissive flag explicitly in MSVC build to allow third-party code (df143ce)
- Use CMAKE_CXX_FLAGS_INIT to override Qt's compiler flags more effectively (74206d4)
- Explicitly set MSVC compiler flags to avoid /permissive- in Windows workflow (ed4d878)
- Remove _POSIX_C_SOURCE define from Windows MSVC build (4073fbb)
- Initial plan (64f4cff)
- Remove /permissive- flag for MSVC to improve third-party code compatibility (7282614)
- Lower Qt version requirement to 6.8.1 for Windows compatibility (3e80071)
- Fix Windows CMake configuration: use Ninja generator with explicit cl compiler (4fa9db7)
- Fix PowerShell cmake command in Windows CI (79c4749)
- Bootstrap vcpkg manually on Windows CI (de9f7f8)
- Handle unknown raw CAN direction values explicitly (d84c715)
- Fix vcpkg path in Windows CI (57e27d2)
- Potential fix for pull request finding (5bfb139)
- Fix raw CAN review feedback (4c27b8c)
- ...and 89 earlier commits (see `git log`)
