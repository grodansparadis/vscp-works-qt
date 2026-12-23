// Qt Installer Framework install script for VSCP Works.
//
// The installed tree differs per system:
//   Windows: bin\vscp-works-qt.exe (the windeployqt install tree)
//   macOS:   vscp-works-qt.app
//   Linux:   AppRun, usr/bin/vscp-works-qt (the AppImage's AppDir, Qt bundled)
// The installer adds the Start menu and desktop shortcuts on Windows and
// the menu entry on Linux. The maintenance tool removes them again.

function Component()
{
}

Component.prototype.createOperations = function()
{
    // Install the files first
    component.createOperations();

    var os = systemInfo.kernelType;

    if (os === "winnt") {
        var exe = "@TargetDir@/bin/vscp-works-qt.exe";
        component.addOperation("CreateShortcut", exe,
                               "@StartMenuDir@/VSCP Works.lnk",
                               "workingDirectory=@TargetDir@/bin",
                               "iconPath=" + exe, "iconId=0",
                               "description=VSCP Works, the VSCP toolbox");
        component.addOperation("CreateShortcut", "@TargetDir@/vscp-works-qt-maintenance.exe",
                               "@StartMenuDir@/Uninstall or update VSCP Works.lnk",
                               "workingDirectory=@TargetDir@",
                               "description=Update or remove VSCP Works");
        component.addOperation("CreateShortcut", exe,
                               "@DesktopDir@/VSCP Works.lnk",
                               "workingDirectory=@TargetDir@/bin",
                               "iconPath=" + exe, "iconId=0",
                               "description=VSCP Works, the VSCP toolbox");
    }
    else if (os === "linux") {
        // A relative file name goes to the user's (or, as root, the
        // system's) applications folder
        component.addOperation("CreateDesktopEntry", "vscp-works-qt.desktop",
                               "Type=Application\n" +
                               "Name=VSCP Works\n" +
                               "GenericName=VSCP framework multi protocol tool\n" +
                               "Comment=A tool for VSCP (the Very Simple Control Protocol)\n" +
                               "Exec=\"@TargetDir@/AppRun\" %F\n" +
                               "Icon=@TargetDir@/vscpworks.png\n" +
                               "Terminal=false\n" +
                               "StartupNotify=true\n" +
                               "StartupWMClass=vscp-works-qt\n" +
                               "Categories=Development;Electronics;\n" +
                               "Keywords=vscp;mqtt;iot;socketcan;canbus;electronics;\n");
    }
}
