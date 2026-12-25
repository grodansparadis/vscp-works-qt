# UI designer samples

This page has ready-made projects to start from, and short recipes for data sources, events to send, scripts and custom widgets. Everything here works with the [UI designer](uidesigner.md) as it is: the sample projects were run with the events they expect, and the values, the events they send and their scripts were checked.

## Opening a sample project

1. Download the project file (`.json`) from the list below.
2. In the designer, click `Projects` and then `Import a project file…`, and choose the file.
3. Open the `Connections` tab and set the address of your VSCP server. The samples use `ws://localhost:8884/ws2` and ask for the login when the page opens.
4. Change the zones, sensor indexes and GUIDs to those of your nodes. They are in the data source and event fields of each widget, and are listed for each sample below.

| Sample | File | What it shows |
| ------ | ---- | ------------- |
| [Weather station](#weather-station) | [weather-station.json](https://raw.githubusercontent.com/grodansparadis/vscp-works-qt/master/docs/uidesigner/samples/weather-station.json ':ignore') | Gauges, a compass, a dew point calculation, pressure trend, rain counter, 24 hour minimum and maximum, charts on a second page |
| [Lighting](#lighting) | [lighting.json](https://raw.githubusercontent.com/grodansparadis/vscp-works-qt/master/docs/uidesigner/samples/lighting.json ':ignore') | Switches and dimmers that follow the lamps, scenes, LED colour, all off, a garden light timer, blinds |
| [Heating](#heating) | [heating.json](https://raw.githubusercontent.com/grodansparadis/vscp-works-qt/master/docs/uidesigner/samples/heating.json ':ignore') | Thermostats per room, house mode, radiator valves, frost alarm, sensor watchdogs |
| [Energy](#energy) | [energy.json](https://raw.githubusercontent.com/grodansparadis/vscp-works-qt/master/docs/uidesigner/samples/energy.json ':ignore') | Power, energy today (W to kWh), cost, circuits, load shedding of a car charger |
| [Security](#security) | [security.json](https://raw.githubusercontent.com/grodansparadis/vscp-works-qt/master/docs/uidesigner/samples/security.json ':ignore') | A code keypad, arm and disarm, doors, motion, smoke and water, a camera image, an event log |
| [System monitor](#system-monitor) | [system-monitor.json](https://raw.githubusercontent.com/grodansparadis/vscp-works-qt/master/docs/uidesigner/samples/system-monitor.json ':ignore') | Connection state, heartbeats of nodes, events a minute, all events, and a custom widget |
| [Laboratory](#laboratory) | [science.json](https://raw.githubusercontent.com/grodansparadis/vscp-works-qt/master/docs/uidesigner/samples/science.json ':ignore') | The Science widgets: a curve fit of an NTC sensor, a histogram of noise, an oscilloscope and a spectrum of a vibration, a wind rose, a heat map, and an oven sweep run by a background task |

The sample files are also in the source tree, in `docs/uidesigner/samples/`.

## Weather station

![](./images/uidesigner-samples/weather-station.png)

The outdoor sensors are sensor index 0, the indoor sensors index 1 and the rain gauge index 2. All are CLASS1.MEASUREMENT events.

| Widget | Data |
| ------ | ---- |
| `outTemp` (Gauge) | CLASS1.MEASUREMENT TEMPERATURE (10, 6), index 0, unit 1 (°C) |
| `humidity` (Gauge, half) | HUMIDITY (10, 35), index 0 |
| `pressure` (Value tile) | PRESSURE (10, 12), index 0, with the expression `m.value / 100` to show hPa instead of Pa |
| `wind` (Compass) | ANGLE (10, 30) for the direction, SPEED (10, 32) for the speed |
| `indoor` (Value table) | TEMPERATURE, HUMIDITY and CHEMICAL_CONCENTRATION_MOLAR (10, 45, as CO₂), index 1 |
| `rainTips` (Counter) | COUNT (10, 1), index 2: one event for each tip of the rain gauge bucket |

The logic widgets do the work behind the page:

* `dewPoint` (Calculation) works out the dew point from the temperature (its input) and the humidity widget, with the Magnus formula:

  ```js
  (() => { const h = Math.max(1, w.humidity.value || 50); const g = Math.log(h / 100) + 17.62 * value / (243.12 + value); return 243.12 * g / (17.62 - g); })()
  ```

  The `Dew point` label and the dew point series of the chart use the output `result` of `dewPoint`.
* `tempStats` (Statistics) keeps the values of the last 24 hours (`seconds` 86400). Two labels show its outputs `max` and `min`.
* `windAvg` (Filter) is a moving average of the last 10 wind speeds.
* `pressureRate` (Rate of change) gives the change of the pressure per hour, and `trendText` (Calculation) turns it into a word with `value > 0.5 ? 'rising' : value < -0.5 ? 'falling' : 'steady'`. The State text `pressureTrend` has a text and colour for each word:

  ```
  rising:Rising, better weather:#73bf69
  steady:Steady:#8e8e8e
  falling:Falling, worse weather:#ff9830
  ```

* `rainMm` (Calculation) is `value * 0.2`, the millimetres of rain for the counted tips. The counter is kept between visits (`persist`), and the Schedule `midnight` starts it from 0 every night with the script `w.rainTips.reset();` behind its `time` event.

The second page, *History*, has charts of the last 24 hours (`window` 1440 minutes) and of the last hour, and a button that starts the minimum and maximum again (`w.tempStats.reset();`).

![](./images/uidesigner-samples/weather-history.png)

## Lighting

![](./images/uidesigner-samples/lighting.png)

Each lamp is a zone and subzone: the living room is zone 1, the kitchen zone 2, the garden zone 3 and the blinds zone 4.

* **Switches** send CLASS1.CONTROL TURNON (30, 5) and TURNOFF (30, 6) with the data `0, zone, subzone`. They show the state the lamp reports with CLASS1.INFORMATION ON (20, 3) and OFF (20, 4). Their data source is CLASS1.INFORMATION, any type, with the zone and subzone of the lamp and the expression:

  ```js
  event.vscpType === 3 ? 1 : event.vscpType === 4 ? 0 : undefined
  ```

  `undefined` means "no new value", so other CLASS1.INFORMATION events of the same zone are skipped.
* **Dimmers** (Slider, Stepper, Knob) send CLASS1.CONTROL CHANGE_LEVEL (30, 22) with the data `value, zone, subzone`. The slider follows the level the dimmer reports with CLASS1.INFORMATION LEVEL_CHANGED (20, 40), data byte 0.
* **Scene** (Drop-down) sends CLASS1.CONTROL SET_PRESET (30, 28) with `value, 1, 255`, and shows the scene the node reports with CLASS1.INFORMATION PRESET_ACTIVE (20, 48), data byte 3.
* **Shelf LED colour** (Colour picker) sends CLASS1.DISPLAY SHOW_LED_COLOR (102, 49) with `0, 1, 3, r, g, b`.
* **All lights off** sends CLASS1.CONTROL ALL_LAMPS_OFF (30, 41) to all zones (`0, 255, 255`) after asking. Its `click` script shows the switches as off at once:

  ```js
  for (const name of ['livingCeiling', 'livingFloor', 'kitchenCeiling', 'kitchenBench']) w[name].value = 0;
  ui.toast('All lights off');
  ```

* **Lights on** (Indicator) shows the output of the Logic gate `anyLightOn`, an OR of the four switches.

On a phone the same page is placed automatically, in the same order:

![](./images/uidesigner-samples/lighting-phone.png)

The *Garden* page has a garden light with three modes, Off, Timer and On, and the blinds:

![](./images/uidesigner-samples/lighting-garden.png)

* The Button group `gardenMode` has no event of its own. Its `change` script keeps the choice and sends what the mode needs:

  ```js
  ui.store.set('gardenMode', value);
  if (value === 0) w.gardenLights.value = 0;
  if (value === 2) ui.send({ class: 30, type: 5, data: '0, 3, 0' });
  ```

  The page's `load` script sets the mode chosen the last time: `w.gardenMode.value = ui.store.get('gardenMode', 1);`
* The Schedule `gardenTimer` has the times `18:00 1` and `23:30 0` and no event. Its `time` script sends on or off, but only in the Timer mode:

  ```js
  if (w.gardenMode.value !== 1) return;
  ui.send({ class: 30, type: value ? 5 : 6, data: '0, 3, 0' });
  ```

* The blinds have Up (CLASS1.CONTROL OPEN, 30, 3), Down (CLOSE, 30, 4) and Stop (STOP, 30, 8). **Hold to raise** sends the event when pressed (`Send the event` set to `press`): OPEN on press and STOP on release, so the blind moves while the button is held. The State text shows CLASS1.INFORMATION OPENED (20, 7) and CLOSED (20, 8) for zone 4, with the expression `event.vscpType === 7 ? 'open' : event.vscpType === 8 ? 'closed' : undefined`.

## Heating

![](./images/uidesigner-samples/heating.png)

The room sensors are CLASS1.MEASUREMENT TEMPERATURE with sensor index 1 (living room), 2 (kitchen) and 3 (bedroom); index 0 is outdoors. The rooms are zones 1, 2 and 3.

* **Thermostats** show the room temperature and send a new set point with CLASS1.SETVALUEZONE TEMPERATURE (85, 6). The data for the living room is:

  ```
  [1, 1, 0, ...meas(value, 1, 0, 1)]
  ```

  That is sensor index 1, zone 1, subzone 0, and then the set point coded as a measurement in °C (unit 1) with one decimal. The thermostat sends after the last press, so a few presses send only one event. The set point the controller reports, CLASS1.MEASUREZONE TEMPERATURE (65, 6) for the zone, is shown under *Set point from the device*.
* Each thermostat's `change` script keeps the set point in the browser, `ui.store.set('sp:living', value);`, and the app's `start` script puts the kept set points back:

  ```js
  for (const r of ['living', 'kitchen', 'bedroom']) {
    const sp = ui.store.get('sp:' + r);
    if (sp != null) w[r].setpoint = sp;
  }
  ```

* **House mode** (Button group) sends CLASS1.CONTROL SET_PRESET (30, 28) to all zones: `value, 255, 255`, with Home 1, Night 2, Away 3 and Holiday 4.
* **Radiator valves** (Bar gauge) shows CLASS1.MEASUREMENT RELATIVE_LEVEL (10, 50) with index 1, 2 and 3, in segments.
* **A room is below 18 °C** is a Logic gate (OR) of three Compare widgets, one per room (`<` 18).
* **Frost alarm** is an Alarm on the outdoor temperature: active below 3 °C, cleared at 4 °C (hysteresis 1). It sends CLASS1.ALARM ALARM (1, 2) when active and ALARM RESET (1, 13) when cleared, and shows a message with its `alarm` script:

  ```js
  ui.toast('Frost outside: ' + ui.util.fmt(value, 1) + ' °C', 'warn');
  ```

* **All sensors report** is an AND of three Watchdogs. A watchdog goes to 0 when its sensor has sent nothing for 5 minutes (`timeout` 300).

## Energy

![](./images/uidesigner-samples/energy.png)

The meter sends CLASS1.MEASUREMENT POWER (10, 14) for the whole house with index 0, and for four circuits with index 1 to 4. Voltage (10, 16), current (10, 5) and the meter reading, ENERGY (10, 13) in kWh (unit 1), have index 0.

* `energyToday` (Integrator) adds up the power over time. The value is per hour and the scale is 0.001, so watts become kWh. It is kept between visits, and the Schedule `midnight` starts it from 0: `w.energyToday.reset();`
* `cost` (Calculation) is `value * (ui.vars.price || 0)` of the kWh. The price is entered in the Input field `price`, whose `change` script checks it and keeps it:

  ```js
  const p = Number(value);
  if (!(p >= 0)) { ui.toast('Give the price as a number', 'error'); return; }
  ui.vars.price = p;
  ui.store.set('price', p);
  ```

  The app's `start` script reads it again: `ui.vars.price = ui.store.get('price', 1.5); w.price.value = ui.vars.price;`
* **Power now** (Value tile) colours its background by the value: green up to 2000 W, yellow up to 3500 W and red above, with the colours `0:#73bf69`, `2000:#f2cc0c`, `3500:#f2495c`.
* **Load shedding.** The Alarm `highLoad` (high 3500, hysteresis 500) sends CLASS1.CONTROL TURNOFF to the car charger in zone 9 when the power goes above 3500 W, and TURNON when it is below 3000 W again. The hysteresis keeps the charger from going on and off around one value. An Indicator shows the alarm's `active` output.
* `smooth` (Filter, exponential, alpha 0.1) is the second line of the chart.

## Security

![](./images/uidesigner-samples/security.png)

* **Keypad.** When four digits are entered, the keypad sends them as CLASS1.SECURITY GENERAL (2, 0) with the data `digits` (the digits as bytes). The code is checked by the alarm panel, not by the page. Change the event to the one your panel takes. The panel's answers, CLASS1.SECURITY PIN_OK (2, 26) and PIN_FAIL (2, 27), are shown by the app's `event` script:

  ```js
  if (event.vscpClass === 2 && event.vscpType === 26) ui.toast('Code accepted');
  if (event.vscpClass === 2 && event.vscpType === 27) ui.toast('Wrong code', 'error');
  if (event.vscpClass === 1 && event.vscpType === 2) {
    ui.toast('ALARM in zone ' + event.data[1], 'error');
    ui.show('Security');
  }
  ```

* **Alarm system** (State text) shows CLASS1.ALARM ARM (1, 10) and DISARM (1, 11), with the expression `event.vscpType === 10 ? 1 : event.vscpType === 11 ? 0 : undefined`.
* **Doors** show CLASS1.INFORMATION OPENED and CLOSED for zones 1, 2 and 3.
* **Motion** indicators show CLASS1.SECURITY MOTION (2, 1) for a zone. Byte 3 of the event is the status, and 2 means inactivated, so the expression is `data[3] === 2 ? 0 : 1`. Each indicator's `data` script turns it off again after 30 seconds without new motion:

  ```js
  clearTimeout(ui.vars.t_hallMotion);
  if (value) ui.vars.t_hallMotion = setTimeout(() => (w.hallMotion.value = 0), 30000);
  ```

* **Smoke** and **Water leak** are CLASS1.SECURITY SMOKE_SENSOR (2, 6) and WATER_DETECTED (2, 16), the same way.
* **Motion today** is a Counter of the motion events, started from 0 at midnight.
* **Front door camera** (Web view) reloads `http://camera.local/snapshot.jpg` every 2 seconds. Give it the snapshot address of your camera.
* The Event log shows all CLASS1.SECURITY events (class 2, any type).

## System monitor

![](./images/uidesigner-samples/system-monitor.png)

* **Connection.** The app's `connect` and `disconnect` scripts write the state into an HTML widget:

  ```js
  // (App), event "connect"
  w.connInfo.html = '<span style="font-size:1.4em;color:#2e9e4f">● Connected</span><br>' + args.connection + ' since ' + new Date().toLocaleTimeString();
  ```

* **Running for** is a custom widget, `uptime`, made in `Settings/Custom widgets`. It shows the time since the page was opened and the time since the last event. Its source is below, under [Custom widgets](#custom-widgets).
* **Events a minute.** The Counter `events` counts all events (a data source with no class). The Timer `minute` ticks every 60 seconds and its `tick` script moves the count to the Variable `perMinute` and starts the counter again:

  ```js
  w.perMinute.value = w.events.count;
  w.events.reset();
  ```

  The Value tile shows the variable, with a sparkline of the last 30 minutes.
* **Nodes.** Each node has a Watchdog on its CLASS1.INFORMATION NODE_HEARTBEAT (20, 9), filtered by the node's GUID, and an Indicator of the watchdog's `alive` output. The watchdog's `timeout` and `back` scripts show a message. Put the GUIDs of your nodes in the watchdogs' data sources.
* **Reconnect** opens the connection again:

  ```js
  const c = ui.connection('vscp');
  c.disconnect();
  setTimeout(() => c.connect(), 500);
  ```

## Laboratory

![](./images/uidesigner-samples/science.png)

A laboratory bench with the [Science widgets](uidesigner_widgets.md). All values are CLASS1.MEASUREMENT events:

| Widget | Data |
| ------ | ---- |
| `benchTemp` (Scientific value) | TEMPERATURE (10, 6), index 0, unit 1 (°C). It shows the mean of the last 50 values ± one standard deviation, and the statistics under it |
| `resistance` (Scientific value) | ELECTRICAL_RESISTANCE (10, 18), index 0, in SI notation (`2.961 kΩ`) |
| `ntcCurve` (XY plot) | X: TEMPERATURE index 5, a reference thermometer. Y: the resistance of the NTC sensor, index 0. Each resistance becomes a point with the last temperature |
| `tempNoise` (Histogram) | The bench temperature, index 0, in 20 bins with a normal curve |
| `vibration` (Oscilloscope) and `vibSpectrum` (Spectrum) | ACCELERATION (10, 33), index 1 |
| `windRose` (Polar plot) | ANGLE (10, 30) and SPEED (10, 32), index 2 |
| `zones` (Heat map) | TEMPERATURE indexes 0 (bench), 3 (oven) and 4 (room) |
| `ovenTemp` (Label) and the chart `ovenChart` | The oven temperature, index 3 |

* **Curve fit.** An NTC resistor falls exponentially with the temperature, so `ntcCurve` has the fit `exponential`. It shows the equation and R² under the plot, and has the outputs `slope`, `intercept`, `r2` and `count`. The label `Fit R²` shows the output `r2`. When the fit gets worse, the sensor or its wiring has a problem.
* **Noise.** The histogram of a steady temperature shows the noise of the sensor. Its σ is the noise, and the normal curve shows whether the noise is random. The Scientific value `benchTemp` shows the same σ as `± 0.1 °C`.
* **Vibration.** The oscilloscope triggers on the rising edge and measures the frequency, peak to peak, mean and RMS. The spectrum takes the sample rate from the times of the events. With events 20 times a second, frequencies up to 10 Hz can be seen. The labels `Vibration peak` and `Vibration RMS` show the outputs `peak` of the spectrum and `rms` of the oscilloscope, the RMS in engineering notation.
* **Clear measurements** starts all the plots again, without code in the button. Its **On click** is *call a function*, `resetAll`, a function in `(General)`:

  ```js
  // (General), declarations
  function resetAll() {
    for (const name of ['ntcCurve', 'tempNoise', 'vibration', 'vibSpectrum']) w[name].clear();
    w.benchTemp.reset();
    w.resistance.reset();
    ui.toast('Measurements cleared');
  }

  function toggleSweep() {
    if (w.sweep.running) w.sweep.stop();
    else w.sweep.start();
  }
  ```

The second page, *Environment*, has the wind rose, the heat map of the three temperatures (a column for each 10 seconds, the last 10 minutes), and an **oven sweep**:

![](./images/uidesigner-samples/science-env.png)

* The button **Start sweep** calls `toggleSweep` with its On click. That starts or stops the Background task `sweep` (repeat `once`).
* The task's `run` script raises the oven in steps of 10 %. It sends CLASS1.CONTROL CHANGE_LEVEL (30, 22) to zone 1, subzone 3, and waits at each step. `await self.sleep()` ends at once when the task is stopped:

  ```js
  // Background task "sweep", event "run"
  w.sweepBtn.text = 'Stop sweep';
  for (let level = 0; level <= 100; level += 10) {
    ui.vars.ovenLevel = level;
    ui.send({ class: 30, type: 22, data: [level, 1, 3] }); // CHANGE_LEVEL, zone 1, subzone 3
    await self.sleep(ui.vars.stepSeconds * 1000);
  }
  ```

  ```js
  // Background task "sweep", event "done": also when it is stopped
  w.sweepBtn.text = 'Start sweep';
  ui.vars.ovenLevel = 0;
  ui.send({ class: 30, type: 22, data: [0, 1, 3] });
  ui.toast('Sweep finished');
  ```

* `ovenLevel` and `stepSeconds` are [project variables](uidesigner_scripting.md#variables). `stepSeconds` (60) is kept in the browser, so a new time per step stays: set it in a script, for example `ui.vars.stepSeconds = 30`. The label `Oven level` and the chart both have `ovenLevel` as a data source, so the chart draws the level beside the oven temperature.

Change the sensor indexes, and the zone and subzone of the oven, to those of your nodes.

## Data source recipes

These are set with `Data source`, `VSCP event`. The value is chosen under *Value*; for an expression the names are `event` (the event), `data` (its data bytes; for Level I events sent over Level II, the bytes after the GUID) and `m` (the decoded measurement, or `null`).

| To get | Class, type and filter | Value |
| ------ | ---------------------- | ----- |
| A temperature in °C from one sensor | CLASS1.MEASUREMENT, TEMPERATURE, sensor index, unit 1 | `measurement` |
| The same in °F | as above | expression `m.value * 1.8 + 32` |
| A temperature from a node, whatever its sensor index | CLASS1.MEASUREMENT, TEMPERATURE, GUID of the node | `measurement` |
| Pressure in hPa | CLASS1.MEASUREMENT, PRESSURE | expression `m.value / 100` |
| A measurement in a zone | CLASS1.MEASUREZONE (65), the type, zone, subzone | `measurement` |
| A Level II float or string measurement | CLASS2.MEASUREMENT_FLOAT (1060) or MEASUREMENT_STR (1040), the type | `measurement` |
| On/off of a lamp or relay | CLASS1.INFORMATION, any type, zone, subzone | `on/off`, or the expression `event.vscpType === 3 ? 1 : event.vscpType === 4 ? 0 : undefined` to take only ON and OFF |
| A dimmer level | CLASS1.INFORMATION, LEVEL_CHANGED, zone, subzone | `data byte` 0 |
| Open/closed as text | CLASS1.INFORMATION, any type, zone | expression `event.vscpType === 7 ? 'open' : event.vscpType === 8 ? 'closed' : undefined` |
| A 16 bit value in bytes 1 and 2 | the class and type | expression `(data[1] << 8) \| data[2]` |
| A signed 16 bit value | the class and type | expression `((data[1] << 8) \| data[2]) << 16 >> 16` |
| One bit of a byte | the class and type | expression `(data[0] >> 3) & 1` |
| A button number | CLASS1.INFORMATION, BUTTON (20, 1) | `data byte` 0 |
| The time of the event | the class and type | expression `new Date().toLocaleTimeString()` |
| The text of an event | the class and type | expression `String.fromCharCode(...data.slice(3))` |
| Every event of a class | the class, no type | `whole event` (for the Event log) or `type` (for a Counter) |
| Every event | no class | `type` |
| The output of a logic widget | `Widget output`, the widget, the output (`max`, `result`, `active` ...) | |

Return `undefined` from an expression to skip an event: the widget keeps its value. An expression can also use `ui`, for example `m.value * (ui.vars.factor || 1)`.

## Recipes for events to send

The data is a list of byte values. Each one can be an expression of `value`, and the helpers below give several bytes at once. Spread them with `...` in a list in brackets, or give them as one item of the list.

| To send | Class, type | Data |
| ------- | ----------- | ---- |
| Turn on zone 1, subzone 2 | CLASS1.CONTROL, TURNON (30, 5) | `0, 1, 2` |
| Turn off all zones | CLASS1.CONTROL, TURNOFF (30, 6) | `0, 255, 255` |
| Toggle | CLASS1.CONTROL, TOGGLE_STATE (30, 29) | `0, 1, 2` |
| A dimmer level from a slider | CLASS1.CONTROL, CHANGE_LEVEL (30, 22) | `value, 1, 2` |
| A level 0–100 as 0–255 | CLASS1.CONTROL, CHANGE_LEVEL | `Math.round(value * 2.55), 1, 2` |
| A scene | CLASS1.CONTROL, SET_PRESET (30, 28) | `value, 1, 255` |
| A pulse of 5 s in zone 1 | CLASS1.CONTROL, TIMED_PULSE_ON (30, 30) | `0, 1, 0, 2, ...u32(5)` (control byte 2: the time is in seconds) |
| An LED colour | CLASS1.DISPLAY, SHOW_LED_COLOR (102, 49) | `0, 1, 3, r, g, b` (from the Colour picker) |
| A temperature set point | CLASS1.SETVALUEZONE, TEMPERATURE (85, 6) | `[0, 1, 0, ...meas(value, 1, 0, 1)]` |
| A measurement, two decimals | CLASS1.MEASUREMENT, the type | `meas(value, unit, index, 2)` |
| A 16 bit value | any | `u16(value), 1, 2` |
| A 32 bit float | any | `f32(value)` |
| A text | any | `str('Hello')` |
| The digits of a code | any (from the Keypad) | `digits` |
| A button press | CLASS1.INFORMATION, BUTTON (20, 1) | `0, 1, 2` |

The helpers are `u8`, `i8`, `u16`, `i16`, `u32`, `i32` (big endian, as VSCP uses), `f32`, `f64`, `str` and `meas(value, unit, index, decimals)`, which codes a CLASS1.MEASUREMENT value as a normalized integer.

Leave the GUID empty to have the server fill in its own. To send to a node on a Level II bus, give the node's GUID. To send on another connection than the default one, choose it in the event dialog.

## Script recipes

Scripts are written in the code window (`Code`, or double-click a widget). The object is at the top left and the event at the top right.

**Change another widget.**

```js
// Switch "heater", event "on"
w.heaterLevel.enable();
w.heaterLevel.value = 50;
w.status.text = 'Heating';
```

**Show or hide widgets by a value.**

```js
// Gauge "tank", event "data"
if (value < 10) w.refillButton.show(); else w.refillButton.hide();
```

**Send an event from a script.** The data can be a list in text, with the same helpers as above, or an array of numbers.

```js
ui.send({ class: 30, type: 5, data: '0, 3, 0' });
ui.send({ class: 30, type: 22, data: [70, 1, 2] });
ui.send({ class: 85, type: 6, data: '[0, 1, 0, ...meas(21.5, 1, 0, 1)]' });
ui.send({ class: 30, type: 5, data: '0, 1, 0', conn: 'garage' }); // on the connection "garage"
```

**Send the event a widget already has.** `send(property)` sends the event of that property, with the widget's value.

```js
// Button "allOn", event "click": also send the event of the switch "porch"
w.porch.send('sendOn');
```

**A sequence of events.**

```js
// Button "goodNight", event "click"
ui.send({ class: 30, type: 41, data: '0, 255, 255' }); // all lamps off
setTimeout(() => ui.send({ class: 30, type: 4, data: '0, 4, 0' }), 2000); // blinds down after 2 s
setTimeout(() => ui.send({ class: 30, type: 28, data: '2, 255, 255' }), 4000); // heating to night
ui.toast('Good night');
```

**Ask before acting.** A Button has `Ask before sending` for its own event. In a script, use `confirm`:

```js
if (confirm('Open the garage door?')) ui.send({ class: 30, type: 3, data: '0, 8, 0' });
```

**React on any event.** The `(App)` event `event` runs for every incoming event.

```js
// (App), event "event"
if (event.vscpClass === 20 && event.vscpType === 1) {
  // CLASS1.INFORMATION BUTTON: show which button was pressed
  w.lastButton.value = 'Button ' + event.data[0] + ' in zone ' + event.data[1];
}
```

**Decode a measurement yourself.**

```js
// (App), event "event"
const m = ui.measurement(event);
if (m && event.vscpClass === 10 && event.vscpType === 6 && m.index === 4) w.freezer.value = m.value;
```

**Keep a value between visits.**

```js
// Slider "volume", event "change"
ui.store.set('volume', value);
// Page "Home", event "load"
w.volume.value = ui.store.get('volume', 30);
```

**Share values between scripts** with `ui.vars`:

```js
// (App), event "start"
ui.vars.away = false;
// Switch "awayMode", event "change"
ui.vars.away = !!value;
```

**Do something every few seconds.** Set the interval in `Settings/General`, `App timer (ms)`, and use the `(App)` event `timer`; or add a Timer widget and use its `tick` event. A Timer can be started and stopped:

```js
// Switch "panelAlive", event "on"
w.heartbeat.start();
// Switch "panelAlive", event "off"
w.heartbeat.stop();
// Timer "heartbeat" (interval 60000), event "tick": tell the system the panel is there
ui.send({ class: 20, type: 9, data: '0, 0, 0' }); // CLASS1.INFORMATION NODE_HEARTBEAT
```

**Go to a page.**

```js
// Alarm "fireAlarm", event "alarm"
ui.show('Security');
ui.toast('Fire alarm!', 'error');
```

**Show connection state.**

```js
// (App), event "disconnect"
ui.toast('Connection ' + args.connection + ' lost', 'warn');
w.sendButtons.disable();
// (App), event "connect"
w.sendButtons.enable();
```

**Charts and maps from a script.** A chart has `add(series, value)` and `clear()`; a map has `setMarker(name, lat, lng, text)`, `removeMarker(name)`, `clear()` and `center(lat, lng, zoom)`.

```js
// (App), event "event": positions in CLASS1.GNSS POSITION (206, 1), latitude and longitude as floats
if (event.vscpClass === 206 && event.vscpType === 1) {
  const dv = new DataView(new Uint8Array(event.data).buffer);
  const name = event.guid.slice(-5); // the last two GUID bytes name the marker
  w.map.setMarker(name, dv.getFloat32(0), dv.getFloat32(4), 'Seen ' + new Date().toLocaleTimeString());
}
// Button "chartPoint", event "click": a point in series 0 of a chart
w.chart1.add(0, 42);
```

A map follows one position by itself: set its *Latitude source* and *Longitude source* to CLASS1.GNSS POSITION with the expressions `new DataView(new Uint8Array(data).buffer).getFloat32(0)` and `new DataView(new Uint8Array(data).buffer).getFloat32(4)`.

**MQTT.** With an MQTT connection, `publish` sends a plain message, and the `(App)` event `mqtt` gets every message, with `args.topic` and the text in `value`:

```js
// Button "doorbell", event "click"
ui.connection('broker').publish('home/doorbell', 'ring', 0, false);
// (App), event "mqtt"
if (args.topic === 'home/outdoor/temp') w.outdoor.value = Number(value);
```

**Log while you work.** `ui.log` writes to the designer's console when the design runs, and to the browser console.

```js
ui.log('received', event.vscpClass, event.vscpType, event.data);
```

## Custom widgets

Custom widgets are added in `Settings/Custom widgets`. A widget is a JavaScript file that calls `VscpUI.widget(type, definition)`. In `create(el)` it draws itself in `el`, in `value(v, meta)` it shows new data from its source, and `this.props` holds its properties. Use `this.every(ms, fn)` for timers (they are stopped when the widget is removed), `this.state` for its own values, `this.fire(name, value)` for script events and `this.output(name, value)` for outputs.

**Uptime** (from the System monitor sample): a property with a data source, a timer and its own CSS class.

```js
VscpUI.widget('uptime', {
  title: 'Uptime',
  category: 'Custom',
  size: { w: 3, h: 2 },
  props: [
    { name: 'label', label: 'Label', type: 'text', default: 'Running for' },
    { name: 'source', label: 'Data source (for "last event")', type: 'source', default: { mode: 'vscp', value: 'type' }, group: 'Data' },
  ],
  create(el) {
    el.innerHTML = '<div class="vui-label-text"></div><div class="up-time" style="font-size:1.6em;font-weight:600"></div><div class="up-last vui-label-text"></div>';
    el.querySelector('div').textContent = this.props.label;
    this.state.start = this.state.start || Date.now();
    const hms = (ms) => {
      const s = Math.floor(ms / 1000);
      return Math.floor(s / 3600) + ' h ' + String(Math.floor(s / 60) % 60).padStart(2, '0') + ' min ' + String(s % 60).padStart(2, '0') + ' s';
    };
    const tick = () => {
      el.querySelector('.up-time').textContent = hms(Date.now() - this.state.start);
      el.querySelector('.up-last').textContent = this.state.last ? 'Last event ' + Math.round((Date.now() - this.state.last) / 1000) + ' s ago' : 'No event yet';
    };
    tick();
    this.every(1000, tick);
  },
  value() {
    this.state.last = Date.now();
  },
});
```

**Pill button** that sends one event and shows the state from another, with two event properties:

```js
VscpUI.widget('pill', {
  title: 'Pill button',
  category: 'Custom',
  size: { w: 2, h: 1 },
  props: [
    { name: 'text', label: 'Text', type: 'text', default: 'Fan' },
    { name: 'onColor', label: 'Colour when on', type: 'color', default: '#2e9e4f' },
    { name: 'sendOn', label: 'Event for on', type: 'event', default: { conn: '', vscpClass: 30, vscpType: 5, guid: '', data: '0, 0, 0' }, group: 'Send' },
    { name: 'sendOff', label: 'Event for off', type: 'event', default: { conn: '', vscpClass: 30, vscpType: 6, guid: '', data: '0, 0, 0' }, group: 'Send' },
    { name: 'source', label: 'State', type: 'source', default: { mode: 'vscp', value: 'onoff' }, group: 'Data' },
  ],
  events: ['change'],
  outputs: ['value'],
  create(el) {
    const b = (this.state.b = document.createElement('button'));
    b.type = 'button';
    b.style.cssText = 'width:100%;height:100%;border:0;border-radius:999px;font:inherit;font-weight:600;cursor:pointer';
    b.textContent = this.props.text;
    el.appendChild(b);
    b.onclick = () => {
      const on = !this.value;
      this.sendTemplate(on ? 'sendOn' : 'sendOff', { value: on ? 1 : 0 });
      this.setValue(on ? 1 : 0);
      this.fire('change', { value: on ? 1 : 0 });
    };
    this.def.value.call(this, this.value);
  },
  value(v) {
    this.state.b.style.background = v ? this.props.onColor : 'var(--vui-track)';
    this.state.b.style.color = v ? '#fff' : 'inherit';
  },
});
```

**Progress ring**, an SVG drawn from the value, with minimum and maximum:

```js
VscpUI.widget('ring', {
  title: 'Progress ring',
  category: 'Custom',
  size: { w: 2, h: 3 },
  props: [
    { name: 'label', label: 'Label', type: 'text', default: 'Tank' },
    { name: 'min', label: 'Minimum', type: 'number', default: 0 },
    { name: 'max', label: 'Maximum', type: 'number', default: 100 },
    { name: 'unit', label: 'Unit', type: 'text', default: '%' },
    { name: 'ringColor', label: 'Colour', type: 'color', default: '#5794f2' },
    { name: 'source', label: 'Data source', type: 'source', default: null, group: 'Data' },
  ],
  create(el) {
    el.innerHTML =
      '<svg viewBox="0 0 100 100" style="width:100%;height:80%">' +
      '<circle cx="50" cy="50" r="40" fill="none" stroke="var(--vui-track)" stroke-width="10"/>' +
      '<circle class="arc" cx="50" cy="50" r="40" fill="none" stroke-width="10" stroke-linecap="round" transform="rotate(-90 50 50)" stroke-dasharray="0 252"/>' +
      '<text x="50" y="56" text-anchor="middle" font-size="18" fill="currentColor"></text></svg>' +
      '<div style="text-align:center"></div>';
    el.querySelector('.arc').setAttribute('stroke', this.props.ringColor);
    el.querySelector('div').textContent = this.props.label;
    this.def.value.call(this, this.value);
  },
  value(v) {
    const p = this.props;
    const n = Number(v);
    const f = Number.isFinite(n) ? Math.min(1, Math.max(0, (n - p.min) / (p.max - p.min || 1))) : 0;
    this.content.querySelector('.arc').setAttribute('stroke-dasharray', (f * 251.3).toFixed(1) + ' 252');
    this.content.querySelector('text').textContent = Number.isFinite(n) ? VscpUI.util.fmt(n, 0) + ' ' + p.unit : '–';
  },
});
```

**A logic widget** has `visual: false`. It is listed in the logic tray, not on the page, and gives its result as an output for other widgets:

```js
VscpUI.widget('minmaxday', {
  title: 'Min and max today',
  category: 'Logic',
  visual: false,
  outputs: ['min', 'max'],
  props: [{ name: 'source', label: 'Data source', type: 'source', default: null }],
  input(v) {
    const n = Number(v);
    if (!Number.isFinite(n)) return;
    const s = this.state;
    const today = new Date().toDateString();
    if (s.day !== today) Object.assign(s, { day: today, min: n, max: n });
    s.min = Math.min(s.min, n);
    s.max = Math.max(s.max, n);
    this.output('min', s.min);
    this.output('max', s.max);
  },
});
```

A widget saved as a `.js` file in the `uidesigner/widgets` folder of the share folder is offered to every project.

## Themes and your own CSS

`Settings/Theme` sets light or dark mode, the colours, the corner radius and the font. `Your own CSS` is added to every page. Every widget has the classes `vui-w` and `vui-w-<type>`, and the `CSS class` you give it in its properties. Some examples:

```css
/* Orange values in all gauges */
.vui-w-gauge .vui-gauge-value { color: #ff9830; fill: #ff9830; }

/* A widget with the CSS class "warning" */
.warning { border: 2px solid #f2495c; }

/* Square corners and no shadows */
.vui-card { box-shadow: none; }

/* A background picture behind the pages */
.vui-main { background: url(house.jpg) center / cover; }
```

Pictures and other files that the CSS or Image widgets use can be put in the exported site's folder, next to `index.html`, and named without a path.
