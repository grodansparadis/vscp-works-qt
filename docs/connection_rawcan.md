# Raw CAN

A raw CAN connection is a CAN interface opened in the [CAN frame session](rawcan_window.md) window. It works with plain CAN and CAN FD frames, not VSCP events, so you can see all traffic on a bus and send any frame.

The interface is either a **Qt CAN bus plugin** (SocketCAN, PEAK, SYS TEC, Tiny-CAN, Vector, Qt's virtual CAN bus...) or a **CANAL driver** (a VSCP Level I driver). Raw CAN connections are available on Windows, Linux and macOS.

The session, configuration, node scan and bootloader windows are not available for raw CAN connections.

## Add a connection

Right-click **Raw CAN Connections** in the connection tree and select `Add new raw CAN connection...`, choose **Raw CAN** in the new connection dialog, or select `CAN frame session...` in the **File** menu (which also opens the window).

| Field | Value |
| ----- | ----- |
| Name | A name for the connection. |
| Use | `Qt CAN bus plugin` or `CANAL driver`. |

### Qt CAN bus plugin

| Field | Value |
| ----- | ----- |
| Plugin | The Qt CAN bus plugins found in this installation. |
| Interface | The interface for the plugin. The list shows the interfaces the plugin finds now (`Refresh` looks again); a name can also be typed in. The line below the field tells which names the plugin uses. |
| Bit rate | Nominal bit rate in bit/s. `Interface setting` leaves it as it is. Rates not in the list can be typed in. |
| CAN FD | Send and receive CAN FD frames. The interface must support CAN FD. |
| Data bit rate | CAN FD data phase bit rate in bit/s, or `Interface setting`. |
| Receive own frames | Frames sent from the window also come back as received frames. |

The plugins that come with Qt:

| Plugin | Systems | Interface names | CAN FD | Needs |
| ------ | ------- | --------------- | ------ | ----- |
| socketcan | Linux | Network interface, e.g. `can0`, `vcan0` | Yes | Kernel SocketCAN driver for the adapter. Set the bit rates with `ip link` (see below). |
| peakcan | Windows, Linux, macOS | `usb0`-`usb15`, `pci0`-`pci15` (macOS: USB only) | Yes | PEAK drivers and PCAN-Basic (`pcanbasic.dll` on Windows, `libpcanbasic.so` on Linux, the PCBUSB library on macOS). |
| systeccan | Windows | `can<module>.<channel>`, e.g. `can0.0` | | SYS TEC drivers (`usbcan32.dll`/`usbcan64.dll`). |
| tinycan | Windows, Linux | `can0.0` | | MHS Elektronik Tiny-CAN drivers (`mhstcan.dll`/`libmhstcan.so`). |
| vectorcan | Windows | `can0`-`can63` | Yes | Vector drivers (`vxlapi.dll`/`vxlapi64.dll`). |
| virtualcan | All | `can0`-`can9`, or `tcp://host:35468/can0` | Yes | Nothing. A bus over TCP between programs using Qt's virtual CAN; the first program starts the server. |
| passthrucan | Windows (mainly) | The J2534 interface name | No | A SAE J2534 Pass-Thru library from the adapter vendor. |

See [Qt CAN Bus plugins](https://doc.qt.io/qt-6/qtcanbus-backends.html) for details. The bit rate of a SocketCAN interface is normally set with `ip link`, for example:

```bash
sudo ip link set can0 type can bitrate 125000
sudo ip link set can0 up
# CAN FD
sudo ip link set can0 type can bitrate 500000 dbitrate 2000000 fd on
```

### CANAL driver

| Field | Value |
| ----- | ----- |
| Driver | Path to the CANAL driver: a `.dll` on Windows, `.so` on Linux, `.dylib` on macOS. |
| Configuration | The configuration string for the driver, see the driver's documentation. |
| Flags | Driver flags, decimal or hex (`0x...`). |

`Driver settings, test and wizard...` opens the [CANAL connection](connection_canal.md) dialog for the driver. There the driver can be tested, and the configuration string and flags can be set with the driver's own wizard. The driver path, configuration and flags are taken back when you press `OK`.

Any CANAL driver can be used. CAN FD frames can be sent and received when the driver has the CAN FD functions of CANAL 1.1; other drivers send and receive standard CAN frames.

CANAL drivers for the same adapters as the Qt plugins above. They also work in the VSCP daemon, vscp-cli and other CANAL hosts, and give the bus state (warning, passive, bus off) in the driver status:

| Driver | Systems | Configuration string | CAN FD | Needs |
| ------ | ------- | -------------------- | ------ | ----- |
| [vscpl1drv-peak](https://github.com/grodansparadis/vscpl1drv-peak) | Windows, Linux, macOS | `channel;bitrate;data-bitrate;library;queue-size` | Yes | PCAN-Basic (PCBUSB on macOS). |
| [vscpl1drv-vector](https://github.com/grodansparadis/vscpl1drv-vector) | Windows | `channel;bitrate;data-bitrate;library;queue-size` | Yes | Vector XL Driver Library (`vxlapi64.dll`/`vxlapi.dll`). |
| [vscpl1drv-systeccan](https://github.com/grodansparadis/vscpl1drv-systeccan) | Windows | `device.channel;bitrate;library;queue-size` | | SYS TEC USB-CANmodul library (`usbcan64.dll`/`usbcan32.dll`). |
| [vscpl1drv-tinycan](https://github.com/grodansparadis/vscpl1drv-tinycan) | Windows, Linux | `channel;bitrate;library;queue-size` | | Tiny-CAN library (`mhstcan.dll`/`libmhstcan.so`). |
| [vscpl1drv-virtualcan](https://github.com/grodansparadis/vscpl1drv-virtualcan) | Windows, Linux, macOS | `channel;host;port;queue-size` | Yes | Nothing. Joins the same TCP bus as Qt's `virtualcan` plugin, so CANAL hosts and Qt programs share one virtual bus. |

The channel names are the same as for the Qt plugins (for example `usb0` for PEAK, `can0` for Vector). All of them describe their configuration to the wizard. On Linux, SYS TEC and Vector adapters are used with SocketCAN instead.

## Raw CAN connections from earlier versions

Earlier versions had raw CAN connections on Linux only, as SocketCAN connections. They are turned into raw CAN connections using the `socketcan` plugin when the configuration is read, with CAN FD and own frames on as before. Saved frames are kept.

## Edit, remove, clone, export

These work as for other connections, see [Edit a connection](connection_tcpip.md#edit-a-connection). Exported raw CAN connections contain no secrets.

[filename](./bottom_copyright.md ':include')
