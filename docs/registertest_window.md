# Register read test tool

The register read test tool reads the registers of a node step by step: first the standard registers, then the MDF the node points at, then the device registers the MDF describes. Use it when a node can't be configured in the [configuration window](config_window.md), to see which step fails and why, or when you develop the firmware of a node.

Open the tool from the main window menu `Tests/Register read test tool...`. The connection selected in the main window is selected in the tool.

## Connection and node

The `Connection` combo lists all connections defined in the main window.

The node is addressed as the configuration window does:

| Addressing | Node |
| ---------- | ---- |
| Full Level II | The node's own GUID. A node lists its GUID first when its interfaces are listed (`Get interfaces` in the [tcp/ip connection settings](connection_tcpip.md)); the field starts with the GUID of the connection's selected interface. `Set GUID...` picks a [known GUID](settings.md?id=guid). |
| Level I | The nickname of the node on an interface (the GUID of the interface, for example a CAN4VSCP gateway). |

`Timeout per request` is how long each register request waits for the answer. It starts at the configuration timeout from the [settings](settings.md).

`Write test` adds a step that writes user id byte 0 (standard register 0x84), reads it back and writes the old value back. It is off by default: the other steps only read.

## Test steps

| Step | What is tested |
| ---- | -------------- |
| Initialize client | A client can be created from the connection settings. A receive callback is set, as the configuration window does. |
| Connect | The client can connect. A node may allow few connections at a time: close other windows that use it. |
| Read the GUID standard register | The node answers a read of its GUID (registers 0xD0-0xDF, 0xFFFFFFD0-0xFFFFFFDF for Level II). For Full Level II the answer must be the GUID the node is addressed with. |
| Read all standard registers | All 128 standard registers are read. The log shows them, 16 a line. |
| Check standard register content | GUID, VSCP version, firmware version and code, bootloader, nickname, pages, family code and MDF location are shown; the GUID must not be zero (and for Full Level II must be the node's GUID), the MDF location must be there and printable. |
| Write and read back a register | Only with `Write test`: see above. |
| Download the MDF the node points at | The MDF is fetched from the location in the standard registers (`http://` is added when the node leaves it out, as nodes do). It must be JSON or XML, not for example an error page. |
| Parse the MDF | The MDF parses. Module name, model, version, level and the number of registers, remote variables and events are shown. The MDF level must match the addressing. The [MDF validation test tool](mdftest_window.md) tells more when this fails. |
| Read the device registers the MDF describes | The registers are read: for Level II the ones the MDF uses, for Level I all pages the MDF uses. |
| Check the device registers | Every register the MDF describes has been read. The log lists them with their values, and marks values outside min/max. |
| Read remote variables | Every remote variable can be decoded from the registers. The log lists them with their values. |
| Disconnect | The client disconnects. |

`Run all steps` runs them in order and stops at the first failure (then disconnects). `Run selected steps` runs the steps selected in the table; a step that needs an earlier one says so.
