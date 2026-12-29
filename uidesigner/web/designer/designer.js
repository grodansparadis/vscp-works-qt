/*
  VSCP UI designer

  The designer page: the project model, the widget sidebar, the canvas,
  the property panels, the code window (one script per object and event,
  chosen with two lists, as in Visual Basic) and saving and exporting.
  The design canvas itself is in design-mode.js (in the iframe).

  This file is part of VSCP Works (https://www.vscp.org)
  The MIT License (MIT)
  Copyright (c) 2000-2026 Ake Hedman, the VSCP project <info@vscp.org>
*/

(function () {
  'use strict';

  const U = VscpUI.util;
  const V = VscpUI.vscp;
  const $ = (s, el) => (el || document).querySelector(s);
  const $$ = (s, el) => Array.from((el || document).querySelectorAll(s));
  const esc = U.esc;

  const DEVICES = {
    phone: { w: 390, h: 844, label: 'Phone' },
    tablet: { w: 820, h: 1180, label: 'Tablet' },
    desktop: { w: 1440, h: 900, label: 'Desktop' },
  };
  const APP_EVENTS = ['start', 'timer', 'event', 'connect', 'disconnect', 'pageChange', 'mqtt', 'varChange', 'keyDown', 'keyUp', 'resize', 'visibility', 'network', 'error', 'unload'];
  const PAGE_EVENTS = ['load', 'show', 'hide', 'keyDown', 'keyUp', 'resize'];
  // The app events of the extensions the project has switched on
  const appEvents = () => {
    const extra = [];
    for (const [name, d] of Object.entries(VscpUI.extensions || {})) if (((S.project.extensions || {})[name] || {}).enabled) for (const e of d.events || []) if (!extra.includes(e)) extra.push(e);
    return APP_EVENTS.concat(extra);
  };
  const CATEGORIES = ['Layout', 'Display', 'Controls', 'Science', 'Logic', 'Custom', 'Other'];

  // ---------------------------------------------------------------------------
  // Storage: the VSCP Works server, or the browser when there is none
  // ---------------------------------------------------------------------------

  const api = {
    server: false,
    info: null,

    async call(method, path, body) {
      const opts = { method, headers: { 'X-VSCP-UI': '1' } };
      if (body !== undefined) {
        opts.headers['Content-Type'] = 'application/json';
        opts.body = typeof body === 'string' ? body : JSON.stringify(body);
      }
      const r = await fetch('/api/' + path, opts);
      const text = await r.text();
      let data = null;
      try {
        data = text ? JSON.parse(text) : null;
      } catch (e) {
        data = text;
      }
      if (!r.ok) throw new Error((data && data.error) || r.status + ' ' + r.statusText);
      return data;
    },

    async init() {
      try {
        this.info = await this.call('GET', 'info');
        this.server = true;
      } catch (e) {
        this.server = false;
      }
      return this.server;
    },

    async list() {
      if (this.server) return this.call('GET', 'projects');
      const out = [];
      for (let i = 0; i < localStorage.length; i++) {
        const k = localStorage.key(i);
        if (k.startsWith('vscpui-project:')) out.push({ name: k.slice(15), modified: '' });
      }
      return out.sort((a, b) => a.name.localeCompare(b.name));
    },

    async load(name) {
      if (this.server) return this.call('GET', 'projects/' + encodeURIComponent(name));
      const s = localStorage.getItem('vscpui-project:' + name);
      if (!s) throw new Error('No project ' + name);
      return JSON.parse(s);
    },

    async save(p) {
      const text = JSON.stringify(p, null, 1);
      if (this.server) return this.call('PUT', 'projects/' + encodeURIComponent(p.name), text);
      localStorage.setItem('vscpui-project:' + p.name, text);
      return { ok: true };
    },

    async remove(name) {
      if (this.server) return this.call('DELETE', 'projects/' + encodeURIComponent(name));
      localStorage.removeItem('vscpui-project:' + name);
      return { ok: true };
    },

    async events() {
      if (this.server) {
        try {
          const e = await this.call('GET', 'vscp/events');
          if (e && e.classes && e.classes.length) return e;
        } catch (err) {
          /* use the built-in list */
        }
      }
      return window.VSCP_EVENTS || { classes: [], types: {}, units: {} };
    },
  };

  // ---------------------------------------------------------------------------
  // State
  // ---------------------------------------------------------------------------

  const S = {
    project: null,
    pageId: null,
    selected: null,
    device: 'desktop',
    landscape: false,
    zoom: 'fit',
    mode: 'design',
    frame: null, // the canvas window
    dragType: null,
    undo: [],
    redo: [],
    dirty: false,
    saveTimer: null,
    events: { classes: [], types: {}, units: {} },
    clipboard: null,
  };
  window.VscpDesigner = S;

  const page = () => S.project.pages.find((p) => p.id === S.pageId) || S.project.pages[0];
  const allWidgets = () => S.project.pages.flatMap((p) => (p.widgets || []).map((w) => ({ w, p })));
  const findWidget = (id) => allWidgets().find((x) => x.w.id === id);
  const defOf = (w) => VscpUI.defs[w.type] || VscpUI.defs.unknown;

  function uniqueName(base) {
    const used = new Set(allWidgets().map((x) => x.w.name));
    let i = 1;
    while (used.has(base + i)) i++;
    return base + i;
  }

  function newId(prefix) {
    const ids = new Set(allWidgets().map((x) => x.w.id).concat(S.project.pages.map((p) => p.id)));
    let id;
    do id = U.uid(prefix);
    while (ids.has(id));
    return id;
  }

  function newProject(name) {
    return {
      format: VscpUI.FORMAT,
      name,
      title: name,
      created: new Date().toISOString(),
      theme: { mode: 'light' },
      layout: {},
      connections: [
        {
          name: 'vscp',
          type: 'ws2',
          url: 'ws://localhost:8884/ws2',
          user: 'admin',
          password: '',
          key: VscpUI.DEFAULT_KEY,
          askCredentials: true,
          autoConnect: true,
          default: true,
        },
      ],
      scripts: {},
      customWidgets: [],
      pages: [
        {
          id: 'home',
          name: 'Home',
          title: 'Home',
          icon: '',
          scripts: {},
          widgets: [
            { id: 'top', type: 'topbar', name: 'topBar', props: VscpUI.defaultProps(VscpUI.defs.topbar) },
          ],
        },
      ],
    };
  }

  // A small example to start from
  function exampleProject(name) {
    const P = (type, props) => Object.assign(VscpUI.defaultProps(VscpUI.defs[type]), props || {});
    const meas = (type, extra) => Object.assign({ mode: 'vscp', vscpClass: 10, vscpType: type, value: 'measurement' }, extra || {});
    const p = newProject(name);
    p.title = 'My home';
    p.theme = { mode: 'dark', primary: '#1f60c4' };
    p.scripts = { start: "ui.log('The interface has started');" };
    p.pages = [
      {
        id: 'home',
        name: 'Home',
        title: 'Home',
        icon: '🏠',
        scripts: {},
        widgets: [
          { id: 'w1', type: 'topbar', name: 'topBar', props: P('topbar') },
          { id: 'w2', type: 'gauge', name: 'temperature', props: P('gauge', { label: 'Indoor temperature', unit: '°C', min: 0, max: 40, stops: '0:#5794f2\n18:#73bf69\n26:#ff9830\n30:#f2495c', source: meas(6) }), layout: { desktop: { x: 0, y: 0, w: 3, h: 4 } } },
          { id: 'w3', type: 'gauge', name: 'humidity', props: P('gauge', { label: 'Humidity', gaugeType: 'half', unit: '%', source: meas(35) }), layout: { desktop: { x: 3, y: 0, w: 3, h: 4 } } },
          { id: 'w4', type: 'chart', name: 'tempChart', props: P('chart', { label: 'Temperature', series: [{ label: 'Indoor', color: '#73bf69', source: meas(6) }], unit: '°C' }), layout: { desktop: { x: 6, y: 0, w: 6, h: 5 } } },
          { id: 'w5', type: 'switch', name: 'livingRoom', props: P('switch', { label: 'Living room light', sendOn: { conn: '', vscpClass: 30, vscpType: 5, guid: '', data: '0, 1, 0' }, sendOff: { conn: '', vscpClass: 30, vscpType: 6, guid: '', data: '0, 1, 0' }, source: { mode: 'vscp', vscpClass: 20, zone: 1, value: 'onoff' } }), layout: { desktop: { x: 0, y: 4, w: 3, h: 1 } } },
          { id: 'w6', type: 'slider', name: 'dimmer', props: P('slider', { label: 'Dimmer', unit: '%', send: { conn: '', vscpClass: 30, vscpType: 22, guid: '', data: 'value, 1, 0' } }), layout: { desktop: { x: 3, y: 4, w: 3, h: 1 } } },
          { id: 'w7', type: 'label', name: 'maxTemp', props: P('label', { label: 'Highest today', unit: '°C', source: { mode: 'widget', widget: 'tempStats', output: 'max' } }), layout: { desktop: { x: 0, y: 5, w: 3, h: 1 } } },
          { id: 'w8', type: 'label', name: 'minTemp', props: P('label', { label: 'Lowest today', unit: '°C', source: { mode: 'widget', widget: 'tempStats', output: 'min' } }), layout: { desktop: { x: 3, y: 5, w: 3, h: 1 } } },
          { id: 'w9', type: 'stats', name: 'tempStats', props: P('stats', { samples: 10000, seconds: 86400, source: meas(6) }) },
          { id: 'w10', type: 'alarm', name: 'heatAlarm', props: P('alarm', { high: 30, hysteresis: 1, source: meas(6) }), scripts: { alarm: "ui.toast('It is hot: ' + value + ' °C', 'warn');" } },
          { id: 'w11', type: 'clock', name: 'clock', props: P('clock', {}), layout: { desktop: { x: 6, y: 5, w: 3, h: 2 } } },
          { id: 'w12', type: 'button', name: 'allOff', props: P('button', { text: 'All lights off', icon: '⏻', send: { conn: '', vscpClass: 30, vscpType: 41, guid: '', data: '0, 255, 255' }, confirm: 'Turn all lights off?' }), layout: { desktop: { x: 9, y: 5, w: 3, h: 1 } }, scripts: { click: "w.livingRoom.value = 0;\nui.toast('All lights off');" } },
          { id: 'w13', type: 'bottombar', name: 'bottomBar', props: P('bottombar', { left: 'VSCP' }) },
        ],
      },
      {
        id: 'map',
        name: 'Map',
        title: 'Where',
        icon: '🗺',
        scripts: {},
        widgets: [
          { id: 'w20', type: 'topbar', name: 'topBar2', props: P('topbar', { back: true }) },
          { id: 'w21', type: 'map', name: 'map', props: P('map', { markers: 'Home, 59.3293, 18.0686, Home' }), layout: { desktop: { x: 0, y: 0, w: 12, h: 10 } } },
        ],
      },
    ];
    return p;
  }

  // Upgrade and repair a loaded project
  function normalize(p) {
    p.format = p.format || VscpUI.FORMAT;
    p.theme = p.theme || {};
    p.layout = p.layout || {};
    p.connections = p.connections || [];
    p.scripts = p.scripts || {};
    p.customWidgets = p.customWidgets || [];
    p.pages = p.pages && p.pages.length ? p.pages : newProject(p.name || 'project').pages;
    for (const pg of p.pages) {
      pg.id = pg.id || U.uid('p');
      pg.name = pg.name || pg.id;
      pg.widgets = pg.widgets || [];
      pg.scripts = pg.scripts || {};
      for (const w of pg.widgets) {
        w.id = w.id || U.uid('w');
        w.name = w.name || w.id;
        w.props = w.props || {};
      }
    }
    return p;
  }

  // ---------------------------------------------------------------------------
  // Changes, undo and saving
  // ---------------------------------------------------------------------------

  function snapshot() {
    return JSON.stringify(S.project);
  }

  // Call before changing the project. 'key' merges quick changes of one
  // field into one undo step.
  let lastKey = null;
  let lastTime = 0;
  function willChange(key) {
    const now = Date.now();
    if (key && key === lastKey && now - lastTime < 1500) {
      lastTime = now;
      return;
    }
    lastKey = key || null;
    lastTime = now;
    S.undo.push(snapshot());
    if (S.undo.length > 200) S.undo.shift();
    S.redo = [];
  }

  function changed(what) {
    S.dirty = true;
    showSaveState();
    clearTimeout(S.saveTimer);
    S.saveTimer = setTimeout(save, 1200);
    updateUndoButtons();
    if (what === 'none') return;
    if (what && what.widget) {
      if (S.frame && S.mode === 'design') S.frame.VscpDesign.update(what.widget);
    } else if (what === 'layout') {
      if (S.frame && S.mode === 'design') S.frame.VscpDesign.relayout();
    } else {
      renderCanvas();
    }
    renderTray();
  }

  function restore(text) {
    S.project = JSON.parse(text);
    if (!page()) S.pageId = S.project.pages[0].id;
    if (S.selected && !findWidget(S.selected)) S.selected = null;
    lastKey = null;
    loadCustomWidgets();
    refreshAll();
    S.dirty = true;
    showSaveState();
    clearTimeout(S.saveTimer);
    S.saveTimer = setTimeout(save, 1200);
  }

  function undo() {
    if (!S.undo.length) return;
    S.redo.push(snapshot());
    restore(S.undo.pop());
  }

  function redo() {
    if (!S.redo.length) return;
    S.undo.push(snapshot());
    restore(S.redo.pop());
  }

  function updateUndoButtons() {
    $('[data-cmd=undo]').disabled = !S.undo.length;
    $('[data-cmd=redo]').disabled = !S.redo.length;
  }

  async function save() {
    clearTimeout(S.saveTimer);
    if (!S.project) return true;
    S.project.modified = new Date().toISOString();
    try {
      await api.save(S.project);
      S.dirty = false;
      localStorage.setItem('vscpui-designer:last', S.project.name);
      showSaveState();
      return true;
    } catch (e) {
      showSaveState('Not saved: ' + e.message);
      log('error', 'Saving: ' + e.message);
      return false;
    }
  }

  function showSaveState(err) {
    const el = $('#saveState');
    el.textContent = err || (S.dirty ? 'Not saved yet' : api.server ? 'Saved' : 'Saved in the browser');
    el.style.color = err ? '#ff8a80' : '';
  }

  // ---------------------------------------------------------------------------
  // Canvas
  // ---------------------------------------------------------------------------

  S.canvasReady = function (win) {
    S.frame = win;
    win.VscpDesign.host = canvasHost;
    if (!S.project) return;
    if (S.mode === 'run') win.VscpDesign.run(S.project, S.pageId);
    else renderCanvas();
  };

  const canvasHost = {
    select(id) {
      S.selected = id;
      renderProps();
      renderTray();
    },
    move(id, rect) {
      const x = findWidget(id);
      if (!x) return;
      willChange();
      materialize(x.p);
      x.w.layout[S.device] = rect;
      changed('layout');
      renderProps();
    },
    drop(type, rect) {
      addWidget(type, rect);
    },
    dblclick(id) {
      const x = findWidget(id);
      if (x) openCode({ kind: 'widget', id, event: defOf(x.w).defaultEvent || defOf(x.w).events[0] });
    },
    context(id, x, y) {
      const r = $('#canvas').getBoundingClientRect();
      const z = currentScale();
      contextMenu(id, r.left + x * z, r.top + y * z);
    },
    dragType() {
      return S.dragType;
    },
    key(e) {
      return handleKey(e);
    },
    log(level, msg) {
      log(level, msg);
    },
    event(ev) {
      if ($('#console').classList.contains('d-closed')) return;
      log('rx', '← ' + ev.conn + ' ' + ev.vscpClass + ':' + ev.vscpType + ' ' + ev.guid + ' [' + ev.data.join(',') + ']');
    },
    sent(ev) {
      log('tx', '→ ' + (ev.conn || 'default') + ' ' + ev.vscpClass + ':' + ev.vscpType + ' [' + (ev.data || []).join(',') + ']');
    },
  };

  // Give every widget of the page its own layout for the device, so that
  // moving one does not move the others
  function materialize(pg) {
    const s = VscpUI.layout.settings(S.project);
    const ws = pg.widgets.filter((w) => defOf(w).visual && !defOf(w).slot);
    const pos = VscpUI.layout.resolve(ws, S.device, s);
    for (const w of ws) {
      w.layout = w.layout || {};
      if (!w.layout[S.device] && pos[w.id]) w.layout[S.device] = Object.assign({}, pos[w.id]);
    }
  }

  function deviceSize() {
    const d = DEVICES[S.device];
    return S.landscape && S.device !== 'desktop' ? { w: d.h, h: d.w } : { w: d.w, h: d.h };
  }

  function currentScale() {
    const stage = $('#stage');
    const { w, h } = deviceSize();
    if (S.zoom !== 'fit') return Number(S.zoom);
    const pad = 48;
    return Math.min(1, (stage.clientWidth - pad) / w, (stage.clientHeight - pad) / h);
  }

  function sizeCanvas() {
    const { w, h } = deviceSize();
    const dev = $('#device');
    const frame = $('#canvas');
    frame.style.width = w + 'px';
    frame.style.height = h + 'px';
    const z = currentScale();
    dev.style.transform = 'scale(' + z + ')';
    dev.classList.toggle('d-desktop', S.device === 'desktop');
    const stage = $('#stage');
    const left = Math.max(24, (stage.clientWidth - w * z) / 2);
    dev.style.left = left + 'px';
    dev.style.top = '24px';
    // Room to scroll when zoomed in
    let spacer = $('#stageSpacer');
    if (!spacer) {
      spacer = document.createElement('div');
      spacer.id = 'stageSpacer';
      spacer.style.cssText = 'position:absolute;width:1px;height:1px;pointer-events:none';
      stage.appendChild(spacer);
    }
    spacer.style.left = left + w * z + 22 + 'px';
    spacer.style.top = 24 + h * z + 22 + 'px';
    for (const b of $$('[data-device]')) b.classList.toggle('d-on', b.dataset.device === S.device);
  }

  function effectiveDevice() {
    // A turned tablet is as wide as a small PC: use the layout its width gives
    const { w } = deviceSize();
    return VscpUI.layout.device(w, VscpUI.layout.settings(S.project));
  }

  function renderCanvas() {
    sizeCanvas();
    if (!S.frame || !S.frame.VscpDesign) return;
    if (S.mode === 'run') return;
    S.device = S.device; // the device chosen in the toolbar
    S.frame.VscpDesign.render(S.project, page().id, effectiveDevice(), S.selected);
  }

  function setDevice(d) {
    S.device = d;
    localStorage.setItem('vscpui-designer:device', d);
    if (S.mode === 'run') {
      sizeCanvas();
      return;
    }
    renderCanvas();
    renderProps();
  }

  // ---------------------------------------------------------------------------
  // Widget sidebar and the logic tray
  // ---------------------------------------------------------------------------

  // The category a widget is shown under (its colour in the designer)
  function catOf(d) {
    return d && CATEGORIES.includes(d.category) ? d.category : 'Other';
  }

  function renderPalette() {
    const pal = $('#palette');
    pal.innerHTML = '';
    const defs = Object.values(VscpUI.defs).filter((d) => d.type !== 'unknown');
    for (const cat of CATEGORIES) {
      const list = defs.filter((d) => (CATEGORIES.includes(d.category) ? d.category : 'Other') === cat);
      if (!list.length) continue;
      const head = U.el('div', 'd-pal-cat', pal);
      head.textContent = cat;
      head.dataset.cat = cat;
      const grid = U.el('div', 'd-pal-grid', pal);
      for (const d of list) {
        const it = U.el('div', 'd-pal-item', grid);
        it.dataset.cat = cat;
        it.tabIndex = 0;
        it.draggable = true;
        it.title = d.title + (d.description ? ': ' + d.description : '') + '\nDrag to the page, or click to add';
        it.setAttribute('role', 'button');
        it.setAttribute('aria-label', 'Add ' + d.title);
        it.innerHTML = (d.icon || VscpUI.icons.html) + '<span>' + esc(d.title) + '</span>';
        it.ondragstart = (e) => {
          S.dragType = d.type;
          e.dataTransfer.setData('text/plain', d.type);
          e.dataTransfer.effectAllowed = 'copy';
        };
        it.ondragend = () => (S.dragType = null);
        it.onclick = () => addWidget(d.type, null);
        it.onkeydown = (e) => {
          if (e.key === 'Enter' || e.key === ' ') {
            e.preventDefault();
            addWidget(d.type, null);
          }
        };
      }
    }
  }

  function renderTray() {
    const box = $('#trayItems');
    box.innerHTML = '';
    for (const w of page().widgets.filter((x) => !defOf(x).visual)) {
      const c = U.el('button', 'd-chip' + (w.id === S.selected ? ' d-sel' : ''), box);
      c.type = 'button';
      c.innerHTML = (defOf(w).icon || '') + esc(w.name);
      c.dataset.cat = catOf(defOf(w));
      c.title = defOf(w).title;
      c.onclick = () => select(w.id);
      c.ondblclick = () => openCode({ kind: 'widget', id: w.id, event: defOf(w).defaultEvent || defOf(w).events[0] });
      c.oncontextmenu = (e) => {
        e.preventDefault();
        select(w.id);
        contextMenu(w.id, e.clientX, e.clientY);
      };
    }
  }

  function addWidget(type, rect) {
    const def = VscpUI.defs[type];
    if (!def) return;
    const pg = page();
    if (def.slot && pg.widgets.some((w) => defOf(w).slot === def.slot)) {
      toast('The page already has a ' + def.title.toLowerCase() + '.');
      return;
    }
    willChange();
    const w = { id: newId('w'), type, name: uniqueName(type), props: VscpUI.defaultProps(def) };
    if (def.visual && !def.slot) {
      materialize(pg);
      const s = VscpUI.layout.settings(S.project);
      const cols = s.cols[effectiveDevice()];
      let r = rect;
      if (!r) {
        // First free place, reading order
        const occ = new Set();
        for (const o of pg.widgets) {
          const l = o.layout && o.layout[S.device];
          if (!l) continue;
          for (let y = l.y; y < l.y + l.h; y++) for (let x = l.x; x < l.x + l.w; x++) occ.add(y * 1000 + x);
        }
        const ww = Math.min(def.size.w, cols);
        const h = def.size.h;
        let found = null;
        for (let y = 0; !found; y++) {
          for (let x = 0; x + ww <= cols && !found; x++) {
            let ok = true;
            for (let yy = y; yy < y + h && ok; yy++) for (let xx = x; xx < x + ww && ok; xx++) if (occ.has(yy * 1000 + xx)) ok = false;
            if (ok) found = { x, y, w: ww, h };
          }
        }
        r = found;
      }
      w.layout = { [S.device]: r };
    }
    pg.widgets.push(w);
    S.selected = w.id;
    changed();
    renderProps();
    activateTab('props');
  }

  function deleteWidget(id) {
    const x = findWidget(id);
    if (!x) return;
    willChange();
    x.p.widgets = x.p.widgets.filter((w) => w.id !== id);
    if (S.selected === id) S.selected = null;
    changed();
    renderProps();
  }

  function duplicateWidget(id, cfg) {
    const src = cfg || (findWidget(id) && findWidget(id).w);
    if (!src) return;
    const def = defOf(src);
    if (def.slot && page().widgets.some((w) => defOf(w).slot === def.slot)) {
      toast('The page already has a ' + def.title.toLowerCase() + '.');
      return;
    }
    willChange();
    const w = U.clone(src);
    w.id = newId('w');
    w.name = uniqueName(src.name.replace(/\d+$/, '') || src.type);
    if (w.layout) for (const d of Object.keys(w.layout)) w.layout[d].y += w.layout[d].h;
    page().widgets.push(w);
    S.selected = w.id;
    changed();
    renderProps();
  }

  function select(id) {
    S.selected = id;
    if (S.frame && S.mode === 'design') S.frame.VscpDesign.select(id);
    renderProps();
    renderTray();
    activateTab('props');
  }

  function bringTo(id, front) {
    const x = findWidget(id);
    if (!x) return;
    willChange();
    const layers = x.p.widgets.map((w) => U.int(w.props.layer, 0));
    x.w.props.layer = front ? Math.max(...layers) + 1 : Math.min(...layers) - 1;
    changed({ widget: id });
    renderProps();
  }

  // ---------------------------------------------------------------------------
  // Side panels
  // ---------------------------------------------------------------------------

  function activateTab(name) {
    for (const b of $$('.d-tabs button')) b.classList.toggle('d-tab-on', b.dataset.tab === name);
    for (const p of $$('.d-panel')) p.hidden = p.id !== 'panel-' + name;
    if (name === 'pages') renderPages();
    if (name === 'conns') renderConns();
    if (name === 'props') renderProps();
  }

  function field(parent, label, input, hint, wide) {
    const f = U.el('div', 'd-field' + (wide ? ' d-field-wide' : ''), parent);
    const l = U.el('label', '', f);
    l.textContent = label;
    const id = U.uid('f');
    if (input.id === '') input.id = id;
    l.htmlFor = input.id;
    f.appendChild(input);
    if (hint) U.el('div', 'd-fieldhint', f).textContent = hint;
    return f;
  }

  function input(type, value, on, attrs) {
    const i = document.createElement(type === 'textarea' ? 'textarea' : 'input');
    if (type !== 'textarea') i.type = type;
    if (type === 'checkbox') i.checked = !!value;
    else i.value = value == null ? '' : value;
    Object.assign(i, attrs || {});
    i.addEventListener(type === 'checkbox' ? 'change' : 'input', () => on(type === 'checkbox' ? i.checked : i.value, i));
    return i;
  }

  function selectBox(options, value, on) {
    const s = document.createElement('select');
    for (const o of options) {
      const opt = document.createElement('option');
      if (typeof o === 'object') {
        opt.value = o.value;
        opt.textContent = o.label;
      } else {
        opt.value = o;
        opt.textContent = o;
      }
      s.appendChild(opt);
    }
    s.value = value == null ? '' : String(value);
    s.onchange = () => on(s.value, s);
    return s;
  }

  function colorInput(value, on) {
    const box = document.createElement('div');
    box.className = 'd-color';
    const c = U.el('input', '', box);
    c.type = 'color';
    const t = U.el('input', 'd-input', box);
    t.type = 'text';
    t.placeholder = 'default';
    t.value = value || '';
    const hex = /^#[0-9a-f]{6}$/i;
    c.value = hex.test(value || '') ? value : '#000000';
    c.oninput = () => {
      t.value = c.value;
      on(c.value);
    };
    t.oninput = () => {
      if (hex.test(t.value)) c.value = t.value;
      on(t.value);
    };
    box.id = '';
    return box;
  }

  // Editor for one property of a widget
  function propEditor(w, p, container) {
    const id = w.id;
    const set = (v, keyed) => {
      willChange(keyed ? 'prop:' + id + ':' + p.name : null);
      w.props[p.name] = v;
      changed({ widget: id });
    };
    const val = w.props[p.name];
    let el;
    switch (p.type) {
      case 'bool':
        el = input('checkbox', val, (v) => set(v));
        break;
      case 'number':
        el = input('number', val, (v) => set(v === '' ? '' : Number(v), true));
        break;
      case 'textarea':
        el = input('textarea', val, (v) => set(v, true), { rows: 3 });
        break;
      case 'select':
        el = selectBox(p.options, val, (v) => set(v));
        break;
      case 'color':
        el = colorInput(val, (v) => set(v, true));
        break;
      case 'source':
        el = document.createElement('button');
        el.type = 'button';
        el.className = 'd-btn d-summary';
        el.textContent = sourceSummary(val);
        el.title = 'Where the data comes from';
        el.onclick = () =>
          editSource(val, (v) => {
            set(v);
            renderProps();
          });
        break;
      case 'event':
        el = document.createElement('button');
        el.type = 'button';
        el.className = 'd-btn d-summary';
        el.textContent = eventSummary(val);
        el.title = 'The VSCP event that is sent';
        el.onclick = () =>
          editEvent(val, (v) => {
            set(v);
            renderProps();
          });
        break;
      case 'series':
        el = document.createElement('div');
        renderSeries(el, w, p);
        break;
      default:
        el = input('text', val, (v) => set(v, true));
    }
    const wide = p.type === 'textarea' || p.type === 'series';
    field(container, p.label || p.name, el, p.hint, wide);
  }

  function renderSeries(box, w, p) {
    box.innerHTML = '';
    const list = w.props[p.name] || (w.props[p.name] = []);
    list.forEach((sr, i) => {
      const row = U.el('div', 'd-list-item', box);
      row.style.cursor = 'default';
      const c = colorInput(sr.color, (v) => {
        willChange('series:' + w.id + i);
        sr.color = v;
        changed({ widget: w.id });
      });
      c.style.flex = 'none';
      c.querySelector('.d-input').style.width = '0';
      c.querySelector('.d-input').style.display = 'none';
      row.appendChild(c);
      const l = input('text', sr.label, (v) => {
        willChange('series:' + w.id + i);
        sr.label = v;
        changed({ widget: w.id });
      });
      l.className = 'd-input';
      row.appendChild(l);
      const src = U.el('button', 'd-btn d-btn-small', row);
      src.type = 'button';
      src.textContent = sr.source ? 'Data ✓' : 'Data…';
      src.title = sourceSummary(sr.source);
      src.onclick = () =>
        editSource(sr.source, (v) => {
          willChange();
          sr.source = v;
          changed({ widget: w.id });
          renderProps();
        });
      const del = U.el('button', 'd-btn d-btn-small d-btn-danger', row);
      del.type = 'button';
      del.textContent = '×';
      del.title = 'Remove the series';
      del.onclick = () => {
        willChange();
        list.splice(i, 1);
        changed({ widget: w.id });
        renderProps();
      };
    });
    const add = U.el('button', 'd-btn d-btn-small', box);
    add.type = 'button';
    add.textContent = 'Add a series';
    add.onclick = () => {
      willChange();
      list.push({ label: 'Series ' + (list.length + 1), color: ['#5794f2', '#73bf69', '#f2cc0c', '#ff9830', '#f2495c', '#b877d9'][list.length % 6], source: null });
      changed({ widget: w.id });
      renderProps();
    };
  }

  function renderProps() {
    const box = $('#panel-props');
    box.innerHTML = '';
    const x = S.selected && findWidget(S.selected);
    if (!x) return renderPageProps(box);
    const w = x.w;
    const def = defOf(w);
    const head = U.el('div', 'd-panel-head', box);
    head.dataset.cat = catOf(def);
    head.innerHTML = (def.icon || '') + '<h3>' + esc(def.title) + '</h3>';
    const code = U.el('button', 'd-btn d-btn-small', head);
    code.textContent = 'Code…';
    code.title = 'Event scripts of this widget (double-click the widget)';
    code.onclick = () => openCode({ kind: 'widget', id: w.id, event: def.defaultEvent || def.events[0] });

    const name = input('text', w.name, (v, el) => {
      const ok = /^[A-Za-z_$][\w$]*$/.test(v) && !allWidgets().some((o) => o.w.name === v && o.w.id !== w.id);
      el.style.borderColor = ok ? '' : '#c62828';
      el.title = ok ? '' : 'A name starts with a letter, has only letters, digits and _, and is not used by another widget';
      if (!ok) return;
      willChange('name:' + w.id);
      renameInScripts(w.name, v);
      w.name = v;
      changed({ widget: w.id });
      renderTray();
    });
    field(box, 'Name', name, 'Scripts use it: w.' + w.name);

    // Properties by group
    const groups = new Map();
    for (const p of def.allProps) {
      const g = p.group || 'General';
      if (!groups.has(g)) groups.set(g, []);
      groups.get(g).push(p);
    }
    const order = ['General', 'Data', 'Send', 'Map', 'Axes', 'Appearance', 'Behaviour'];
    const names = Array.from(groups.keys()).sort((a, b) => (order.indexOf(a) + 99) % 99 - ((order.indexOf(b) + 99) % 99));
    const openState = (S.openGroups = S.openGroups || { General: true, Data: true, Send: true, Map: true, Layout: true });
    for (const g of names) {
      const sec = U.el('details', 'd-sec', box);
      sec.dataset.group = g;
      sec.open = openState[g] !== undefined ? openState[g] : false;
      sec.ontoggle = () => (openState[g] = sec.open);
      U.el('summary', '', sec).textContent = g;
      for (const p of groups.get(g)) propEditor(w, p, sec);
    }

    // Place on the grid for this screen
    if (def.visual && !def.slot) {
      const sec = U.el('details', 'd-sec', box);
      sec.dataset.group = 'Layout';
      sec.open = openState.Layout !== false;
      sec.ontoggle = () => (openState.Layout = sec.open);
      U.el('summary', '', sec).textContent = 'Place on the ' + DEVICES[S.device].label.toLowerCase() + ' grid';
      const s = VscpUI.layout.settings(S.project);
      const pos = VscpUI.layout.resolve(x.p.widgets.filter((o) => defOf(o).visual && !defOf(o).slot), S.device, s)[w.id] || { x: 0, y: 0, w: 1, h: 1 };
      const own = w.layout && w.layout[S.device];
      const row = U.el('div', 'd-row', sec);
      for (const k of ['x', 'y', 'w', 'h']) {
        const i = input('number', pos[k], (v) => {
          const n = U.int(v, null);
          if (n == null) return;
          willChange('layout:' + w.id + k);
          materialize(x.p);
          w.layout[S.device][k] = n;
          changed('layout');
        });
        i.className = 'd-input';
        i.style.width = '62px';
        i.min = k === 'w' || k === 'h' ? 1 : 0;
        const l = U.el('label', 'd-hint', row);
        l.textContent = { x: 'Column', y: 'Row', w: 'Width', h: 'Height' }[k];
        l.appendChild(document.createElement('br'));
        l.appendChild(i);
      }
      const note = U.el('div', 'd-hint', sec);
      note.style.marginTop = '6px';
      note.textContent = own
        ? 'This widget has its own place on this screen.'
        : 'Placed automatically from the layout of another screen. Move it to give it its own place.';
      if (own && Object.keys(w.layout).length > 1) {
        const b = U.el('button', 'd-btn d-btn-small', sec);
        b.textContent = 'Place automatically on this screen';
        b.onclick = () => {
          willChange();
          delete w.layout[S.device];
          changed('layout');
          renderProps();
        };
      }
    }

    const foot = U.el('div', 'd-row', box);
    foot.style.marginTop = '14px';
    const dup = U.el('button', 'd-btn', foot);
    dup.textContent = 'Duplicate';
    dup.onclick = () => duplicateWidget(w.id);
    const del = U.el('button', 'd-btn d-btn-danger', foot);
    del.textContent = 'Delete';
    del.onclick = () => deleteWidget(w.id);
  }

  function renderPageProps(box) {
    const pg = page();
    const head = U.el('div', 'd-panel-head', box);
    head.innerHTML = '<h3>Page: ' + esc(pg.name) + '</h3>';
    const code = U.el('button', 'd-btn d-btn-small', head);
    code.textContent = 'Code…';
    code.onclick = () => openCode({ kind: 'page', id: pg.id, event: 'show' });
    U.el('p', 'd-hint', box).textContent = 'Select a widget on the page to see its properties. Drag widgets from the sidebar to the page.';
    pageFields(box, pg);
  }

  function pageFields(box, pg) {
    const set = (k, v, keyed, what) => {
      willChange(keyed ? 'page:' + pg.id + k : null);
      pg[k] = v;
      changed(what);
      renderPageSelect();
    };
    field(box, 'Name (in the address)', input('text', pg.name, (v) => set('name', v, true, 'none')), '#/' + U.slug(pg.name));
    field(box, 'Title', input('text', pg.title, (v) => set('title', v, true)));
    field(box, 'Icon in the menu', input('text', pg.icon, (v) => set('icon', v, true, 'none'), { placeholder: 'an emoji or character' }));
    field(box, 'In the menu', input('checkbox', pg.showInNav !== false, (v) => set('showInNav', v, false, 'none')));
    field(box, 'Background', colorInput(pg.background, (v) => set('background', v, true)));
    field(
      box,
      'Start page',
      input('checkbox', (S.project.startPage || S.project.pages[0].id) === pg.id, (v) => {
        willChange();
        S.project.startPage = v ? pg.id : S.project.pages[0].id;
        changed('none');
      })
    );
  }

  function renderPageSelect() {
    const s = $('#pageSelect');
    s.innerHTML = '';
    for (const p of S.project.pages) {
      const o = U.el('option', '', s);
      o.value = p.id;
      o.textContent = p.name;
    }
    s.value = page().id;
  }

  function showPageById(id) {
    S.pageId = id;
    S.selected = null;
    renderPageSelect();
    if (S.mode === 'run') S.frame && S.frame.VscpDesign.app && S.frame.VscpDesign.app.showPage(id);
    else renderCanvas();
    renderProps();
    renderTray();
    if (!$('#panel-pages').hidden) renderPages();
  }

  function renderPages() {
    const box = $('#panel-pages');
    box.innerHTML = '';
    const list = U.el('div', 'd-list', box);
    S.project.pages.forEach((p, i) => {
      const it = U.el('div', 'd-list-item' + (p.id === page().id ? ' d-sel' : ''), list);
      it.innerHTML = '<span>' + esc(p.icon || '📄') + '</span><span class="d-grow">' + esc(p.name) + '</span>';
      if ((S.project.startPage || S.project.pages[0].id) === p.id) it.insertAdjacentHTML('beforeend', '<span class="d-badge">start</span>');
      it.onclick = () => showPageById(p.id);
      const btn = (t, title, fn, disabled) => {
        const b = U.el('button', 'd-btn d-btn-small', it);
        b.textContent = t;
        b.title = title;
        b.disabled = !!disabled;
        b.onclick = (e) => {
          e.stopPropagation();
          fn();
        };
      };
      btn('↑', 'Move up', () => movePage(i, -1), i === 0);
      btn('↓', 'Move down', () => movePage(i, 1), i === S.project.pages.length - 1);
    });
    const row = U.el('div', 'd-row', box);
    const add = U.el('button', 'd-btn', row);
    add.textContent = 'Add a page';
    add.onclick = addPage;
    const dup = U.el('button', 'd-btn', row);
    dup.textContent = 'Duplicate';
    dup.onclick = () => duplicatePage(page().id);
    const del = U.el('button', 'd-btn d-btn-danger', row);
    del.textContent = 'Delete';
    del.disabled = S.project.pages.length < 2;
    del.onclick = () => {
      if (!confirm('Delete the page ' + page().name + ' and its widgets?')) return;
      willChange();
      const id = page().id;
      S.project.pages = S.project.pages.filter((p) => p.id !== id);
      if (S.project.startPage === id) delete S.project.startPage;
      S.pageId = S.project.pages[0].id;
      S.selected = null;
      changed();
      refreshAll();
    };
    const sec = U.el('details', 'd-sec', box);
    sec.open = true;
    U.el('summary', '', sec).textContent = 'This page';
    pageFields(sec, page());
  }

  function movePage(i, d) {
    willChange();
    const ps = S.project.pages;
    [ps[i], ps[i + d]] = [ps[i + d], ps[i]];
    changed('none');
    renderPageSelect();
    renderPages();
  }

  function addPage() {
    willChange();
    const n = S.project.pages.length + 1;
    let name = 'Page' + n;
    while (S.project.pages.some((p) => p.name === name)) name += 'x';
    const id = newId('p');
    S.project.pages.push({
      id,
      name,
      title: name,
      icon: '',
      scripts: {},
      widgets: [{ id: newId('w'), type: 'topbar', name: uniqueName('topBar'), props: VscpUI.defaultProps(VscpUI.defs.topbar) }],
    });
    changed('none');
    showPageById(id);
    activateTab('pages');
  }

  function duplicatePage(id) {
    const src = S.project.pages.find((p) => p.id === id);
    if (!src) return;
    willChange();
    const p = U.clone(src);
    p.id = newId('p');
    p.name = src.name + ' copy';
    p.title = (src.title || src.name) + ' copy';
    for (const w of p.widgets) {
      w.id = newId('w');
      w.name = uniqueName(w.name.replace(/\d+$/, '') || w.type);
    }
    S.project.pages.push(p);
    changed('none');
    showPageById(p.id);
  }

  // ---- connections panel

  function renderConns() {
    const box = $('#panel-conns');
    box.innerHTML = '';
    U.el('p', 'd-hint', box).textContent =
      'The interface gets and sends VSCP events on these connections: the VSCP websocket interfaces ws1 and ws2, or an MQTT broker with websockets. A variable connection gets and sets the variables of the VSCP variable driver (vscpl2drv-variable) as variables of the interface.';
    const list = U.el('div', 'd-list', box);
    S.project.connections.forEach((c, i) => {
      const it = U.el('div', 'd-list-item' + (S.connSel === i ? ' d-sel' : ''), list);
      const st = S.mode === 'run' && S.frame && S.frame.VscpDesign.app && S.frame.VscpDesign.app.conns[c.name];
      it.innerHTML =
        '<span class="d-dot ' + (st ? 'd-dot-' + st.state : '') + '"></span><span class="d-grow">' + esc(c.name) + '</span><span class="d-badge">' + esc(c.type) + '</span>' + (c.default ? '<span class="d-badge">default</span>' : '');
      it.onclick = () => {
        S.connSel = i;
        renderConns();
      };
    });
    const row = U.el('div', 'd-row', box);
    for (const t of ['ws2', 'ws1', 'mqtt', 'variable']) {
      const b = U.el('button', 'd-btn', row);
      b.textContent = 'Add ' + (t === 'variable' ? 'variable driver' : t);
      b.onclick = () => {
        willChange();
        let name = t === 'mqtt' ? 'broker' : t === 'variable' ? 'variables' : 'vscp';
        let n = 1;
        while (S.project.connections.some((c) => c.name === (n > 1 ? name + n : name))) n++;
        if (n > 1) name += n;
        const c = { name, type: t, url: '', user: '', password: '', autoConnect: true, default: !S.project.connections.length };
        if (t === 'mqtt') Object.assign(c, { url: 'ws://localhost:9001', subscribe: 'vscp/#', publish: 'vscp/{{guid}}/{{class}}/{{type}}' });
        else if (t === 'variable') Object.assign(c, { url: 'ws://localhost:8885/variables', token: '', mirror: false, prefix: '', default: false });
        else Object.assign(c, { url: 'ws://localhost:8884/' + t, user: 'admin', key: VscpUI.DEFAULT_KEY, askCredentials: true });
        S.project.connections.push(c);
        S.connSel = S.project.connections.length - 1;
        changed('none');
        renderConns();
      };
    }
    const c = S.project.connections[S.connSel];
    if (!c) return;
    const sec = U.el('details', 'd-sec', box);
    sec.open = true;
    U.el('summary', '', sec).textContent = 'Connection ' + c.name;
    connFields(sec, c);
  }

  function connFields(box, c) {
    const set = (k, v, keyed) => {
      willChange(keyed ? 'conn:' + c.name + k : null);
      c[k] = v;
      changed('none');
    };
    field(
      box,
      'Name',
      input('text', c.name, (v) => {
        if (!v || S.project.connections.some((o) => o !== c && o.name === v)) return;
        const old = c.name;
        set('name', v, true);
        // Data sources and events that name the connection follow it, and the variables linked to it
        for (const { w } of allWidgets()) {
          for (const k of Object.keys(w.props)) {
            const pv = w.props[k];
            if (pv && typeof pv === 'object' && pv.conn === old) pv.conn = v;
          }
        }
        for (const d of S.project.variables || []) if (d && d.conn === old) d.conn = v;
      })
    );
    field(box, 'Type', selectBox([{ value: 'ws2', label: 'ws2 (JSON websocket)' }, { value: 'ws1', label: 'ws1 (text websocket)' }, { value: 'mqtt', label: 'MQTT over websocket' }, { value: 'variable', label: 'variable (vscpl2drv-variable)' }], c.type, (v) => {
      set('type', v);
      renderConns();
    }));
    const isVar = c.type === 'variable';
    field(box, 'URL', input('text', c.url, (v) => set('url', v, true), { placeholder: c.type === 'mqtt' ? 'ws://host:9001' : isVar ? 'ws://host:8885/variables' : 'ws://host:8884/' + c.type }), 'Use wss:// when the page is served over https');
    if (isVar) field(box, 'Token', input('password', c.token, (v) => set('token', v, true), { autocomplete: 'new-password' }), 'The websocket token of the driver, if it has one. Sent in the URL and stored in the exported web site.');
    field(box, 'User name', input('text', c.user, (v) => set('user', v, true)));
    field(box, 'Ask for the login', input('checkbox', c.askCredentials, (v) => set('askCredentials', v)), 'The password is then not stored in the web site: the user gives it once per browser session.');
    field(box, 'Password', input('password', c.password, (v) => set('password', v, true), { autocomplete: 'new-password' }), 'Stored in the exported web site, readable by anyone who can open it.');
    if (c.type !== 'mqtt' && !isVar) field(box, 'VSCP key (32 hex)', input('text', c.key, (v) => set('key', v, true), { placeholder: VscpUI.DEFAULT_KEY }), 'The key-file of the websocket server');
    if (isVar) {
      U.el('p', 'd-hint', box).innerHTML =
        'Link variables of the interface to variables of the driver under <b>Project &gt; Variables</b>: widgets that show such a variable show the driver\'s value as it changes, and a value they set is written to the driver. Without a users file in the driver, leave the user name empty.';
      field(box, 'All driver variables', input('checkbox', !!c.mirror, (v) => {
        set('mirror', v);
        renderConns();
      }), 'Every variable of the driver is also a variable of the interface, as prefix + name (characters other than letters, digits and _ become _)');
      if (c.mirror) field(box, 'Name prefix', input('text', c.prefix, (v) => set('prefix', v.replace(/[^\w$]/g, '_'), true), { placeholder: 'drv_' }));
    }
    if (c.type === 'mqtt') {
      field(box, 'Subscribe to', input('textarea', Array.isArray(c.subscribe) ? c.subscribe.join('\n') : c.subscribe, (v) => set('subscribe', v, true), { rows: 2 }), 'One topic per line; + and # work', true);
      field(box, 'Publish on', input('text', c.publish, (v) => set('publish', v, true)), '{{guid}}, {{class}}, {{type}}, {{nickname}} and {{index}} are filled in');
      field(box, 'Client id', input('text', c.clientId, (v) => set('clientId', v, true), { placeholder: 'random' }));
      field(box, 'QoS', selectBox(['0', '1'], String(c.qos || 0), (v) => set('qos', Number(v))));
      field(box, 'Retain published', input('checkbox', c.retain, (v) => set('retain', v)));
    }
    if (!isVar) field(box, 'GUID of sent events', input('text', c.guid, (v) => set('guid', v, true), { placeholder: 'empty: the server fills in its own' }));
    field(box, 'Connect at start', input('checkbox', c.autoConnect !== false, (v) => set('autoConnect', v)));
    if (!isVar) {
      field(box, 'Default for sending', input('checkbox', !!c.default, (v) => {
        willChange();
        for (const o of S.project.connections) o.default = false;
        c.default = v;
        changed('none');
        renderConns();
      }));
    }
    const row = U.el('div', 'd-row', box);
    row.style.marginTop = '10px';
    const del = U.el('button', 'd-btn d-btn-danger', row);
    del.textContent = 'Remove the connection';
    del.onclick = () => {
      willChange();
      S.project.connections = S.project.connections.filter((o) => o !== c);
      S.connSel = null;
      changed('none');
      renderConns();
    };
  }

  // ---------------------------------------------------------------------------
  // VSCP class and type names
  // ---------------------------------------------------------------------------

  const ev = {
    className(c) {
      const hit = S.events.classes.find((x) => x[0] === Number(c));
      return hit ? hit[1] : '';
    },
    typeName(c, t) {
      const list = S.events.types[String(c)] || S.events.types[String(Number(c) % 512)] || [];
      const hit = list.find((x) => x[0] === Number(t));
      return hit ? hit[1] : '';
    },
    types(c) {
      return S.events.types[String(c)] || (Number(c) >= 512 && Number(c) < 1024 ? S.events.types[String(Number(c) - 512)] : null) || [];
    },
    units(c, t) {
      const lc = Number(c) >= 512 && Number(c) < 1024 ? Number(c) - 512 : Number(c);
      return S.events.units[lc + ':' + t] || S.events.units[10 + ':' + t] || [];
    },
  };

  function sourceSummary(s) {
    if (!s || !s.mode || s.mode === 'none') return 'No data';
    if (s.mode === 'widget') return 'Output ' + (s.output || 'value') + ' of ' + (s.widget || '?');
    if (s.mode === 'var') return 'Variable ' + (s.name || '?');
    const parts = [];
    if (s.vscpClass !== '' && s.vscpClass != null) {
      const cn = ev.className(s.vscpClass).replace(/^CLASS[12]\./, '');
      parts.push(cn || 'class ' + s.vscpClass);
      if (s.vscpType !== '' && s.vscpType != null) parts.push(ev.typeName(s.vscpClass, s.vscpType) || 'type ' + s.vscpType);
    } else parts.push('Any event');
    for (const k of ['index', 'zone', 'subzone']) if (s[k] !== '' && s[k] != null) parts.push(k + ' ' + s[k]);
    if (s.guid) parts.push('from ' + s.guid.slice(-11));
    return parts.join(' · ');
  }

  function eventSummary(t) {
    if (!t || t.vscpClass === '' || t.vscpClass == null) return 'No event';
    const cn = ev.className(t.vscpClass).replace(/^CLASS[12]\./, '') || 'class ' + t.vscpClass;
    return cn + ' · ' + (ev.typeName(t.vscpClass, t.vscpType) || 'type ' + t.vscpType) + (t.data ? ' [' + t.data + ']' : '');
  }

  // Class and type pickers: a list with the names, or a number
  function classPicker(value, on) {
    const s = document.createElement('select');
    s.innerHTML = '<option value="">Any class</option>' + S.events.classes.map((c) => '<option value="' + c[0] + '">' + c[0] + ' ' + esc(c[1]) + '</option>').join('');
    if (value !== '' && value != null && !S.events.classes.some((c) => c[0] === Number(value))) s.insertAdjacentHTML('beforeend', '<option value="' + Number(value) + '">' + Number(value) + '</option>');
    s.value = value == null ? '' : String(value);
    s.onchange = () => on(s.value === '' ? '' : Number(s.value));
    return s;
  }

  function typePicker(cls, value, on) {
    const s = document.createElement('select');
    const list = ev.types(cls);
    s.innerHTML = '<option value="">Any type</option>' + list.map((t) => '<option value="' + t[0] + '">' + t[0] + ' ' + esc(t[1]) + '</option>').join('');
    if (value !== '' && value != null && !list.some((t) => t[0] === Number(value))) s.insertAdjacentHTML('beforeend', '<option value="' + Number(value) + '">' + Number(value) + '</option>');
    s.value = value == null ? '' : String(value);
    s.onchange = () => on(s.value === '' ? '' : Number(s.value));
    return s;
  }

  // ---------------------------------------------------------------------------
  // Dialogs
  // ---------------------------------------------------------------------------

  function dialog(title, opts) {
    opts = opts || {};
    const ov = U.el('div', 'd-overlay', $('#dialogs'));
    const d = U.el('div', 'd-dialog' + (opts.wide ? ' d-dialog-wide' : ''), ov);
    d.setAttribute('role', 'dialog');
    d.setAttribute('aria-modal', 'true');
    d.setAttribute('aria-label', title);
    const head = U.el('div', 'd-dialog-head', d);
    U.el('h2', '', head).textContent = title;
    const x = U.el('button', 'd-x', head);
    x.innerHTML = '×';
    x.setAttribute('aria-label', 'Close');
    const body = U.el('div', 'd-dialog-body', d);
    const foot = U.el('div', 'd-dialog-foot', d);
    const close = () => {
      ov.remove();
      document.removeEventListener('keydown', onKey, true);
      if (opts.onClose) opts.onClose();
    };
    const onKey = (e) => {
      if (e.key === 'Escape') {
        e.stopPropagation();
        close();
      }
    };
    document.addEventListener('keydown', onKey, true);
    x.onclick = close;
    ov.addEventListener('mousedown', (e) => {
      if (e.target === ov && !opts.modal) close();
    });
    const button = (text, fn, cls) => {
      const b = U.el('button', 'd-btn ' + (cls || ''), foot);
      b.type = 'button';
      b.textContent = text;
      b.onclick = fn;
      return b;
    };
    return { body, foot, close, button, el: d };
  }

  // ---- data source

  function editSource(src, done) {
    const s = Object.assign({ mode: 'none' }, U.clone(src) || {});
    const dlg = dialog('Data source');
    const draw = () => {
      const b = dlg.body;
      b.innerHTML = '';
      field(
        b,
        'Data from',
        selectBox(
          [
            { value: 'none', label: 'Nothing' },
            { value: 'vscp', label: 'VSCP events' },
            { value: 'widget', label: 'An output of another widget' },
            { value: 'var', label: 'A variable (ui.vars)' },
          ],
          s.mode,
          (v) => {
            s.mode = v;
            if (v === 'vscp' && !s.value) s.value = 'measurement';
            draw();
          }
        )
      );
      if (s.mode === 'vscp') {
        field(b, 'Connection', selectBox([{ value: '', label: 'Any' }].concat(S.project.connections.map((c) => ({ value: c.name, label: c.name }))), s.conn || '', (v) => (s.conn = v)));
        field(b, 'Class', classPicker(s.vscpClass, (v) => {
          s.vscpClass = v;
          s.vscpType = '';
          draw();
        }));
        if (s.vscpClass !== '' && s.vscpClass != null) field(b, 'Type', typePicker(s.vscpClass, s.vscpType, (v) => {
          s.vscpType = v;
          draw();
        }));
        field(b, 'From GUID', input('text', s.guid, (v) => (s.guid = v.trim()), { placeholder: 'any' }));
        const row = U.el('div', 'd-row', b);
        for (const [k, label] of [['index', 'Sensor index'], ['zone', 'Zone'], ['subzone', 'Subzone']]) {
          const l = U.el('label', 'd-hint', row);
          l.textContent = label;
          l.appendChild(document.createElement('br'));
          const i = input('number', s[k], (v) => (s[k] = v === '' ? '' : Number(v)), { placeholder: 'any', min: 0, max: 255 });
          i.className = 'd-input';
          i.style.width = '90px';
          l.appendChild(i);
        }
        const units = s.vscpType !== '' && s.vscpType != null ? ev.units(s.vscpClass, s.vscpType) : [];
        if (units.length)
          field(b, 'Unit', selectBox([{ value: '', label: 'Any' }].concat(units.map((u) => ({ value: u[0], label: u[0] + ': ' + (u[1] || u[2]) + (u[2] && u[1] ? ' (' + u[2] + ')' : '') }))), s.unit == null ? '' : String(s.unit), (v) => (s.unit = v === '' ? '' : Number(v))));
        else field(b, 'Unit', input('number', s.unit, (v) => (s.unit = v === '' ? '' : Number(v)), { placeholder: 'any', min: 0, max: 255 }));
        field(
          b,
          'Value',
          selectBox(
            [
              { value: 'measurement', label: 'The measurement value' },
              { value: 'onoff', label: 'On/off: 1 for ON or TURNON, 0 for OFF or TURNOFF' },
              { value: 'byte', label: 'One data byte' },
              { value: 'data', label: 'All data bytes' },
              { value: 'type', label: 'The event type' },
              { value: 'event', label: 'The whole event' },
              { value: 'expr', label: 'An expression' },
            ],
            s.value || 'measurement',
            (v) => {
              s.value = v;
              draw();
            }
          )
        );
        if (s.value === 'byte') field(b, 'Data byte (from 0)', input('number', s.byte || 0, (v) => (s.byte = Number(v)), { min: 0 }), 'For Level I events sent over Level II, counted after the 16 GUID bytes');
        if (s.value === 'expr')
          field(b, 'Expression', input('textarea', s.expr || 'm ? m.value * 1000 : undefined', (v) => (s.expr = v), { rows: 2 }), 'JavaScript with event, data (the bytes) and m (the measurement); undefined is ignored', true);
        U.el('p', 'd-hint', b).textContent = 'Empty fields match any value. Measurements of Level II (classes 1040 and 1060) and of Level I over Level II (512 and up) are understood too.';
      } else if (s.mode === 'var') {
        const names = (S.project.variables || []).map((v) => v.name).filter(Boolean);
        const list = U.el('datalist', '', b);
        list.id = 'd-var-names';
        for (const n of names) U.el('option', '', list).value = n;
        const i = input('text', s.name || '', (v) => (s.name = v.trim()), { placeholder: 'name' });
        i.setAttribute('list', 'd-var-names');
        field(b, 'Variable', i, 'The widget shows the variable and follows its changes. Declare variables in Project settings, Variables, or set them in scripts (ui.vars.name = ...)');
      } else if (s.mode === 'widget') {
        const ws = allWidgets()
          .map((x) => x.w)
          .filter((w) => (defOf(w).outputs || []).length);
        field(b, 'Widget', selectBox([{ value: '', label: '(choose)' }].concat(ws.map((w) => ({ value: w.name, label: w.name + ' (' + defOf(w).title + ')' }))), s.widget || '', (v) => {
          s.widget = v;
          s.output = '';
          draw();
        }));
        const w = ws.find((x) => x.name === s.widget);
        if (w) field(b, 'Output', selectBox(defOf(w).outputs, s.output || defOf(w).outputs[0], (v) => (s.output = v)));
        if (w && !s.output) s.output = defOf(w).outputs[0];
        if (!ws.length) U.el('p', 'd-hint', b).textContent = 'No widget has outputs yet. Logic widgets (statistics, alarm, calculation, timer, variable) and controls such as sliders have them.';
      }
    };
    draw();
    dlg.button('Cancel', dlg.close);
    dlg.button(
      'OK',
      () => {
        dlg.close();
        if (s.mode === 'none') return done(null);
        if (s.mode === 'widget') return done({ mode: 'widget', widget: s.widget, output: s.output || 'value' });
        if (s.mode === 'var') return done(s.name ? { mode: 'var', name: s.name } : null);
        const out = { mode: 'vscp' };
        for (const k of ['conn', 'vscpClass', 'vscpType', 'guid', 'index', 'zone', 'subzone', 'unit', 'value', 'byte', 'expr']) if (s[k] !== undefined && s[k] !== '') out[k] = s[k];
        done(out);
      },
      'd-btn-primary'
    );
  }

  // ---- event to send

  const PRESETS = [
    { label: 'Turn on (CONTROL TURNON)', t: { vscpClass: 30, vscpType: 5, data: '0, zone, subzone' } },
    { label: 'Turn off (CONTROL TURNOFF)', t: { vscpClass: 30, vscpType: 6, data: '0, zone, subzone' } },
    { label: 'Toggle (CONTROL TOGGLE_STATE)', t: { vscpClass: 30, vscpType: 29, data: '0, zone, subzone' } },
    { label: 'Change level (CONTROL CHANGE_LEVEL)', t: { vscpClass: 30, vscpType: 22, data: 'value, zone, subzone' } },
    { label: 'Big change level (CONTROL BIG_CHANGE_LEVEL)', t: { vscpClass: 30, vscpType: 33, data: '0, zone, subzone, ...u16(value)' } },
    { label: 'All lamps on (CONTROL ALL_LAMPS_ON)', t: { vscpClass: 30, vscpType: 40, data: '0, zone, subzone' } },
    { label: 'All lamps off (CONTROL ALL_LAMPS_OFF)', t: { vscpClass: 30, vscpType: 41, data: '0, zone, subzone' } },
    { label: 'Button pressed (INFORMATION BUTTON)', t: { vscpClass: 20, vscpType: 1, data: '1, zone, subzone, 0, 0' } },
    { label: 'Set value with zone (SETVALUEZONE)', t: { vscpClass: 85, vscpType: 0, data: 'index, zone, subzone, ...meas(value, 0, 0, 2).slice(0)' } },
    { label: 'Measurement value (MEASUREMENT)', t: { vscpClass: 10, vscpType: 6, data: 'meas(value, 1, 0, 2)' } },
  ];

  function editEvent(tmpl, done) {
    const t = Object.assign({ conn: '', vscpClass: 30, vscpType: 5, guid: '', data: '0, 0, 0' }, U.clone(tmpl) || {});
    const dlg = dialog('Event to send', { wide: false });
    const draw = () => {
      const b = dlg.body;
      b.innerHTML = '';
      field(
        b,
        'Start from',
        selectBox([{ value: '', label: '(a common event)' }].concat(PRESETS.map((p, i) => ({ value: String(i), label: p.label }))), '', (v) => {
          if (v === '') return;
          Object.assign(t, U.clone(PRESETS[Number(v)].t));
          draw();
        })
      );
      field(b, 'Connection', selectBox([{ value: '', label: 'The default one' }].concat(S.project.connections.map((c) => ({ value: c.name, label: c.name }))), t.conn || '', (v) => (t.conn = v)));
      field(b, 'Class', classPicker(t.vscpClass, (v) => {
        t.vscpClass = v;
        draw();
      }));
      field(b, 'Type', typePicker(t.vscpClass, t.vscpType, (v) => {
        t.vscpType = v;
        draw();
      }));
      field(b, 'GUID', input('text', t.guid, (v) => (t.guid = v.trim()), { placeholder: "empty: the connection's (or the server's)" }));
      const prev = U.el('div', 'd-preview');
      const show = () => {
        try {
          const bytes = V.buildData(t.data, { value: 1, zone: 0, subzone: 0, index: 0, state: 'high' });
          prev.classList.remove('d-error');
          prev.textContent = 'With value = 1: [' + bytes.join(', ') + ']';
        } catch (e) {
          prev.classList.add('d-error');
          prev.textContent = e.message;
        }
      };
      field(b, 'Data', input('textarea', t.data, (v) => {
        t.data = v;
        show();
      }, { rows: 2 }), null, true);
      b.appendChild(prev);
      show();
      const help = U.el('div', 'd-hint', b);
      help.innerHTML =
        'The data is a list of bytes, written in JavaScript: <code>0, 1, 2</code>. <code>value</code> is the value of the widget (the slider position, the selected button). ' +
        'Helpers: <code>u16(x)</code>, <code>u32(x)</code>, <code>f32(x)</code>, <code>f64(x)</code> (big-endian bytes), <code>str(text)</code>, <code>meas(value, unit, index, decimals)</code> (a measurement data coding). Use <code>...u16(value)</code> inside a list. <code>zone</code>, <code>subzone</code> and <code>index</code> are 0 unless the widget sets them.';
    };
    draw();
    dlg.button('No event', () => {
      dlg.close();
      done(null);
    }, 'd-left');
    dlg.button('Cancel', dlg.close);
    dlg.button(
      'OK',
      () => {
        try {
          V.buildData(t.data, { value: 1, zone: 0, subzone: 0, index: 0 });
        } catch (e) {
          toast('The data is not valid: ' + e.message, true);
          return;
        }
        dlg.close();
        done({ conn: t.conn || '', vscpClass: t.vscpClass, vscpType: t.vscpType === '' ? 0 : t.vscpType, guid: t.guid || '', data: t.data || '' });
      },
      'd-btn-primary'
    );
  }

  // ---------------------------------------------------------------------------
  // The code window: one script per object and event
  // ---------------------------------------------------------------------------

  function objectsForCode() {
    const pg = page();
    const list = [
      { kind: 'general', id: '', label: '(General)', events: ['declarations'] },
      { kind: 'app', id: '', label: '(App)', events: appEvents() },
    ];
    list.push({ kind: 'page', id: pg.id, label: '(Page) ' + pg.name, events: PAGE_EVENTS });
    for (const w of pg.widgets) list.push({ kind: 'widget', id: w.id, label: w.name, events: defOf(w).events });
    return list;
  }

  function scriptsOf(obj) {
    if (obj.kind === 'app' || obj.kind === 'general') return (S.project.scripts = S.project.scripts || {});
    if (obj.kind === 'page') {
      const p = S.project.pages.find((x) => x.id === obj.id);
      return (p.scripts = p.scripts || {});
    }
    const x = findWidget(obj.id);
    return (x.w.scripts = x.w.scripts || {});
  }

  const EVENT_HELP = {
    start: 'When the interface starts',
    timer: 'Every "App timer" milliseconds (project settings)',
    event: 'For every VSCP event that arrives (event)',
    connect: 'A connection is up (args.connection)',
    disconnect: 'A connection is down (args.connection)',
    pageChange: 'Another page is shown (args.from, args.to)',
    mqtt: 'An MQTT message that is not a VSCP event (args.topic, value)',
    load: 'The first time the page is shown',
    show: 'Each time the page is shown',
    hide: 'When another page is shown',
    data: 'New data from the data source (value, event)',
    click: 'Clicked',
    press: 'Pressed down',
    release: 'Released',
    change: 'The value changed (value)',
    input: 'While dragging (value)',
    on: 'Turned on',
    off: 'Turned off',
    submit: 'Enter pressed (value)',
    tick: 'Each interval (value: the count)',
    alarm: 'The alarm starts (value, args.state)',
    clear: 'The alarm ends (value)',
    menu: 'The menu button is clicked',
    declarations: 'Functions and module variables for all scripts: function name() {...} can be called by name from every script and from "On click"',
    varChange: 'A variable changed (args.name, value, args.old)',
    keyDown: 'A key went down (args.key, args.code, args.shift: 1 Shift, 2 Ctrl, 4 Alt); return false to stop it',
    keyUp: 'A key went up (args.key, args.code, args.shift)',
    keyPress: 'A character key (args.key); return false to stop it',
    resize: 'The size changed (args.width, args.height)',
    visibility: 'The browser tab was hidden or shown again (value: true when visible)',
    network: 'The network went away or came back (value: true when online)',
    error: 'A script failed (args.message, args.where)',
    unload: 'The interface is closed or reloaded',
    dblClick: 'Double-clicked (args.x, args.y)',
    mouseDown: 'A mouse button or finger went down (args.x, args.y, args.button: 1 left, 2 right, 4 middle, args.shift)',
    mouseUp: 'A mouse button or finger went up (args.x, args.y, args.button)',
    mouseMove: 'The pointer moved over the widget (args.x, args.y)',
    mouseEnter: 'The pointer came over the widget',
    mouseLeave: 'The pointer left the widget',
    gotFocus: 'The widget got the keyboard focus',
    lostFocus: 'The widget lost the keyboard focus',
    run: 'The work of the task; may use await, and self.sleep(ms) to wait (it ends when the task is stopped)',
    done: 'The task has stopped (value: the number of runs)',
    consent: 'The user answered the cookie banner (args.consent)',
    login: 'A user logged in (args.user, args.roles)',
    logout: 'The user logged out (args.user, args.reason)',
    loginFailed: 'A wrong password or PIN code (args.user)',
    file: 'A file was chosen (value: the content, args.name, args.size)',
    rowClick: 'A row was clicked (args.row)',
    buttonClick: 'A button in a row was clicked (args.row, args.column)',
    confirm: 'Confirmed (value: the input)',
    dismiss: 'Closed with the button',
    timeout: 'Closed after the time',
    spoken: 'The text has been said',
  };

  function openCode(target) {
    const objs = objectsForCode();
    let obj = objs.find((o) => o.kind === (target && target.kind) && (o.kind === 'app' || o.id === target.id)) || objs[0];
    let evName = (target && target.event) || obj.events[0];
    const dlg = dialog('Code', { wide: true, modal: true, onClose: () => renderProps() });
    const bar = U.el('div', 'd-code-bar', dlg.body);
    const objSel = U.el('select', '', bar);
    objSel.title = 'Object';
    const evSel = U.el('select', '', bar);
    evSel.title = 'Event';
    const evHelp = U.el('span', 'd-hint', bar);
    const wrap = U.el('div', 'd-code-wrap', dlg.body);
    const ta = U.el('textarea', 'd-code', wrap);
    ta.spellcheck = false;
    ta.setAttribute('aria-label', 'Script');
    const help = U.el('div', 'd-code-help', wrap);
    const status = U.el('div', 'd-code-status', dlg.body);

    const fillObjects = () => {
      objSel.innerHTML = '';
      objs.forEach((o, i) => {
        const has = Object.values(scriptsOf(o)).some((c) => c && c.trim());
        const op = U.el('option', '', objSel);
        op.value = i;
        op.textContent = (has ? '● ' : '   ') + o.label;
      });
      objSel.value = String(objs.indexOf(obj));
    };
    const fillEvents = () => {
      const sc = scriptsOf(obj);
      evSel.innerHTML = '';
      for (const e of obj.events) {
        const op = U.el('option', '', evSel);
        op.value = e;
        op.textContent = (sc[e] && sc[e].trim() ? '● ' : '   ') + e;
      }
      if (!obj.events.includes(evName)) evName = obj.events[0];
      evSel.value = evName || '';
      evHelp.textContent = EVENT_HELP[evName] || '';
    };
    const load = () => {
      fillObjects();
      fillEvents();
      ta.value = (evName && scriptsOf(obj)[evName]) || '';
      ta.disabled = !evName;
      ta.placeholder = evName ? '// ' + (EVENT_HELP[evName] || evName) + '\n' : 'This object has no events';
      renderHelp();
      check();
    };
    const check = () => {
      const code = ta.value;
      if (!code.trim()) {
        status.textContent = '';
        return true;
      }
      try {
        // eslint-disable-next-line no-new-func
        new Function('ui', 'w', 'self', 'page', 'event', 'value', 'args', '"use strict";\n' + code);
        status.className = 'd-code-status d-hint';
        status.textContent = 'No syntax errors.';
        return true;
      } catch (e) {
        status.className = 'd-code-status d-error';
        status.textContent = e.message;
        return false;
      }
    };
    let checkTimer = null;
    ta.oninput = () => {
      if (!evName) return;
      willChange('code:' + obj.kind + obj.id + evName);
      const sc = scriptsOf(obj);
      if (ta.value.trim()) sc[evName] = ta.value;
      else delete sc[evName];
      changed('none');
      clearTimeout(checkTimer);
      checkTimer = setTimeout(() => {
        check();
        fillObjects();
        fillEvents();
      }, 400);
    };
    ta.onkeydown = (e) => {
      if (e.key === 'Tab') {
        e.preventDefault();
        const s = ta.selectionStart;
        const en = ta.selectionEnd;
        ta.setRangeText('  ', s, en, 'end');
        ta.oninput();
      }
    };
    objSel.onchange = () => {
      obj = objs[Number(objSel.value)];
      evName = obj.events[0];
      load();
    };
    evSel.onchange = () => {
      evName = evSel.value;
      load();
    };

    // Help with lists of the widgets' properties and actions to insert
    function renderHelp() {
      help.innerHTML = '';
      U.el('div', '', help).innerHTML = '<b>Insert</b>';
      const row = U.el('div', 'd-row', help);
      const wSel = U.el('select', 'd-input', row);
      const mSel = U.el('select', 'd-input', row);
      const ins = U.el('button', 'd-btn d-btn-small', row);
      ins.textContent = 'Insert';
      const others = allWidgets().map((x) => x.w);
      wSel.innerHTML = '<option value="ui">ui</option>' + others.map((w) => '<option value="' + esc(w.name) + '">w.' + esc(w.name) + '</option>').join('');
      const fillMembers = () => {
        mSel.innerHTML = '';
        let items;
        if (wSel.value === 'ui') {
          items = [
            ['send({vscpClass: 30, vscpType: 5, data: [0, 1, 0]})', 'send an event'],
            ["show('Home')", 'show a page'],
            ['back()', 'previous page'],
            ["toast('Hello')", 'show a message'],
            ["log('text')", 'write to the console'],
            ['vars.name', 'your own values, kept between scripts'],
            ["store.set('name', value)", 'keep a value in the browser'],
            ["store.get('name', 0)", 'read a kept value'],
            ['measurement(event)', '{value, unit, index, zone, subzone}'],
            ["connection('vscp').state", 'connection state'],
            ["connection('broker').publish('topic', 'text')", 'MQTT message'],
            ["connection('variables').set('setpoint', 22)", 'write a variable of the variable driver'],
            ["await connection('variables').get('setpoint')", 'read a variable of the variable driver'],
            ["connection('variables').variables()", 'the variables of the variable driver'],
            ['device', "'phone', 'tablet' or 'desktop'"],
          ];
        } else {
          const w = others.find((x) => x.name === wSel.value);
          const d = defOf(w);
          items = [['value', 'the value']]
            .concat(d.allProps.filter((p) => p.type !== 'source' && p.type !== 'event' && p.type !== 'series').map((p) => [p.name, p.label]))
            .concat(Object.keys(d.actions).map((a) => [a + '()', 'action']))
            .concat((d.outputs || []).filter((o) => o !== 'value').map((o) => [o, 'output']))
            .concat([['show()', ''], ['hide()', ''], ["send('" + (d.allProps.find((p) => p.type === 'event') || { name: 'send' }).name + "')", 'send its event']]);
        }
        for (const [m, h] of items) {
          const op = U.el('option', '', mSel);
          op.value = m;
          op.textContent = m + (h ? '  – ' + h : '');
        }
      };
      wSel.onchange = fillMembers;
      fillMembers();
      ins.onclick = () => {
        const text = (wSel.value === 'ui' ? 'ui.' : 'w.' + wSel.value + '.') + mSel.value;
        ta.focus();
        ta.setRangeText(text, ta.selectionStart, ta.selectionEnd, 'end');
        ta.oninput();
      };
      const dl = U.el('dl', '', help);
      dl.innerHTML =
        '<dt>w.name</dt><dd>a widget by its name: <code>w.lamp.value = 1</code>, <code>w.chart1.clear()</code></dd>' +
        '<dt>self</dt><dd>the widget the script belongs to</dd>' +
        '<dt>value</dt><dd>the new value, where the event has one</dd>' +
        '<dt>event</dt><dd>the VSCP event: <code>event.vscpClass</code>, <code>event.vscpType</code>, <code>event.guid</code>, <code>event.data</code></dd>' +
        '<dt>page</dt><dd>the page: <code>page.name</code></dd>' +
        '<dt>args</dt><dd>everything about the event</dd>' +
        '<dt>ui</dt><dd>the interface: sending, pages, messages, storage</dd>';
    }

    dlg.button('Check', check, 'd-left');
    dlg.button('Close', dlg.close, 'd-btn-primary');
    load();
    setTimeout(() => ta.focus(), 0);
  }

  function renameInScripts(oldName, newName) {
    const re = new RegExp('\\bw\\.' + oldName.replace(/[$]/g, '\\$') + '\\b', 'g');
    const fix = (sc) => {
      for (const k of Object.keys(sc || {})) sc[k] = sc[k].replace(re, 'w.' + newName);
    };
    fix(S.project.scripts);
    for (const p of S.project.pages) {
      fix(p.scripts);
      for (const w of p.widgets) {
        fix(w.scripts);
        for (const v of Object.values(w.props)) {
          if (v && typeof v === 'object' && v.mode === 'widget' && v.widget === oldName) v.widget = newName;
          if (Array.isArray(v)) for (const sr of v) if (sr && sr.source && sr.source.widget === oldName) sr.source.widget = newName;
        }
      }
    }
  }

  // ---------------------------------------------------------------------------
  // Projects, settings and export
  // ---------------------------------------------------------------------------

  async function openProjects(first) {
    const dlg = dialog('Projects', { modal: first && !S.project });
    const b = dlg.body;
    b.innerHTML = '<p class="d-hint">Loading…</p>';
    let list = [];
    try {
      list = await api.list();
    } catch (e) {
      b.innerHTML = '<p class="d-error">' + esc(e.message) + '</p>';
    }
    b.innerHTML = '';
    if (!api.server) U.el('p', 'd-hint', b).textContent = 'The VSCP Works server is not reached: projects are kept in this browser. Open the designer from VSCP Works (File menu) to keep them as files.';
    const l = U.el('div', 'd-list', b);
    if (!list.length) U.el('p', 'd-hint', l).textContent = 'No projects yet.';
    for (const p of list) {
      const it = U.el('div', 'd-list-item' + (S.project && S.project.name === p.name ? ' d-sel' : ''), l);
      it.innerHTML = '<span class="d-grow">' + esc(p.name) + '</span><span class="d-hint">' + esc((p.modified || '').replace('T', ' ').slice(0, 16)) + '</span>';
      it.onclick = async () => {
        await openProject(p.name);
        dlg.close();
      };
      const del = U.el('button', 'd-btn d-btn-small d-btn-danger', it);
      del.textContent = 'Delete';
      del.onclick = async (e) => {
        e.stopPropagation();
        if (!confirm('Delete the project ' + p.name + '? This cannot be undone.')) return;
        await api.remove(p.name);
        dlg.close();
        if (S.project && S.project.name === p.name) S.project = null;
        openProjects(!S.project);
      };
    }
    const sec = U.el('details', 'd-sec', b);
    sec.open = true;
    U.el('summary', '', sec).textContent = 'New project';
    const nameIn = input('text', '', () => {}, { placeholder: 'my-house' });
    field(sec, 'Name', nameIn, 'Letters, digits, - and _; it is also the file name');
    const kind = selectBox([{ value: 'empty', label: 'Empty' }, { value: 'example', label: 'An example to start from' }], 'example', () => {});
    field(sec, 'Start with', kind);
    const row = U.el('div', 'd-row', sec);
    const create = U.el('button', 'd-btn d-btn-primary', row);
    create.textContent = 'Create';
    create.onclick = async () => {
      const name = nameIn.value.trim();
      if (!/^[\w][\w.-]{0,63}$/.test(name)) return toast('Use letters, digits, - and _ in the name.', true);
      if (list.some((p) => p.name === name)) return toast('There is a project ' + name + ' already.', true);
      S.project = kind.value === 'example' ? exampleProject(name) : newProject(name);
      afterOpen();
      await save();
      dlg.close();
    };
    const imp = U.el('button', 'd-btn', row);
    imp.textContent = 'Import a project file…';
    imp.onclick = () =>
      pickFile('.json,application/json', async (text) => {
        let p;
        try {
          p = JSON.parse(text);
          if (!Array.isArray(p.pages)) throw new Error('Not a VSCP UI project');
        } catch (e) {
          return toast(e.message, true);
        }
        let name = (p.name || 'imported').replace(/[^\w.-]/g, '-');
        while (list.some((x) => x.name === name)) name += '-2';
        p.name = name;
        S.project = normalize(p);
        afterOpen();
        await save();
        dlg.close();
      });
    if (S.project) dlg.button('Close', dlg.close);
    nameIn.focus();
  }

  async function openProject(name) {
    if (S.project && S.dirty) await save();
    try {
      S.project = normalize(await api.load(name));
    } catch (e) {
      toast('Could not open ' + name + ': ' + e.message, true);
      return;
    }
    afterOpen();
  }

  function afterOpen() {
    S.undo = [];
    S.redo = [];
    S.selected = null;
    S.pageId = (S.project.startPage && S.project.pages.find((p) => p.id === S.project.startPage) ? S.project.startPage : S.project.pages[0].id);
    S.dirty = false;
    localStorage.setItem('vscpui-designer:last', S.project.name);
    loadCustomWidgets();
    if (S.mode === 'run') setMode('design');
    refreshAll();
  }

  function refreshAll() {
    $('#projectName').textContent = S.project.title && S.project.title !== S.project.name ? S.project.name + ' – ' + S.project.title : S.project.name;
    renderPalette();
    renderPageSelect();
    renderCanvas();
    renderTray();
    for (const b of $$('.d-tabs button')) if (b.classList.contains('d-tab-on')) activateTab(b.dataset.tab);
    updateUndoButtons();
    showSaveState();
  }

  // Custom widgets of the project, so the sidebar shows them
  function loadCustomWidgets() {
    for (const cw of S.project.customWidgets || []) {
      try {
        // eslint-disable-next-line no-new-func
        new Function('VscpUI', cw.source)(VscpUI);
      } catch (e) {
        log('error', 'Custom widget ' + (cw.name || '') + ': ' + e.message);
      }
    }
  }

  const CUSTOM_TEMPLATE = `// A custom widget. VscpUI.widget(type, definition) registers it.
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
    el.style.textAlign = 'center';
    el.innerHTML = '<div class="lbl"></div><div class="val" style="font-size:2.4em;font-weight:600">–</div>';
    el.querySelector('.lbl').textContent = this.props.label;
    el.onclick = () => this.fire('click');
  },
  // New data from the source (at most once per frame)
  value(v) {
    this.content.querySelector('.val').textContent = VscpUI.util.fmt(v, 1) + ' ' + this.props.unit;
  },
});
`;

  function openSettings(tab) {
    const p = S.project;
    const dlg = dialog('Project settings', { wide: true, onClose: () => refreshAll() });
    const tabs = U.el('div', 'd-dtabs', dlg.body);
    const body = U.el('div', '', dlg.body);
    const names = [
      ['general', 'General'],
      ['theme', 'Theme'],
      ['layout', 'Layout'],
      ['variables', 'Variables'],
      ['extensions', 'Extensions'],
      ['custom', 'Custom widgets'],
    ];
    const set = (obj, k, v, keyed, what) => {
      willChange(keyed ? 'set:' + k : null);
      if (v === '' || v === undefined) delete obj[k];
      else obj[k] = v;
      changed(what || 'none');
    };
    const show = (t) => {
      for (const b of $$('button', tabs)) b.classList.toggle('d-tab-on', b.dataset.t === t);
      body.innerHTML = '';
      if (t === 'general') {
        field(body, 'Project name', input('text', p.name, () => {}, { disabled: true }), 'The file name; make a copy to rename');
        field(body, 'Title', input('text', p.title, (v) => set(p, 'title', v, true)), 'Shown in the browser tab and the menu');
        field(body, 'Start page', selectBox(p.pages.map((x) => ({ value: x.id, label: x.name })), p.startPage || p.pages[0].id, (v) => set(p, 'startPage', v)));
        field(body, 'App timer (ms)', input('number', p.timerInterval || 1000, (v) => set(p, 'timerInterval', Number(v), true)), 'How often the (App) timer script runs');
        field(body, 'Description', input('textarea', p.description, (v) => set(p, 'description', v, true), { rows: 3 }), null, true);
      } else if (t === 'theme') {
        const th = p.theme;
        field(body, 'Mode', selectBox([{ value: 'light', label: 'Light' }, { value: 'dark', label: 'Dark' }], th.mode || 'light', (v) => set(th, 'mode', v, false, 'layout')));
        for (const [k, l] of [
          ['primary', 'Main colour'],
          ['onPrimary', 'Text on the main colour'],
          ['accent', 'Accent colour'],
          ['background', 'Page background'],
          ['surface', 'Card background'],
          ['text', 'Text colour'],
        ])
          field(body, l, colorInput(th[k], (v) => set(th, k, v, true, 'layout')));
        field(body, 'Corner radius (px)', input('number', th.radius, (v) => set(th, 'radius', v === '' ? '' : Number(v), true, 'layout'), { placeholder: '8' }));
        field(body, 'Font', input('text', th.font, (v) => set(th, 'font', v, true, 'layout'), { placeholder: 'system-ui, sans-serif' }));
        field(body, 'Your own CSS', input('textarea', th.css, (v) => set(th, 'css', v, true, 'layout'), { rows: 6 }), 'Added to every page, e.g. .vui-w-gauge .vui-gauge-value { font-size: 24px }', true);
      } else if (t === 'layout') {
        const l = p.layout;
        const s = VscpUI.layout.settings(p);
        U.el('p', 'd-hint', body).textContent =
          'Each page is a grid. Widgets have a place on the grid of each screen size; one without a place of its own for a screen is placed from the layout of another.';
        field(body, 'Row height (px)', input('number', s.rowHeight, (v) => set(l, 'rowHeight', Number(v), true, 'layout')));
        field(body, 'Gap (px)', input('number', s.gap, (v) => set(l, 'gap', Number(v), true, 'layout')));
        field(body, 'Largest width (px, 0: none)', input('number', s.maxWidth, (v) => set(l, 'maxWidth', Number(v), true, 'layout')));
        field(body, 'Phone: up to (px)', input('number', s.phoneMax, (v) => set(l, 'phoneMax', Number(v), true, 'layout')));
        field(body, 'Tablet: up to (px)', input('number', s.tabletMax, (v) => set(l, 'tabletMax', Number(v), true, 'layout')));
        for (const d of ['phone', 'tablet', 'desktop'])
          field(body, 'Columns on ' + DEVICES[d].label.toLowerCase(), input('number', s.cols[d], (v) => {
            willChange('cols' + d);
            l.cols = Object.assign({}, l.cols, { [d]: U.clamp(U.int(v, s.cols[d]), 1, 24) });
            changed('layout');
          }));
      } else if (t === 'variables') {
        renderVariables(body);
      } else if (t === 'extensions') {
        renderExtensions(body, () => show('extensions'));
      } else if (t === 'custom') {
        renderCustom(body);
      }
    };
    for (const [t, l] of names) {
      const b = U.el('button', '', tabs);
      b.dataset.t = t;
      b.textContent = l;
      b.onclick = () => show(t);
    }
    show(tab || 'general');
    dlg.button('Close', dlg.close, 'd-btn-primary');
  }

  // Project variables: ui.vars.<name> in scripts, vars.<name> in event data,
  // ${vars.<name>} in texts, and a data source of widgets
  function renderVariables(body) {
    const p = S.project;
    p.variables = p.variables || [];
    U.el('p', 'd-hint', body).innerHTML =
      'Variables are values for the whole interface: <code>ui.vars.level</code> in scripts, <code>vars.level</code> in the data of events, <code>${vars.level}</code> in texts, and the data source of widgets. ' +
      'They can be kept between visits, in the browser storage or in a cookie (with the cookie extension, only after consent). ' +
      'A variable linked to a <i>variable</i> connection shows a variable of the VSCP variable driver: its value comes from the driver, and a value set by a widget or a script is written to it.';
    const tbl = U.el('table', 'd-table', body);
    const head = U.el('tr', '', U.el('thead', '', tbl));
    for (const h of ['Name', 'Value at start', 'Kept', 'Days (cookie)', 'Driver connection', 'Driver variable', '']) U.el('th', '', head).textContent = h;
    const varConns = [{ value: '', label: 'none' }].concat((p.connections || []).filter((c) => c.type === 'variable').map((c) => ({ value: c.name, label: c.name })));
    const tb = U.el('tbody', '', tbl);
    const KEEP = [
      { value: 'none', label: 'not kept' },
      { value: 'session', label: 'until the tab closes' },
      { value: 'local', label: 'in the browser' },
      { value: 'cookie', label: 'in a cookie' },
    ];
    const draw = () => {
      tb.innerHTML = '';
      p.variables.forEach((v, i) => {
        const tr = U.el('tr', '', tb);
        const cell = (el) => U.el('td', '', tr).appendChild(el);
        const name = input('text', v.name, (x) => {
          willChange('var' + i);
          v.name = x.trim().replace(/[^\w$]/g, '_');
          changed('none');
        });
        name.className = 'd-input';
        cell(name);
        const init = input('text', v.initial == null ? '' : v.initial, (x) => {
          willChange('vari' + i);
          v.initial = x;
          changed('none');
        }, { placeholder: '0, text, true, [1,2]' });
        init.className = 'd-input';
        cell(init);
        cell(selectBox(KEEP, v.persist || 'none', (x) => {
          willChange();
          v.persist = x;
          changed('none');
          draw();
        }));
        const days = input('number', v.days == null ? 365 : v.days, (x) => {
          willChange('vard' + i);
          v.days = Number(x);
          changed('none');
        });
        days.className = 'd-input';
        days.style.width = '80px';
        days.disabled = v.persist !== 'cookie';
        cell(days);
        cell(selectBox(varConns, v.conn || '', (x) => {
          willChange();
          if (x) v.conn = x;
          else delete v.conn;
          changed('none');
          draw();
        }));
        const remote = input('text', v.remote || '', (x) => {
          willChange('varr' + i);
          v.remote = x.trim();
          changed('none');
        }, { placeholder: v.name });
        remote.className = 'd-input';
        remote.disabled = !v.conn;
        cell(remote);
        const del = U.el('button', 'd-btn d-btn-small', U.el('td', '', tr));
        del.type = 'button';
        del.textContent = 'Remove';
        del.onclick = () => {
          willChange();
          p.variables.splice(i, 1);
          changed('none');
          draw();
        };
      });
    };
    draw();
    const add = U.el('button', 'd-btn', body);
    add.type = 'button';
    add.textContent = 'Add variable';
    add.onclick = () => {
      willChange();
      let n = 1;
      while (p.variables.some((v) => v.name === 'var' + n)) n++;
      p.variables.push({ name: 'var' + n, initial: '0', persist: 'none' });
      changed('none');
      draw();
    };
  }

  // Extensions: switched on per project, with their settings
  function renderExtensions(body, redraw) {
    const p = S.project;
    p.extensions = p.extensions || {};
    const list = Object.values(VscpUI.extensions || {});
    U.el('p', 'd-hint', body).innerHTML =
      'An extension adds functions for scripts (<code>ui.ext.name</code>) and for "On click" (<code>name.function</code>). Custom widgets can add extensions with <code>VscpUI.extension(name, definition)</code>.';
    if (!list.length) U.el('p', 'd-hint', body).textContent = 'No extensions are loaded.';
    for (const d of list) {
      const cfg = (p.extensions[d.name] = p.extensions[d.name] || { enabled: false });
      const box = U.el('fieldset', 'd-ext', body);
      const lg = U.el('legend', '', box);
      const cb = input('checkbox', !!cfg.enabled, (v) => {
        willChange();
        cfg.enabled = v;
        changed('none');
        redraw();
      });
      lg.appendChild(cb);
      lg.append(' ' + d.title + ' (' + d.name + ')');
      U.el('p', 'd-hint', box).textContent = d.description || '';
      if (!cfg.enabled) continue;
      for (const sp of d.settings || []) {
        const val = cfg[sp.name] !== undefined ? cfg[sp.name] : sp.default;
        const set = (v, keyed) => {
          willChange(keyed ? 'ext:' + d.name + ':' + sp.name : null);
          cfg[sp.name] = v;
          changed('none');
        };
        let el;
        if (sp.type === 'bool') el = input('checkbox', val, (v) => set(v));
        else if (sp.type === 'number') el = input('number', val, (v) => set(v === '' ? '' : Number(v), true));
        else if (sp.type === 'select') el = selectBox(sp.options, val, (v) => set(v));
        else if (sp.type === 'textarea') el = input('textarea', val, (v) => set(v, true), { rows: 4 });
        else el = input('text', val, (v) => set(v, true));
        field(box, sp.label, el, sp.hint, sp.type === 'textarea');
      }
      if (typeof d.designer === 'function')
        d.designer(box, cfg, {
          set: (k, v) => {
            willChange();
            cfg[k] = v;
            changed('none');
          },
          refresh: redraw,
        });
    }
  }

  function renderCustom(body) {
    const p = S.project;
    U.el('p', 'd-hint', body).innerHTML =
      'A custom widget is JavaScript that calls <code>VscpUI.widget(type, definition)</code>. It is kept in the project and in the exported web site. ' +
      'See the built-in widgets in <code>vscpui-widgets.js</code> for examples.';
    const split = U.el('div', 'd-split', body);
    const left = U.el('div', '', split);
    const right = U.el('div', '', split);
    const list = U.el('div', 'd-list', left);
    let cur = S.customSel != null ? S.customSel : 0;
    const drawList = () => {
      list.innerHTML = '';
      p.customWidgets.forEach((cw, i) => {
        const it = U.el('div', 'd-list-item' + (i === cur ? ' d-sel' : ''), list);
        it.innerHTML = '<span class="d-grow">' + esc(cw.name || 'widget ' + (i + 1)) + '</span>';
        it.onclick = () => {
          cur = S.customSel = i;
          drawList();
          drawEditor();
        };
      });
    };
    const row = U.el('div', 'd-row', left);
    const add = U.el('button', 'd-btn d-btn-small', row);
    add.textContent = 'New';
    add.onclick = () => {
      willChange();
      p.customWidgets.push({ name: 'bigvalue', source: CUSTOM_TEMPLATE });
      cur = S.customSel = p.customWidgets.length - 1;
      changed('none');
      loadCustomWidgets();
      renderPalette();
      drawList();
      drawEditor();
    };
    const imp = U.el('button', 'd-btn d-btn-small', row);
    imp.textContent = 'Import…';
    imp.onclick = () =>
      pickFile('.js,text/javascript', (text, file) => {
        willChange();
        p.customWidgets.push({ name: file.name.replace(/\.js$/, ''), source: text });
        cur = S.customSel = p.customWidgets.length - 1;
        changed('none');
        loadCustomWidgets();
        renderPalette();
        drawList();
        drawEditor();
      });
    if (api.server) {
      const lib = U.el('button', 'd-btn d-btn-small', row);
      lib.textContent = 'From the library…';
      lib.title = 'Widgets in the VSCP Works widget folder';
      lib.onclick = async () => {
        let ws = [];
        try {
          ws = await api.call('GET', 'widgets');
        } catch (e) {
          return toast(e.message, true);
        }
        if (!ws.length) return toast('The widget folder ' + ((api.info && api.info.folders && api.info.folders.widgets) || '') + ' has no .js files.');
        const dl = dialog('Widget library');
        for (const w of ws) {
          const it = U.el('div', 'd-list-item', dl.body);
          it.innerHTML = '<span class="d-grow">' + esc(w.file) + '</span>';
          it.onclick = () => {
            willChange();
            p.customWidgets.push({ name: w.file.replace(/\.js$/, ''), source: w.source });
            cur = S.customSel = p.customWidgets.length - 1;
            changed('none');
            loadCustomWidgets();
            renderPalette();
            drawList();
            drawEditor();
            dl.close();
          };
        }
        dl.button('Close', dl.close);
      };
    }
    const drawEditor = () => {
      right.innerHTML = '';
      const cw = p.customWidgets[cur];
      if (!cw) {
        U.el('p', 'd-hint', right).textContent = 'No custom widgets.';
        return;
      }
      field(right, 'Name', input('text', cw.name, (v) => {
        willChange('cwname');
        cw.name = v;
        changed('none');
        drawList();
      }));
      const ta = U.el('textarea', 'd-code', right);
      ta.style.minHeight = '320px';
      ta.value = cw.source;
      ta.spellcheck = false;
      const st = U.el('div', 'd-code-status', right);
      const r = U.el('div', 'd-row', right);
      const apply = U.el('button', 'd-btn d-btn-primary d-btn-small', r);
      apply.textContent = 'Use the changes';
      apply.onclick = () => {
        try {
          // eslint-disable-next-line no-new-func
          new Function('VscpUI', ta.value)(VscpUI);
        } catch (e) {
          st.className = 'd-code-status d-error';
          st.textContent = e.message;
          return;
        }
        willChange();
        cw.source = ta.value;
        changed();
        renderPalette();
        st.className = 'd-code-status d-hint';
        st.textContent = 'Done. The widget is in the sidebar under its category.';
      };
      const del = U.el('button', 'd-btn d-btn-danger d-btn-small', r);
      del.textContent = 'Remove';
      del.onclick = () => {
        willChange();
        p.customWidgets.splice(cur, 1);
        cur = S.customSel = 0;
        changed();
        drawList();
        drawEditor();
      };
      const dl = U.el('button', 'd-btn d-btn-small', r);
      dl.textContent = 'Download';
      dl.onclick = () => download((cw.name || 'widget') + '.js', ta.value, 'text/javascript');
    };
    drawList();
    drawEditor();
  }

  // The files of the exported web site
  async function siteFiles() {
    let list;
    if (api.server) list = await api.call('GET', 'site-files');
    else list = SITE_FILES;
    const files = [];
    for (const path of list) {
      const r = await fetch('../site/' + path);
      if (!r.ok) throw new Error('Could not read ' + path);
      files.push({ path, data: new Uint8Array(await r.arrayBuffer()) });
    }
    files.push({ path: 'app.js', data: new TextEncoder().encode(appJs(S.project)) });
    return files;
  }

  const SITE_FILES = [
    'index.html',
    'vscpui/vscpui.css',
    'vscpui/vscpui-core.js',
    'vscpui/vscpui-conn.js',
    'vscpui/vscpui-widgets.js',
    'vscpui/vscpui-dashboard.js',
    'vscpui/vscpui-science.js',
    'vscpui/vscpui-ext.js',
    'lib/uplot/uPlot.iife.min.js',
    'lib/uplot/uPlot.min.css',
    'lib/uplot/LICENSE',
    'lib/leaflet/leaflet.js',
    'lib/leaflet/leaflet.css',
    'lib/leaflet/LICENSE',
  ];

  function appJs(p) {
    return '// Made with the VSCP Works UI designer\n// Project: ' + p.name + ', ' + new Date().toISOString() + '\nVscpUI.start(' + JSON.stringify(p) + ');\n';
  }

  async function openExport() {
    await save();
    const dlg = dialog('Export the web site');
    const b = dlg.body;
    const p = S.project;
    U.el('p', '', b).textContent =
      'The interface is a static web site: index.html, app.js (your project) and the runtime. Copy it to any web server, for example the web folder of the VSCP daemon or a Raspberry Pi with nginx.';
    const secrets = p.connections.filter((c) => c.password && !c.askCredentials);
    if (secrets.length)
      U.el('p', 'd-error', b).textContent =
        'The password of ' + secrets.map((c) => c.name).join(', ') + ' is in app.js, readable by anyone who can open the site. Set "Ask for the login" on the connection to leave it out.';
    if (api.server) {
      const sec = U.el('details', 'd-sec', b);
      sec.open = true;
      U.el('summary', '', sec).textContent = 'To a folder on this computer';
      const def = (api.info && api.info.folders && api.info.folders.sites ? api.info.folders.sites + '/' : '') + p.name;
      const dir = input('text', p.exportDir || def, () => {});
      field(sec, 'Folder', dir, 'Made if it does not exist; files with the same names are replaced', true);
      const r = U.el('div', 'd-row', sec);
      const go = U.el('button', 'd-btn d-btn-primary', r);
      go.textContent = 'Export';
      const out = U.el('div', 'd-hint', sec);
      go.onclick = async () => {
        go.disabled = true;
        try {
          const res = await api.call('POST', 'export/' + encodeURIComponent(p.name), { dir: dir.value.trim() });
          if (p.exportDir !== dir.value.trim()) {
            p.exportDir = dir.value.trim();
            changed('none');
          }
          out.textContent = res.files + ' files written to ' + res.dir;
          log('info', 'Exported ' + p.name + ' to ' + res.dir);
        } catch (e) {
          out.textContent = e.message;
          out.className = 'd-error';
        }
        go.disabled = false;
      };
    }
    const sec2 = U.el('details', 'd-sec', b);
    sec2.open = true;
    U.el('summary', '', sec2).textContent = 'Download';
    const r2 = U.el('div', 'd-row', sec2);
    const zip = U.el('button', 'd-btn', r2);
    zip.textContent = 'The web site as a ZIP file';
    zip.onclick = async () => {
      try {
        const files = await siteFiles();
        download(p.name + '.zip', makeZip(files.map((f) => ({ path: p.name + '/' + f.path, data: f.data }))), 'application/zip');
      } catch (e) {
        toast(e.message, true);
      }
    };
    const pj = U.el('button', 'd-btn', r2);
    pj.textContent = 'The project file';
    pj.onclick = () => download(p.name + '.vscpui.json', JSON.stringify(p, null, 1), 'application/json');
    appSection(b, p);
    if (api.server) {
      const sec3 = U.el('details', 'd-sec', b);
      sec3.open = !!(api.info && api.info.lan && api.info.lan.enabled);
      U.el('summary', '', sec3).textContent = 'Try it on a phone or tablet';
      const lan = api.info.lan || {};
      const urls = U.el('div', 'd-hint', sec3);
      const drawUrls = (l) => {
        urls.innerHTML = l.enabled
          ? 'Open one of these on a device on the same network:<br>' + (l.urls || []).map((u) => '<code>' + esc(u + '/preview/' + encodeURIComponent(p.name) + '/') + '</code>').join('<br>')
          : 'The preview is only open to this computer.';
      };
      drawUrls(lan);
      const tg = input('checkbox', lan.enabled, async (v) => {
        try {
          api.info.lan = await api.call('POST', 'lan', { enable: v });
          drawUrls(api.info.lan);
        } catch (e) {
          toast(e.message, true);
        }
      });
      field(sec3, 'Open the preview to the network', tg, 'Only the preview pages are served to the network, never the designer or your projects. Turn it off when you are done.');
    }
    dlg.button('Close', dlg.close, 'd-btn-primary');
  }

  // Export: an Android and an iOS app (mobile/appgen.js)
  function appSection(b, p) {
    const Gen = window.VscpAppGen;
    if (!Gen) return;
    const sec = U.el('details', 'd-sec', b);
    sec.open = !!p.mobileApp;
    U.el('summary', '', sec).textContent = 'Android and iOS app';
    U.el('p', 'd-hint', sec).textContent =
      'An Android Studio project and an Xcode project that show the interface full screen, with its files in the app. Build the Android app on any computer with Android Studio (or Gradle), and the iOS app on a Mac with Xcode. The README in the folder tells how.';
    const o = Gen.defaults(p);
    const keep = () => {
      p.mobileApp = Object.assign({}, o);
      changed('none');
    };
    const txt = (k, label, hint, attrs) => field(sec, label, input('text', o[k], (v) => ((o[k] = v), keep()), attrs), hint);
    txt('appName', 'App name', 'Shown under the icon');
    txt('appId', 'App id', 'Unique for the app, as org.example.myhome: an update must keep it');
    txt('versionName', 'Version', 'As 1.0 or 1.2.3');
    field(
      sec,
      'Build number',
      input('number', o.versionCode, (v) => ((o.versionCode = parseInt(v, 10)), keep()), { min: 1, step: 1 }),
      'Raise it for each version you give to others'
    );
    txt(
      'server',
      'VSCP server',
      Gen.needsServer(p)
        ? 'For the connections without a server or with localhost (on a phone, localhost is the phone). Empty: the app asks at the first start. It can be changed in the app.'
        : 'The connections have servers of their own. A server here is used for connections without one.',
      { placeholder: '192.168.1.10 or vscp.local' }
    );
    field(sec, 'Keep the screen on', input('checkbox', o.keepScreenOn, (v) => ((o.keepScreenOn = v), keep())), 'For a wall panel; can be changed in the app');
    field(sec, 'Icon colour', input('color', o.iconColor, (v) => ((o.iconColor = v), keep())), 'The background of the icon');
    const pic = input('file', '', () => {}, { accept: 'image/png,image/jpeg,image/webp,image/svg+xml' });
    field(sec, 'Icon picture', pic, 'Optional, square, at least 512 x 512. Without one the icon is a gauge.');
    txt('iosTeam', 'Apple team id', 'Optional: 10 characters, from Xcode (Settings, Accounts). You can also choose the team in Xcode.');

    const make = async () => {
      const c = Gen.check(o);
      if (c.errors) throw new Error(c.errors.join('. '));
      const site = await siteFiles();
      const icon = pic.files && pic.files[0] ? await appIcons(pic.files[0], c.opts.iconColor) : null;
      return Gen.generate({
        project: p,
        options: c.opts,
        site,
        icon,
        template: async (t) => {
          const r = await fetch('../mobile/' + t);
          if (!r.ok) throw new Error('Could not read the template ' + t);
          return r.text();
        },
        deflate: window.CompressionStream ? deflate : null,
      });
    };
    const enc = new TextEncoder();
    const bytes = (d) => (typeof d === 'string' ? enc.encode(d) : d);
    const fail = (e) => {
      out.textContent = e.message;
      out.className = 'd-error';
    };
    const okMsg = (t) => {
      out.textContent = t;
      out.className = 'd-hint';
    };
    const base = Gen.slug(p.name) + '-app';
    let dirInput = null;
    if (api.server) {
      const def = (api.info && api.info.folders && api.info.folders.sites ? api.info.folders.sites + '/' : '') + base;
      dirInput = input('text', p.appDir || def, () => {});
      field(sec, 'Folder', dirInput, 'Made if it does not exist; the files the designer makes are replaced', true);
    }
    const r = U.el('div', 'd-row', sec);
    const out = U.el('div', 'd-hint', sec);
    if (api.server) {
      const go = U.el('button', 'd-btn d-btn-primary', r);
      go.textContent = 'Make the app';
      go.onclick = async () => {
        go.disabled = true;
        try {
          const files = await make();
          const dir = dirInput.value.trim();
          const res = await api.call('POST', 'app/' + encodeURIComponent(p.name), {
            dir,
            files: files.map((f) => ({ path: f.path, data: b64(bytes(f.data)) })),
          });
          if (p.appDir !== dir) {
            p.appDir = dir;
            changed('none');
          }
          okMsg(res.files + ' files written to ' + res.dir + '. Open its android folder in Android Studio, or its ios folder in Xcode on a Mac' + (res.android ? ', or build the Android app here.' : '.'));
          build.hidden = !res.android;
          build.dataset.dir = res.dir;
          log('info', 'Made the app of ' + p.name + ' in ' + res.dir);
        } catch (e) {
          fail(e);
        }
        go.disabled = false;
      };
    }
    const zip = U.el('button', 'd-btn', r);
    zip.textContent = 'Download as a ZIP file';
    zip.onclick = async () => {
      zip.disabled = true;
      try {
        const files = await make();
        download(base + '.zip', makeZip(files.map((f) => ({ path: base + '/' + f.path, data: bytes(f.data) }))), 'application/zip');
        okMsg('Unpack it and see README.md in it.');
      } catch (e) {
        fail(e);
      }
      zip.disabled = false;
    };
    // The Android app built here, when VSCP Works finds Gradle and the Android SDK
    const build = U.el('button', 'd-btn', r);
    build.textContent = 'Build the Android app';
    build.hidden = true;
    const logBox = U.el('pre', 'd-buildlog', sec);
    logBox.hidden = true;
    build.onclick = async () => {
      build.disabled = true;
      logBox.hidden = false;
      logBox.textContent = '';
      try {
        await api.call('POST', 'app-build', { dir: build.dataset.dir });
        for (;;) {
          await new Promise((res) => setTimeout(res, 1500));
          const st = await api.call('GET', 'app-build');
          logBox.textContent = st.log || '';
          logBox.scrollTop = logBox.scrollHeight;
          if (st.running) continue;
          if (st.ok) okMsg('The Android app: ' + st.apk + '. Install it with adb install -r, or copy it to the phone.');
          else fail(new Error(st.error || 'The build failed: see the log'));
          break;
        }
      } catch (e) {
        fail(e);
      }
      build.disabled = false;
    };
  }

  function b64(u8) {
    let s = '';
    for (let i = 0; i < u8.length; i += 0x8000) s += String.fromCharCode.apply(null, u8.subarray(i, i + 0x8000));
    return btoa(s);
  }

  async function deflate(u8) {
    const cs = new CompressionStream('deflate');
    const res = new Response(new Blob([u8]).stream().pipeThrough(cs));
    return new Uint8Array(await res.arrayBuffer());
  }

  // The icons from a picture: Android's foreground (432 x 432, the picture
  // in the middle 288, where every launcher shows it) and iOS (1024 x 1024,
  // no transparency: the icon colour behind the picture)
  async function appIcons(file, bg) {
    let img;
    try {
      img = await createImageBitmap(file);
    } catch (e) {
      // SVG: through an <img>
      img = await new Promise((res, rej) => {
        const i = new Image();
        i.onload = () => res(i);
        i.onerror = () => rej(new Error('Could not read the picture ' + file.name));
        i.src = URL.createObjectURL(file);
      });
    }
    const draw = (size, inner, fill) => {
      const c = document.createElement('canvas');
      c.width = c.height = size;
      const g = c.getContext('2d');
      if (fill) {
        g.fillStyle = fill;
        g.fillRect(0, 0, size, size);
      }
      const w = img.width || size;
      const h = img.height || size;
      const k = inner / Math.max(w, h);
      g.imageSmoothingQuality = 'high';
      g.drawImage(img, (size - w * k) / 2, (size - h * k) / 2, w * k, h * k);
      if (!fill) return new Promise((res) => c.toBlob((bl) => bl.arrayBuffer().then((a) => res(new Uint8Array(a))), 'image/png'));
      // The App Store takes no icon with an alpha channel: RGB only
      const px = g.getImageData(0, 0, size, size).data;
      const rgb = new Uint8Array(size * size * 3);
      for (let i = 0, j = 0; i < px.length; i += 4, j += 3) {
        rgb[j] = px[i];
        rgb[j + 1] = px[i + 1];
        rgb[j + 2] = px[i + 2];
      }
      return window.VscpAppGen.png(size, rgb, window.CompressionStream ? deflate : null);
    };
    return { android: await draw(432, 288, null), ios: await draw(1024, 1024, bg) };
  }

  // ---------------------------------------------------------------------------
  // Snippets: widgets, or a whole page, to use again in other projects
  // ---------------------------------------------------------------------------
  //
  // A snippet file (name.vscpsnip.json) holds the widgets with their code,
  // and what they need from the project: the custom widgets they are made
  // with, the connections they name (without passwords) and the variables
  // they use. With "page" it is a whole page, added as a new page.

  const SNIPPET_FORMAT = 'vscp-ui-snippet/1';
  const SNIPPET_EXT = '.vscpsnip.json';

  // Every value of the widgets' properties (deep), for what they name
  function eachProp(v, fn, key) {
    if (Array.isArray(v)) v.forEach((x) => eachProp(x, fn, key));
    else if (v && typeof v === 'object') for (const k of Object.keys(v)) eachProp(v[k], fn, k);
    else fn(key, v);
  }

  function makeSnippet(widgets, pg, name, description) {
    const p = S.project;
    const ws = widgets.map((w) => U.clone(w));
    const types = new Set(ws.map((w) => w.type));
    const conns = new Set();
    for (const w of ws) eachProp(w.props, (k, v) => k === 'conn' && v && conns.add(v));
    const text = JSON.stringify(ws) + (pg ? JSON.stringify(pg.scripts || {}) : '');
    const used = (n) => new RegExp('(^|[^A-Za-z0-9_$])' + n.replace(/[$]/g, '\\$') + '($|[^A-Za-z0-9_$])').test(text);
    const customTypes = (src) => Array.from(String(src).matchAll(/VscpUI\.widget\(\s*['"`]([^'"`]+)/g), (m) => m[1]);
    const snip = {
      format: SNIPPET_FORMAT,
      name: name,
      description: description || '',
      created: new Date().toISOString(),
      widgets: ws,
      customWidgets: (p.customWidgets || []).filter((cw) => customTypes(cw.source).some((t) => types.has(t))).map((cw) => ({ name: cw.name, source: cw.source })),
      connections: (p.connections || [])
        .filter((c) => conns.has(c.name))
        .map((c) => {
          const o = U.clone(c);
          // A snippet is passed around: no secrets in it
          delete o.password;
          delete o.default;
          o.askCredentials = true;
          return o;
        }),
      variables: (p.variables || []).filter((v) => v.name && used(v.name)).map((v) => U.clone(v)),
    };
    if (pg) {
      snip.page = { name: pg.name, title: pg.title, icon: pg.icon, scripts: U.clone(pg.scripts || {}) };
      for (const k of Object.keys(pg)) if (!['id', 'widgets', 'name', 'title', 'icon', 'scripts'].includes(k)) snip.page[k] = U.clone(pg[k]);
    }
    return snip;
  }

  function checkSnippet(snip) {
    if (!snip || typeof snip !== 'object' || snip.format !== SNIPPET_FORMAT || !Array.isArray(snip.widgets)) throw new Error('Not a VSCP UI snippet');
    for (const w of snip.widgets) if (!w || typeof w.type !== 'string' || typeof w.name !== 'string') throw new Error('The snippet has a widget without a type or a name');
  }

  // Put a snippet in the project; returns what was done, for the user
  function insertSnippet(snip) {
    checkSnippet(snip);
    const p = S.project;
    const notes = [];
    willChange();

    // What the widgets need: custom widgets first, so their types are known
    for (const cw of snip.customWidgets || []) {
      const have = p.customWidgets.find((x) => x.name === cw.name);
      if (!have) {
        p.customWidgets.push({ name: cw.name, source: cw.source });
        notes.push('custom widget ' + cw.name + ' added');
      } else if (have.source !== cw.source) notes.push('custom widget ' + cw.name + ': the project has its own, kept');
    }
    loadCustomWidgets();
    for (const c of snip.connections || []) {
      if (p.connections.some((x) => x.name === c.name)) continue;
      p.connections.push(Object.assign(U.clone(c), { default: false }));
      notes.push('connection ' + c.name + ' added (check its server and login in Settings)');
    }
    if ((snip.variables || []).length) {
      p.variables = p.variables || [];
      for (const v of snip.variables) {
        if (p.variables.some((x) => x.name === v.name)) continue;
        p.variables.push(U.clone(v));
        notes.push('variable ' + v.name + ' added');
      }
    }

    // A whole page, or the widgets on this page
    let target = page();
    if (snip.page) {
      let name = snip.page.name || snip.name || 'Page';
      const base = name;
      for (let i = 2; p.pages.some((x) => x.name === name); i++) name = base + ' ' + i;
      target = Object.assign(U.clone(snip.page), { id: newId('p'), name, widgets: [] });
      target.scripts = target.scripts || {};
      p.pages.push(target);
    }

    // New ids, and names that are free (references among them follow)
    const renamed = {};
    const ws = [];
    for (const src of snip.widgets) {
      const def = defOf(src);
      if (def.slot && target.widgets.concat(ws).some((w) => defOf(w).slot === def.slot)) {
        notes.push(src.name + ' left out: the page has a ' + def.title.toLowerCase() + ' already');
        continue;
      }
      const w = U.clone(src);
      w.id = newId('w');
      w.props = w.props || {};
      const taken = new Set(allWidgets().map((x) => x.w.name).concat(ws.map((x) => x.name)));
      if (taken.has(w.name)) {
        let i = 2;
        const b = w.name.replace(/\d+$/, '') || w.type;
        while (taken.has(b + i)) i++;
        renamed[w.name] = b + i;
        w.name = b + i;
      }
      ws.push(w);
    }
    const olds = Object.keys(renamed);
    if (olds.length) {
      const fixText = (t) => {
        let r = String(t);
        for (const o of olds) {
          const e = o.replace(/[$]/g, '\\$');
          r = r.replace(new RegExp('\\bw\\.' + e + '(?![A-Za-z0-9_$])', 'g'), 'w.' + renamed[o]).replace(new RegExp('w\\[([\'"])' + e + '\\1\\]', 'g'), "w['" + renamed[o] + "']");
        }
        return r;
      };
      const fixProps = (v) => {
        if (Array.isArray(v)) return v.map(fixProps);
        if (v && typeof v === 'object') {
          for (const k of Object.keys(v)) {
            if (k === 'widget' && typeof v[k] === 'string' && renamed[v[k]]) v[k] = renamed[v[k]];
            else v[k] = fixProps(v[k]);
          }
        }
        return v;
      };
      for (const w of ws) {
        fixProps(w.props);
        if (w.scripts) for (const k of Object.keys(w.scripts)) w.scripts[k] = fixText(w.scripts[k]);
      }
      if (snip.page) for (const k of Object.keys(target.scripts)) target.scripts[k] = fixText(target.scripts[k]);
      notes.push('renamed: ' + olds.map((o) => o + ' → ' + renamed[o]).join(', '));
    }

    // On this page: below what is there, for each device
    if (!snip.page) {
      const devices = new Set();
      for (const w of ws) for (const d of Object.keys(w.layout || {})) devices.add(d);
      for (const d of devices) {
        let bottom = 0;
        for (const w of target.widgets) {
          const l = w.layout && w.layout[d];
          if (l) bottom = Math.max(bottom, l.y + l.h);
        }
        const top = Math.min(...ws.filter((w) => w.layout && w.layout[d]).map((w) => w.layout[d].y));
        for (const w of ws) if (w.layout && w.layout[d]) w.layout[d].y += bottom - top;
      }
    }
    target.widgets.push(...ws);
    changed();
    if (snip.page) showPageById(target.id);
    else {
      S.selected = ws.length ? ws[0].id : null;
      refreshAll();
    }
    renderPalette();
    const msg = 'Added the snippet ' + (snip.name || '') + ': ' + ws.length + ' widget' + (ws.length === 1 ? '' : 's') + (snip.page ? ' on the new page ' + target.name : '');
    log('info', msg + (notes.length ? '; ' + notes.join('; ') : ''));
    toast(msg + (notes.length ? '. ' + notes.join('. ') + '.' : '.'));
  }

  async function readSnippetFile(file) {
    if (file.size > 32 * 1024 * 1024) throw new Error('The file is too large for a snippet');
    let snip;
    try {
      snip = JSON.parse(await file.text());
    } catch (e) {
      throw new Error(file.name + ' is not JSON: ' + e.message);
    }
    checkSnippet(snip);
    return snip;
  }

  function openSnippets(selectedIds) {
    const dlg = dialog('Snippets');
    const b = dlg.body;
    const pg = page();
    U.el('p', '', b).textContent =
      'A snippet is a part of an interface to use again: widgets with their code, or a whole page. It takes along the custom widgets, connections (without passwords) and variables the widgets need.';

    // Save
    const sec = U.el('details', 'd-sec', b);
    sec.open = true;
    U.el('summary', '', sec).textContent = 'Save a snippet from the page ' + pg.name;
    const chosen = new Set(selectedIds && selectedIds.length ? selectedIds : []);
    const whole = input('checkbox', !chosen.size, (v) => {
      list.classList.toggle('d-disabled', v);
    });
    field(sec, 'The whole page', whole, 'With all its widgets, its settings and its code: it is added as a new page');
    const list = U.el('div', 'd-list d-snip-list' + (!chosen.size ? ' d-disabled' : ''), sec);
    for (const w of pg.widgets) {
      const it = U.el('label', 'd-list-item', list);
      const cb = U.el('input', '', it);
      cb.type = 'checkbox';
      cb.checked = chosen.has(w.id);
      cb.onchange = () => {
        if (cb.checked) chosen.add(w.id);
        else chosen.delete(w.id);
        if (cb.checked && whole.checked) {
          whole.checked = false;
          list.classList.remove('d-disabled');
        }
      };
      U.el('span', 'd-grow', it).textContent = w.name;
      U.el('span', 'd-badge', it).textContent = defOf(w).title || w.type;
    }
    const nameIn = input('text', (chosen.size === 1 ? findWidget([...chosen][0]).w.name : pg.name).replace(/[^A-Za-z0-9_.-]+/g, '_').slice(0, 64), () => {});
    field(sec, 'Name', nameIn, 'Letters, digits, _ . and -; the file name too');
    const descIn = input('text', '', () => {});
    field(sec, 'Description', descIn, 'Optional: what it is for');
    const out = U.el('div', 'd-hint', sec);
    const build = () => {
      const name = nameIn.value.trim();
      if (!/^[A-Za-z0-9_][A-Za-z0-9_.-]{0,63}$/.test(name) || name.includes('..')) throw new Error('Give the snippet a name: letters, digits, _ . and -');
      const ws = whole.checked ? pg.widgets : pg.widgets.filter((w) => chosen.has(w.id));
      if (!ws.length && !whole.checked) throw new Error('Choose the widgets, or the whole page');
      return makeSnippet(ws, whole.checked ? pg : null, name, descIn.value.trim());
    };
    const r = U.el('div', 'd-row', sec);
    if (api.server) {
      const keep = U.el('button', 'd-btn d-btn-primary', r);
      keep.textContent = 'Save in the library';
      keep.onclick = async () => {
        try {
          const snip = build();
          await api.call('PUT', 'snippets/' + encodeURIComponent(snip.name), snip);
          out.textContent = 'Saved in the snippet library as ' + snip.name + '.';
          out.className = 'd-hint';
          drawLib();
        } catch (e) {
          out.textContent = e.message;
          out.className = 'd-error';
        }
      };
    }
    const dl = U.el('button', 'd-btn', r);
    dl.textContent = 'Download';
    dl.onclick = () => {
      try {
        const snip = build();
        download(snip.name + SNIPPET_EXT, JSON.stringify(snip, null, 1), 'application/json');
      } catch (e) {
        out.textContent = e.message;
        out.className = 'd-error';
      }
    };

    // Add
    const sec2 = U.el('details', 'd-sec', b);
    sec2.open = true;
    U.el('summary', '', sec2).textContent = 'Add a snippet to the page ' + pg.name;
    const libBox = U.el('div', '', sec2);
    const drawLib = async () => {
      if (!api.server) return;
      libBox.innerHTML = '';
      let items = [];
      try {
        items = await api.call('GET', 'snippets');
      } catch (e) {
        U.el('div', 'd-error', libBox).textContent = e.message;
        return;
      }
      if (!items.length) {
        U.el('div', 'd-hint', libBox).textContent = 'The snippet library ' + ((api.info && api.info.folders && api.info.folders.snippets) || '') + ' is empty.';
        return;
      }
      const l = U.el('div', 'd-list', libBox);
      for (const sn of items) {
        const it = U.el('div', 'd-list-item', l);
        const t = U.el('span', 'd-grow', it);
        t.innerHTML = esc(sn.name) + (sn.description ? '<br><small class="d-hint">' + esc(sn.description) + '</small>' : '');
        U.el('span', 'd-badge', it).textContent = sn.page ? 'page' : sn.widgets + ' widget' + (sn.widgets === 1 ? '' : 's');
        const add = U.el('button', 'd-btn d-btn-small', it);
        add.textContent = 'Add';
        add.onclick = async () => {
          try {
            insertSnippet(await api.call('GET', 'snippets/' + encodeURIComponent(sn.name)));
            dlg.close();
          } catch (e) {
            toast(e.message, true);
          }
        };
        const del = U.el('button', 'd-btn d-btn-small d-btn-danger', it);
        del.textContent = 'Delete';
        del.onclick = async () => {
          if (!confirm('Delete the snippet ' + sn.name + ' from the library?')) return;
          try {
            await api.call('DELETE', 'snippets/' + encodeURIComponent(sn.name));
            drawLib();
          } catch (e) {
            toast(e.message, true);
          }
        };
      }
    };
    drawLib();
    const r2 = U.el('div', 'd-row', sec2);
    const fileBtn = U.el('button', 'd-btn', r2);
    fileBtn.textContent = 'From a file…';
    const fileIn = input('file', '', () => {}, { accept: SNIPPET_EXT + ',.json,application/json' });
    fileIn.hidden = true;
    r2.appendChild(fileIn);
    fileBtn.onclick = () => fileIn.click();
    fileIn.onchange = async () => {
      const f = fileIn.files && fileIn.files[0];
      if (!f) return;
      try {
        insertSnippet(await readSnippetFile(f));
        dlg.close();
      } catch (e) {
        toast(e.message, true);
      }
      fileIn.value = '';
    };
    if (S.clipboard) {
      const clip = U.el('button', 'd-btn', r2);
      clip.textContent = 'The copied widget';
      clip.title = 'Paste the widget copied with Ctrl+C or Copy';
      clip.onclick = () => {
        insertSnippet(makeSnippet([S.clipboard], null, S.clipboard.name, ''));
        dlg.close();
      };
    }
    dlg.button('Close', dlg.close, 'd-btn-primary');
  }

  // A snippet file dropped on the designer is added to the page
  document.addEventListener('dragover', (e) => {
    if (e.dataTransfer && Array.from(e.dataTransfer.items || []).some((i) => i.kind === 'file')) e.preventDefault();
  });
  document.addEventListener('drop', async (e) => {
    const f = e.dataTransfer && e.dataTransfer.files && e.dataTransfer.files[0];
    if (!f || !/\.vscpsnip\.json$/i.test(f.name) || !S.project) return;
    e.preventDefault();
    try {
      insertSnippet(await readSnippetFile(f));
    } catch (err) {
      toast(err.message, true);
    }
  });

  async function preview() {
    if (!(await save())) return;
    if (api.server) {
      window.open('/preview/' + encodeURIComponent(S.project.name) + '/', 'vscpui-preview-' + S.project.name);
      return;
    }
    // No server: a page made in the browser
    const html =
      '<!DOCTYPE html><html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><base href="' +
      new URL('../site/', location.href).href +
      '"><link rel="stylesheet" href="vscpui/vscpui.css"></head><body class="vui-root"><script src="vscpui/vscpui-core.js"></scr' +
      'ipt><script src="vscpui/vscpui-conn.js"></scr' +
      'ipt><script src="vscpui/vscpui-widgets.js"></scr' +
      'ipt><script src="vscpui/vscpui-dashboard.js"></scr' +
      'ipt><script src="vscpui/vscpui-science.js"></scr' +
      'ipt><script src="vscpui/vscpui-ext.js"></scr' +
      'ipt><script>' +
      appJs(S.project).replace(/<\/script/gi, '<\\/script') +
      '</scr' +
      'ipt></body></html>';
    const url = URL.createObjectURL(new Blob([html], { type: 'text/html' }));
    window.open(url, '_blank');
  }

  // ---------------------------------------------------------------------------
  // Run mode: the interface with live data in the canvas
  // ---------------------------------------------------------------------------

  function setMode(m) {
    S.mode = m;
    $('#runBtn').classList.toggle('d-on', m === 'run');
    $('#runBtn').textContent = m === 'run' ? '■ Stop' : '▶ Run';
    document.body.classList.toggle('d-running', m === 'run');
    if (m === 'run') {
      $('#console').classList.remove('d-closed');
      $('#consoleToggle').textContent = 'Hide';
      log('info', 'Running ' + S.project.name + ': the connections are opened.');
    } else log('info', 'Stopped.');
    // A fresh canvas for each run, so nothing is left from the last one
    S.frame = null;
    $('#canvas').src = 'canvas.html?' + m + '=' + Date.now();
    sizeCanvas();
    setTimeout(() => activateTab($('.d-tabs .d-tab-on').dataset.tab), 50);
  }

  // ---------------------------------------------------------------------------
  // Keys, menus and small helpers
  // ---------------------------------------------------------------------------

  function handleKey(e) {
    const mod = e.ctrlKey || e.metaKey;
    const k = e.key;
    if (mod && (k === 'z' || k === 'Z')) {
      if (e.shiftKey) redo();
      else undo();
      return true;
    }
    if (mod && (k === 'y' || k === 'Y')) {
      redo();
      return true;
    }
    if (mod && (k === 's' || k === 'S')) {
      save();
      return true;
    }
    if (mod && (k === 'o' || k === 'O')) {
      openProjects();
      return true;
    }
    if (k === 'F5') {
      setMode(S.mode === 'run' ? 'design' : 'run');
      return true;
    }
    if (k === 'F7') {
      const x = S.selected && findWidget(S.selected);
      openCode(x ? { kind: 'widget', id: x.w.id, event: defOf(x.w).defaultEvent || defOf(x.w).events[0] } : { kind: 'page', id: page().id });
      return true;
    }
    if (S.mode !== 'design' || !S.selected) return false;
    const x = findWidget(S.selected);
    if (!x) return false;
    if (k === 'Delete' || k === 'Backspace') {
      deleteWidget(S.selected);
      return true;
    }
    if (mod && (k === 'c' || k === 'C')) {
      S.clipboard = U.clone(x.w);
      return true;
    }
    if (mod && (k === 'v' || k === 'V')) {
      if (S.clipboard) duplicateWidget(null, S.clipboard);
      return true;
    }
    if (mod && (k === 'd' || k === 'D')) {
      duplicateWidget(S.selected);
      return true;
    }
    if (k === 'Escape') {
      select(null);
      return true;
    }
    const dirs = { ArrowLeft: [-1, 0], ArrowRight: [1, 0], ArrowUp: [0, -1], ArrowDown: [0, 1] };
    if (dirs[k] && defOf(x.w).visual && !defOf(x.w).slot) {
      willChange('arrow:' + x.w.id + (e.shiftKey ? 's' : 'm'));
      materialize(x.p);
      const l = x.w.layout[S.device];
      const cols = VscpUI.layout.settings(S.project).cols[effectiveDevice()];
      const [dx, dy] = dirs[k];
      if (e.shiftKey) {
        l.w = U.clamp(l.w + dx, 1, cols - l.x);
        l.h = Math.max(1, l.h + dy);
      } else {
        l.x = U.clamp(l.x + dx, 0, cols - l.w);
        l.y = Math.max(0, l.y + dy);
      }
      changed('layout');
      renderProps();
      return true;
    }
    return false;
  }

  function contextMenu(id, x, y) {
    const m = $('#ctxMenu');
    const wx = findWidget(id);
    if (!wx) return;
    const def = defOf(wx.w);
    m.innerHTML = '';
    const item = (t, fn) => {
      const b = U.el('button', '', m);
      b.textContent = t;
      b.onclick = () => {
        m.hidden = true;
        fn();
      };
    };
    item('Code…', () => openCode({ kind: 'widget', id, event: def.defaultEvent || def.events[0] }));
    item('Duplicate', () => duplicateWidget(id));
    item('Copy', () => (S.clipboard = U.clone(wx.w)));
    item('Save as a snippet…', () => openSnippets([id]));
    if (def.visual && !def.slot) {
      U.el('hr', '', m);
      item('Bring to front', () => bringTo(id, true));
      item('Send to back', () => bringTo(id, false));
    }
    U.el('hr', '', m);
    item('Delete', () => deleteWidget(id));
    m.hidden = false;
    m.style.left = Math.min(x, innerWidth - 190) + 'px';
    m.style.top = Math.min(y, innerHeight - m.offsetHeight - 8) + 'px';
  }
  document.addEventListener('mousedown', (e) => {
    if (!e.target.closest('#ctxMenu')) $('#ctxMenu').hidden = true;
  });

  function log(level, msg) {
    const body = $('#consoleBody');
    const line = U.el('div', level === 'error' ? 'd-err' : level === 'warn' ? 'd-warn' : level === 'rx' ? 'd-rx' : level === 'tx' ? 'd-tx' : '', body);
    line.textContent = new Date().toLocaleTimeString() + '  ' + msg;
    while (body.childElementCount > 500) body.firstElementChild.remove();
    body.scrollTop = body.scrollHeight;
  }

  let toastTimer = null;
  function toast(text, error) {
    let t = $('.d-toast');
    if (!t) t = U.el('div', 'd-toast', document.body);
    t.className = 'd-toast' + (error ? ' d-toast-error' : '');
    t.textContent = text;
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => t.remove(), 3500);
  }

  function pickFile(accept, fn) {
    const i = document.createElement('input');
    i.type = 'file';
    i.accept = accept;
    i.onchange = async () => {
      const f = i.files[0];
      if (f) fn(await f.text(), f);
    };
    i.click();
  }

  function download(name, data, type) {
    const url = URL.createObjectURL(new Blob([data], { type }));
    const a = document.createElement('a');
    a.href = url;
    a.download = name;
    document.body.appendChild(a);
    a.click();
    a.remove();
    setTimeout(() => URL.revokeObjectURL(url), 2000);
  }

  // A ZIP file without compression (enough for a few hundred kilobytes)
  const CRC = (() => {
    const t = new Uint32Array(256);
    for (let n = 0; n < 256; n++) {
      let c = n;
      for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
      t[n] = c >>> 0;
    }
    return t;
  })();
  function crc32(d) {
    let c = 0xffffffff;
    for (let i = 0; i < d.length; i++) c = CRC[(c ^ d[i]) & 255] ^ (c >>> 8);
    return (c ^ 0xffffffff) >>> 0;
  }
  function makeZip(files) {
    const enc = new TextEncoder();
    const parts = [];
    const central = [];
    let offset = 0;
    const now = new Date();
    const dosTime = (now.getHours() << 11) | (now.getMinutes() << 5) | (now.getSeconds() >> 1);
    const dosDate = ((now.getFullYear() - 1980) << 9) | ((now.getMonth() + 1) << 5) | now.getDate();
    for (const f of files) {
      const name = enc.encode(f.path);
      const data = f.data;
      const crc = crc32(data);
      const h = new DataView(new ArrayBuffer(30));
      h.setUint32(0, 0x04034b50, true);
      h.setUint16(4, 20, true);
      h.setUint16(6, 0x0800, true);
      h.setUint16(8, 0, true);
      h.setUint16(10, dosTime, true);
      h.setUint16(12, dosDate, true);
      h.setUint32(14, crc, true);
      h.setUint32(18, data.length, true);
      h.setUint32(22, data.length, true);
      h.setUint16(26, name.length, true);
      h.setUint16(28, 0, true);
      parts.push(new Uint8Array(h.buffer), name, data);
      const c = new DataView(new ArrayBuffer(46));
      c.setUint32(0, 0x02014b50, true);
      c.setUint16(4, 20, true);
      c.setUint16(6, 20, true);
      c.setUint16(8, 0x0800, true);
      c.setUint16(10, 0, true);
      c.setUint16(12, dosTime, true);
      c.setUint16(14, dosDate, true);
      c.setUint32(16, crc, true);
      c.setUint32(20, data.length, true);
      c.setUint32(24, data.length, true);
      c.setUint16(28, name.length, true);
      c.setUint32(42, offset, true);
      central.push(new Uint8Array(c.buffer), name);
      offset += 30 + name.length + data.length;
    }
    const csize = central.reduce((a, b) => a + b.length, 0);
    const e = new DataView(new ArrayBuffer(22));
    e.setUint32(0, 0x06054b50, true);
    e.setUint16(8, files.length, true);
    e.setUint16(10, files.length, true);
    e.setUint32(12, csize, true);
    e.setUint32(16, offset, true);
    return new Blob(parts.concat(central, [new Uint8Array(e.buffer)]));
  }
  S.makeZip = makeZip;
  S.siteFiles = siteFiles;
  S.snippets = { make: makeSnippet, insert: insertSnippet, open: openSnippets };

  // ---------------------------------------------------------------------------
  // Start
  // ---------------------------------------------------------------------------

  function wire() {
    document.addEventListener('click', (e) => {
      const b = e.target.closest('[data-cmd]');
      if (!b || !S.project) return;
      const c = b.dataset.cmd;
      if (c === 'open') openProjects();
      else if (c === 'addPage') addPage();
      else if (c === 'rotate') {
        S.landscape = !S.landscape;
        renderCanvas();
      } else if (c === 'undo') undo();
      else if (c === 'redo') redo();
      else if (c === 'code') handleKey({ key: 'F7' });
      else if (c === 'settings') openSettings();
      else if (c === 'run') setMode(S.mode === 'run' ? 'design' : 'run');
      else if (c === 'preview') preview();
      else if (c === 'export') openExport();
      else if (c === 'snippets') openSnippets(S.selected ? [S.selected] : []);
      else if (c === 'clearConsole') $('#consoleBody').innerHTML = '';
      else if (c === 'toggleConsole') {
        const cl = $('#console').classList.toggle('d-closed');
        b.textContent = cl ? 'Show' : 'Hide';
        sizeCanvas();
      }
    });
    for (const b of $$('[data-device]')) b.onclick = () => setDevice(b.dataset.device);
    $('#zoomSelect').onchange = (e) => {
      S.zoom = e.target.value;
      sizeCanvas();
    };
    $('#pageSelect').onchange = (e) => showPageById(e.target.value);
    for (const b of $$('.d-tabs button')) b.onclick = () => activateTab(b.dataset.tab);
    document.addEventListener('keydown', (e) => {
      if ($('.d-overlay')) return;
      const inField = /^(INPUT|TEXTAREA|SELECT)$/.test(document.activeElement.tagName);
      if (inField && !(e.ctrlKey || e.metaKey) && e.key !== 'F5' && e.key !== 'F7') return;
      if (inField && (e.key === 'z' || e.key === 'y' || e.key === 'c' || e.key === 'v')) return;
      if (handleKey(e)) e.preventDefault();
    });
    window.addEventListener('resize', sizeCanvas);
    window.addEventListener('beforeunload', (e) => {
      if (S.dirty) {
        save();
        e.preventDefault();
      }
    });
    // The stage can take drops too (beside the device)
    $('#stage').addEventListener('dragover', (e) => S.dragType && e.preventDefault());
  }

  async function start() {
    wire();
    $('#console').classList.add('d-closed');
    $('#consoleToggle').textContent = 'Show';
    S.device = localStorage.getItem('vscpui-designer:device') || 'desktop';
    await api.init();
    S.events = await api.events();
    renderPalette();
    const want = new URLSearchParams(location.search).get('project') || localStorage.getItem('vscpui-designer:last');
    if (want) {
      try {
        S.project = normalize(await api.load(want));
        afterOpen();
      } catch (e) {
        S.project = null;
      }
    }
    if (!S.project) openProjects(true);
    log('info', api.server ? 'Connected to VSCP Works.' : 'VSCP Works is not reached: projects are kept in this browser.');
  }

  start();
})();
