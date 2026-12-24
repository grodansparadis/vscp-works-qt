# TFTP server

VSCP Works has a TFTP server for nodes and boot loaders that load their firmware, or other files, over TFTP. Open it with `Tools/TFTP server...`. The server runs while the window is open.

TFTP (Trivial File Transfer Protocol, RFC 1350) is a small file transfer protocol over UDP. Many boot loaders, network boot ROMs, IP phones and embedded nodes use it, because a client fits in a few kilobytes. It has no login, so the server only serves the files in one folder.

## Settings

| Setting | What it does |
| ------- | ------------ |
| Folder | The folder to serve. Clients can load the files in it and in its subfolders, for example `fw/node.hex`. `Open folder` opens it in the file manager. The default is the `tftp` folder in the VSCP Works share folder (on Linux `~/.local/share/VSCP/vscp-works-qt/tftp`). |
| Listen on | `This computer only (127.0.0.1)`, `All network interfaces (0.0.0.0)`, or one interface by its address. A node on the network needs one of the last two. |
| Port | 69 is the TFTP port, and the one clients use unless they are told another one. See [Port 69](#port-69) for Linux. |
| Allow uploads | Lets clients write files to the folder. Off by default. Anyone who can reach the port can then write files, so allow it only on a network you trust, and only while you need it. |
| Uploads may replace files | Without it, an upload of a file that is already there is refused (TFTP error 6). |
| Largest upload | Uploads larger than this are stopped (TFTP error 3). |
| Timeout, Retries | The time before a packet is sent again, and how many times. A client can ask for its own timeout with the `timeout` option. |

`Start` starts the server, and `Stop` stops it. The settings are kept for the next time.

## Transfers

Each transfer is a row in the list: the time it started, the client's address and port, the file, `Download ↓` (the client reads) or `Upload ↑` (the client writes), the size, the progress, the speed and the result. A failed transfer shows why, for example `no answer from the client` or `the client ended the transfer`. `Clear list` removes the transfers that have ended. The log under the list has every request, also the refused ones, with the options the client asked for.

## What the server does

* Modes `octet` (binary, what firmware loading uses) and `netascii` (text, with CR LF line ends on the wire).
* The options of RFC 2347:
  * `blksize` (RFC 2348): blocks of 8 to 65464 bytes instead of 512. Larger blocks load much faster.
  * `tsize` (RFC 2349): the file size, so the client can show progress or check that the file fits.
  * `timeout` (RFC 2349).
  * `windowsize` (RFC 7440): several blocks before each acknowledgement, up to 64. This is the fastest way over a link with delay.
* Files larger than 32 MB at 512 byte blocks: the block number starts again from 0 after 65535, as most clients expect.
* Lost packets are sent again. With `windowsize`, the server sends again from the first block the client did not get.
* Each transfer has its own UDP port, as the protocol asks. A packet to it from another address or port is answered with TFTP error 5 (unknown transfer ID), and the transfer goes on.
* An upload is written to a hidden temporary file that gets its name only when the whole file has arrived. A broken upload leaves nothing behind.

## Names that are refused

A client can only reach files in the served folder. These names are refused with TFTP error 2 (access violation):

* names with `..`, such as `../secret.txt`;
* names of hidden files and folders (starting with `.`);
* names with `\` or `:`, such as `C:/boot.ini`;
* links that point out of the folder;
* a folder instead of a file.

A leading `/` is ignored, so `/fw/node.hex` and `fw/node.hex` are the same file, as many boot loaders send the name with a `/` first.

## Port 69

On **Windows** and **macOS** (10.14 and later) port 69 can be used directly. The firewall may ask whether VSCP Works may receive connections; allow it for the network the nodes are on.

On **Linux**, ports below 1024 need extra rights, and the server shows `The address is protected` when it cannot open port 69. Use one of these:

* Let programs open ports from 69 and up (until the next restart):

  ```bash
  sudo sysctl -w net.ipv4.ip_unprivileged_port_start=69
  ```

  To keep it, put `net.ipv4.ip_unprivileged_port_start=69` in a file in `/etc/sysctl.d/`.
* Give the installed program the right to open low ports (not for the AppImage, which is unpacked each time it starts). For the Debian package:

  ```bash
  sudo setcap 'cap_net_bind_service=+ep' /usr/bin/vscp-works-qt
  ```

  For the installer, the program is `usr/bin/vscp-works-qt` in the folder it was installed in, for example `/opt/vscp-works-qt/usr/bin/vscp-works-qt`.

* Use a port above 1024, for example 6969, if the client can be told the port. Or send port 69 to it:

  ```bash
  sudo iptables -t nat -A PREROUTING -p udp --dport 69 -j REDIRECT --to-ports 6969
  ```

## Trying it

With the server on port 69 and a file `node.hex` in the folder, any TFTP client can load it:

```bash
# curl
curl -o node.hex tftp://192.168.1.20/node.hex
curl --tftp-blksize 1468 -o node.hex tftp://192.168.1.20/node.hex

# tftp-hpa
tftp 192.168.1.20 -m binary -c get node.hex

# BusyBox, also on many embedded Linux systems
busybox tftp -g -b 1468 -r node.hex 192.168.1.20

# Upload (with uploads allowed)
curl -T log.txt tftp://192.168.1.20/log.txt
```

On a node, the address is the one VSCP Works runs on, and the file name is the name in the served folder.
