# MDF validation test tool

The MDF validation test tool checks a module description file (MDF) step by step. Use it when you write an MDF, before you publish it, or when VSCP Works can't use the MDF of a node.

Open the tool from the main window menu `Tests/MDF validation test tool...`.

## The MDF

Give a file (or press `Browse...`) or a URL. A URL may leave out `http://`, as nodes store their MDF location; it is downloaded as VSCP Works downloads a node's MDF.

`Check that the file links answer` adds a step that asks every file link in the MDF (manuals, firmware, pictures, videos, drivers, setup) if it is there.

## Test steps

Each step ends with `PASS`, `WARN` (works, but something should be fixed), `FAIL` or `SKIP`. The log shows what each step found.

| Step | What is checked |
| ---- | --------------- |
| Load the MDF | The file is there, or the URL can be downloaded. |
| Syntax (JSON or XML) | The file is valid JSON with a `module` object, or well-formed XML. Errors give line and column. Content that is neither (for example a web server's error page) fails. |
| Parse | VSCP's MDF parser reads the file. |
| Parser warnings and errors | The warnings and errors the parser logged while it read the file, for example a section it could not read. Warnings give `WARN`, errors `FAIL`. |
| Module information | Name (needed), model, version, changed date, manufacturer and description. |
| Registers | No two registers use the same register; Level I registers are within 0x00-0x7F of their page, Level II registers below the standard registers and on page 0; default values within min/max; every register can be read or written. |
| Remote variables | Every byte of a remote variable is a register the MDF describes; names are there and unique. |
| Decision matrix | Rows have a size, the matrix fits in the Level I user registers, and actions are defined. An MDF without a decision matrix passes. |
| Events | Events have names and known VSCP classes. |
| File entries | Every file entry has a full URL; firmware entries have md5sum and size. |
| File links answer | Only with the link check: every file URL answers. |

`Run all steps` runs them in order; it stops only when the MDF can't be loaded or parsed. `Run selected steps` runs the steps selected in the table.
