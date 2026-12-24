# UI designer

With the UI designer you build web user interfaces for VSCP: dashboards, control panels and status pages that show live measurements and send VSCP events. You drag widgets from a sidebar onto pages, set their properties and connect them to VSCP events. You can add small scripts, VB style, behind widget events.

Sample projects to start from, and recipes for data sources, events, scripts and custom widgets, are in [UI designer samples](uidesigner_samples.md).

The result is a plain web site: an `index.html`, the runtime files and an `app.js` that holds the design. Any web server can serve it, also a small one on a node, a Raspberry Pi or a NAS. The pages fit phones, tablets and full screens. In the browser they connect directly to VSCP over **ws1**, **ws2** or **MQTT** (over websockets), so no extra server is needed.

## Opening the designer

Select `File/UI designer...` in the main window. VSCP Works starts its built-in web server on `127.0.0.1` (port 8095, or the next free one) and opens the designer in your web browser. If no browser opens, the address is shown in a message box and in the status bar.

The designer runs as long as VSCP Works runs. It works in any recent version of Chrome, Edge, Firefox or Safari.

> The designer needs the Qt **HttpServer** module. A VSCP Works built without it shows a message instead of the designer.

## The designer window

![](./images/uidesigner.png)

* **Toolbar.** `Projects` opens, makes and imports projects. Next to it are the project name and its save state, the page list (`+` adds a page), the device buttons (phone, tablet, desktop, and rotate), zoom, and undo/redo. On the right are `Code`, `Settings`, `Run`, `Preview` and `Export`.
* **Sidebar.** All widgets, as icons, in groups: Layout, Display, Controls and Logic. Drag one onto the page, or click it to add it at the first free place.
* **Design area.** The page as it looks on the chosen device, on a grid of 4 (phone), 8 (tablet) or 12 (desktop) columns. Drag a widget to move it; drag its bottom-right corner to resize it. Double-click a widget to open its code.
* **Logic tray.** Logic widgets (statistics, alarm, calculation, timer, variable) are not shown on the page. They are listed under the design area.
* **Properties, Pages, Connections.** The tabs on the right. They show the properties of the selected widget (or of the page when none is selected), the list of pages, and the VSCP connections.
* **Console.** Messages from the runtime, scripts and connections when you run the design.

Projects are saved automatically, about a second after each change. `Ctrl+Z`/`Ctrl+Y` undo and redo, `Ctrl+S` saves, `Ctrl+O` opens a project, `Delete` deletes the selected widget, `Ctrl+C`/`Ctrl+V`/`Ctrl+D` copy, paste and duplicate it, and the arrow keys move it. `F5` runs the design and `F7` opens the code window.

### Phones, tablets and screens

Each widget has a place on the desktop grid. On a tablet or phone it is placed automatically from that layout: in the same order, scaled to the narrower grid, and wide widgets take the full width on a phone. Move or resize a widget while the phone or tablet is chosen to give it a place of its own on that device. The property panel shows `Placed automatically` until you do.

Which layout is used is decided by the width of the browser window: up to 599 pixels it is the phone layout, up to 1023 pixels the tablet layout. You can change these limits, the column counts and the row height in `Settings/Layout`.

## Widgets

| Group | Widget | What it does |
| ----- | ------ | ------------ |
| Layout | Top bar | Title, menu button, back/forward buttons and a connection status dot, at the top of the page |
| Layout | Bottom bar | Info text, clock or date and connection status, at the bottom of the page |
| Layout | Group | A titled frame |
| Layout | Divider | A line, with an optional heading, between parts of a page |
| Layout | Page link | A button that goes to a page, back, forward, or opens the menu |
| Display | Text | Text with values (`Temperature ${value} °C`, with the decimals set in `Decimals`) |
| Display | Label and value | A label with a value at the right, with unit and decimals |
| Display | HTML | Your own HTML, with values |
| Display | Image | A picture, or a picture for each value (on/off) |
| Display | Indicator | A LED with colours for on and off or for value levels |
| Display | Clock | Digital or analog clock |
| Display | Gauge | Arc, half circle, donut, linear bar or tank, with colours by value |
| Display | Chart | A time chart with one or more series (line, area, step, bars, points), each with its own data source |
| Display | Map | Markers placed from positions in events, with a trail and follow mode |
| Display | Event log | A list of the latest events that match a filter |
| Display | Value tile | A big value with unit and trend arrow, a sparkline of the latest values, and colours by value |
| Display | Bar gauge | Several values as bars, each with its own source and colour, or coloured by value |
| Display | Value table | Several values as rows: label, value, unit and the time of the last update |
| Display | State text | A text and colour for each value, such as Closed/Open/Moving |
| Display | Compass | A direction (wind, heading) with N, NE, E ..., and a second value such as speed |
| Display | Battery | A battery level from a value range, red when low |
| Display | Bar chart | Several values side by side, as vertical or horizontal bars |
| Display | Web view / camera | A camera image reloaded at an interval, or a web page |
| Controls | Button | Sends an event on click, or on press and release |
| Controls | Button group | A row of buttons for choosing one value (off/low/high) |
| Controls | Switch | On/off switch that sends an event for on and one for off, and shows the state from incoming events |
| Controls | Slider | Sends a level while dragged or when released |
| Controls | Input field | Text or number entry |
| Controls | Drop-down | A list of choices; sends the value of the choice (CLASS1.CONTROL SET_PRESET by default) |
| Controls | Stepper | − and + buttons that step a value between limits and send it after the last press |
| Controls | Knob | A rotary knob that sends a level when released |
| Controls | Colour picker | Quick colours and a colour picker; sends `r`, `g` and `b` |
| Controls | Keypad | A PIN pad that sends the code when it is complete or OK is pressed |
| Controls | Thermostat | The current temperature and a set point with − and +; sends CLASS1.SETVALUEZONE temperature |
| Logic | Statistics | Minimum, maximum, average, sum, count and last value of its input |
| Logic | Alarm | Goes active above a high level or below a low level, with hysteresis, and can send events for alarm and clear |
| Logic | Calculation | A JavaScript expression of its inputs |
| Logic | Timer | Ticks at an interval; start, stop, reset |
| Logic | Variable | Holds a value, and can keep it between visits |
| Logic | Compare | 1 when the value is above, below, equal to, between or outside limits, else 0; can send events when it changes |
| Logic | Filter | Moving average, median, exponential smoothing or deadband |
| Logic | Rate of change | The change of the value per second, minute or hour |
| Logic | Integrator | Adds up the value over time, for example power (W) to energy (kWh) |
| Logic | Watchdog | Goes to 0 when no data has come for a time, and back to 1 when it comes; can send events |
| Logic | Counter | Counts events, rising edges, or adds up values |
| Logic | Logic gate | AND, OR, XOR, NAND, NOR of up to four inputs, or NOT |
| Logic | Schedule | Sends an event at times of day, on chosen weekdays |

The Bar gauge, Value table and Bar chart take a list of values, each with a label, a colour and its own data source, like the series of a chart. The Compass, Thermostat and Logic gate have more than one data source.

Every visual widget also has the common properties: frame, title, colours, font size, tooltip, CSS class, layer, visible and enabled.

The chart uses [uPlot](https://github.com/leeoniya/uPlot) (MIT) and the map uses [Leaflet](https://leafletjs.com) (BSD 2-clause) with OpenStreetMap tiles. Both come with the exported site and are loaded only by pages that use them.

## Data sources

Widgets that show values have a **Data source**. Click it to choose where the value comes from:

* **VSCP event.** Choose the class and type from lists taken from the VSCP event database. Optionally choose a connection, a GUID, a sensor index, zone, subzone and unit, to take the value only from the right sensor. The value can be:
  * `measurement`: the decoded measurement. All codings of CLASS1.MEASUREMENT and the related classes are understood (bits, byte, string, integer, normalized integer, float and double, and Level II measurements 1040 and 1060).
  * `on/off`: on for CLASS1.INFORMATION ON and CLASS1.CONTROL TURNON and their likes, off for OFF and TURNOFF.
  * `data byte`: one byte of the data.
  * `data`: all data bytes, as an array.
  * `type`: the event type.
  * `whole event`: the event object.
  * `expression`: a JavaScript expression of `event`, `data` (the data bytes) and `m` (the decoded measurement), for example `m.value * 1.8 + 32` or `(data[1] << 8) | data[2]`.
* **Widget output.** The output of another widget, for example the `max` of a Statistics widget, or the `active` state of an Alarm.

Several widgets can listen to the same event. Incoming values are drawn at most once per screen frame, so pages stay fast also with many events a second.

## Sending events

Controls have one or more **events to send**, for example `Send on click`, or `Send when on` and `Send when off` for a switch. Click the field to choose the class and type and to fill in the data. The presets give common events directly: CLASS1.CONTROL TURNON, TURNOFF, TOGGLE, CHANGE_LEVEL and ALL_LAMPS_ON/OFF, and CLASS1.INFORMATION BUTTON.

The data is a comma-separated list of values. Each value can be an expression with `value` (the widget's value, for example the slider level) and helpers that encode multi-byte values, such as `u16(value)`, `f32(value)` and `meas(value, unit, index)`. The dialog shows the bytes as you type them. The presets use `zone`, `subzone` and `index`, which are 0: replace them with the numbers of your node, for example `0, 1, 2` for zone 1, subzone 2.

## Scripts

Click `Code` (or double-click a widget) to open the code window. As in Visual Basic, pick the object at the top left, the widget, a page or `(App)`, and the event at the top right. Then write the code that runs when that event happens. Events that have code are marked with ●. `Insert` adds the names of widgets, their properties and actions, and the `ui` functions. `Check` checks the syntax.

```js
// Switch "livingRoom", event "on"
w.dimmer.enable();
ui.toast('Light on');

// Statistics "tempStats", event "change"
if (value.max > 28) w.warning.show();

// (App), event "event": runs for every incoming event
if (event.vscpClass === 20 && event.vscpType === 1) ui.log('button', event.data);
```

The names you can use in a script:

| Name | What it is |
| ---- | ---------- |
| `w` | All widgets by name: `w.gauge1.value`, `w.label1.label = 'Hall'`, `w.chart1.clear()`, `w.alarm1.active` |
| `self` | The widget the code belongs to |
| `value` | The value of the event (the new value, or the data of a data event) |
| `event` | The VSCP event, when there is one (`vscpClass`, `vscpType`, `guid`, `data`, `conn`) |
| `page` | The current page |
| `args` | All arguments of the event |
| `ui` | The application, see below |

Every widget has `show()`, `hide()`, `enable()`, `disable()`, `send(property)` (sends the event of that property) and `element()` (its HTML element). Its properties can be read and set by name. Its own actions are listed below.

| Widget | Events | Actions | Outputs |
| ------ | ------ | ------- | ------- |
| Top bar | menu, data | | |
| Bottom bar, Text, Label and value, HTML, Image, Indicator, Gauge, Map, Event log | data | Map: setMarker, removeMarker, clear, center. Event log: clear | |
| Chart | | add, clear | |
| Button | click, press, release | click | |
| Button group | change, data | | value |
| Switch | change, on, off, data | | value |
| Slider | change (released), input (while dragged), data | | value |
| Input field | change, submit, data | | value |
| Statistics | change, data | reset | min, max, avg, sum, count, last |
| Alarm | alarm, clear, data | | active, state, value |
| Calculation | change, data | | result |
| Timer | tick | start, stop, reset | tick |
| Variable | change, data | | value |
| Page link | click | | |
| Value tile, State text, Compass, Battery, Web view | data | | |
| Drop-down | change, data | | value |
| Stepper | change, data | | value |
| Knob | change (released), input (while turned), data | | value |
| Colour picker | change, data | | value, r, g, b |
| Keypad | submit, key | | value |
| Thermostat | change (new set point), data | | value, setpoint |
| Compare | true, false, change, data | | result, value |
| Filter | change, data | reset | value |
| Rate of change | change, data | | rate |
| Integrator | change, data | reset | total |
| Watchdog | timeout, back, data | | alive, age |
| Counter | change, data | reset, increment(n) | count |
| Logic gate | true, false, change, data | | result |
| Schedule | time | | value |

Pages have the events `load` (the first time it is shown), `show` and `hide`. `(App)` has `start`, `timer` (at the interval set in `Settings/General`), `event` (every incoming event), `connect`, `disconnect`, `pageChange` and `mqtt` (every MQTT message, with `args.topic` and the text in `value`).

The `ui` object:

| Function | What it does |
| -------- | ------------ |
| `ui.show('page')`, `ui.back()`, `ui.forward()` | Go to a page by name, or back and forward |
| `ui.menu(open)` | Open or close the page menu |
| `ui.send({class, type, guid, data, conn})` | Send an event. `data` is an array or a list such as `'0,1,value'` |
| `ui.connection('name')` | A connection: `state`, `connect()`, `disconnect()`, `send(event)`, and `publish(topic, text, qos, retain)` for MQTT |
| `ui.state` | The state of all connections: `connected`, `partial`, `connecting`, `disconnected` |
| `ui.measurement(event)` | Decode a measurement event: `{value, unit, index, zone, subzone}` |
| `ui.toast(text, kind)` | A short message at the bottom of the screen (`info`, `warn` or `error`) |
| `ui.log(...)` | A message in the browser console (and in the designer's console) |
| `ui.store.get(key, default)`, `ui.store.set(key, value)` | Values kept in the browser between visits |
| `ui.vars` | An object for your own values, shared by all scripts |
| `ui.page`, `ui.device`, `ui.project` | The current page, `phone`/`tablet`/`desktop`, and the project |
| `ui.vscp`, `ui.util` | Helpers: GUID and data encoding, number formatting |

## Pages

A project can have any number of pages. Add them with `+` in the toolbar or in the `Pages` tab, where you also set each page's name, title, icon and background, choose whether it is in the menu, and pick the start page. A page's address is `#/name`, so a page can be bookmarked or linked to. A Top bar gives the menu of all pages and back and forward buttons. Buttons can go to a page with `ui.show('name')`.

## Connections

In the `Connections` tab, add the VSCP servers the interface talks to:

* **ws1** and **ws2**: the VSCP websocket interfaces, for example `ws://host:8884/ws1`. Give the user and password, and the encryption key when the server does not use the default key.
* **MQTT**: an MQTT broker with a websocket listener, for example `ws://host:9001`. Set the topics to subscribe to (`vscp/#`) and the topic to publish on, for example `vscp/{{guid}}/{{class}}/{{type}}/{{nickname}}`. Events are sent and received as VSCP JSON.

A design can use several connections. Events go out on the default connection unless another one is named. Lost connections are opened again automatically.

Leave the password empty, or tick `Ask for the login`, to have the page ask for the user name and password when it opens. The answer is kept only while the browser tab is open.

> **Note.** A password entered in a connection is written into the exported `app.js`, where anyone who can open the page can read it. For pages that others can reach, ask for the login, use a user with only the rights the page needs, or protect the site with the web server's own login.

## Run and preview

* `Run` (`F5`) runs the design in the design area, with live connections, so you can try it while you work. Click it again to go back to design mode.
* `Preview` opens the saved project in a new browser tab, as the exported site will look.

To try the design on a phone or tablet, open `Export` and click **Open the preview to the network** (under *Try it on a phone or tablet*). VSCP Works then also listens on all network interfaces, on port 8195 or the next free one, and shows the addresses to open, such as `http://192.168.1.20:8195/preview/my-house/`. That listener serves the preview pages and nothing else. Turn it off when you are done; it is always off when VSCP Works starts.

## Export

`Export` makes the web site:

* **To a folder on this computer** writes `index.html`, `app.js`, the runtime (`vscpui/`) and the libraries (`lib/`) to a folder. By default this is a folder for the project under the share folder (`uidesigner/sites/`). Copy the folder to any web server, or point the server at it.
* **Download** gives the same files in one ZIP file.
* **The project file** saves the project (`.json`), for backup or for opening on another computer with `Projects`, `Import a project file…`.

The site needs no server-side code. The web server can be anything that serves files: nginx, Apache, lighttpd, `python3 -m http.server`, or the web server of a VSCP node. When the page is served over `https`, the connections must use `wss://`.

## Custom widgets

In `Settings/Custom widgets` you can add your own widget types, written in JavaScript. They are saved in the project and go with the exported site. `New` starts from an example:

```js
VscpUI.widget('bigvalue', {
  title: 'Big value',
  category: 'Custom',
  size: { w: 3, h: 2 },
  props: [
    { name: 'label', label: 'Label', type: 'text', default: 'Value' },
    { name: 'unit', label: 'Unit', type: 'text', default: '' },
    { name: 'source', label: 'Data source', type: 'source', default: null, group: 'Data' },
  ],
  events: ['click'],
  // Draw the widget in el; this.props has the properties
  create(el) {
    el.innerHTML = '<div class="lbl"></div><div class="val">–</div>';
    el.querySelector('.lbl').textContent = this.props.label;
    el.onclick = () => this.fire('click');
  },
  // New data from the source (at most once per frame)
  value(v) {
    this.content.querySelector('.val').textContent = VscpUI.util.fmt(v, 1) + ' ' + this.props.unit;
  },
});
```

Property types are `text`, `textarea`, `number`, `bool`, `color`, `select` (with `options`), `source` and `event`. A widget with a `source` property gets its values in `value(v)` and fires the `data` event. Use `this.fire(name, value)` for your own events and `this.output(name, value)` for outputs that other widgets can use.

Widget files (`.js`) placed in the `uidesigner/widgets` folder of the share folder are offered in `Settings/Custom widgets` for every project.

## Files

Everything the designer saves is in the VSCP Works share folder (on Linux `~/.local/share/VSCP/vscp-works-qt/`):

| Folder | What it holds |
| ------ | ------------- |
| `uidesigner/projects/` | The projects, one `.json` file each. Deleted projects are moved to `deleted/` |
| `uidesigner/sites/` | Exported web sites, one folder each |
| `uidesigner/widgets/` | Custom widget files offered to all projects |

## Security

The designer and its API answer only requests from this computer, made to `127.0.0.1` with the designer's own address. Web pages of other sites cannot use them. The network preview serves the preview pages only, never the designer or the project files. The export can write only to a folder you give as a full path, not to the home or root folder itself.

