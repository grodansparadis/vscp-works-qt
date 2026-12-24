# UI designer widgets

This page has the properties of the display, control and scientific widgets of the [UI designer](uidesigner.md). Where Node-RED Dashboard 2 has the same widget, the properties have the same meaning, and mostly the same names, so a dashboard made in Node-RED can be made again here with little thought. The [samples](uidesigner_samples.md) show the widgets in use.

## Node-RED Dashboard 2 and VSCP Works

| Node-RED Dashboard 2 | VSCP Works widget | Notes |
| -------------------- | ----------------- | ----- |
| ui-button | Button | `Icon`, `Icon position`, `Button colour`, `Text colour`, `Icon colour`. Node-RED's pointerdown and pointerup are `Send the event: press` and `Event on release`. To go to a page, use the Page link widget, or `ui.show()` in the click script |
| ui-button-group | Button group | `Appearance` rounded or rectangular, `Use the theme colours`, a colour and an icon for each button |
| ui-switch | Switch | `Layout`, `Clickable`, `On icon`/`Off icon`, `On colour`/`Off colour`. `Show only the state from the data` is Node-RED's Indicator (decouple): a click sends the event, and the switch moves when the device answers |
| ui-slider | Slider | `Value on the thumb` (thumb label), `Ticks at each step` (show ticks), `Number field beside it` (showTextField), `Icon before`/`Icon after`, `Slider colour`, `Track colour`, `Thumb colour`. A minimum above the maximum turns the slider around |
| ui-text | Label and value | The layouts `row-left`, `row-center`, `row-right`, `row-spread` and `col-center`, `Font`, `Value size`, `Value colour` |
| ui-text-input | Input field | The modes text, password, email, number, tel, color, date, time, week, month and datetime-local, `Icon`, `Icon position`, `Clear button`. Send on Enter, on change, on leaving the field, or a while after typing (`Delay`) |
| ui-number-input | Input field (number) or Stepper | `Minimum`, `Maximum`, `Step` |
| ui-dropdown | Drop-down | `Allow more than one`, `Chips`, `Clear button`, `Search`, and send on each change or when the list closes (msg trigger) |
| ui-radio-group | Radio group | `Columns` |
| ui-form | Form | Fields of the types text, multiline, password, email, number, checkbox, switch, dropdown, multiselect, date and time (and colour), `Two columns`, `Clear after submit` |
| ui-table | Table | `Rows per page` (max rows), `New data` append or replace, `Unique key`, `Selection`, `Search`, the cell types of Node-RED |
| ui-gauge | Gauge | The types half, 3/4, tile, battery and tank, the styles rounded and needle, segments, prefix, suffix, units, icon and the sizes of the arc, gap and segments |
| ui-chart | Chart, Pie chart, Histogram, XY plot, Bar chart | Line, area, step, bars, points and scatter over time in the Chart, with Node-RED's interpolations and X axis time formats. Pie and doughnut in the Pie chart, histograms in the Histogram, and X against Y in the XY plot |
| ui-progress | Progress | `Colour` as a colour or as primary, success, warning, error or info |
| ui-notification | Notification | `Position`, `Colour`, `Close after`, `Countdown bar`, close and confirm buttons with their texts, an input field, HTML text |
| ui-markdown | Markdown | Values with `${value}` instead of `{{msg.payload}}`. Mermaid diagrams are not drawn |
| ui-template | HTML, or a [custom widget](uidesigner.md#custom-widgets) | |
| ui-spacer | Spacer | |
| ui-file-input | File input | `File types` (accept), `More than one file`, `Largest file`. The file goes to the widget's `file` script |
| ui-audio | Audio | Audio player, or text to speech with voice, language, rate, pitch and volume |
| ui-event, ui-control | Page and app scripts | The `load`, `show`, `hide` and `pageChange` scripts, and `ui.show()`, `w.<name>.show()`/`hide()`/`enable()`/`disable()` in scripts |

What is a message property in Node-RED (`msg.payload`, `msg.ui_update`) is a data source or a script here: the value comes from a VSCP event, the output of another widget, or a script that sets `w.name.value`, and any property can be changed from a script with `w.name.<property> = ...`.

## Display widgets

### Label and value

| Property | Meaning |
| -------- | ------- |
| Label, Unit | The text before the value and the unit after it |
| Decimals | The number of decimals, or the number of significant digits for the notations below |
| Notation | `fixed` (decimals), `SI prefix` (4.70 kΩ, 12.3 mA), `engineering` (470×10³) or `scientific` (4.70×10⁵) |
| Layout | `row` (label left, value right), `column` (value under the label), or Node-RED's `row-left`, `row-center`, `row-right`, `row-spread`, `col-center` |
| Value size, Font, Value colour | How the value looks. `Value colours` (value:colour pairs) colour it by the value |

### Gauge

| Property | Meaning |
| -------- | ------- |
| Type | `Arc` (240°), `Half` (gauge-half), `3/4` (gauge-34), `Donut`, `Linear`, `Tank` (gauge-tank), `Tile` (gauge-tile) and `Battery` (gauge-battery) |
| Style | `rounded` (a coloured arc up to the value) or `needle` (a needle over the coloured segments). Arcs only |
| Prefix, Suffix | Text just before and after the value, for example `~` or `%` |
| Units | Small text under the value |
| Icon | A character or emoji under the value |
| Segments | `from:colour` pairs, one per line. The arc, bar or tile takes the colour of the highest `from` below the value. A tank without segments gets the water colours of Node-RED |
| Show the segments beside the arc | A thin ring with the segment colours outside the arc |
| Label position | Where the label is on a tile |
| Gauge thickness, Segment thickness, Gap | Node-RED's sizes of the gauge, the segments and the gap between them |

### Chart

Besides the type, series and time window, the chart has:

| Property | Meaning |
| -------- | ------- |
| Interpolation | `linear`, `step`, `bezier`, `cubic` or `cubic-mono`, as in Node-RED. Bezier and cubic draw smooth lines through the points |
| Points on the lines, Point radius | Dots on the points of line, area and step charts |
| Time format | The time on the X axis: `{HH}:{mm}:{ss}`, `{HH}:{mm}`, `{yyyy}-{M}-{d}`, `{d}/{M}`, `{ee} {HH}:{mm}`, or your own with the tokens `{yyyy} {yy} {Q} {MMMM} {MMM} {MM} {M} {dd} {d} {eeee} {ee} {e} {HH} {H} {hh} {h} {mm} {m} {ss} {s} {SSS} {S} {A}` |
| Axis text colour, Grid line colour | The colours of the axes |

### Pie chart

A slice for each value of the list, with its own data source. `Type` pie or doughnut, `Values on the slices` as the value or in percent, a legend, and in a doughnut a text in the middle (`${total}` is the sum). Scripts can set a slice with `w.pie.set(index, value)`.

### Table

The table gets rows from its data source, or from scripts.

| Property | Meaning |
| -------- | ------- |
| Columns | One column per line: `key | label | type | width | align`. Empty: a column for each key in the data |
| New data | `append rows` or `replace all rows` |
| Unique key | With append, a row with the same value for this key replaces the old row, so a table of nodes shows the latest values of each node |
| Rows kept, Newest row first | How many rows the table keeps, and where new rows go |
| Rows per page | Pages of rows, 0 for one long list |
| Selection | `click` selects a row: the `selected` output and the `rowClick` script get it |
| Search | A search field over the values of all columns |

The cell types: `text`, `number` (with the decimals), `html`, `link`, `color` (a colour swatch), `tick` (✓ or ✗), `progress` (0–100), `sparkline` and `sparkbar` (a list of numbers), `button` (the `buttonClick` script gets the row and the column), `rownumber`, `image` (a URL), `datetime`, `date` and `time` (seconds or milliseconds since 1970, or a date text).

The data source is usually an expression that gives a row. To list the nodes that send temperatures:

```
({ node: event.guid.slice(-5), value: m.value, time: Date.now() })
```

with `node | Node | text`, `value | °C | number | | right` and `time | Last | time` as the columns and `node` as the unique key. In scripts: `w.table.add(row or rows)`, `w.table.set(rows)`, `w.table.clear()` and `w.table.rows()`. An empty list clears the table, as in Node-RED.

### Markdown

Markdown with `${value}`, `${value:1}` (one decimal), `${unit}` and `${time}`: headings, **bold**, *italic*, `code`, code blocks, links, images, lists, task lists, quotes, rules and tables. The value is put in before the markdown is turned into HTML, and it is escaped, so an event cannot add HTML to the page.

### Progress

A bar from `Value at 0 %` to `Value at 100 %`, shown as `Label: 45%`. The colour can be a colour or one of primary, secondary, success, warning, error and info, and `Colour by value` gives the bar the colour of `from:colour` pairs.

### Notification

A box that pops up at a corner, or in the middle, of the screen. It has no place on the page: it is under the page's logic widgets in the designer.

| Property | Meaning |
| -------- | ------- |
| Text | What it says, with `${value}` |
| Show | On every value, when the value changes, when the value is on (not 0), or only from a script (`w.note.show(text)`) |
| Position, Colour | Where it shows, and the colour of its border and countdown bar |
| Close after | Seconds, or 0 to stay until closed |
| Close button, Confirm button | With their texts. `Event on confirm` and `Event on close` send VSCP events; the `confirm`, `dismiss` and `timeout` scripts run too |
| Input field | A field in the box; its value is `value` in the event on confirm and in the `confirm` script |

### Audio

`audio player` plays a sound from its URL, or from the data source (a URL), for example a door bell. `text to speech` says the text, with `${value}`, when a value comes or changes: "The garage door is open". The voice is a name or a number (the browser's list of voices), and language, rate, pitch and volume can be set. Browsers speak only after the user has clicked on the page once: the `🔊 Speech` button gives that click and tests the voice. Scripts: `w.audio.speak(text)`, `w.audio.play(url)`, `w.audio.pause()`, `w.audio.stop()`.

## Controls

### Button

`Icon position` puts the icon left or right of the text, and `Text colour` and `Icon colour` override the colours on the button. Without a text the button shows only the icon.

### Button group

A label before the buttons, `Appearance` rounded or rectangular, and without `Use the theme colours`, the colour of each selected button from `Colour of a selected button` (`value:colour` lines). `Icons` gives buttons an icon (`value:icon` lines).

### Switch

| Property | Meaning |
| -------- | ------- |
| Layout | `spread` (label left, switch right), `spread reversed`, `left` (label, then switch) or `left reversed` |
| Clickable | The whole `line`, only the `switch`, or only the `label` |
| On icon, Off icon | Characters or emoji shown instead of the switch, for example 💡 and ⚫, with the on and off colours |
| Show only the state from the data | A click sends the event but does not move the switch: it moves when the device reports its new state. This shows what the device really does |

### Slider

`Value on the thumb` and `Ticks at each step` can be off, shown while dragging, or always. `Number field beside it` lets the user type the value. A minimum larger than the maximum gives a slider that goes from high to low. The slider, track and thumb colours can be set.

### Input field

The types (modes) number, text, password, email, tel, color, date, time, week, month and datetime-local; minimum, maximum and step for numbers; an icon left or right; and a clear button. `Send the event` is on Enter, on change (Enter or leaving a changed field), on leaving the field also unchanged, or a while (`Delay`) after the last key. `Send when cleared with the button` sends when the clear button is used.

### Drop-down

`Allow more than one` makes the value a list, for example `[1, 3]`; in the event data use `...value` to put all of them in, and `count` for how many. `Chips` shows the choices as small labels, `Clear button` clears the choice, and `Search` gives a field that filters the list. With `Send the event` set to `when the list closes`, the event is sent once after the user has chosen.

### Radio group

The choices (`label:value` lines) as radio buttons in one or more columns. Data with an empty value clears the choice.

### Form

The fields are one per line, `name | label | type | required | choices`:

```
zone  | Zone      | number   | required
level | Level (%) | number   | required
mode  | Mode      | dropdown |          | Off=0, Eco=1, Comfort=2
note  | Note      | multiline
```

On submit, the event data can use the names of the fields, for example `level, zone, mode`, and the `submit` script gets all fields in `value` (`value.level`). A data source or `w.form.fill({zone: 3})` fills in fields. `w.form.reset()` clears it and `w.form.submit()` submits it.

### File input

The user chooses a file, and the `file` script gets it: `args.name`, `args.type`, `args.size` and the content in `value`, as text, as bytes (an ArrayBuffer) or as a data URL. Use it to load a list of set points or a configuration from a file:

```js
// file script of a File input with "File types" .csv
for (const line of value.split('\n')) {
  const [zone, temp] = line.split(',').map(Number);
  if (Number.isFinite(zone)) ui.send({ class: 85, type: 6, data: `[0, ${zone}, 0, ...meas(${temp}, 1, 0, 1)]` });
}
```

Files larger than `Largest file` give the `error` script instead.

## Scientific widgets

The scientific widgets draw on a canvas and work out their numbers in the browser. Most have outputs that other widgets and scripts can use, for example the frequency of the peak of a spectrum. They show the statistics under the plot.

### XY plot

One value against another: the Y data makes a point with the last X value, for example humidity against temperature, current against voltage, or the power of a heat pump against the outside temperature.

| Property | Meaning |
| -------- | ------- |
| X data, Y data | The two data sources |
| Curve fit | `linear`, `quadratic`, `cubic` (least squares polynomials), `exponential` (y = a·eᵇˣ), `logarithmic` (y = a + b·ln x) or `power` (y = a·xᵇ) |
| Show the equation and R² | The fitted equation and how well it fits (1 is a perfect fit) |
| Lines between the points, Older points fainter | How the points are drawn |
| Logarithmic X, Logarithmic Y | Log axes |

Outputs: `slope` and `intercept` (of a straight line through the points), `r2` and `count`. Scripts: `w.xy.add(x, y)`, `w.xy.clear()`, `w.xy.points()`.

### Histogram

How often values occur. With `bins`, the values are counted in a number of equal bins between the lowest and highest value (or the limits you give); with `categorical`, each value is counted by itself (states, codes). It shows the number of values, the mean (x̄), the standard deviation (σ), the median and the range, and can draw the normal curve with the same mean and σ over the bars, a cumulative histogram, and percents. Outputs: `count`, `mean`, `stddev`, `median`, `min` and `max`.

### Spectrum (FFT)

The frequencies in a signal, from the last 32 to 4096 samples, for example the vibration of a motor or the ripple on a supply. Give the sample rate in Hz, or leave it empty to work it out from the times the values came.

| Property | Meaning |
| -------- | ------- |
| Samples | The size of the FFT. The frequency resolution is the sample rate divided by this |
| Window | `hann` (the usual), `hamming`, `blackman` (low leakage), `flat top` (exact amplitudes) or `none` |
| Amplitude | `linear` in the unit of the samples (a sine of amplitude 1 gives 1), or `dB` |
| Remove the mean (DC), Spectra averaged | Takes away the constant part, and averages the spectra for a steadier plot |
| Highest frequency shown, Logarithmic frequency axis | The X axis |

Outputs: `peak` (Hz, between the bins), `peakAmplitude` and `rate`. Scripts: `w.fft.add(value, time)` and `w.fft.clear()`.

### Polar plot

Values by direction. `points` and `line` put each radius value at the last angle, for example wind speed at the wind direction. `rose` adds them up in sectors (16 by default) as a wind rose: the share of the values from each direction, or the mean or largest radius. Without a radius source, the angles are counted. Zero can be north or east, angles can grow clockwise or counterclockwise, in degrees or radians. Output: `meanAngle`, the vector mean of the directions.

### Heat map

`values over time` gives a row for each value of the list (rooms, floors, sensors) and a column for each period (`Seconds per column`); the cell has the colour of the mean value in that period. `a matrix` shows a list of numbers as a grid, for example the 8 × 8 temperatures of an AMG8833 thermal sensor, from an expression such as `data.slice(0, 64)` or a script with `w.heat.set(list)`. `Smooth the matrix` interpolates between the cells. The colours are viridis, inferno, cool-warm, green-red or grey, with a scale.

### Oscilloscope

A signal on a screen of a number of samples, as on an oscilloscope. The `Trigger` starts the screen where the signal crosses the `Trigger level` going up (rising) or down (falling); `auto` shows the latest samples when there is no trigger, and `none` rolls. `single` sweep keeps the first triggered screen until `w.scope.arm()`. `Old traces kept` shows the last screens faded (persistence). The measurements are the frequency, peak to peak, mean and RMS, also as outputs (`frequency`, `peakToPeak`, `mean`, `rms`).

### Scientific value

A value in `SI prefix` (4.700 kΩ), `engineering`, `scientific` or `fixed` notation, with the number of significant digits, and under it the mean, standard deviation, minimum and maximum of the last values. `Show ± one standard deviation` gives the value as 4.700 kΩ ± 10 Ω. `Multiply by` and `Then add` scale the value first, for example from V to mV. Outputs: `mean`, `stddev`, `min` and `max`.

### For custom widgets

The maths and drawing of these widgets are in `VscpUI.science` for custom widgets and scripts: `fit(model, xs, ys)`, `polyfit(xs, ys, degree)`, `stats(list)` (n, mean, stddev, median, quartiles, rms), `fft(re, im)`, `spectrum(samples, rate, window, removeDC)`, `ticks(lo, hi, n)` and `scaleColor(name, t)`, and `VscpUI.util.sci(value, notation, digits, unit)` for the notations.
