# vscp-works-qt


![License](https://img.shields.io/badge/license-MIT-blue.svg)
![Linux Build](https://github.com/grodansparadis/vscp-works-qt/actions/workflows/cmake.yml/badge.svg) 
[![AppImage](https://github.com/grodansparadis/vscp-works-qt/actions/workflows/appimage.yml/badge.svg)](https://github.com/grodansparadis/vscp-works-qt/actions/workflows/appimage.yml)
[![Debian packages](https://github.com/grodansparadis/vscp-works-qt/actions/workflows/debian-packages.yml/badge.svg)](https://github.com/grodansparadis/vscp-works-qt/actions/workflows/debian-packages.yml)
![Windows Build](https://github.com/grodansparadis/vscp-works-qt/actions/workflows/msbuild.yml/badge.svg)
[![Mac build](https://github.com/grodansparadis/vscp-works-qt/actions/workflows/cmake-mac.yml/badge.svg)](https://github.com/grodansparadis/vscp-works-qt/actions/workflows/cmake-mac.yml)
[![Project Status: Active – The project has reached a stable, usable state and is being actively developed.](https://www.repostatus.org/badges/latest/active.svg)](https://www.repostatus.org/#active)


![](docs/images/session-event.png) 

**Documentation:** <https://grodansparadis.github.io/vscp-works-qt/>

## Introduction

This is the new version of **vscpworks** that replaces [the long since deprecated version](https://github.com/grodansparadis/vscpworks). It is a total rewrite and there is still a lot of things to add and fix. There is currently very little documentation but it will grow as we go. The state of the code should be regarded as alpha still for some time.  That said a lot of functionality works and it may be a useful tool for VSCP developers. 

The VSCP system consists of the VSCP daemon, VSCP Works, and the VSCP helper libraries and a lot of other systems, code and hardware. The VSCP daemon is the core of the VSCP system and is responsible for handling events and actions. VSCP Works is a graphical user interface that is used to configure and manage VSCP nodes. The VSCP helper libraries are a set of libraries that provide functionality for working with VSCP events and actions.

  * Communication channels can be opened over socketcan/CANAL/tcp/ip and MQTT to remote devices. GUID's and sensors can have symbolic names. Easy to investigate event values and timing.  
  * Configuration handling can be onended to remote devices over socketcan/CANAL/tcp/ip and MQTT.
  * Scan of devices can be handled for remote devices over socketcan/CANAL/tcp/ip and MQTT.
  * Firmware loading can be done using the VSCP bootloader protocol and the PIC1 protocol. 
  * RS-232 terminal: a serial port terminal in the style of minicom, for a device's console or bootloader prompt. Keys go straight to the port (control characters, VT100 arrow keys), with local echo, hex display, DTR/RTS, break, capture to file, send file, and sending and receiving files with XMODEM (checksum, CRC and 1K), YMODEM, ZMODEM and Kermit (a device that starts sending with ZMODEM or Kermit starts the download by itself). See [Raw RS-232](https://grodansparadis.github.io/vscp-works-qt/#/connection_rs232).
  * Bluetooth LE: VSCP events from Bluetooth LE nodes (E1, authenticated and encrypted A2, and F1 advertising) are shown in a Bluetooth LE session window, which can also connect to a node over the G1 GATT service to send and receive events. See [Bluetooth LE](https://grodansparadis.github.io/vscp-works-qt/#/connection_ble).
  * mdf editor is available that can be used to build mdf-files in XML or json format. This solution may still have problems with some more advanced files so be careful and save often.

Binary versions for Linux and windows is available in the release section.

The full documentation is available [here](https://grodansparadis.github.io/vscp-works-qt/#/)

## Install from binary file
See the [release section]() for binary files for Linux and Windows.

## Manual as PDF

The whole manual is available as a PDF:
[vscp-works-qt.pdf](https://github.com/grodansparadis/vscp-works-qt/releases/download/docs-latest/vscp-works-qt.pdf) (latest, made from the docs on master).
Every release includes the PDF manual of its own version, made by the
**PDF manual** workflow; see [docs/tools/README.md](docs/tools/README.md).
