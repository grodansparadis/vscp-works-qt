# UI designer scripting

Scripts in the UI designer work much as in Visual Basic. Every widget, page and the app itself have **events**. Code you write for an event runs when the event happens. This page lists all the events, timers, code that runs in the background, the **On click** action of widgets, variables, and the **extensions** for cookies and security.

Open the code window with `Code` or `F7`. Choose the object at the top left: a widget, a page, `(App)` or `(General)`. Then choose the event at the top right. Events that already have code are marked with ●.

## Events of all widgets

Every widget that is shown on a page has these events, as the controls of Visual Basic do. A widget that has an event of the same name keeps its own meaning. For example, the `click` of a button comes after its confirm question.

| Event | When | `args` |
| ----- | ---- | ------ |
| `load` | The interface has started (after the `start` script of `(App)`), or the widget was added | |
| `unload` | The widget is removed | |
| `click`, `dblClick` | Clicked or tapped, and double-clicked | `x`, `y` (in the widget), `button`, `shift` |
| `mouseDown`, `mouseUp` | A mouse button or a finger goes down or up | `x`, `y`, `button` (1 left, 2 right, 4 middle), `shift` |
| `mouseMove`, `mouseEnter`, `mouseLeave` | The pointer moves over the widget, comes over it, or leaves it | `x`, `y` |
| `gotFocus`, `lostFocus` | The widget gets or loses the keyboard focus | |
| `keyDown`, `keyUp` | A key goes down or up while the widget has the focus | `key` (`'a'`, `'Enter'`, `'ArrowUp'`), `code`, `keyCode`, `shift` |
| `keyPress` | A character key | `key`, `shift` |
| `resize` | The widget changes size | `width`, `height` |

`shift` holds the keys that are held down, as in Visual Basic: 1 for Shift, 2 for Ctrl, 4 for Alt. If a script returns `false`, the browser's own handling stops. This works as `KeyAscii = 0` does in Visual Basic:

```js
// Input field "pin", event keyPress: digits only
if (!/[0-9]/.test(args.key)) return false;

// Gauge "boiler", event dblClick
ui.show('Boiler details');

// Image "plan", event mouseDown: where was it clicked?
ui.vars.lastX = args.x;
ui.vars.lastY = args.y;
if (args.button === 2) ui.toast('Right button');
```

## Events of pages and the app

Pages have these events:

* `load`: the first time the page is shown.
* `show` and `hide`.
* `keyDown` and `keyUp`: any key while the page is shown. The page sees the key before `(App)` does, as a form with `KeyPreview` does.
* `resize`: the window changed size.

`(App)` has these events:

| Event | When |
| ----- | ---- |
| `start` | The interface starts, before the `load` events of the widgets |
| `timer` | At the interval set in `Settings/General` |
| `event` | Every incoming VSCP event |
| `connect`, `disconnect` | A connection connects or disconnects |
| `pageChange` | Another page is shown |
| `mqtt` | Every MQTT message (`args.topic`, the text in `value`) |
| `varChange` | A variable changed (`args.name`, `value`, `args.old`) |
| `keyDown`, `keyUp` | A key, on any page (return `false` to stop it) |
| `resize` | The window changed size (`args.width`, `args.height`, `args.device`) |
| `visibility` | The browser tab was hidden or shown again (`value` is `true` when it is visible) |
| `network` | The network went away or came back (`value` is `true` when online) |
| `error` | A script failed (`args.message`, `args.where`) |
| `unload` | The interface is closed or reloaded |
| `consent`, `login`, `logout`, `loginFailed` | From the cookies and security extensions, when they are on |

```js
// (App), event keyDown: F2 opens the settings page, Escape goes back
if (args.key === 'F2') { ui.show('Settings'); return false; }
if (args.key === 'Escape') ui.back();

// (App), event visibility: stop the polling while nobody looks
if (value) w.poll.start(); else w.poll.stop();

// (App), event error: show script errors on the screen
ui.toast(args.where + ': ' + args.message, 'error');
```

## (General): your own functions

The object `(General)` has one event, `declarations`. It works as the declarations part of a Visual Basic module. Write functions and module variables there. Every script can call the functions by name, and **On click** can call them too. The code runs once, when the interface starts.

```js
// (General), declarations
let presses = 0;

function setScene(name) {
  ui.vars.scene = name;
  const levels = { morning: 60, evening: 30, night: 5 };
  ui.send({ class: 30, type: 22, data: [levels[name] || 0, 1, 0] });
}

function countPress() {
  presses++;
  w.counter.label = 'Pressed ' + presses + ' times';
}

const celsius = (f) => ((f - 32) * 5) / 9;
```

```js
// Button "evening", event click
setScene('evening');
countPress();
```

The functions can also be reached as `ui.fn.setScene(...)`, and by name as `ui.call('setScene', 'night')`.

## On click: pages, functions and variables without code

Every widget has a **Click** group in its properties. **On click** says what happens when the widget is clicked:

| On click | Page, function, variable or address | Arguments or value |
| -------- | ----------------------------------- | ------------------ |
| show a page | the name of the page | |
| go back, go forward, open the menu | | |
| call a function | `setScene`, a function of `(General)`; or `cookies.showBanner`, a function of an extension | the arguments, as JavaScript: `'evening'`, `value, 2`, `vars.level` |
| set a variable | the name of the variable | the new value, as an expression: `0`, `vars.level + 10`, `value` |
| toggle a variable | the name of the variable | |
| open a web address | `https://...`, or a path on the same site | `_self` to open it in the same tab |

A button does the On click after its confirm question, when it has one. The `click` script still runs too, before the On click. A widget with an On click action gets a hand pointer.

## Timers

The **Timer** widget (Logic) works as the Timer control of Visual Basic. It has these properties:

* `interval`, in milliseconds.
* `mode`: `continuous` (runs again and again) or `once` (a one-shot timer).
* `autostart`.

| Timer | |
| ----- | --- |
| Events | `tick` (`value` is the number of ticks) |
| Actions | `start([interval])`, `stop()`, `reset()`, `restart([interval])` |
| Read | `running` |
| Set | `interval`: when the timer runs, it starts again with the new interval |

```js
// Button "snooze", event click: the one-shot timer "alarmAgain" in 5 minutes
w.alarmAgain.start(5 * 60 * 1000);

// Timer "alarmAgain", event tick
w.buzzer.play();
```

Scripts can also make timers without a widget:

```js
// Once, after 2 s
ui.after(2000, () => w.status.hide());

// Every 500 ms, until stopped
const blink = ui.every(500, () => w.warning.visible = !w.warning.visible);
ui.after(10000, () => blink.stop());
```

Both return a handle with `stop()`, `restart([ms])` and `running`. `ui.stopTimers()` stops all timers made this way.

## Code in the background

A script that uses `await` runs as an async function. It can wait without stopping the interface:

| Function | What it does |
| -------- | ------------ |
| `await ui.sleep(ms)` | Waits |
| `await ui.waitFor(filter, ms)` | Waits for the next VSCP event that matches `filter` (`{vscpClass, vscpType, guid, ...}`). Gives `null` after `ms` |
| `await ui.compute(fn, ...args)` | Runs `fn` in a web worker, so heavy maths does not stop the interface. `fn` must be self-contained: it cannot use `ui`, `w` or your other functions |

```js
// Button "test", event click: turn on, wait for the answer, check it
ui.send({ class: 30, type: 5, data: [0, 1, 0] });
const ev = await ui.waitFor({ vscpClass: 20, vscpType: 3 }, 2000); // INFORMATION ON
w.result.label = ev ? 'The lamp answered' : 'No answer in 2 s';

// (App), event start: a long calculation, without stopping the page
const total = await ui.compute((n) => {
  let s = 0;
  for (let i = 0; i < n; i++) s += Math.sin(i) ** 2;
  return s;
}, 1e6);
```

The **Background task** widget (Logic) runs its `run` script again and again, or once. Its properties are `autostart`, `repeat` (`once` or `loop`) and `pause` (the time between runs). It is the place for code that runs for a long time, such as a sequence, a poll or a test:

| Background task | |
| --------------- | --- |
| Events | `run` (the work: may use `await`; `value` is the number of the run), `done` (it stopped) |
| Actions | `start()`, `stop()`, `sleep(ms)` |
| Read | `running`, `stopped`, `runs` |
| Outputs | `running`, `runs` |

Inside `run`, wait with `await self.sleep(ms)`. When the task is stopped, the wait ends and so does the script. An ordinary `ui.sleep` would wait to its end.

```js
// Background task "sequence", event run, repeat "loop", pause 0
for (const zone of [1, 2, 3, 4]) {
  ui.send({ class: 30, type: 5, data: [0, zone, 0] });     // TURNON
  await self.sleep(1000);
  ui.send({ class: 30, type: 6, data: [0, zone, 0] });     // TURNOFF
}

// Switch "running", event change
if (value) w.sequence.start(); else w.sequence.stop();
```

## Variables

Variables are values for the whole interface. Declare them in `Settings/Variables`, with a name, a value at start, and where the variable is kept:

* **not kept**: it starts again from the start value on every visit.
* **until the tab closes**: kept in the session storage of the browser.
* **in the browser**: kept in the local storage, for good.
* **in a cookie**: for the number of days you give.

You can also make a variable in a script, by setting it. It is not kept then.

Variables can be used in four places:

* Scripts: `ui.vars.level`, `ui.vars.level = 5`. Setting a variable saves it, updates the widgets that show it, and runs the `varChange` script of `(App)`.
* Widgets: choose **A variable** as the data source. The widget shows the value and follows its changes.
* The data of events to send: `vars.level`, for example `vars.level, 1, 0`.
* Texts: `${vars.mode}` in the text of a Text widget, the HTML widget, Markdown and Notification. In HTML and Markdown the value is escaped, so a variable cannot add HTML.

`ui.variables` has these functions:

| Function | What it does |
| -------- | ------------ |
| `save([name])` | Saves the kept variables now (they are saved when set anyway) |
| `load([name])` | Loads them again from where they are kept |
| `reset([name])` | Removes the kept value and goes back to the start value |
| `list()` | All variables and their values |

The value at start is read as JSON when it can be: `5` is a number, `true` is a truth value, `[1, 2]` is a list, and `eco` stays text.

```js
// Slider "setpoint", event change: remember it (the variable is kept "in the browser")
ui.vars.setpoint = value;

// Page "Main", event load
w.setpoint.value = ui.vars.setpoint;
```

When the cookies extension is on, variables kept in the browser or in a cookie are saved only after the user has given consent for **Preferences**. Until then they work as usual but are not kept.

### Variables of the variable driver

A variable linked to a **variable** connection (see [UI designer](uidesigner.md#variables-of-the-variable-driver)) works as any other: `ui.vars.setpoint = 22` writes 22 to the driver, and `varChange` runs when the driver's value changes. The connection also has functions of its own. Those that ask the driver return a promise, so use them with `await`:

| Function | What it does |
| -------- | ------------ |
| `await get(name)` | The value of a driver variable, asked for now |
| `await set(name, value)` | Writes a driver variable; gives the value the driver keeps |
| `variables()` | The driver variables as last received: `name`, `type`, `value`, `access`, `unit`, `change-time`, ... |
| `variable(name)` | One of them, or `null` |
| `access()` | `'read'`, `'write'` or `'create'`: what the user may do (`null` when the driver has no users) |
| `await create(name, options)` | Creates a driver variable; options: `type` (`'double'`, `'string'`, `'date'`, ...), `size`, `persistent`, `value`, `unit`, `description`. Needs the `variable-create` right |
| `await remove(name)` | Deletes a variable that was created (not one of the driver's configuration) |
| `await timer(names, seconds)` | Has the driver send the variables at an interval (`0` stops); `'*'` for all |
| `await mdf()` | The MDF of the driver |

A function that the driver refuses throws, with the driver's reason as the message.

```js
// Button "boost", event click
const vars = ui.connection('variables');
try {
  await vars.set('setpoint', (await vars.get('setpoint')) + 2);
} catch (e) {
  ui.toast(e.message);
}

// (App), event connect: a variable that is kept in the driver
if (args.connection === 'variables' && !ui.connection('variables').variable('visits')) {
  await ui.connection('variables').create('visits', { type: 'uint32_t', persistent: true });
}
```

`start` runs before the connection has opened, so wait for `connect` (with `args.connection`) before asking the driver.

## Extensions

An extension adds functions that scripts reach as `ui.ext.<name>`, and On click as `<name>.<function>`. Switch extensions on, and set them, in `Settings/Extensions`. VSCP Works has two: `cookies` and `security`.

### cookies: cookies and consent

When this is on, the user is asked once whether the interface may keep values. The banner has the buttons *Accept all*, *Only necessary* and *Choose*. *Choose* shows the categories: Necessary (always on), Preferences, and, if you ask for it, Statistics. The answer is kept in a cookie for the days you set (180 by default). You can set the banner's text, a link to your privacy policy, the button texts, and the position: bottom, top or center.

| Function | What it does |
| -------- | ------------ |
| `get(name)`, `list()` | Reads a cookie, or all of them |
| `set(name, value, days, category)` | Writes a cookie, only if the user agreed to `category` (default `preferences`). Gives `false` when it may not |
| `remove(name)` | Removes a cookie |
| `consent()` | The answer: `{necessary, preferences, statistics, time}`, or `null` before the user answered |
| `hasConsent(category)` | `true` when the user agreed |
| `accept([categories])`, `reject()` | Answers for the user, as the buttons do |
| `showBanner()` | Shows the banner again, for a "Cookie settings" button |
| `withdraw()` | Removes the answer and the kept variables, and asks again |

The `(App)` event `consent` runs when the user answers (`args.consent`).

```js
// Button "Cookie settings": On click "call a function", cookies.showBanner
// or, in a script:
ui.ext.cookies.showBanner();

// (App), event consent
if (args.consent.statistics) startCounting();
```

### security: users, roles and passwords

With this on, you can protect pages and widgets with roles:

* **Users**: one per line, as `name | roles | password hash`, for example `anna | admin, user | pbkdf2-sha256$20000$...`. To make the line, write the user, the roles and the password below the settings and click **Add user**. Only the hash is stored in the project, never the password. A user with the role `*` may open everything.
* **Pages that need a role**: one per line, as `page | roles`, for example `Settings | admin`. Opening such a page shows the login box first. After a good login the page opens.
* **Widgets that need a role**: one per line, as `widget | roles`. These widgets are hidden from everyone else.
* **Log in before anything is shown**: the login box comes first, and cannot be closed.
* **Ask for**: a user name and password, or only a PIN code (the PIN of any user logs that user in).
* **Log out after minutes without use**: 15 by default. 0 means never.
* **Wrong tries before a lock** and **Lock time**: 5 tries, then 60 seconds by default.
* **Stay logged in when the page is reloaded**: keeps the login in the browser tab until the tab is closed.

| Function | What it does |
| -------- | ------------ |
| `await login(user, password)`, `await login(pin)` | Logs in; gives `true` or `false` |
| `logout()` | Logs out. A page the user may no longer see is left |
| `user`, `roles`, `hasRole(role)` | Who is logged in |
| `canShow(page)` | Whether the user may open a page |
| `await require(role)` | `true` when the user has the role, after a login box if needed |
| `showLogin()` | Shows the login box |
| `await hash(password)` | Makes a password hash for the user list |

The events of `(App)` are `login` (`args.user`, `args.roles`), `logout` (`args.reason` is `idle` after the time without use), and `loginFailed`.

```js
// Button "reset counters", event click
if (!(await ui.ext.security.require('admin'))) return;
w.energy.reset();

// (App), event login
w.who.label = args.user;
```

**What this protects.** The security extension locks the interface in the browser. It does not protect the files of the web site or the connection. Someone who can load the pages can read the project, and someone who can reach the VSCP server can send events without the interface. Real protection comes from the login of the connection (VSCP daemon, MQTT broker or websocket server) and of the web server that serves the pages. Use https when the interface is reached over a network. The passwords are kept as PBKDF2-SHA256 hashes with a random salt, so they are not shown in the project file. A short PIN can still be guessed from its hash, so do not use it for anything that matters.

### Writing an extension

An extension is a JavaScript file that calls `VscpUI.extension`, and it is added like a custom widget (`Settings/Custom widgets`):

```js
VscpUI.extension('weather', {
  title: 'Weather service',
  description: 'The forecast from a web service',
  events: ['forecast'],                  // new (App) events
  settings: [
    { name: 'url', label: 'Address', type: 'text', default: 'https://example.com/api' },
    { name: 'minutes', label: 'Update every (minutes)', type: 'number', default: 30 },
  ],
  create(app, settings) {
    const get = async () => {
      const r = await fetch(settings.url);
      const data = await r.json();
      app.runScript(null, 'forecast', { value: data });
    };
    const t = setInterval(get, settings.minutes * 60000);
    get();
    return {
      update: get,                       // ui.ext.weather.update(), or On click "weather.update"
      destroy() { clearInterval(t); },
    };
  },
});
```

The settings are shown in `Settings/Extensions` and saved in the project. `app.guards.push(fn)` adds a check that runs before a page is shown: when `fn(page)` gives `false`, the page is not shown. The security extension works this way.
