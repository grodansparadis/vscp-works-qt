# Setting up the system

## VSCP Works setup instructions

1. **Download the installer**
  - Go to the [VSCP Works GitHub Releases](https://github.com/grodansparadis/vscp-works-qt/releases) page.
  - Download the latest installer for your operating system (see the table below).

2. **Install the application**
  - Run the installer you downloaded.
  - Follow the on-screen instructions to complete the installation.

3. **Launch VSCP Works**
  - Start the application from your list of installed programs.
  - Check that the application starts without errors.

4. **Configure the initial settings**
  - Select `Edit` > `Settings...`.
  - Set your preferences, such as logging options and how data is displayed. See [settings](settings.md).

5. **Connect to a VSCP daemon**
  - Select `File` > `New connection...` and choose the connection type, for example tcp/ip.
  - Enter the details of your VSCP daemon, such as host address, port and credentials.
  - Use `Test connection` in the dialog to check the settings.

6. **Verify the connection**
  - Right-click the new connection and select `Session` to open a session window.
  - Connect, and check that events are received. You can also send a test event.

7. **Explore the features**
  - Get to know the features and tools available in VSCP Works.
  - See the [VSCP Works documentation](https://grodansparadis.github.io/vscp-works-qt/#/) for detailed guides.

8. **Keep the application up to date**
  - Check for updates regularly so you have the latest features and security fixes.
  - Use `Help` > `Check for updates...` to see if a new version is available.

After these steps, VSCP Works is set up and ready to use.

## Downloads

Each release has these files (`<version>` is for example `26.12.22`):

| System | File | What it is |
| ------ | ---- | ---------- |
| Windows | `vscp-works-qt-<version>-windows-installer.exe` | Installer. Installs to `Program Files\VSCP Works` with Start menu and desktop shortcuts |
| Windows | `vscp-works-qt-<version>-windows-install.zip` | The same files as a ZIP, to unpack anywhere and run `bin\vscp-works-qt.exe` |
| macOS | `vscp-works-qt-<version>-macos-installer.dmg` | Installer. Installs `VSCP Works` in `Applications` |
| macOS | `vscp-works-qt-<version>-macos-install.tar.gz` | The app bundle as an archive |
| Linux | `vscp-works-qt-<version>-linux-x86_64-installer.run` | Installer (x86-64). Installs to `~/vscp-works-qt`, or `/opt/vscp-works-qt` when run as root, with a menu entry. Make it executable first: `chmod +x vscp-works-qt-*-installer.run` |
| Linux | `vscpworks-<version>-x86_64.AppImage` | One file that runs without installing (`chmod +x`, then start it) |
| Debian 13 | `vscp-works-qt_<version>_<arch>_trixie.deb` | Debian package (amd64, arm64), also in the [VSCP apt repository](https://apt.vscp.org): `sudo apt install vscp-works-qt` |

The installers come with a maintenance tool, `vscp-works-qt-maintenance`, in the install folder (on Windows also in the Start menu as *Uninstall or update VSCP Works*). Use it to remove VSCP Works. Your settings and data in the share folder are kept.

The Linux installer and the AppImage bundle Qt and run on distributions with glibc 2.35 or newer (Ubuntu 22.04, Debian 12 and later). The installers are made with the [Qt Installer Framework](https://doc.qt.io/qtinstallerframework/); see `installer/` and `cmake/package_ifw.cmake` in the source to build one yourself.
