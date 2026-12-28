/*
  VSCP UI runtime: the built-in widgets

  A widget is registered with VscpUI.widget(type, definition). The
  definition lists its properties (shown in the designer), the script
  events it fires, its actions and outputs, and the functions that draw
  it. See "Custom widgets" in the designer manual.

  This file is part of VSCP Works (https://www.vscp.org)
  The MIT License (MIT)
  Copyright (c) 2000-2026 Ake Hedman, the VSCP project <info@vscp.org>
*/

(function (global) {
  'use strict';

  const VscpUI = global.VscpUI;
  const U = VscpUI.util;
  const W = VscpUI.widget;

  // ---- property helpers

  const source = (name, label, dflt) => ({ name: name || 'source', label: label || 'Data source', type: 'source', default: dflt || null, group: 'Data' });
  const sendEvt = (name, label, dflt) => ({ name, label, type: 'event', default: dflt || null, group: 'Send' });
  const control = (type, data) => ({ conn: '', vscpClass: 30, vscpType: type, guid: '', data });
  const NUM = (name, label, dflt, group) => ({ name, label, type: 'number', default: dflt, group: group || 'General' });
  const TXT = (name, label, dflt, group) => ({ name, label, type: 'text', default: dflt, group: group || 'General' });
  const BOOL = (name, label, dflt, group) => ({ name, label, type: 'bool', default: dflt, group: group || 'General' });
  const SEL = (name, label, options, dflt, group) => ({ name, label, type: 'select', options, default: dflt, group: group || 'General' });
  const COL = (name, label, dflt, group) => ({ name, label, type: 'color', default: dflt, group: group || 'General' });
  const AREA = (name, label, dflt, group, hint) => ({ name, label, type: 'textarea', default: dflt, group: group || 'General', hint });
  const NOTATIONS = [
    { value: 'fixed', label: 'fixed (decimals)' },
    { value: 'si', label: 'SI prefix (4.70 kΩ)' },
    { value: 'engineering', label: 'engineering (470×10³)' },
    { value: 'scientific', label: 'scientific (4.70×10⁵)' },
  ];

  // ---- icons (24x24, drawn with currentColor)

  const svg = (body) =>
    '<svg viewBox="0 0 24 24" width="24" height="24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">' +
    body +
    '</svg>';
  const ICON = {
    topbar: svg('<rect x="3" y="4" width="18" height="16" rx="2"/><path d="M3 9h18M6 6.5h3"/>'),
    bottombar: svg('<rect x="3" y="4" width="18" height="16" rx="2"/><path d="M3 15h18M15 17.5h3"/>'),
    text: svg('<path d="M5 6h14M5 10h14M5 14h10M5 18h7"/>'),
    label: svg('<path d="M4 8h7M4 16h5"/><path d="M14 16V8h3.5a2 2 0 0 1 0 4H14"/>'),
    button: svg('<rect x="3" y="7" width="18" height="10" rx="5"/><path d="M9 12h6"/>'),
    buttongroup: svg('<rect x="2" y="7" width="20" height="10" rx="3"/><path d="M9 7v10M15 7v10"/>'),
    switch: svg('<rect x="2" y="7" width="20" height="10" rx="5"/><circle cx="16" cy="12" r="3"/>'),
    slider: svg('<path d="M3 12h18"/><circle cx="9" cy="12" r="3" fill="currentColor"/>'),
    input: svg('<rect x="3" y="7" width="18" height="10" rx="2"/><path d="M7 10v4"/>'),
    gauge: svg('<path d="M4 17a8 8 0 1 1 16 0"/><path d="M12 17l4-5"/>'),
    chart: svg('<path d="M3 20h18"/><path d="M4 16l5-6 4 3 7-8"/>'),
    map: svg('<path d="M9 4L3 6v14l6-2 6 2 6-2V4l-6 2-6-2z"/><path d="M9 4v14M15 6v14"/>'),
    clock: svg('<circle cx="12" cy="12" r="9"/><path d="M12 7v5l3 2"/>'),
    image: svg('<rect x="3" y="5" width="18" height="14" rx="2"/><circle cx="9" cy="10" r="2"/><path d="M21 16l-5-5-9 8"/>'),
    led: svg('<circle cx="12" cy="12" r="5" fill="currentColor"/><path d="M12 2v2M12 20v2M2 12h2M20 12h2M5 5l1.5 1.5M17.5 17.5L19 19M5 19l1.5-1.5M17.5 6.5L19 5"/>'),
    group: svg('<rect x="3" y="4" width="18" height="16" rx="2"/><path d="M3 8h18"/>'),
    eventlog: svg('<path d="M8 6h13M8 12h13M8 18h13M3 6h.01M3 12h.01M3 18h.01"/>'),
    html: svg('<path d="M8 8l-4 4 4 4M16 8l4 4-4 4M14 5l-4 14"/>'),
    stats: svg('<path d="M4 20V10M10 20V4M16 20v-7M22 20H2"/>'),
    alarm: svg('<path d="M12 3l9 16H3z"/><path d="M12 10v4M12 17h.01"/>'),
    calc: svg('<rect x="5" y="3" width="14" height="18" rx="2"/><path d="M8 7h8M8 12h.01M12 12h.01M16 12h.01M8 16h.01M12 16h.01M16 16h.01"/>'),
    timer: svg('<circle cx="12" cy="13" r="8"/><path d="M12 9v4l2 2M9 2h6"/>'),
    variable: svg('<path d="M7 4c-2 3-2 13 0 16M17 4c2 3 2 13 0 16M9.5 9l5 6M14.5 9l-5 6"/>'),
  };
  VscpUI.icons = Object.assign(VscpUI.icons || {}, ICON);

  // ---------------------------------------------------------------------------
  // Layout: bars and groups
  // ---------------------------------------------------------------------------

  function statusDot(app, el) {
    el.className = 'vui-status vui-status-' + app.connState();
    el.title = 'Connection: ' + app.connState();
  }

  W('topbar', {
    title: 'Top bar',
    category: 'Layout',
    icon: ICON.topbar,
    slot: 'top',
    size: { w: 12, h: 1 },
    props: [
      TXT('text', 'Title', '', 'General'),
      BOOL('menu', 'Menu button', true),
      BOOL('back', 'Back button', false),
      BOOL('forward', 'Forward button', false),
      TXT('right', 'Right text', ''),
      BOOL('status', 'Connection status', true),
      COL('color', 'Text colour', '', 'Appearance'),
      COL('background', 'Background', '', 'Appearance'),
      source('source', 'Data for the right text (${value})'),
    ],
    events: ['menu'],
    create(el) {
      const p = this.props;
      el.classList.add('vui-bar');
      const btn = (cls, label, fn) => {
        const b = U.el('button', 'vui-bar-btn ' + cls, el);
        b.type = 'button';
        b.setAttribute('aria-label', label);
        b.onclick = fn;
        return b;
      };
      if (p.menu)
        btn('vui-icon-menu', 'Menu', () => {
          this.fire('menu');
          this.app.toggleDrawer();
        });
      if (p.back) btn('vui-icon-back', 'Back', () => this.app.back());
      if (p.forward) btn('vui-icon-forward', 'Forward', () => this.app.forward());
      U.el('div', 'vui-bar-title', el).textContent = p.text || this.page.cfg.title || this.page.cfg.name || '';
      this.state.right = U.el('div', 'vui-bar-right', el);
      this.state.right.textContent = U.template(p.right, { value: this.value });
      if (p.status) {
        this.state.dot = U.el('span', '', el);
        statusDot(this.app, this.state.dot);
        // In the Android or iOS app the dot opens the settings (the server)
        if (!this.app.design && VscpUI.inApp()) this.state.dot.onclick = () => VscpUI.appSettings();
      }
    },
    value(v) {
      this.state.right.textContent = U.template(this.props.right || '${value}', { value: U.fmt(v) });
    },
    connChanged() {
      if (this.state.dot) statusDot(this.app, this.state.dot);
    },
  });

  W('bottombar', {
    title: 'Bottom bar',
    category: 'Layout',
    icon: ICON.bottombar,
    slot: 'bottom',
    size: { w: 12, h: 1 },
    props: [
      TXT('left', 'Left text', ''),
      TXT('center', 'Centre text', ''),
      BOOL('clock', 'Clock', true),
      BOOL('date', 'Date with the clock', false),
      BOOL('seconds', 'Seconds', true),
      BOOL('status', 'Connection status', true),
      COL('color', 'Text colour', '', 'Appearance'),
      COL('background', 'Background', '', 'Appearance'),
      source('source', 'Data for the centre text (${value})'),
    ],
    create(el) {
      const p = this.props;
      el.classList.add('vui-bar', 'vui-bar-bottom');
      U.el('div', 'vui-bar-left', el).textContent = p.left;
      this.state.center = U.el('div', 'vui-bar-center', el);
      this.state.center.textContent = U.template(p.center, { value: '' });
      const right = U.el('div', 'vui-bar-right', el);
      if (p.clock) {
        const c = U.el('span', 'vui-bar-clock', right);
        const tick = () => {
          const d = new Date();
          c.textContent =
            (p.date ? d.toLocaleDateString() + ' ' : '') +
            d.toLocaleTimeString([], { hour: '2-digit', minute: '2-digit', second: p.seconds ? '2-digit' : undefined });
        };
        tick();
        this.every(1000, tick);
      }
      if (p.status) {
        this.state.dot = U.el('span', '', right);
        statusDot(this.app, this.state.dot);
      }
    },
    value(v) {
      this.state.center.textContent = U.template(this.props.center || '${value}', { value: U.fmt(v) });
    },
    connChanged() {
      if (this.state.dot) statusDot(this.app, this.state.dot);
    },
  });

  W('group', {
    title: 'Group',
    category: 'Layout',
    icon: ICON.group,
    size: { w: 6, h: 4 },
    props: [TXT('title', 'Title', 'Group'), NUM('layer', 'Layer (z-order)', -1, 'Appearance')],
    create(el) {
      el.classList.add('vui-group');
    },
  });

  // ---------------------------------------------------------------------------
  // Display
  // ---------------------------------------------------------------------------

  W('text', {
    title: 'Text',
    category: 'Display',
    icon: ICON.text,
    frame: 'none',
    size: { w: 4, h: 1 },
    props: [
      AREA('text', 'Text', 'Text', 'General', '${value}, ${unit} and ${time} are replaced by the data'),
      SEL('align', 'Alignment', ['left', 'center', 'right'], 'left'),
      SEL('weight', 'Weight', ['normal', 'bold'], 'normal'),
      TXT('font', 'Font', '', 'Appearance'),
      NUM('decimals', 'Decimals', '', 'Data'),
      source(),
    ],
    create(el) {
      el.classList.add('vui-text');
      el.style.textAlign = this.props.align;
      el.style.fontWeight = this.props.weight;
      if (this.props.font) el.style.fontFamily = this.props.font;
      this.def.value.call(this, this.value, this.meta);
    },
    value(v, meta) {
      this.content.textContent = U.template(this.props.text, {
        vars: this.app.vars,
        value: U.fmt(v, this.props.decimals),
        unit: meta && meta.unitText != null ? meta.unitText : '',
        time: new Date().toLocaleTimeString(),
      });
    },
    update(name, v) {
      if (name !== 'text') return false;
      this.def.value.call(this, this.value, this.meta);
    },
  });

  W('label', {
    title: 'Label and value',
    category: 'Display',
    icon: ICON.label,
    size: { w: 3, h: 1 },
    props: [
      TXT('label', 'Label', 'Temperature'),
      TXT('unit', 'Unit', '°C'),
      NUM('decimals', 'Decimals (or significant digits)', 1),
      SEL('notation', 'Notation', NOTATIONS, 'fixed'),
      SEL(
        'layout',
        'Layout',
        [
          { value: 'row', label: 'row: label left, value right (row-spread)' },
          { value: 'column', label: 'column: value under the label (col-center)' },
          'row-left',
          'row-center',
          'row-right',
          'row-spread',
          'col-center',
        ],
        'row'
      ),
      NUM('valueSize', 'Value size (px)', ''),
      TXT('font', 'Font', '', 'Appearance'),
      COL('valueColor', 'Value colour', '', 'Appearance'),
      AREA('colors', 'Value colours', '', 'Data', 'value:colour pairs, e.g. 0:#2196f3, 20:#4caf50, 30:#f44336'),
      TXT('empty', 'Text before any data', '–', 'Data'),
      source(),
    ],
    create(el) {
      const p = this.props;
      const layout = { 'row-spread': 'row', 'col-center': 'column' }[p.layout] || p.layout || 'row';
      el.classList.add('vui-label', 'vui-label-' + layout);
      if (p.layout === 'col-center') el.classList.add('vui-label-col-center');
      if (p.font) el.style.fontFamily = p.font;
      U.el('span', 'vui-label-text', el).textContent = p.label;
      const v = (this.state.v = U.el('span', 'vui-label-value', el));
      if (U.num(p.valueSize, 0) > 0) v.style.fontSize = p.valueSize + 'px';
      if (p.valueColor) v.style.color = p.valueColor;
      this.state.stops = U.stops(p.colors);
      v.textContent = p.empty;
    },
    value(v) {
      const p = this.props;
      const sci = p.notation && p.notation !== 'fixed' && typeof v === 'number';
      this.state.v.textContent =
        v === undefined ? p.empty : sci ? U.sci(v, p.notation, p.decimals, p.unit) : U.fmt(v, p.decimals) + (p.unit ? ' ' + p.unit : '');
      if (this.state.stops.length && typeof v === 'number') this.state.v.style.color = U.stopColor(this.state.stops, v, p.valueColor || '');
    },
  });

  // Variables for HTML: escaped, so a variable cannot add HTML
  const escVars = (vars) => new Proxy({}, { get: (t, k) => (typeof k === 'string' && vars[k] !== undefined ? U.esc(vars[k]) : undefined) });

  W('html', {
    title: 'HTML',
    category: 'Display',
    icon: ICON.html,
    size: { w: 4, h: 2 },
    props: [AREA('html', 'HTML', '<b>${value}</b>', 'General', '${value} is replaced by the data'), NUM('decimals', 'Decimals', '', 'Data'), source()],
    create(el) {
      el.innerHTML = U.template(this.props.html, { value: '' });
    },
    value(v) {
      this.content.innerHTML = U.template(this.props.html, { value: U.esc(U.fmt(v, this.props.decimals)), vars: escVars(this.app.vars) });
    },
  });

  W('image', {
    title: 'Image',
    category: 'Display',
    icon: ICON.image,
    frame: 'none',
    size: { w: 3, h: 3 },
    props: [
      TXT('src', 'Image URL', ''),
      AREA('states', 'Image by value', '', 'Data', 'value:URL pairs, one per line, e.g. 0:off.png'),
      SEL('fit', 'Fit', ['contain', 'cover', 'fill'], 'contain'),
      TXT('alt', 'Description', ''),
      source(),
    ],
    create(el) {
      const img = (this.state.img = U.el('img', 'vui-image', el));
      img.alt = this.props.alt;
      img.style.objectFit = this.props.fit;
      if (this.props.src) img.src = this.props.src;
      else el.classList.add('vui-image-empty');
      // "value:URL" per line; the URL may contain ':' itself
      this.state.map = String(this.props.states || '')
        .split('\n')
        .map((l) => l.trim())
        .filter((l) => l.indexOf(':') > 0)
        .map((l) => {
          const i = l.indexOf(':');
          return { value: l.slice(0, i).trim(), url: l.slice(i + 1).trim() };
        });
    },
    value(v) {
      const hit = this.state.map.find((m) => String(m.value) === String(v));
      if (hit) this.state.img.src = hit.url;
    },
  });

  W('led', {
    title: 'Indicator',
    category: 'Display',
    icon: ICON.led,
    size: { w: 2, h: 1 },
    props: [
      TXT('label', 'Label', 'Status'),
      COL('onColor', 'On colour', '#2ecc71'),
      COL('offColor', 'Off colour', '#5f6368'),
      NUM('threshold', 'On above', 0, 'Data'),
      BOOL('blink', 'Blink when on', false),
      source('source', 'Data source', { mode: 'vscp', value: 'onoff' }),
    ],
    create(el) {
      el.classList.add('vui-led-wrap');
      this.state.led = U.el('span', 'vui-led', el);
      U.el('span', 'vui-led-label', el).textContent = this.props.label;
      this.def.value.call(this, this.value);
    },
    getters: {
      on() {
        return this.state.on;
      },
    },
    value(v) {
      const on = (this.state.on = v === true || (typeof v === 'number' && v > U.num(this.props.threshold, 0)) || v === 'on');
      const l = this.state.led;
      l.style.background = on ? this.props.onColor : this.props.offColor;
      l.style.boxShadow = on ? '0 0 10px ' + this.props.onColor : 'none';
      l.classList.toggle('vui-blink', on && this.props.blink);
    },
  });

  W('clock', {
    title: 'Clock',
    category: 'Display',
    icon: ICON.clock,
    size: { w: 3, h: 3 },
    props: [
      SEL('style', 'Style', ['digital', 'analog'], 'digital'),
      BOOL('seconds', 'Seconds', true),
      BOOL('date', 'Date', true),
      BOOL('hour12', '12 hour clock', false),
      TXT('timezone', 'Time zone', '', 'General'),
      TXT('label', 'Label', ''),
    ],
    create(el) {
      const p = this.props;
      el.classList.add('vui-clock');
      let tz = p.timezone || undefined;
      try {
        new Intl.DateTimeFormat([], { timeZone: tz });
      } catch (e) {
        tz = undefined;
      }
      if (p.label) U.el('div', 'vui-clock-label', el).textContent = p.label;
      if (p.style === 'analog') {
        const face = U.el('div', 'vui-clock-analog', el);
        let ticks = '';
        for (let i = 0; i < 12; i++) ticks += '<line x1="50" y1="6" x2="50" y2="' + (i % 3 ? 10 : 14) + '" transform="rotate(' + i * 30 + ' 50 50)"/>';
        face.innerHTML =
          '<svg viewBox="0 0 100 100"><circle cx="50" cy="50" r="47" class="vui-clock-face"/><g class="vui-clock-ticks">' +
          ticks +
          '</g><line class="vui-clock-h" x1="50" y1="50" x2="50" y2="27"/><line class="vui-clock-m" x1="50" y1="50" x2="50" y2="15"/>' +
          (p.seconds ? '<line class="vui-clock-s" x1="50" y1="56" x2="50" y2="12"/>' : '') +
          '<circle cx="50" cy="50" r="2.5" class="vui-clock-pin"/></svg>';
        const [h, m, s] = ['h', 'm', 's'].map((k) => face.querySelector('.vui-clock-' + k));
        const fmt = new Intl.DateTimeFormat('en-GB', { timeZone: tz, hour: 'numeric', minute: 'numeric', second: 'numeric', hour12: false });
        const tick = () => {
          const parts = Object.fromEntries(fmt.formatToParts(new Date()).map((x) => [x.type, Number(x.value)]));
          h.setAttribute('transform', 'rotate(' + (((parts.hour % 12) + parts.minute / 60) * 30) + ' 50 50)');
          m.setAttribute('transform', 'rotate(' + (parts.minute + parts.second / 60) * 6 + ' 50 50)');
          if (s) s.setAttribute('transform', 'rotate(' + parts.second * 6 + ' 50 50)');
        };
        tick();
        this.every(1000, tick);
      } else {
        const t = U.el('div', 'vui-clock-time', el);
        const d = p.date ? U.el('div', 'vui-clock-date', el) : null;
        const tf = new Intl.DateTimeFormat([], { timeZone: tz, hour: '2-digit', minute: '2-digit', second: p.seconds ? '2-digit' : undefined, hour12: !!p.hour12 });
        const df = new Intl.DateTimeFormat([], { timeZone: tz, weekday: 'short', year: 'numeric', month: 'short', day: 'numeric' });
        const tick = () => {
          const now = new Date();
          t.textContent = tf.format(now);
          if (d) d.textContent = df.format(now);
        };
        tick();
        this.every(p.seconds ? 1000 : 10000, tick);
      }
    },
  });

  // ---- gauge
  //
  // The types and properties follow the Node-RED Dashboard 2 gauge
  // (ui-gauge): gtype half, 3/4, tile, battery and tank, the needle or
  // rounded style, segments, prefix, suffix, units and icon. 'arc' (240°),
  // 'donut' and 'linear' are VSCP Works' own.

  const GAUGE_TYPES = [
    { value: 'arc', label: 'Arc (240°)' },
    { value: 'half', label: 'Half (gauge-half)' },
    { value: 'three-quarter', label: '3/4 (gauge-34)' },
    { value: 'donut', label: 'Donut' },
    { value: 'linear', label: 'Linear' },
    { value: 'tank', label: 'Tank (gauge-tank)' },
    { value: 'tile', label: 'Tile (gauge-tile)' },
    { value: 'battery', label: 'Battery (gauge-battery)' },
  ];
  // The water tank colours of Node-RED's gauge-tank, used when no colours are given
  const TANK_STOPS = '0:#A8F5FF\n15:#55DBEC\n35:#53B4FD\n50:#2397D1';

  W('gauge', {
    title: 'Gauge',
    category: 'Display',
    icon: ICON.gauge,
    size: { w: 3, h: 4 },
    defaultEvent: 'data',
    props: [
      TXT('label', 'Label', 'Gauge'),
      SEL('gaugeType', 'Type', GAUGE_TYPES, 'arc'),
      SEL('gaugeStyle', 'Style (arcs)', ['rounded', 'needle'], 'rounded'),
      NUM('min', 'Minimum', 0),
      NUM('max', 'Maximum', 100),
      TXT('prefix', 'Prefix (before the value)', ''),
      TXT('suffix', 'Suffix (after the value)', ''),
      TXT('unit', 'Units (under the value)', ''),
      TXT('icon', 'Icon (a character or emoji)', ''),
      NUM('decimals', 'Decimals', 1),
      AREA('stops', 'Segments (colours)', '0:#2e9e4f\n70:#f0a020\n90:#d9302c', 'General', 'from:colour pairs; the colour of the highest "from" below the data is used'),
      BOOL('showSegments', 'Show the segments beside the arc', false),
      BOOL('showMinMax', 'Show minimum and maximum', true),
      SEL('labelPosition', 'Label position (tile)', ['top-left', 'top-right', 'bottom-left', 'bottom-right'], 'top-left'),
      NUM('thickness', 'Gauge thickness', 10, 'Appearance'),
      NUM('segmentThickness', 'Segment thickness', 3, 'Appearance'),
      NUM('gap', 'Gap to the segments', 2, 'Appearance'),
      source(),
    ],
    create(el) {
      const p = this.props;
      const t = p.gaugeType === '34' || p.gaugeType === 'gauge-34' ? 'three-quarter' : String(p.gaugeType || 'arc').replace(/^gauge-/, '');
      this.state.t = t;
      el.classList.add('vui-gauge', 'vui-gauge-' + t);
      this.state.stops = U.stops(p.stops || (t === 'tank' ? TANK_STOPS : ''));
      const th = U.clamp(U.num(p.thickness, 10), 2, 30);
      const label = '<div class="vui-gauge-label"></div>';
      if (t === 'tile') {
        el.classList.add('vui-gauge-tile-' + (p.labelPosition || 'top-left'));
        el.innerHTML = label + '<div class="vui-gauge-tile-value"><span class="vui-gauge-value"></span></div>';
      } else if (t === 'battery') {
        el.innerHTML =
          label + '<div class="vui-gauge-batt"><div class="vui-gauge-batt-body"><div class="vui-gauge-fill"></div><span class="vui-gauge-value"></span></div><div class="vui-gauge-batt-tip"></div></div>';
      } else if (t === 'linear' || t === 'tank') {
        el.innerHTML =
          label +
          '<div class="vui-gauge-track"><div class="vui-gauge-fill"></div></div>' +
          '<div class="vui-gauge-value"></div>' +
          (p.showMinMax ? '<div class="vui-gauge-minmax"><span></span><span></span></div>' : '');
        el.querySelector('.vui-gauge-track').style.setProperty('--th', th * 2 + 'px');
      } else {
        // Arcs: start and sweep angles in degrees, 0 = up, clockwise
        const sweep = t === 'half' ? 180 : t === 'donut' ? 359.99 : t === 'three-quarter' ? 270 : 240;
        const start = -sweep / 2;
        const segs = p.showSegments && this.state.stops.length && t !== 'donut';
        const sth = U.clamp(U.num(p.segmentThickness, 3), 1, 12);
        const gap = U.clamp(U.num(p.gap, 2), 0, 10);
        const r = 50 - th / 2 - 2 - (segs ? sth + gap : 0);
        const needle = p.gaugeStyle === 'needle' && t !== 'donut';
        const pt = (a, rr) => {
          const rad = ((a - 90) * Math.PI) / 180;
          return [60 + rr * Math.cos(rad), 60 + rr * Math.sin(rad)];
        };
        // An arc in two halves, so a full circle (donut) is drawn too
        const arc = (a0, a1, rr) => {
          const f = (a) => pt(a, rr).map((v) => v.toFixed(2)).join(' ');
          const m = (a0 + a1) / 2;
          const A = ' A' + rr + ' ' + rr + ' 0 0 1 ';
          return 'M' + f(a0) + A + f(m) + A + f(a1);
        };
        this.state.arc = { start, sweep, r, pt };
        const d = arc(start, start + sweep, r);
        const [x0, y0] = pt(start, r);
        const [x1, y1] = pt(start + sweep, r);
        // The segments, as a thin ring outside the arc, or as the arc itself with the needle
        const min = U.num(p.min, 0);
        const max = U.num(p.max, 100);
        const angle = (v) => start + U.clamp((v - min) / (max - min || 1), 0, 1) * sweep;
        let segPaths = '';
        const pieces = (rr, w, cls) => {
          let out = '';
          this.state.stops.forEach((s, i) => {
            const next = this.state.stops[i + 1];
            const a0 = angle(Math.max(s.at, min));
            const a1 = angle(next ? next.at : max);
            if (a1 - a0 > 0.2) out += '<path class="' + cls + '" d="' + arc(a0, a1, rr) + '" stroke="' + U.esc(s.color) + '" stroke-width="' + w + '"/>';
          });
          return out;
        };
        if (segs) segPaths += pieces(r + th / 2 + gap + sth / 2, sth, 'vui-g-seg');
        const bigArc = needle && this.state.stops.length && !segs ? pieces(r, th, 'vui-g-seg vui-g-seg-wide') : '';
        const icon = !!p.icon;
        const tall = t === 'half' ? (needle ? (icon ? 98 : 86) : icon ? 84 : 76) : t === 'donut' ? 120 : t === 'three-quarter' ? 112 : needle ? 112 : 108;
        const vy = t === 'half' ? (needle ? 84 : 62) : needle ? 94 : 66;
        const uy = t === 'half' ? (needle ? 46 : 40) : needle ? 42 : 82;
        const iy = t === 'half' ? (needle ? 96 : 80) : needle ? 108 : 98;
        el.innerHTML =
          label +
          '<svg class="vui-gauge-svg" viewBox="0 0 120 ' +
          tall +
          '" preserveAspectRatio="xMidYMid meet">' +
          (bigArc ? '' : '<path class="vui-g-bg" d="' + d + '" stroke-width="' + th + '"/>') +
          bigArc +
          segPaths +
          (needle
            ? '<g class="vui-g-needle"><path d="M60 ' + (60 - r + th / 2 + 2) + ' L62.6 60 L57.4 60 Z"/><circle cx="60" cy="60" r="4.5"/></g>'
            : '<path class="vui-g-val" d="' + d + '" stroke-width="' + th + '" pathLength="1000" stroke-dasharray="0 1001"/>') +
          '<text class="vui-gauge-value" x="60" y="' +
          vy +
          '" text-anchor="middle"></text><text class="vui-gauge-unit" x="60" y="' +
          uy +
          '" text-anchor="middle"></text>' +
          (p.icon ? '<text class="vui-gauge-icon" x="60" y="' + iy + '" text-anchor="middle"></text>' : '') +
          (p.showMinMax && t !== 'donut'
            ? '<text class="vui-gauge-mm" x="' + x0.toFixed(1) + '" y="' + (y0 + 12).toFixed(1) + '" text-anchor="middle"></text>' +
              '<text class="vui-gauge-mm" x="' + x1.toFixed(1) + '" y="' + (y1 + 12).toFixed(1) + '" text-anchor="middle"></text>'
            : '') +
          '</svg>';
        el.querySelector('.vui-gauge-unit').textContent = p.unit;
        if (p.icon) el.querySelector('.vui-gauge-icon').textContent = p.icon;
      }
      el.querySelector('.vui-gauge-label').textContent = p.label;
      const mm = el.querySelectorAll('.vui-gauge-mm, .vui-gauge-minmax span');
      if (mm.length === 2) {
        mm[0].textContent = U.fmt(U.num(p.min, 0));
        mm[1].textContent = U.fmt(U.num(p.max, 100));
      }
      this.def.value.call(this, this.value);
    },
    value(v) {
      const p = this.props;
      const t = this.state.t;
      const min = U.num(p.min, 0);
      const max = U.num(p.max, 100);
      const n = typeof v === 'number' ? v : Number(v);
      const has = v !== undefined && v !== null && v !== '' && Number.isFinite(n);
      const frac = has ? U.clamp((n - min) / (max - min || 1), 0, 1) : 0;
      const color = U.stopColor(this.state.stops, has ? n : min, 'var(--vui-primary)');
      const val = this.content.querySelector('.vui-gauge-value');
      const text = has ? (p.prefix || '') + U.fmt(n, p.decimals) + (p.suffix || '') : '–';
      if (t === 'tile') {
        this.content.style.background = has ? color : '';
        this.content.classList.toggle('vui-gauge-tile-on', has);
        val.textContent = text + (has && p.unit ? ' ' + p.unit : '');
      } else if (t === 'battery') {
        const f = this.content.querySelector('.vui-gauge-fill');
        f.style.width = frac * 100 + '%';
        f.style.background = color;
        val.textContent = text + (has && p.unit ? ' ' + p.unit : '');
      } else if (t === 'linear' || t === 'tank') {
        const f = this.content.querySelector('.vui-gauge-fill');
        f.style[t === 'tank' ? 'height' : 'width'] = frac * 100 + '%';
        f.style.background = color;
        val.textContent = text + (has && p.unit ? ' ' + p.unit : '');
      } else {
        const needle = this.content.querySelector('.vui-g-needle');
        if (needle) {
          const a = this.state.arc.start + frac * this.state.arc.sweep;
          needle.setAttribute('transform', 'rotate(' + a.toFixed(2) + ' 60 60)');
          needle.style.opacity = has ? '' : '0.35';
        } else {
          const a = this.content.querySelector('.vui-g-val');
          a.setAttribute('stroke-dasharray', (frac * 1000).toFixed(1) + ' 1001');
          a.style.strokeOpacity = frac > 0 ? '' : '0';
          a.style.stroke = color;
        }
        val.textContent = text;
      }
    },
  });

  // ---- chart (uPlot)

  // A time in the format of Node-RED's chart (eCharts): {yyyy} {yy} {Q}
  // {MMMM} {MMM} {MM} {M} {dd} {d} {eeee} {ee} {e} {HH} {H} {hh} {h} {mm}
  // {m} {ss} {s} {SSS} {S}, and {A} for AM/PM
  function timeFormat(fmt, d) {
    const z = (n, w) => String(n).padStart(w, '0');
    const h = d.getHours();
    const lang = (o) => d.toLocaleString([], o);
    const map = {
      yyyy: d.getFullYear(),
      yy: z(d.getFullYear() % 100, 2),
      Q: Math.floor(d.getMonth() / 3) + 1,
      MMMM: lang({ month: 'long' }),
      MMM: lang({ month: 'short' }),
      MM: z(d.getMonth() + 1, 2),
      M: d.getMonth() + 1,
      dd: z(d.getDate(), 2),
      d: d.getDate(),
      eeee: lang({ weekday: 'long' }),
      ee: lang({ weekday: 'short' }),
      e: d.getDay(),
      HH: z(h, 2),
      H: h,
      hh: z(h % 12 || 12, 2),
      h: h % 12 || 12,
      mm: z(d.getMinutes(), 2),
      m: d.getMinutes(),
      ss: z(d.getSeconds(), 2),
      s: d.getSeconds(),
      SSS: z(d.getMilliseconds(), 3),
      S: d.getMilliseconds(),
      A: h < 12 ? 'AM' : 'PM',
    };
    return String(fmt).replace(/\{(\w+)\}/g, (m, k) => (k in map ? map[k] : m));
  }
  VscpUI.util.timeFormat = timeFormat;

  W('chart', {
    title: 'Chart',
    category: 'Display',
    icon: ICON.chart,
    size: { w: 6, h: 5 },
    outputs: [],
    props: [
      TXT('label', 'Label', ''),
      { name: 'series', label: 'Series', type: 'series', default: [{ label: 'Value', color: '#5794f2', source: null }], group: 'Data' },
      SEL('chartType', 'Type', ['line', 'area', 'step', 'bars', 'points', { value: 'scatter', label: 'scatter (points)' }], 'area'),
      SEL(
        'interpolation',
        'Interpolation (lines)',
        [{ value: '', label: 'from the type' }, 'linear', 'step', 'bezier', 'cubic', 'cubic-mono'],
        '',
        'Appearance'
      ),
      NUM('window', 'Time window (minutes)', 10, 'Data'),
      NUM('maxPoints', 'Most points kept', 2000, 'Data'),
      NUM('yMin', 'Y minimum (empty: automatic)', '', 'Axes'),
      NUM('yMax', 'Y maximum (empty: automatic)', '', 'Axes'),
      TXT('unit', 'Unit', '', 'Axes'),
      NUM('decimals', 'Decimals', 1, 'Axes'),
      BOOL('legend', 'Legend', true, 'Axes'),
      BOOL('smooth', 'Smooth lines', false, 'Appearance'),
      NUM('lineWidth', 'Line width', 2, 'Appearance'),
      BOOL('showPoints', 'Points on the lines', false, 'Appearance'),
      NUM('pointRadius', 'Point radius (px)', 2.5, 'Appearance'),
      SEL(
        'xAxisFormat',
        'Time format (X axis)',
        [{ value: '', label: 'automatic' }, '{HH}:{mm}:{ss}', '{HH}:{mm}', '{yyyy}-{M}-{d}', '{d}/{M}', '{ee} {HH}:{mm}', 'custom'],
        '',
        'Axes'
      ),
      TXT('xAxisCustom', 'Custom time format', '{yyyy}-{MM}-{dd} {HH}:{mm}', 'Axes'),
      COL('textColor', 'Axis text colour', '', 'Appearance'),
      COL('gridColor', 'Grid line colour', '', 'Appearance'),
    ],
    actions: {
      // add(seriesIndex, value, [time in ms])
      add(i, v, t) {
        const s = this.state;
        if (!s.ys) return;
        const n = Number(v);
        if (!Number.isFinite(n)) return;
        const x = (t || Date.now()) / 1000;
        s.xs.push(x);
        s.ys.forEach((arr, k) => arr.push(k === i ? n : null));
        const from = x - U.num(this.props.window, 10) * 60;
        const maxPts = Math.max(10, U.int(this.props.maxPoints, 2000));
        let cut = 0;
        while (cut < s.xs.length && (s.xs[cut] < from || s.xs.length - cut > maxPts)) cut++;
        if (cut) {
          s.xs.splice(0, cut);
          s.ys.forEach((arr) => arr.splice(0, cut));
        }
        this.app.queue(this);
      },
      clear() {
        const s = this.state;
        s.xs = [];
        s.ys = (this.props.series || []).map(() => []);
        this.app.queue(this);
      },
    },
    create(el) {
      el.classList.add('vui-chart');
      const p = this.props;
      if (p.label) U.el('div', 'vui-chart-label', el).textContent = p.label;
      const box = (this.state.box = U.el('div', 'vui-chart-box', el));
      const s = this.state;
      // Keep the data when the chart is redrawn for a property change
      if (!s.xs || (s.ys && s.ys.length !== (p.series || []).length)) {
        s.xs = [];
        s.ys = (p.series || []).map(() => []);
      }
      if (this.design && !s.xs.length) {
        // Sample data so the chart can be seen in the designer
        const now = Date.now() / 1000;
        for (let i = 0; i < 60; i++) {
          s.xs.push(now - (60 - i) * 10);
          s.ys.forEach((arr, k) => arr.push(50 + 25 * Math.sin(i / 8 + k) + 10 * Math.sin(i / 2.3 + k * 2)));
        }
      }
      VscpUI.lib('uplot')
        .then((uPlot) => {
          if (!box.isConnected) return;
          this.state.uPlot = uPlot;
          this.def.build.call(this);
        })
        .catch((e) => (box.textContent = e.message));
    },
    build() {
      const uPlot = this.state.uPlot;
      const p = this.props;
      const box = this.state.box;
      const css = getComputedStyle(this.app.root);
      const axisColor = p.textColor || css.getPropertyValue('--vui-muted').trim() || '#888';
      const gridColor = p.gridColor || css.getPropertyValue('--vui-grid').trim() || 'rgba(128,128,128,.15)';
      const lw = U.num(p.lineWidth, 2);
      const type = p.chartType === 'scatter' ? 'points' : p.chartType;
      // Interpolation as in Node-RED: linear, step, bezier, cubic, cubic-mono
      const ip = p.interpolation || (type === 'step' ? 'step' : p.smooth ? 'cubic-mono' : 'linear');
      const paths =
        type === 'bars'
          ? uPlot.paths.bars({ size: [0.6, 30] })
          : ip === 'step'
            ? uPlot.paths.stepped({ align: 1 })
            : ip !== 'linear' && uPlot.paths.spline
              ? uPlot.paths.spline()
              : undefined;
      const pr = U.clamp(U.num(p.pointRadius, 2.5), 1, 12);
      const xfmt = p.xAxisFormat === 'custom' ? p.xAxisCustom : p.xAxisFormat;
      const dec = U.int(p.decimals, 1);
      const series = [{}].concat(
        (p.series || []).map((sr, i) => {
          const color = sr.color || ['#5794f2', '#73bf69', '#f2cc0c', '#ff9830', '#f2495c', '#b877d9'][i % 6];
          return {
            label: sr.label || 'Series ' + (i + 1),
            stroke: color,
            width: lw,
            fill: type === 'area' || type === 'bars' ? color + (type === 'bars' ? 'bb' : '33') : undefined,
            paths: type === 'points' ? () => null : paths,
            points: { show: type === 'points' || (type !== 'bars' && !!p.showPoints), size: pr * 2, fill: color },
            spanGaps: true,
            value: (u, v) => (v == null ? '–' : v.toFixed(dec) + (p.unit ? ' ' + p.unit : '')),
          };
        })
      );
      const yMin = U.num(p.yMin, null);
      const yMax = U.num(p.yMax, null);
      const size = () => ({ width: Math.max(50, box.clientWidth), height: Math.max(40, box.clientHeight - (p.legend ? 28 : 0)) });
      const opts = Object.assign(size(), {
        series,
        legend: { show: !!p.legend, live: true },
        cursor: { points: { size: 6 }, drag: { x: true, y: false } },
        scales: {
          x: { time: true },
          y: {
            range: (u, lo, hi) => {
              const a = yMin != null ? yMin : lo;
              const b = yMax != null ? yMax : hi;
              if (a === b || a == null || b == null) return [(a || 0) - 1, (b || 0) + 1];
              const pad = (b - a) * 0.08;
              return [yMin != null ? a : a - pad, yMax != null ? b : b + pad];
            },
          },
        },
        axes: [
          Object.assign(
            { stroke: axisColor, grid: { stroke: gridColor, width: 1 }, ticks: { stroke: gridColor } },
            xfmt ? { values: (u, vals) => vals.map((v) => timeFormat(xfmt, new Date(v * 1000))) } : {}
          ),
          {
            stroke: axisColor,
            grid: { stroke: gridColor, width: 1 },
            ticks: { stroke: gridColor },
            size: (u, vals) => (vals && vals.length ? Math.max(...vals.map((s) => String(s).length)) * 7 + 16 : 50),
            values: (u, vals) => vals.map((v) => U.fmt(v, Math.abs(v) >= 100 ? 0 : dec) + (p.unit ? ' ' + p.unit : '')),
          },
        ],
      });
      if (this.state.u) this.state.u.destroy();
      box.innerHTML = '';
      this.state.u = new uPlot(opts, [this.state.xs].concat(this.state.ys), box);
      this.state.size = size;
      if (this.state.ro) this.state.ro.disconnect();
      if (typeof ResizeObserver === 'function') {
        this.state.ro = new ResizeObserver(() => this.def.resized.call(this));
        this.state.ro.observe(box);
      }
    },
    start() {
      // One subscription per series
      (this.props.series || []).forEach((sr, i) => {
        if (sr.source) this.unsubs.push(this.app.subscribe(sr.source, (v, meta) => this.def.actions.add.call(this, i, v, meta && meta.time), this));
      });
    },
    flush() {
      if (this.state.u) this.state.u.setData([this.state.xs].concat(this.state.ys));
    },
    resized() {
      const s = this.state;
      if (!s.u || !s.box.clientWidth) return;
      const z = s.size();
      if (z.width !== s.u.width || z.height !== s.u.height) s.u.setSize(z);
    },
    shown() {
      setTimeout(() => this.def.resized.call(this), 0);
    },
    destroy() {
      if (this.state.ro) this.state.ro.disconnect();
      if (this.state.u) this.state.u.destroy();
      this.state.u = null;
    },
  });

  // ---- map (Leaflet)

  W('map', {
    title: 'Map',
    category: 'Display',
    icon: ICON.map,
    size: { w: 6, h: 6 },
    props: [
      TXT('tiles', 'Tile URL', 'https://tile.openstreetmap.org/{z}/{x}/{y}.png', 'Map'),
      TXT('attribution', 'Attribution', '© OpenStreetMap contributors', 'Map'),
      NUM('lat', 'Latitude', 59.3293, 'Map'),
      NUM('lng', 'Longitude', 18.0686, 'Map'),
      NUM('zoom', 'Zoom', 11, 'Map'),
      AREA('markers', 'Markers', '', 'Map', 'One per line: name, latitude, longitude, text'),
      COL('markerColor', 'Marker colour', '#e0533d', 'Map'),
      TXT('liveName', 'Name of the live marker', 'Position', 'Data'),
      source('latSource', 'Latitude source'),
      source('lngSource', 'Longitude source'),
      BOOL('follow', 'Follow the live marker', true, 'Data'),
      BOOL('trail', 'Draw a trail', false, 'Data'),
    ],
    actions: {
      setMarker(name, lat, lng, text) {
        const s = this.state;
        if (!s.map) {
          (s.pending = s.pending || []).push([name, lat, lng, text]);
          return;
        }
        let m = s.markers[name];
        if (!m) {
          m = s.markers[name] = s.L.circleMarker([lat, lng], { radius: 8, color: '#fff', weight: 2, fillColor: this.props.markerColor, fillOpacity: 1 }).addTo(s.map);
          m.bindTooltip(String(name));
        } else m.setLatLng([lat, lng]);
        if (text) m.bindPopup(String(text));
      },
      removeMarker(name) {
        const m = this.state.markers && this.state.markers[name];
        if (m) {
          m.remove();
          delete this.state.markers[name];
        }
      },
      clear() {
        for (const n of Object.keys(this.state.markers || {})) this.def.actions.removeMarker.call(this, n);
        if (this.state.trail) this.state.trail.setLatLngs([]);
      },
      center(lat, lng, zoom) {
        if (this.state.map) this.state.map.setView([lat, lng], zoom != null ? zoom : this.state.map.getZoom());
      },
    },
    create(el) {
      el.classList.add('vui-map');
      const box = U.el('div', 'vui-map-box', el);
      const s = this.state;
      s.markers = {};
      VscpUI.lib('leaflet')
        .then((L) => {
          if (!box.isConnected) return;
          const p = this.props;
          s.L = L;
          s.map = L.map(box, { zoomControl: true, attributionControl: true }).setView([U.num(p.lat, 0), U.num(p.lng, 0)], U.int(p.zoom, 10));
          L.tileLayer(p.tiles, { attribution: p.attribution, maxZoom: 19 }).addTo(s.map);
          if (p.trail) s.trail = L.polyline([], { color: p.markerColor, weight: 3, opacity: 0.7 }).addTo(s.map);
          for (const line of String(p.markers || '').split('\n')) {
            const f = line.split(',').map((x) => x.trim());
            if (f.length >= 3 && Number.isFinite(Number(f[1])) && Number.isFinite(Number(f[2])))
              this.def.actions.setMarker.call(this, f[0], Number(f[1]), Number(f[2]), f.slice(3).join(', '));
          }
          for (const m of s.pending || []) this.def.actions.setMarker.apply(this, m);
          s.pending = null;
          setTimeout(() => s.map && s.map.invalidateSize(), 0);
        })
        .catch((e) => (box.textContent = e.message));
    },
    input(v, meta) {
      const s = this.state;
      const n = Number(v);
      if (!Number.isFinite(n)) return;
      if (meta.source === 'latSource') s.lat = n;
      else if (meta.source === 'lngSource') s.lng = n;
      if (s.lat == null || s.lng == null) return;
      this.def.actions.setMarker.call(this, this.props.liveName || 'Position', s.lat, s.lng);
      if (s.trail) s.trail.addLatLng([s.lat, s.lng]);
      if (this.props.follow && s.map) s.map.panTo([s.lat, s.lng], { animate: false });
    },
    resized() {
      if (this.state.map) this.state.map.invalidateSize();
    },
    shown() {
      setTimeout(() => this.state.map && this.state.map.invalidateSize(), 0);
    },
    destroy() {
      if (this.state.map) this.state.map.remove();
      this.state.map = null;
    },
  });

  W('eventlog', {
    title: 'Event log',
    category: 'Display',
    icon: ICON.eventlog,
    size: { w: 6, h: 5 },
    props: [
      TXT('label', 'Label', 'Events'),
      NUM('rows', 'Rows kept', 50),
      BOOL('showGuid', 'Show GUID', false),
      BOOL('showData', 'Show data', true),
      source('source', 'Events to show', { mode: 'vscp', value: 'event' }),
    ],
    actions: {
      clear() {
        if (this.state.list) this.state.list.innerHTML = '';
      },
    },
    create(el) {
      el.classList.add('vui-eventlog');
      if (this.props.label) U.el('div', 'vui-chart-label', el).textContent = this.props.label;
      this.state.list = U.el('div', 'vui-eventlog-list', el);
      this.state.pending = [];
      if (this.design) {
        this.state.pending.push({ vscpClass: 10, vscpType: 6, guid: VscpUI.vscp.ZERO_GUID, data: [0x89, 0x82, 0x09, 0x29] });
        this.def.flush.call(this);
      }
    },
    input(v, meta) {
      const ev = meta.event || v;
      if (!ev || ev.vscpClass === undefined) return;
      this.state.pending.push(ev);
      this.app.queue(this);
    },
    flush() {
      const s = this.state;
      const p = this.props;
      const max = Math.max(1, U.int(p.rows, 50));
      const frag = document.createDocumentFragment();
      for (const ev of s.pending.splice(0).slice(-max)) {
        const m = VscpUI.vscp.measurement(ev);
        const row = U.el('div', 'vui-eventlog-row');
        row.innerHTML =
          '<span class="vui-el-time">' +
          new Date().toLocaleTimeString() +
          '</span><span class="vui-el-ct">' +
          ev.vscpClass +
          ':' +
          ev.vscpType +
          '</span>' +
          (m && Number.isFinite(m.value) ? '<span class="vui-el-val">' + U.esc(U.fmt(m.value)) + '</span>' : '') +
          (p.showData ? '<span class="vui-el-data">' + U.esc((ev.data || []).map((b) => '0x' + b.toString(16).padStart(2, '0')).join(' ')) + '</span>' : '') +
          (p.showGuid ? '<span class="vui-el-guid">' + U.esc(ev.guid) + '</span>' : '');
        frag.prepend(row);
      }
      s.list.prepend(frag);
      while (s.list.childElementCount > max) s.list.lastElementChild.remove();
    },
  });

  // ---------------------------------------------------------------------------
  // Controls
  // ---------------------------------------------------------------------------

  W('button', {
    title: 'Button',
    category: 'Controls',
    icon: ICON.button,
    frame: 'none',
    size: { w: 2, h: 1 },
    defaultEvent: 'click',
    props: [
      TXT('text', 'Text', 'Button'),
      TXT('icon', 'Icon (a character or emoji)', ''),
      SEL('iconPosition', 'Icon position', ['left', 'right'], 'left'),
      SEL('variant', 'Style', ['filled', 'tonal', 'outlined', 'text'], 'filled'),
      COL('buttonColor', 'Button colour', ''),
      COL('textColor', 'Text colour on the button', ''),
      COL('iconColor', 'Icon colour', ''),
      SEL('sendOn', 'Send the event', ['click', 'press'], 'click', 'Send'),
      sendEvt('send', 'Event on click or press', control(5, '0, 0, 0')),
      sendEvt('release', 'Event on release', null),
      TXT('confirm', 'Ask before sending', '', 'Send'),
    ],
    events: ['click', 'press', 'release'],
    // The "On click" property runs here, after the question
    ownClickAction: true,
    actions: {
      click() {
        this.state.b && this.state.b.click();
      },
    },
    create(el) {
      const p = this.props;
      const b = (this.state.b = U.el('button', 'vui-btn vui-btn-' + p.variant + (p.iconPosition === 'right' ? ' vui-btn-icon-right' : ''), el));
      b.type = 'button';
      b.innerHTML = (p.icon ? '<span class="vui-btn-icon">' + U.esc(p.icon) + '</span>' : '') + (p.text ? '<span>' + U.esc(p.text) + '</span>' : '');
      if (p.buttonColor) b.style.setProperty('--vui-btn', p.buttonColor);
      if (p.textColor) b.style.color = p.textColor;
      if (p.iconColor && p.icon) b.querySelector('.vui-btn-icon').style.color = p.iconColor;
      b.disabled = p.enabled === false;
      if (this.design) return;
      const ok = () => !p.confirm || global.confirm(p.confirm);
      b.onclick = () => {
        if (p.sendOn === 'click' || p.action) {
          if (!ok()) return;
          if (p.sendOn === 'click') this.sendTemplate('send');
        }
        this.fire('click');
        if (p.action) this.app.runAction(this);
      };
      let down = false;
      b.onpointerdown = () => {
        down = true;
        this.fire('press');
        if (p.sendOn === 'press') this.sendTemplate('send');
      };
      const up = () => {
        if (!down) return;
        down = false;
        this.fire('release');
        if (p.release) this.sendTemplate('release');
      };
      b.onpointerup = up;
      b.onpointerleave = up;
      b.onpointercancel = up;
    },
  });

  // "value:something" lines -> Map(String(value) -> something)
  function valueMap(str) {
    const m = new Map();
    for (const line of String(str || '').split('\n')) {
      const i = line.indexOf(':');
      if (i > 0) m.set(line.slice(0, i).trim(), line.slice(i + 1).trim());
    }
    return m;
  }

  W('buttongroup', {
    title: 'Button group',
    category: 'Controls',
    icon: ICON.buttongroup,
    frame: 'none',
    size: { w: 4, h: 1 },
    defaultEvent: 'change',
    outputs: ['value'],
    props: [
      TXT('label', 'Label', ''),
      AREA('options', 'Buttons', 'Off:0\nLow:1\nHigh:2', 'General', 'One label:value per line'),
      TXT('initial', 'Selected at start (value)', ''),
      SEL('orientation', 'Orientation', ['row', 'column'], 'row'),
      SEL('appearance', 'Appearance', ['rounded', 'rectangular'], 'rounded', 'Appearance'),
      BOOL('useThemeColors', 'Use the theme colours', true, 'Appearance'),
      AREA('optionColors', 'Colour of a selected button', '', 'Appearance', 'value:colour per line, e.g. 0:#5f6368, used without the theme colours'),
      AREA('optionIcons', 'Icons', '', 'Appearance', 'value:icon per line, a character or emoji, e.g. 2:🔥'),
      sendEvt('send', 'Event on change (data can use value)', control(22, 'value, 0, 0')),
      source('source', 'Data that selects a button'),
    ],
    events: ['change'],
    create(el) {
      const p = this.props;
      el.classList.add('vui-btngroup-wrap');
      if (p.label) U.el('span', 'vui-btngroup-label', el).textContent = p.label;
      const box = U.el('div', 'vui-btngroup vui-btngroup-' + p.orientation + (p.appearance === 'rectangular' ? ' vui-btngroup-rect' : ''), el);
      const colors = p.useThemeColors === false ? valueMap(p.optionColors) : new Map();
      const icons = valueMap(p.optionIcons);
      this.state.btns = U.options(p.options).map((o) => {
        const b = U.el('button', 'vui-btngroup-btn', box);
        b.type = 'button';
        const icon = icons.get(String(o.value));
        b.innerHTML = (icon ? '<span class="vui-btn-icon">' + U.esc(icon) + '</span> ' : '') + U.esc(o.label);
        b.dataset.value = o.value;
        const c = colors.get(String(o.value));
        if (c) b.style.setProperty('--vui-sel', c);
        b.disabled = p.enabled === false;
        b.onclick = () => {
          if (this.design) return;
          this.setValue(o.value, { user: true });
          this.sendTemplate('send', { value: o.value });
          this.fire('change', { value: o.value });
        };
        return b;
      });
      if (this.value === undefined && p.initial !== '') this.value = U.options(p.initial)[0] ? U.options(p.initial)[0].value : undefined;
      this.def.value.call(this, this.value);
    },
    value(v) {
      for (const b of this.state.btns) b.classList.toggle('vui-selected', String(b.dataset.value) === String(v));
    },
  });

  W('switch', {
    title: 'Switch',
    category: 'Controls',
    icon: ICON.switch,
    size: { w: 3, h: 1 },
    defaultEvent: 'change',
    outputs: ['value'],
    props: [
      TXT('label', 'Label', 'Light'),
      BOOL('initial', 'On at start', false),
      SEL(
        'layout',
        'Layout',
        [
          { value: 'spread', label: 'spread: label left, switch right' },
          { value: 'spread-reversed', label: 'spread reversed: switch left, label right' },
          { value: 'left', label: 'left: label, then switch' },
          { value: 'left-reversed', label: 'left reversed: switch, then label' },
        ],
        'spread'
      ),
      SEL('clickableArea', 'Clickable', ['line', 'switch', 'label'], 'line'),
      TXT('onIcon', 'On icon (replaces the switch)', ''),
      TXT('offIcon', 'Off icon', ''),
      COL('onColor', 'On colour', ''),
      COL('offColor', 'Off colour', ''),
      BOOL('decouple', 'Show only the state from the data', false, 'Data'),
      sendEvt('sendOn', 'Event when turned on', control(5, '0, 0, 0')),
      sendEvt('sendOff', 'Event when turned off', control(6, '0, 0, 0')),
      source('source', 'Data that sets the switch', { mode: 'vscp', value: 'onoff' }),
    ],
    events: ['change', 'on', 'off'],
    create(el) {
      const p = this.props;
      el.classList.add('vui-switch-wrap');
      const area = p.clickableArea || 'line';
      const lab = U.el(area === 'line' ? 'label' : 'div', 'vui-switch vui-switch-' + (p.layout || 'spread'), el);
      const text = U.el(area === 'label' ? 'label' : 'span', 'vui-switch-label', lab);
      text.textContent = p.label;
      const hold = U.el(area === 'switch' ? 'label' : 'span', 'vui-switch-hold', lab);
      const cb = (this.state.cb = U.el('input', '', hold));
      cb.type = 'checkbox';
      cb.disabled = p.enabled === false;
      if (area === 'label') {
        cb.id = U.uid('sw');
        text.htmlFor = cb.id;
      }
      const icons = p.onIcon || p.offIcon;
      if (icons) {
        this.state.icon = U.el('span', 'vui-switch-icon', hold);
      } else {
        const tr = U.el('span', 'vui-switch-track', hold);
        if (p.onColor) tr.style.setProperty('--vui-sw-on', p.onColor);
        if (p.offColor) tr.style.setProperty('--vui-sw-off', p.offColor);
      }
      if (this.value === undefined) this.value = p.initial ? 1 : 0;
      this.def.value.call(this, this.value);
      cb.onchange = () => {
        if (this.design) {
          cb.checked = !cb.checked;
          return;
        }
        const v = cb.checked ? 1 : 0;
        // With "show only the state from the data" the switch waits for the device
        if (p.decouple) cb.checked = this.def.on(this.value);
        else this.setValue(v, { user: true });
        this.def.paint.call(this);
        this.sendTemplate(v ? 'sendOn' : 'sendOff', { value: v });
        this.fire('change', { value: v });
        this.fire(v ? 'on' : 'off', { value: v });
      };
    },
    on(v) {
      return !!(typeof v === 'string' ? v !== 'off' && v !== '0' && v !== '' : v);
    },
    paint() {
      const ic = this.state.icon;
      if (!ic) return;
      const on = this.state.cb.checked;
      const p = this.props;
      ic.textContent = (on ? p.onIcon : p.offIcon) || (on ? '●' : '○');
      ic.style.color = (on ? p.onColor : p.offColor) || '';
    },
    value(v) {
      this.state.cb.checked = this.def.on(v);
      this.def.paint.call(this);
    },
  });

  W('slider', {
    title: 'Slider',
    category: 'Controls',
    icon: ICON.slider,
    size: { w: 4, h: 1 },
    defaultEvent: 'change',
    outputs: ['value'],
    props: [
      TXT('label', 'Label', 'Level'),
      NUM('min', 'Minimum', 0),
      NUM('max', 'Maximum', 100),
      NUM('step', 'Step', 1),
      NUM('initial', 'Value at start', 0),
      BOOL('showValue', 'Show the value', true),
      SEL('thumbLabel', 'Value on the thumb', [{ value: 'off', label: 'no' }, { value: 'drag', label: 'while dragging' }, 'always'], 'off'),
      SEL('showTicks', 'Ticks at each step', [{ value: 'off', label: 'no' }, { value: 'drag', label: 'while dragging' }, 'always'], 'off'),
      BOOL('showTextField', 'Number field beside it', false),
      TXT('unit', 'Unit', ''),
      TXT('iconPrepend', 'Icon before (a character or emoji)', ''),
      TXT('iconAppend', 'Icon after', ''),
      SEL('orientation', 'Orientation', ['horizontal', 'vertical'], 'horizontal'),
      COL('sliderColor', 'Slider colour', '', 'Appearance'),
      COL('trackColor', 'Track colour', '', 'Appearance'),
      COL('thumbColor', 'Thumb colour', '', 'Appearance'),
      SEL('sendWhen', 'Send the event', ['release', 'drag'], 'release', 'Send'),
      NUM('throttle', 'While dragging, at most every (ms)', 200, 'Send'),
      sendEvt('send', 'Event (data can use value)', control(22, 'value, 0, 0')),
      source('source', 'Data that moves the slider'),
    ],
    events: ['change', 'input'],
    create(el) {
      const p = this.props;
      el.classList.add('vui-slider', 'vui-slider-' + p.orientation);
      const head = U.el('div', 'vui-slider-head', el);
      U.el('span', '', head).textContent = p.label;
      const out = (this.state.out = p.showValue ? U.el('span', 'vui-slider-value', head) : null);
      const row = U.el('div', 'vui-slider-row', el);
      if (p.iconPrepend) U.el('span', 'vui-slider-icon', row).textContent = p.iconPrepend;
      const wrap = U.el('div', 'vui-slider-track-wrap', row);
      const r = (this.state.r = U.el('input', '', wrap));
      if (p.iconAppend) U.el('span', 'vui-slider-icon', row).textContent = p.iconAppend;
      r.type = 'range';
      const lo = U.num(p.min, 0);
      const hi = U.num(p.max, 100);
      // Node-RED: a minimum above the maximum turns the slider around
      const flip = lo > hi;
      r.min = Math.min(lo, hi);
      r.max = Math.max(lo, hi);
      r.step = U.num(p.step, 1) || 'any';
      r.disabled = p.enabled === false;
      const custom = p.sliderColor || p.trackColor || p.thumbColor;
      if (custom || flip) {
        r.classList.add('vui-range');
        if (flip) r.classList.add('vui-range-flip');
        if (p.sliderColor) wrap.style.setProperty('--vui-range-fill', p.sliderColor);
        if (p.trackColor) wrap.style.setProperty('--vui-range-track', p.trackColor);
        if (p.thumbColor) wrap.style.setProperty('--vui-range-thumb', p.thumbColor);
      }
      const steps = (Math.max(lo, hi) - Math.min(lo, hi)) / (Math.abs(U.num(p.step, 1)) || 1);
      if (p.showTicks && p.showTicks !== 'off' && steps >= 1 && steps <= 100) {
        const ticks = U.el('div', 'vui-slider-ticks vui-slider-ticks-' + p.showTicks, wrap);
        for (let i = 0; i <= steps; i++) U.el('span', '', ticks).style.left = (i / steps) * 100 + '%';
      }
      const bubble = p.thumbLabel && p.thumbLabel !== 'off' ? U.el('span', 'vui-slider-bubble vui-slider-bubble-' + p.thumbLabel, wrap) : null;
      const field = p.showTextField ? U.el('input', 'vui-slider-field', row) : null;
      if (field) {
        field.type = 'number';
        field.min = r.min;
        field.max = r.max;
        field.step = r.step;
        field.disabled = r.disabled;
      }
      const toUser = (x) => (flip ? Number(r.min) + Number(r.max) - x : x);
      if (this.value === undefined) this.value = U.num(p.initial, 0);
      r.value = toUser(Number(this.value));
      const cur = () => Number(toUser(Number(r.value)).toFixed(6));
      const show = (this.state.show = () => {
        const v = cur();
        if (out) out.textContent = v + (p.unit ? ' ' + p.unit : '');
        const pct = ((Number(r.value) - Number(r.min)) / (Number(r.max) - Number(r.min) || 1)) * 100;
        wrap.style.setProperty('--vui-pct', pct + '%');
        if (bubble) {
          bubble.textContent = v;
          bubble.style.left = pct + '%';
        }
        if (field && document.activeElement !== field) field.value = v;
      });
      show();
      let last = 0;
      let timer = null;
      const go = (v) => {
        last = Date.now();
        this.setValue(v, { user: true });
        this.sendTemplate('send', { value: v });
      };
      r.oninput = () => {
        show();
        wrap.classList.add('vui-dragging');
        if (this.design) return;
        const v = cur();
        this.state.dragging = true;
        this.fire('input', { value: v });
        if (p.sendWhen === 'drag') {
          const wait = U.int(p.throttle, 200) - (Date.now() - last);
          clearTimeout(timer);
          if (wait <= 0) go(cur());
          else timer = setTimeout(() => go(cur()), wait);
        }
      };
      r.onchange = () => {
        this.state.dragging = false;
        wrap.classList.remove('vui-dragging');
        if (this.design) return;
        const v = cur();
        clearTimeout(timer);
        this.setValue(v, { user: true });
        if (p.sendWhen !== 'drag' || Date.now() - last > 20) this.sendTemplate('send', { value: v });
        this.fire('change', { value: v });
      };
      if (field && !this.design)
        field.onchange = () => {
          const v = U.clamp(Number(field.value), Number(r.min), Number(r.max));
          if (!Number.isFinite(v)) return;
          r.value = toUser(v);
          show();
          this.setValue(cur(), { user: true });
          this.sendTemplate('send', { value: cur() });
          this.fire('change', { value: cur() });
        };
      this.state.toUser = toUser;
    },
    value(v) {
      // Data does not move the slider while the user drags it
      if (this.state.dragging) return;
      const n = Number(v);
      if (!Number.isFinite(n)) return;
      this.state.r.value = this.state.toUser(n);
      this.state.show();
    },
  });

  const INPUT_TYPES = ['number', 'text', 'password', 'email', 'tel', 'color', 'date', 'time', 'week', 'month', 'datetime-local'];

  W('input', {
    title: 'Input field',
    category: 'Controls',
    icon: ICON.input,
    size: { w: 3, h: 1 },
    defaultEvent: 'submit',
    outputs: ['value'],
    props: [
      TXT('label', 'Label', 'Set point'),
      SEL('inputType', 'Type (mode)', INPUT_TYPES, 'number'),
      TXT('placeholder', 'Placeholder', ''),
      TXT('initial', 'Value at start', ''),
      NUM('min', 'Minimum (number)', ''),
      NUM('max', 'Maximum (number)', ''),
      NUM('step', 'Step (number)', ''),
      TXT('icon', 'Icon (a character or emoji)', ''),
      SEL('iconPosition', 'Icon position', ['left', 'right'], 'left'),
      BOOL('clearable', 'Clear button', false),
      SEL(
        'sendWhen',
        'Send the event',
        [
          { value: 'enter', label: 'on Enter' },
          { value: 'change', label: 'on change (Enter or leaving the field)' },
          { value: 'blur', label: 'on leaving the field, also unchanged' },
          { value: 'delay', label: 'a while after typing' },
        ],
        'enter',
        'Send'
      ),
      NUM('delay', 'Delay after typing (ms)', 300, 'Send'),
      BOOL('sendOnClear', 'Send when cleared with the button', false, 'Send'),
      sendEvt('send', 'Event (data can use value)', null),
      source('source', 'Data that sets the field'),
    ],
    events: ['change', 'submit', 'clear'],
    getters: {
      value() {
        return this.state.val ? this.state.val() : this.value;
      },
    },
    create(el) {
      const p = this.props;
      el.classList.add('vui-input');
      const lab = U.el('label', '', el);
      U.el('span', '', lab).textContent = p.label;
      const box = U.el('span', 'vui-input-box' + (p.iconPosition === 'right' ? ' vui-input-icon-right' : ''), lab);
      if (p.icon) U.el('span', 'vui-input-icon', box).textContent = p.icon;
      const i = (this.state.i = U.el('input', '', box));
      i.type = INPUT_TYPES.includes(p.inputType) ? p.inputType : 'text';
      i.placeholder = p.placeholder;
      i.disabled = p.enabled === false;
      if (p.inputType === 'number') {
        if (p.min !== '') i.min = p.min;
        if (p.max !== '') i.max = p.max;
        if (p.step !== '') i.step = p.step;
      }
      i.value = this.value !== undefined ? this.value : p.initial;
      const clear = p.clearable ? U.el('button', 'vui-input-clear', box) : null;
      if (clear) {
        clear.type = 'button';
        clear.textContent = '×';
        clear.setAttribute('aria-label', 'Clear');
      }
      const val = (this.state.val = () => (p.inputType === 'number' ? (i.value === '' ? undefined : Number(i.value)) : i.value));
      if (this.design) return;
      const send = () => {
        this.setValue(val(), { user: true });
        this.sendTemplate('send', { value: val() });
      };
      let timer = null;
      i.oninput = () => {
        if (p.sendWhen !== 'delay') return;
        clearTimeout(timer);
        timer = setTimeout(() => {
          send();
          this.fire('change', { value: val() });
        }, Math.max(0, U.int(p.delay, 300)));
      };
      i.onkeydown = (e) => {
        if (e.key === 'Enter') {
          if (p.sendWhen === 'enter') send();
          this.fire('submit', { value: val() });
        }
      };
      i.onchange = () => {
        if (p.sendWhen === 'change') send();
        if (p.sendWhen !== 'delay') this.fire('change', { value: val() });
      };
      i.onblur = () => {
        if (p.sendWhen === 'blur') send();
      };
      if (clear)
        clear.onclick = () => {
          i.value = '';
          i.focus();
          if (p.sendOnClear) send();
          this.fire('clear', { value: val() });
        };
      this.state.stop = () => clearTimeout(timer);
    },
    value(v) {
      if (document.activeElement !== this.state.i) this.state.i.value = v == null ? '' : v;
    },
    destroy() {
      if (this.state.stop) this.state.stop();
    },
  });

  // ---------------------------------------------------------------------------
  // Logic: widgets without a look, one input and some outputs. Other widgets
  // use an output as their data source ("Widget output").
  // ---------------------------------------------------------------------------

  W('stats', {
    title: 'Statistics',
    category: 'Logic',
    icon: ICON.stats,
    visual: false,
    outputs: ['min', 'max', 'avg', 'sum', 'count', 'last', 'stddev', 'median'],
    props: [NUM('samples', 'Samples kept', 100), NUM('seconds', 'Or the last seconds (0: no limit)', 0), source()],
    events: ['change'],
    actions: {
      reset() {
        this.state.list = [];
        this.def.compute.call(this);
      },
    },
    input(v) {
      const n = Number(v);
      if (!Number.isFinite(n)) return;
      const s = this.state;
      const now = Date.now();
      (s.list = s.list || []).push([now, n]);
      const max = Math.max(1, U.int(this.props.samples, 100));
      const secs = U.num(this.props.seconds, 0);
      while (s.list.length > max || (secs > 0 && s.list.length && s.list[0][0] < now - secs * 1000)) s.list.shift();
      this.def.compute.call(this);
    },
    compute() {
      const l = this.state.list || [];
      let min = Infinity;
      let max = -Infinity;
      let sum = 0;
      for (const [, v] of l) {
        if (v < min) min = v;
        if (v > max) max = v;
        sum += v;
      }
      let out;
      if (l.length) {
        const avg = sum / l.length;
        let sq = 0;
        for (const [, v] of l) sq += (v - avg) * (v - avg);
        const sorted = l.map((x) => x[1]).sort((a, b) => a - b);
        const mid = sorted.length >> 1;
        out = {
          min,
          max,
          sum,
          count: l.length,
          avg,
          last: l[l.length - 1][1],
          // The sample standard deviation (n - 1)
          stddev: l.length > 1 ? Math.sqrt(sq / (l.length - 1)) : 0,
          median: sorted.length % 2 ? sorted[mid] : (sorted[mid - 1] + sorted[mid]) / 2,
        };
      } else out = { min: undefined, max: undefined, sum: 0, count: 0, avg: undefined, last: undefined, stddev: undefined, median: undefined };
      for (const k of Object.keys(out)) this.output(k, out[k]);
      this.value = out.last;
      this.fire('change', { value: out.last, stats: out });
    },
  });

  W('alarm', {
    title: 'Alarm',
    category: 'Logic',
    icon: ICON.alarm,
    visual: false,
    outputs: ['active', 'state', 'value'],
    props: [
      NUM('high', 'Alarm above', 80),
      NUM('low', 'Alarm below (empty: none)', ''),
      NUM('hysteresis', 'Hysteresis', 1),
      sendEvt('sendAlarm', 'Event when the alarm starts', null),
      sendEvt('sendClear', 'Event when the alarm ends', null),
      source(),
    ],
    events: ['alarm', 'clear'],
    input(v) {
      const n = Number(v);
      if (!Number.isFinite(n)) return;
      const p = this.props;
      const hi = U.num(p.high, null);
      const lo = U.num(p.low, null);
      const hy = Math.abs(U.num(p.hysteresis, 0));
      const prev = this.state.state || 'normal';
      let st = prev;
      if (hi != null && n > hi) st = 'high';
      else if (lo != null && n < lo) st = 'low';
      else if (prev === 'high' && (hi == null || n <= hi - hy)) st = 'normal';
      else if (prev === 'low' && (lo == null || n >= lo + hy)) st = 'normal';
      this.value = n;
      this.output('value', n);
      if (st === prev && this.state.state) return;
      this.state.state = st;
      this.output('state', st);
      this.output('active', st === 'normal' ? 0 : 1);
      if (st !== 'normal') {
        this.sendTemplate('sendAlarm', { value: n, state: st });
        this.fire('alarm', { value: n, state: st });
      } else if (prev !== 'normal') {
        this.sendTemplate('sendClear', { value: n, state: st });
        this.fire('clear', { value: n, state: st });
      }
    },
  });

  W('calc', {
    title: 'Calculation',
    category: 'Logic',
    icon: ICON.calc,
    visual: false,
    outputs: ['result'],
    props: [TXT('expression', 'Expression of value', 'value * 1.8 + 32', 'General'), source()],
    events: ['change'],
    input(v) {
      const p = this.props;
      if (this.state.src !== p.expression) {
        this.state.src = p.expression;
        try {
          // eslint-disable-next-line no-new-func
          this.state.fn = new Function('value', 'ui', 'w', 'Math', '"use strict"; return (' + (p.expression || 'value') + ');');
        } catch (e) {
          this.state.fn = null;
          this.app.log('error', this.name + ': ' + e.message);
        }
      }
      if (!this.state.fn) return;
      let r;
      try {
        r = this.state.fn(v, this.app.ui, this.app.w, Math);
      } catch (e) {
        this.app.log('error', this.name + ': ' + e.message);
        return;
      }
      this.value = r;
      this.output('result', r);
      this.fire('change', { value: r });
    },
  });

  W('timer', {
    title: 'Timer',
    category: 'Logic',
    icon: ICON.timer,
    visual: false,
    outputs: ['tick'],
    props: [
      NUM('interval', 'Interval (ms)', 1000),
      SEL('mode', 'Runs', [{ value: 'continuous', label: 'continuously' }, { value: 'once', label: 'once (one shot)' }], 'continuous'),
      BOOL('autostart', 'Start with the page', true),
    ],
    events: ['tick'],
    defaultEvent: 'tick',
    getters: {
      running() {
        return !!this.state.t;
      },
    },
    setters: {
      // As the Timer of Visual Basic: a new interval while running restarts it
      interval(v) {
        this.props.interval = v;
        if (this.state.t) this.def.actions.start.call(this);
      },
    },
    actions: {
      // start([interval]), stop(), reset(), restart([interval])
      start(ms) {
        if (ms !== undefined) this.props.interval = ms;
        this.def.actions.stop.call(this);
        const once = this.props.mode === 'once';
        const tick = () => {
          this.state.n = (this.state.n || 0) + 1;
          if (once) this.state.t = null;
          this.output('tick', this.state.n);
          this.fire('tick', { value: this.state.n });
        };
        const ms2 = Math.max(once ? 0 : 20, U.int(this.props.interval, 1000));
        this.state.once = once;
        this.state.t = once ? setTimeout(tick, ms2) : setInterval(tick, ms2);
      },
      stop() {
        if (this.state.t) (this.state.once ? clearTimeout : clearInterval)(this.state.t);
        this.state.t = null;
      },
      reset() {
        this.state.n = 0;
      },
      restart(ms) {
        this.state.n = 0;
        this.def.actions.start.call(this, ms);
      },
    },
    ready() {
      if (this.props.autostart) this.def.actions.start.call(this);
    },
    destroy() {
      this.def.actions.stop.call(this);
    },
  });

  // Code that runs in the background: the "run" script, which may use await.
  // In a loop it can wait with "await self.sleep(ms)"; stop() ends the wait,
  // and the script, at once.
  W('task', {
    title: 'Background task',
    category: 'Logic',
    icon: ICON.timer,
    visual: false,
    outputs: ['running', 'runs'],
    props: [
      BOOL('autostart', 'Start when the interface starts', true),
      SEL('repeat', 'Run the script', [{ value: 'once', label: 'once' }, { value: 'loop', label: 'again and again' }], 'loop'),
      NUM('pause', 'Pause between runs (ms)', 1000),
    ],
    events: ['run', 'done'],
    defaultEvent: 'run',
    getters: {
      running() {
        return !!this.state.running;
      },
      stopped() {
        return !this.state.token || this.state.token.stopped;
      },
      runs() {
        return this.state.runs || 0;
      },
    },
    actions: {
      start() {
        const s = this.state;
        if (s.running) return;
        const token = (s.token = { stopped: false, waits: new Set() });
        s.running = true;
        this.output('running', true);
        const loop = async () => {
          do {
            s.runs = (s.runs || 0) + 1;
            this.output('runs', s.runs);
            await this.app.runScript(this, 'run', { value: s.runs, task: this.api });
            if (token.stopped || this.props.repeat !== 'loop') break;
            try {
              await this.def.actions.sleep.call(this, Math.max(0, U.int(this.props.pause, 1000)));
            } catch (e) {
              break;
            }
          } while (!token.stopped);
          if (s.token === token) {
            s.running = false;
            this.output('running', false);
            this.fire('done', { value: s.runs });
          }
        };
        loop();
      },
      stop() {
        const t = this.state.token;
        if (!t) return;
        t.stopped = true;
        for (const w of t.waits) w();
        t.waits.clear();
        this.state.running = false;
        this.output('running', false);
      },
      // A wait that ends with an error when the task is stopped, so the script ends too
      sleep(ms) {
        const t = this.state.token;
        return new Promise((resolve, reject) => {
          if (!t || t.stopped) {
            const e = new Error('stopped');
            e.vscpuiStop = true;
            return reject(e);
          }
          const id = setTimeout(() => {
            t.waits.delete(stop);
            resolve();
          }, Math.max(0, U.num(ms, 0)));
          const stop = () => {
            clearTimeout(id);
            const e = new Error('stopped');
            e.vscpuiStop = true;
            reject(e);
          };
          t.waits.add(stop);
        });
      },
    },
    ready() {
      if (this.props.autostart) this.def.actions.start.call(this);
    },
    destroy() {
      this.def.actions.stop.call(this);
    },
  });

  W('variable', {
    title: 'Variable',
    category: 'Logic',
    icon: ICON.variable,
    visual: false,
    outputs: ['value'],
    props: [TXT('initial', 'Value at start', ''), BOOL('persist', 'Remember in the browser', false), source()],
    events: ['change'],
    setters: {
      value(v) {
        this.def.input.call(this, v);
      },
    },
    ready() {
      const p = this.props;
      let v = p.initial === '' ? undefined : Number.isFinite(Number(p.initial)) ? Number(p.initial) : p.initial;
      if (p.persist) v = this.app.ui.store.get('var:' + this.name, v);
      if (v !== undefined) this.def.input.call(this, v);
    },
    input(v) {
      this.value = v;
      if (this.props.persist) this.app.ui.store.set('var:' + this.name, v);
      this.output('value', v);
      this.fire('change', { value: v });
    },
  });

  // ---------------------------------------------------------------------------
  // More widgets: layout helpers, value tiles and multi-value displays,
  // controls for levels, set points, colours and PIN codes, and logic for
  // filtering, comparing, counting, watching and scheduling.
  // ---------------------------------------------------------------------------

  Object.assign(ICON, {
    divider: svg('<path d="M3 12h18"/><path d="M3 6h8M3 18h12" opacity=".45"/>'),
    navbutton: svg('<rect x="3" y="6" width="18" height="12" rx="3"/><path d="M11 9l3 3-3 3"/>'),
    stat: svg('<rect x="3" y="4" width="18" height="16" rx="2"/><path d="M7 15l3-3 2 2 5-5"/><path d="M7 8h4"/>'),
    bargauge: svg('<path d="M4 6h13M4 12h9M4 18h16"/>'),
    valuetable: svg('<rect x="3" y="4" width="18" height="16" rx="2"/><path d="M3 9h18M3 14h18M12 4v16"/>'),
    statetext: svg('<rect x="3" y="7" width="18" height="10" rx="5"/><circle cx="8" cy="12" r="2" fill="currentColor"/><path d="M12 12h5"/>'),
    compass: svg('<circle cx="12" cy="12" r="9"/><path d="M15.5 8.5l-2 5-5 2 2-5z"/>'),
    battery: svg('<rect x="2" y="7" width="17" height="10" rx="2"/><path d="M22 10v4M5 10v4M8 10v4"/>'),
    barchart: svg('<path d="M3 20h18"/><rect x="5" y="11" width="3" height="9"/><rect x="10.5" y="6" width="3" height="14"/><rect x="16" y="14" width="3" height="6"/>'),
    webview: svg('<rect x="3" y="4" width="18" height="16" rx="2"/><path d="M3 8h18M6 6h.01M8.5 6h.01"/><circle cx="12" cy="14" r="3"/>'),
    select: svg('<rect x="3" y="7" width="18" height="10" rx="2"/><path d="M14 11l2 2 2-2"/>'),
    stepper: svg('<rect x="2" y="7" width="20" height="10" rx="2"/><path d="M5 12h3M17.5 10.5v3M16 12h3M10 7v10M14 7v10"/>'),
    knob: svg('<circle cx="12" cy="12" r="8"/><path d="M12 12l3.5-3.5"/><path d="M5 19l-1 1M19 19l1 1" opacity=".5"/>'),
    colorpicker: svg('<circle cx="12" cy="12" r="9"/><circle cx="9" cy="9" r="1.5" fill="currentColor"/><circle cx="15" cy="9" r="1.5"/><circle cx="9" cy="15" r="1.5"/><circle cx="15" cy="15" r="1.5" fill="currentColor"/>'),
    keypad: svg('<rect x="4" y="3" width="16" height="18" rx="2"/><path d="M8 7h.01M12 7h.01M16 7h.01M8 11h.01M12 11h.01M16 11h.01M8 15h.01M12 15h.01M16 15h.01M12 18.5h.01"/>'),
    thermostat: svg('<path d="M10 4a2 2 0 0 1 4 0v9.5a4 4 0 1 1-4 0z"/><path d="M12 9v6"/><path d="M18 6h3M19.5 4.5v3" />'),
    compare: svg('<path d="M4 8h6M4 16h6M14 6l6 6-6 6"/>'),
    filter: svg('<path d="M3 12c2-5 4-5 6 0s4 5 6 0 4-5 6 0" opacity=".45"/><path d="M3 13h18"/>'),
    rate: svg('<path d="M4 18L20 6"/><path d="M14 6h6v6"/>'),
    integrate: svg('<path d="M14 4c-2 0-2 2-2.5 8S10 20 8 20"/><path d="M15 9h5M15 15h5" opacity=".6"/>'),
    watchdog: svg('<circle cx="12" cy="13" r="8"/><path d="M12 9v4M9 2h6M12 17h.01"/>'),
    counter: svg('<rect x="3" y="6" width="18" height="12" rx="2"/><path d="M8 10v4M12 10h2v4h-2M17 10v4"/>'),
    gate: svg('<path d="M5 6h6a6 6 0 0 1 0 12H5z"/><path d="M2 9h3M2 15h3M17 12h5"/>'),
    schedule: svg('<rect x="3" y="5" width="18" height="16" rx="2"/><path d="M3 10h18M8 3v4M16 3v4M8 14h3"/>'),
  });
  VscpUI.icons = Object.assign(VscpUI.icons || {}, ICON);

  // A value as text, or a dash when there is none
  const show = (v, dec) => (v === undefined || v === null || v === '' || (typeof v === 'number' && !Number.isFinite(v)) ? '–' : U.fmt(v, dec));

  // Subscribe every entry of a 'series' property; fn(index, value, meta)
  function bindSeries(w, fn) {
    (w.props.series || []).forEach((sr, i) => {
      if (sr && sr.source) w.unsubs.push(w.app.subscribe(sr.source, (v, meta) => fn(i, v, meta), w));
    });
  }
  const SERIES = (dflt) => ({ name: 'series', label: 'Values', type: 'series', default: dflt, group: 'Data' });

  // ---- layout helpers

  W('divider', {
    title: 'Divider',
    category: 'Layout',
    icon: ICON.divider,
    frame: 'none',
    size: { w: 12, h: 1 },
    props: [TXT('text', 'Text', ''), SEL('align', 'Text position', ['left', 'center', 'right'], 'left'), COL('lineColor', 'Line colour', '')],
    create(el) {
      const p = this.props;
      el.classList.add('vui-divider', 'vui-divider-' + p.align);
      if (p.lineColor) el.style.setProperty('--vui-divider', p.lineColor);
      U.el('span', 'vui-divider-line', el);
      if (p.text) U.el('span', 'vui-divider-text', el).textContent = p.text;
      U.el('span', 'vui-divider-line', el);
    },
  });

  W('navbutton', {
    title: 'Page link',
    category: 'Layout',
    icon: ICON.navbutton,
    frame: 'none',
    size: { w: 3, h: 1 },
    props: [
      TXT('text', 'Text', 'More'),
      TXT('icon', 'Icon (emoji or text)', ''),
      SEL('go', 'Go to', ['page', 'back', 'forward', 'menu'], 'page'),
      TXT('page', 'Page name (for "page")', ''),
      COL('buttonColor', 'Button colour', ''),
    ],
    events: ['click'],
    create(el) {
      const p = this.props;
      const b = U.el('button', 'vui-btn vui-navbtn', el);
      b.type = 'button';
      b.innerHTML =
        (p.icon ? '<span class="vui-btn-icon">' + U.esc(p.icon) + '</span>' : '') +
        '<span>' + U.esc(p.text) + '</span>' +
        (p.go === 'page' || p.go === 'forward' ? '<span class="vui-navbtn-arrow">›</span>' : '');
      if (p.buttonColor) b.style.setProperty('--vui-btn', p.buttonColor);
      b.disabled = p.enabled === false;
      if (this.design) return;
      b.onclick = () => {
        const ui = this.app.ui;
        if (p.go === 'back') ui.back();
        else if (p.go === 'forward') ui.forward();
        else if (p.go === 'menu') ui.menu(true);
        else if (p.page) ui.show(p.page);
        this.fire('click');
      };
    },
  });

  // ---- display

  W('stat', {
    title: 'Value tile',
    category: 'Display',
    icon: ICON.stat,
    size: { w: 3, h: 2 },
    props: [
      TXT('label', 'Label', 'Power'),
      TXT('unit', 'Unit', 'W'),
      NUM('decimals', 'Decimals', 0),
      AREA('thresholds', 'Colours', '0:#73bf69\n1000:#f2cc0c\n2000:#f2495c', 'General', 'value:colour pairs; the colour of the highest value below the data is used'),
      SEL('colorMode', 'Colour', ['value', 'background', 'none'], 'value'),
      BOOL('sparkline', 'Show a sparkline', true),
      NUM('points', 'Sparkline points', 60),
      BOOL('trend', 'Show the trend arrow', true),
      source(),
    ],
    create(el) {
      const s = this.state;
      el.classList.add('vui-stat');
      s.spark = U.el('div', 'vui-stat-spark', el);
      const top = U.el('div', 'vui-stat-top', el);
      U.el('div', 'vui-stat-label', top).textContent = this.props.label;
      s.trend = U.el('span', 'vui-stat-trend', top);
      const row = U.el('div', 'vui-stat-row', el);
      s.val = U.el('span', 'vui-stat-value', row);
      U.el('span', 'vui-stat-unit', row).textContent = this.props.unit;
      s.list = s.list || [];
      if (this.design && !s.list.length) for (let i = 0; i < 30; i++) s.list.push(1200 + 500 * Math.sin(i / 4) + 120 * Math.sin(i * 1.7));
      this.def.flush.call(this);
    },
    input(v, meta) {
      const n = Number(v);
      const s = this.state;
      if (Number.isFinite(n)) {
        s.prev = s.last;
        s.last = n;
        s.list.push(n);
        while (s.list.length > Math.max(2, U.int(this.props.points, 60))) s.list.shift();
      }
      this.setValue(v, meta);
    },
    flush() {
      const p = this.props;
      const s = this.state;
      const v = this.value !== undefined ? this.value : this.design ? s.list[s.list.length - 1] : undefined;
      s.val.textContent = show(v, U.int(p.decimals, 0));
      const c = Number.isFinite(Number(v)) ? U.stopColor(U.stops(p.thresholds), Number(v), '') : '';
      s.val.style.color = p.colorMode === 'value' ? c : '';
      this.el.style.background = p.colorMode === 'background' && c ? c : p.background || '';
      this.el.classList.toggle('vui-stat-filled', p.colorMode === 'background' && !!c);
      // Trend: up, down or level against the previous value
      if (p.trend && s.prev !== undefined && s.last !== undefined) {
        const d = s.last - s.prev;
        s.trend.textContent = d > 0 ? '▲' : d < 0 ? '▼' : '▬';
        s.trend.className = 'vui-stat-trend ' + (d > 0 ? 'vui-up' : d < 0 ? 'vui-down' : '');
      } else s.trend.textContent = '';
      // Sparkline in the background
      if (p.sparkline && s.list.length > 1) {
        let lo = Infinity;
        let hi = -Infinity;
        for (const x of s.list) {
          if (x < lo) lo = x;
          if (x > hi) hi = x;
        }
        const span = hi - lo || 1;
        const n = s.list.length - 1;
        const pts = s.list.map((x, i) => ((i / n) * 100).toFixed(2) + ',' + (38 - ((x - lo) / span) * 34).toFixed(2)).join(' ');
        const col = c || 'var(--vui-primary)';
        s.spark.innerHTML =
          '<svg viewBox="0 0 100 40" preserveAspectRatio="none"><polygon points="0,40 ' + pts + ' 100,40" fill="' + U.esc(col) +
          '" fill-opacity=".15"/><polyline points="' + pts + '" fill="none" stroke="' + U.esc(col) +
          '" stroke-width="1.5" vector-effect="non-scaling-stroke"/></svg>';
      } else s.spark.innerHTML = '';
    },
  });

  W('bargauge', {
    title: 'Bar gauge',
    category: 'Display',
    icon: ICON.bargauge,
    size: { w: 4, h: 3 },
    props: [
      NUM('min', 'Minimum', 0),
      NUM('max', 'Maximum', 100),
      TXT('unit', 'Unit', '%'),
      NUM('decimals', 'Decimals', 0),
      AREA('thresholds', 'Colours (empty: each value its own colour)', '', 'General', 'value:colour pairs, as for the gauge'),
      SEL('style', 'Style', ['gradient', 'solid', 'segments'], 'gradient'),
      SERIES([
        { label: 'Kitchen', color: '#73bf69', source: null },
        { label: 'Living room', color: '#5794f2', source: null },
        { label: 'Bedroom', color: '#ff9830', source: null },
      ]),
    ],
    create(el) {
      const p = this.props;
      el.classList.add('vui-bargauge', 'vui-bargauge-' + p.style);
      this.state.vals = this.state.vals || [];
      this.state.rows = (p.series || []).map((sr) => {
        const r = U.el('div', 'vui-bg-row', el);
        U.el('span', 'vui-bg-label', r).textContent = sr.label || '';
        const track = U.el('span', 'vui-bg-track', r);
        const bar = U.el('span', 'vui-bg-bar', track);
        const val = U.el('span', 'vui-bg-val', r);
        return { bar, val, color: sr.color || 'var(--vui-primary)' };
      });
      if (this.design) this.state.vals = this.state.rows.map((x, i) => U.num(p.min, 0) + (U.num(p.max, 100) - U.num(p.min, 0)) * (0.8 - i * 0.22));
      this.def.flush.call(this);
    },
    start() {
      bindSeries(this, (i, v) => {
        this.state.vals[i] = Number(v);
        this.value = v;
        this.app.queue(this);
      });
    },
    flush() {
      const p = this.props;
      const lo = U.num(p.min, 0);
      const hi = U.num(p.max, 100);
      const stops = U.stops(p.thresholds);
      this.state.rows.forEach((r, i) => {
        const v = this.state.vals[i];
        const ok = Number.isFinite(v);
        const f = ok ? U.clamp((v - lo) / (hi - lo || 1), 0, 1) : 0;
        const c = ok && stops.length ? U.stopColor(stops, v, r.color) : r.color;
        r.bar.style.width = (f * 100).toFixed(1) + '%';
        r.bar.style.setProperty('--vui-bg-color', c);
        r.val.textContent = ok ? U.fmt(v, U.int(p.decimals, 0)) + (p.unit ? ' ' + p.unit : '') : '–';
        r.val.style.color = c;
      });
    },
  });

  W('valuetable', {
    title: 'Value table',
    category: 'Display',
    icon: ICON.valuetable,
    size: { w: 4, h: 3 },
    props: [
      AREA('units', 'Units, one per row', '°C\n%\nhPa', 'General', 'In the same order as the values'),
      NUM('decimals', 'Decimals', 1),
      BOOL('showTime', 'Show the time of the last update', true),
      SERIES([
        { label: 'Temperature', color: '', source: null },
        { label: 'Humidity', color: '', source: null },
        { label: 'Pressure', color: '', source: null },
      ]),
    ],
    create(el) {
      const p = this.props;
      const units = String(p.units || '').split('\n');
      this.state.vals = this.state.vals || [];
      this.state.times = this.state.times || [];
      const t = U.el('table', 'vui-vtable', el);
      this.state.rows = (p.series || []).map((sr, i) => {
        const tr = U.el('tr', '', t);
        U.el('td', 'vui-vt-label', tr).textContent = sr.label || '';
        const v = U.el('td', 'vui-vt-val', tr);
        if (sr.color) v.style.color = sr.color;
        U.el('td', 'vui-vt-unit', tr).textContent = (units[i] || '').trim();
        const tm = p.showTime ? U.el('td', 'vui-vt-time', tr) : null;
        return { v, tm };
      });
      this.def.flush.call(this);
    },
    start() {
      bindSeries(this, (i, v) => {
        this.state.vals[i] = v;
        this.state.times[i] = new Date();
        this.value = v;
        this.app.queue(this);
      });
    },
    flush() {
      const dec = U.int(this.props.decimals, 1);
      this.state.rows.forEach((r, i) => {
        r.v.textContent = show(this.state.vals[i], dec);
        if (r.tm) r.tm.textContent = this.state.times[i] ? this.state.times[i].toLocaleTimeString([], { hour: '2-digit', minute: '2-digit' }) : '';
      });
    },
  });

  W('statetext', {
    title: 'State text',
    category: 'Display',
    icon: ICON.statetext,
    size: { w: 3, h: 1 },
    props: [
      TXT('label', 'Label', 'Garage door'),
      AREA('states', 'States', '0:Closed:#73bf69\n1:Open:#f2495c\n2:Moving:#f2cc0c', 'General', 'value:text:colour per line; the value can also be text'),
      TXT('unknown', 'Text for other values', 'Unknown'),
      source(),
    ],
    create(el) {
      el.classList.add('vui-statetext');
      U.el('span', 'vui-st-label', el).textContent = this.props.label;
      this.state.badge = U.el('span', 'vui-st-badge', el);
      this.def.value.call(this, this.value);
    },
    value(v) {
      const list = String(this.props.states || '')
        .split('\n')
        .map((l) => l.split(':'))
        .filter((a) => a.length >= 2);
      const hit = v === undefined ? null : list.find((a) => a[0].trim() === String(v) || (a[0].trim() !== '' && Number(a[0]) === Number(v)));
      const b = this.state.badge;
      b.textContent = hit ? hit[1].trim() : v === undefined ? '–' : this.props.unknown;
      const c = hit && hit[2] ? hit.slice(2).join(':').trim() : '';
      b.style.background = c || '';
      b.classList.toggle('vui-st-plain', !c);
    },
  });

  W('compass', {
    title: 'Compass',
    category: 'Display',
    icon: ICON.compass,
    size: { w: 3, h: 3 },
    props: [
      TXT('label', 'Label', 'Wind'),
      TXT('unit', 'Unit of the second value', 'm/s'),
      BOOL('cardinal', 'Show the direction as N, NE, E ...', true),
      source('source', 'Direction (degrees)'),
      source('speedSource', 'Second value, for example speed'),
    ],
    create(el) {
      const s = this.state;
      el.classList.add('vui-compass');
      let ticks = '';
      for (let a = 0; a < 360; a += 30) {
        const r = (a * Math.PI) / 180;
        const x1 = 50 + 40 * Math.sin(r);
        const y1 = 50 - 40 * Math.cos(r);
        const x2 = 50 + 44 * Math.sin(r);
        const y2 = 50 - 44 * Math.cos(r);
        ticks += '<line x1="' + x1.toFixed(1) + '" y1="' + y1.toFixed(1) + '" x2="' + x2.toFixed(1) + '" y2="' + y2.toFixed(1) + '"/>';
      }
      el.innerHTML =
        '<svg viewBox="0 0 100 100" class="vui-compass-svg"><circle cx="50" cy="50" r="46" class="vui-compass-ring"/>' +
        '<g class="vui-compass-ticks">' + ticks + '</g>' +
        '<text x="50" y="16" class="vui-compass-n">N</text><text x="86" y="53" class="vui-compass-c">E</text>' +
        '<text x="50" y="90" class="vui-compass-c">S</text><text x="14" y="53" class="vui-compass-c">W</text>' +
        '<g class="vui-compass-needle"><path d="M50 18 L56 50 L50 46 L44 50 Z" class="vui-compass-head"/><path d="M50 82 L56 50 L50 54 L44 50 Z" class="vui-compass-tail"/></g>' +
        '</svg><div class="vui-compass-text"><span class="vui-compass-dir">–</span><span class="vui-compass-speed"></span></div>' +
        '<div class="vui-compass-label"></div>';
      el.querySelector('.vui-compass-label').textContent = this.props.label;
      s.needle = el.querySelector('.vui-compass-needle');
      s.dir = el.querySelector('.vui-compass-dir');
      s.spd = el.querySelector('.vui-compass-speed');
      this.def.flush.call(this);
    },
    input(v, meta) {
      if (meta.source === 'speedSource') {
        this.state.speed = v;
        this.app.queue(this);
      } else this.setValue(v, meta);
    },
    flush() {
      const s = this.state;
      const d = Number(this.value);
      if (Number.isFinite(d)) {
        const a = ((d % 360) + 360) % 360;
        s.needle.setAttribute('transform', 'rotate(' + a.toFixed(1) + ' 50 50)');
        const names = ['N', 'NNE', 'NE', 'ENE', 'E', 'ESE', 'SE', 'SSE', 'S', 'SSW', 'SW', 'WSW', 'W', 'WNW', 'NW', 'NNW'];
        s.dir.textContent = this.props.cardinal ? names[Math.round(a / 22.5) % 16] + ' ' + Math.round(a) + '°' : Math.round(a) + '°';
      } else s.dir.textContent = '–';
      s.spd.textContent = s.speed !== undefined ? show(s.speed, 1) + ' ' + this.props.unit : '';
    },
  });

  W('battery', {
    title: 'Battery',
    category: 'Display',
    icon: ICON.battery,
    size: { w: 2, h: 1 },
    props: [
      TXT('label', 'Label', 'Battery'),
      NUM('min', 'Empty at', 0),
      NUM('max', 'Full at', 100),
      SEL('show', 'Show', ['percent', 'value'], 'percent'),
      TXT('unit', 'Unit (for "value")', 'V'),
      NUM('low', 'Low below (%)', 20),
      source(),
    ],
    create(el) {
      el.classList.add('vui-battery');
      U.el('span', 'vui-batt-label', el).textContent = this.props.label;
      const b = U.el('span', 'vui-batt', el);
      this.state.fill = U.el('span', 'vui-batt-fill', b);
      this.state.text = U.el('span', 'vui-batt-text', el);
      this.def.value.call(this, this.design && this.value === undefined ? undefined : this.value);
    },
    value(v) {
      const p = this.props;
      const n = Number(v);
      const ok = v !== undefined && Number.isFinite(n);
      const lo = U.num(p.min, 0);
      const hi = U.num(p.max, 100);
      const pct = ok ? U.clamp(((n - lo) / (hi - lo || 1)) * 100, 0, 100) : this.design ? 70 : 0;
      const s = this.state;
      s.fill.style.width = pct.toFixed(0) + '%';
      s.fill.classList.toggle('vui-batt-low', pct < U.num(p.low, 20));
      s.text.textContent = !ok ? '–' : p.show === 'value' ? U.fmt(n, 2) + ' ' + p.unit : Math.round(pct) + ' %';
    },
  });

  W('barchart', {
    title: 'Bar chart',
    category: 'Display',
    icon: ICON.barchart,
    size: { w: 6, h: 4 },
    props: [
      NUM('min', 'Minimum (empty: from the data)', 0),
      NUM('max', 'Maximum (empty: from the data)', ''),
      TXT('unit', 'Unit', 'kWh'),
      NUM('decimals', 'Decimals', 1),
      SEL('orientation', 'Bars', ['vertical', 'horizontal'], 'vertical'),
      BOOL('values', 'Show the values', true),
      SERIES([
        { label: 'Heating', color: '#f2495c', source: null },
        { label: 'Water', color: '#5794f2', source: null },
        { label: 'Car', color: '#73bf69', source: null },
        { label: 'Other', color: '#b877d9', source: null },
      ]),
    ],
    create(el) {
      el.classList.add('vui-barchart', 'vui-barchart-' + this.props.orientation);
      this.state.vals = this.state.vals || [];
      if (this.design) this.state.vals = (this.props.series || []).map((x, i) => [12.5, 7.2, 9.8, 3.1, 5.5, 8][i % 6]);
      this.state.box = el;
      this.def.flush.call(this);
    },
    start() {
      bindSeries(this, (i, v) => {
        this.state.vals[i] = Number(v);
        this.value = v;
        this.app.queue(this);
      });
    },
    flush() {
      const p = this.props;
      const list = p.series || [];
      const vals = list.map((x, i) => this.state.vals[i]);
      const fin = vals.filter(Number.isFinite);
      const lo = p.min === '' || p.min == null ? Math.min(0, ...fin) : U.num(p.min, 0);
      const hi = p.max === '' || p.max == null ? Math.max(lo + 1, ...fin) : U.num(p.max, 100);
      const dec = U.int(p.decimals, 1);
      let h = '';
      list.forEach((sr, i) => {
        const v = vals[i];
        const f = Number.isFinite(v) ? U.clamp((v - lo) / (hi - lo || 1), 0, 1) : 0;
        h +=
          '<div class="vui-bc-item"><div class="vui-bc-slot"><div class="vui-bc-bar" style="--f:' + f.toFixed(3) +
          ';background:' + U.esc(sr.color || 'var(--vui-primary)') + '"></div>' +
          (p.values ? '<span class="vui-bc-val">' + (Number.isFinite(v) ? U.esc(U.fmt(v, dec)) : '–') + '</span>' : '') +
          '</div><div class="vui-bc-label">' + U.esc(sr.label || '') + '</div></div>';
      });
      if (p.unit) h += '<div class="vui-bc-unit">' + U.esc(p.unit) + '</div>';
      this.state.box.innerHTML = h;
    },
  });

  W('webview', {
    title: 'Web view / camera',
    category: 'Display',
    icon: ICON.webview,
    size: { w: 6, h: 5 },
    props: [
      SEL('kind', 'Shows', ['image', 'page'], 'image'),
      TXT('url', 'Address', ''),
      NUM('refresh', 'Reload the image every (s, 0: never)', 5),
      SEL('fit', 'Image fit', ['contain', 'cover', 'fill'], 'contain'),
      source('source', 'Data that sets the address (optional)'),
    ],
    create(el) {
      const p = this.props;
      el.classList.add('vui-webview');
      if (!p.url) {
        U.el('div', 'vui-webview-empty', el).textContent = this.design ? 'Set the address of a camera image (JPEG, MJPEG) or a web page' : '';
        return;
      }
      if (p.kind === 'page') {
        const f = U.el('iframe', 'vui-webview-frame', el);
        f.setAttribute('sandbox', 'allow-scripts allow-same-origin allow-forms allow-popups');
        f.setAttribute('referrerpolicy', 'no-referrer');
        f.src = this.value && typeof this.value === 'string' ? this.value : p.url;
        if (this.design) f.style.pointerEvents = 'none';
        this.state.frame = f;
        return;
      }
      const img = (this.state.img = U.el('img', 'vui-webview-img', el));
      img.alt = '';
      img.style.objectFit = p.fit;
      this.def.load.call(this);
      const r = U.num(p.refresh, 0);
      if (r > 0 && !this.design) this.every(r * 1000, () => this.def.load.call(this));
    },
    load() {
      const base = this.value && typeof this.value === 'string' ? this.value : this.props.url;
      if (!this.state.img || !base) return;
      // A new query string makes the browser fetch the image again
      const refresh = U.num(this.props.refresh, 0) > 0;
      this.state.img.src = refresh ? base + (base.includes('?') ? '&' : '?') + '_t=' + Date.now() : base;
    },
    value() {
      if (this.state.frame && this.value) this.state.frame.src = this.value;
      else this.def.load.call(this);
    },
  });

  // ---- controls

  W('select', {
    title: 'Drop-down',
    category: 'Controls',
    icon: ICON.select,
    size: { w: 3, h: 1 },
    defaultEvent: 'change',
    outputs: ['value'],
    props: [
      TXT('label', 'Label', 'Scene'),
      AREA('options', 'Choices', 'Off:0\nEvening:1\nMovie:2\nNight:3', 'General', 'One label:value per line'),
      TXT('initial', 'Selected at start (value)', ''),
      BOOL('multiple', 'Allow more than one (the value is a list)', false),
      BOOL('chips', 'Show the choices as chips', false),
      BOOL('clearable', 'Clear button', false),
      BOOL('search', 'Search in the choices', false),
      SEL('msgTrigger', 'Send the event', [{ value: 'change', label: 'on each change' }, { value: 'close', label: 'when the list closes' }], 'change', 'Send'),
      sendEvt('send', 'Event on change (data can use value; a list with more than one)', control(28, 'value, 0, 0')),
      source('source', 'Data that selects a choice (a list with more than one)'),
    ],
    events: ['change'],
    create(el) {
      const p = this.props;
      el.classList.add('vui-select-wrap');
      U.el('span', 'vui-select-label', el).textContent = p.label;
      const opts = (this.state.opts = U.options(p.options));
      if (this.value === undefined && p.initial !== '') {
        this.value = p.multiple ? U.options(p.initial).map((o) => o.value) : U.options(p.initial)[0] ? U.options(p.initial)[0].value : p.initial;
      }
      const emit = (v) => {
        this.setValue(v, { user: true });
        this.sendTemplate('send', { value: v, count: Array.isArray(v) ? v.length : v === undefined ? 0 : 1 });
        this.fire('change', { value: v });
      };
      if (!(p.multiple || p.chips || p.clearable || p.search)) {
        const s = (this.state.s = U.el('select', 'vui-select', el));
        s.disabled = p.enabled === false;
        for (const o of opts) {
          const opt = U.el('option', '', s);
          opt.value = o.value;
          opt.textContent = o.label;
        }
        this.def.value.call(this, this.value);
        s.onchange = () => {
          if (this.design) return;
          emit(Number.isFinite(Number(s.value)) && s.value !== '' ? Number(s.value) : s.value);
        };
        return;
      }
      // Own list: more than one choice, chips, search, clear button
      const box = (this.state.box = U.el('div', 'vui-select vui-dd', el));
      box.tabIndex = p.enabled === false ? -1 : 0;
      box.setAttribute('role', 'combobox');
      const shown = (this.state.shown = U.el('span', 'vui-dd-value', box));
      const clear = p.clearable ? U.el('button', 'vui-dd-clear', box) : null;
      if (clear) {
        clear.type = 'button';
        clear.textContent = '×';
        clear.setAttribute('aria-label', 'Clear');
      }
      U.el('span', 'vui-dd-arrow', box).textContent = '▾';
      this.def.value.call(this, this.value);
      if (this.design) return;
      let list = null;
      let changed = false;
      const selected = () => (p.multiple ? (Array.isArray(this.value) ? this.value : this.value === undefined ? [] : [this.value]) : this.value);
      const close = () => {
        if (!list) return;
        list.remove();
        list = null;
        document.removeEventListener('pointerdown', outside, true);
        if (changed && p.msgTrigger === 'close') emit(this.value);
        changed = false;
      };
      const outside = (e) => {
        if (list && !list.contains(e.target) && !box.contains(e.target)) close();
      };
      const pick = (o) => {
        let v;
        if (p.multiple) {
          const cur = selected().slice();
          const i = cur.findIndex((x) => String(x) === String(o.value));
          if (i >= 0) cur.splice(i, 1);
          else cur.push(o.value);
          // In the order of the choices
          v = opts.filter((x) => cur.some((c) => String(c) === String(x.value))).map((x) => x.value);
        } else v = o.value;
        if (p.msgTrigger === 'close') {
          this.setValue(v, { user: true });
          changed = true;
        } else emit(v);
        if (!p.multiple) close();
        else fill();
      };
      let q = '';
      const fill = () => {
        const items = list.querySelector('.vui-dd-items');
        items.innerHTML = '';
        const sel = selected();
        const has = (v) => (p.multiple ? sel.some((x) => String(x) === String(v)) : String(sel) === String(v));
        for (const o of opts) {
          if (q && !String(o.label).toLowerCase().includes(q.toLowerCase())) continue;
          const it = U.el('div', 'vui-dd-item' + (has(o.value) ? ' vui-selected' : ''), items);
          it.setAttribute('role', 'option');
          it.innerHTML = (p.multiple ? '<span class="vui-dd-check">' + (has(o.value) ? '☑' : '☐') + '</span>' : '') + U.esc(o.label);
          it.onclick = () => pick(o);
        }
        if (!items.children.length) U.el('div', 'vui-dd-none', items).textContent = 'No match';
      };
      const open = () => {
        if (list || p.enabled === false) return;
        list = U.el('div', 'vui-dd-list', this.app.root);
        const r = box.getBoundingClientRect();
        const root = this.app.root.getBoundingClientRect();
        list.style.left = r.left - root.left + this.app.root.scrollLeft + 'px';
        list.style.top = r.bottom - root.top + this.app.root.scrollTop + 2 + 'px';
        list.style.minWidth = r.width + 'px';
        if (p.search) {
          const f = U.el('input', 'vui-dd-search', list);
          f.placeholder = 'Search';
          f.value = q;
          f.oninput = () => {
            q = f.value;
            fill();
          };
          setTimeout(() => f.focus(), 0);
        }
        U.el('div', 'vui-dd-items', list);
        fill();
        document.addEventListener('pointerdown', outside, true);
      };
      this.state.close = close;
      box.onclick = (e) => {
        if (clear && (e.target === clear || clear.contains(e.target))) return;
        if (list) close();
        else open();
      };
      box.onkeydown = (e) => {
        if (e.key === 'Enter' || e.key === ' ' || e.key === 'ArrowDown') {
          e.preventDefault();
          open();
        } else if (e.key === 'Escape') close();
      };
      if (clear)
        clear.onclick = (e) => {
          e.stopPropagation();
          emit(p.multiple ? [] : undefined);
        };
    },
    value(v) {
      const p = this.props;
      if (this.state.s) {
        if (v === undefined) this.state.s.selectedIndex = -1;
        else this.state.s.value = String(v);
        return;
      }
      const list = p.multiple ? (Array.isArray(v) ? v : v === undefined || v === '' ? [] : [v]) : v === undefined ? [] : [v];
      const labels = list.map((x) => {
        const o = this.state.opts.find((o) => String(o.value) === String(x));
        return o ? o.label : String(x);
      });
      const sh = this.state.shown;
      sh.innerHTML = '';
      if (!labels.length) U.el('span', 'vui-dd-placeholder', sh).textContent = 'Choose';
      else if (p.chips) for (const l of labels) U.el('span', 'vui-dd-chip', sh).textContent = l;
      else sh.textContent = labels.join(', ');
    },
    destroy() {
      if (this.state.close) this.state.close();
    },
  });

  W('stepper', {
    title: 'Stepper',
    category: 'Controls',
    icon: ICON.stepper,
    size: { w: 3, h: 1 },
    defaultEvent: 'change',
    outputs: ['value'],
    props: [
      TXT('label', 'Label', 'Level'),
      NUM('min', 'Minimum', 0),
      NUM('max', 'Maximum', 100),
      NUM('step', 'Step', 5),
      NUM('initial', 'Value at start', 50),
      NUM('decimals', 'Decimals', 0),
      TXT('unit', 'Unit', '%'),
      NUM('delay', 'Send after the last press (ms)', 400),
      sendEvt('send', 'Event on change (data can use value)', control(22, 'value, 0, 0')),
      source('source', 'Data that sets the value'),
    ],
    events: ['change'],
    create(el) {
      const p = this.props;
      el.classList.add('vui-stepper');
      U.el('span', 'vui-stepper-label', el).textContent = p.label;
      const box = U.el('span', 'vui-stepper-box', el);
      const minus = U.el('button', 'vui-stepper-btn', box);
      minus.type = 'button';
      minus.textContent = '−';
      this.state.v = U.el('span', 'vui-stepper-val', box);
      const plus = U.el('button', 'vui-stepper-btn', box);
      plus.type = 'button';
      plus.textContent = '+';
      minus.disabled = plus.disabled = p.enabled === false;
      if (this.value === undefined) this.value = U.num(p.initial, 0);
      this.def.value.call(this, this.value);
      const step = (dir) => {
        if (this.design) return;
        const lo = U.num(p.min, 0);
        const hi = U.num(p.max, 100);
        const st = Math.abs(U.num(p.step, 1)) || 1;
        const v = U.clamp(Math.round((U.num(this.value, lo) + dir * st) / st) * st, lo, hi);
        this.setValue(Number(v.toFixed(6)), { user: true });
        clearTimeout(this.state.t);
        this.state.t = setTimeout(() => {
          this.sendTemplate('send', { value: this.value });
          this.fire('change', { value: this.value });
        }, Math.max(0, U.int(p.delay, 400)));
      };
      minus.onclick = () => step(-1);
      plus.onclick = () => step(1);
    },
    value(v) {
      this.state.v.textContent = show(v, U.int(this.props.decimals, 0)) + (this.props.unit ? ' ' + this.props.unit : '');
    },
    destroy() {
      clearTimeout(this.state.t);
    },
  });

  W('knob', {
    title: 'Knob',
    category: 'Controls',
    icon: ICON.knob,
    size: { w: 3, h: 3 },
    defaultEvent: 'change',
    outputs: ['value'],
    props: [
      TXT('label', 'Label', 'Volume'),
      NUM('min', 'Minimum', 0),
      NUM('max', 'Maximum', 100),
      NUM('step', 'Step', 1),
      NUM('initial', 'Value at start', 30),
      TXT('unit', 'Unit', ''),
      COL('knobColor', 'Colour', ''),
      sendEvt('send', 'Event when released (data can use value)', control(22, 'value, 0, 0')),
      source('source', 'Data that sets the knob'),
    ],
    events: ['change', 'input'],
    create(el) {
      const p = this.props;
      const s = this.state;
      el.classList.add('vui-knob');
      if (p.knobColor) el.style.setProperty('--vui-knob', p.knobColor);
      // A 270° arc, from 135° (lower left) clockwise to 45° (lower right)
      el.innerHTML =
        '<svg viewBox="0 0 100 100" class="vui-knob-svg"><path class="vui-knob-track" d="' + arc(0, 1) + '" pathLength="1000"/>' +
        '<path class="vui-knob-arc" d="' + arc(0, 1) + '" pathLength="1000" stroke-dasharray="0 1001"/>' +
        '<circle cx="50" cy="50" r="27" class="vui-knob-cap"/><line x1="50" y1="27" x2="50" y2="35" class="vui-knob-mark"/>' +
        '<text x="50" y="54" class="vui-knob-val"></text></svg><div class="vui-knob-label"></div>';
      el.querySelector('.vui-knob-label').textContent = p.label;
      s.arc = el.querySelector('.vui-knob-arc');
      s.mark = el.querySelector('.vui-knob-mark');
      s.val = el.querySelector('.vui-knob-val');
      if (this.value === undefined) this.value = U.num(p.initial, 0);
      this.def.value.call(this, this.value);
      const svgEl = el.querySelector('svg');
      if (this.design || p.enabled === false) return;
      const lo = U.num(p.min, 0);
      const hi = U.num(p.max, 100);
      const st = Math.abs(U.num(p.step, 1)) || 1;
      const fromPointer = (e) => {
        const r = svgEl.getBoundingClientRect();
        let a = (Math.atan2(e.clientY - (r.top + r.height / 2), e.clientX - (r.left + r.width / 2)) * 180) / Math.PI; // 0 = right
        a = (a - 135 + 360) % 360; // 0 at the start of the arc
        if (a > 270) a = a > 315 ? 0 : 270;
        const v = lo + (a / 270) * (hi - lo);
        return U.clamp(Math.round(v / st) * st, lo, hi);
      };
      let drag = false;
      svgEl.onpointerdown = (e) => {
        drag = true;
        svgEl.setPointerCapture(e.pointerId);
        move(e);
      };
      const move = (e) => {
        if (!drag) return;
        const v = Number(fromPointer(e).toFixed(6));
        if (v === this.value) return;
        this.setValue(v, { user: true });
        this.fire('input', { value: v });
      };
      svgEl.onpointermove = move;
      svgEl.onpointerup = svgEl.onpointercancel = () => {
        if (!drag) return;
        drag = false;
        this.sendTemplate('send', { value: this.value });
        this.fire('change', { value: this.value });
      };
    },
    value(v) {
      const p = this.props;
      const lo = U.num(p.min, 0);
      const hi = U.num(p.max, 100);
      const f = U.clamp((U.num(v, lo) - lo) / (hi - lo || 1), 0, 1);
      const s = this.state;
      s.arc.setAttribute('stroke-dasharray', (f * 1000).toFixed(1) + ' 1001');
      s.mark.setAttribute('transform', 'rotate(' + (-135 + f * 270).toFixed(1) + ' 50 50)');
      s.val.textContent = show(v, 0) + (p.unit ? ' ' + p.unit : '');
    },
  });

  // The knob's 270° arc as an SVG path, from fraction f0 to f1
  function arc(f0, f1) {
    const pt = (f) => {
      const a = ((135 + f * 270) * Math.PI) / 180;
      return (50 + 40 * Math.cos(a)).toFixed(2) + ' ' + (50 + 40 * Math.sin(a)).toFixed(2);
    };
    return 'M' + pt(f0) + ' A40 40 0 ' + ((f1 - f0) * 270 > 180 ? 1 : 0) + ' 1 ' + pt(f1);
  }

  W('colorpicker', {
    title: 'Colour picker',
    category: 'Controls',
    icon: ICON.colorpicker,
    size: { w: 3, h: 1 },
    defaultEvent: 'change',
    outputs: ['value', 'r', 'g', 'b'],
    props: [
      TXT('label', 'Label', 'Lamp colour'),
      COL('initial', 'Colour at start', '#ffb347'),
      AREA('swatches', 'Quick colours', '#ffffff\n#ffb347\n#ff4d4d\n#4dff88\n#4d94ff', 'General', 'One colour per line; empty for none'),
      sendEvt('send', 'Event on change (data can use r, g, b and value)', null),
      source('source', 'Data that sets the colour (#rrggbb or [r, g, b])'),
    ],
    events: ['change'],
    create(el) {
      const p = this.props;
      el.classList.add('vui-colorpick');
      U.el('span', 'vui-cp-label', el).textContent = p.label;
      const row = U.el('span', 'vui-cp-row', el);
      for (const c of String(p.swatches || '').split('\n').map((x) => x.trim()).filter(Boolean)) {
        const b = U.el('button', 'vui-cp-swatch', row);
        b.type = 'button';
        b.style.background = c;
        b.title = c;
        b.onclick = () => this.def.pick.call(this, c);
      }
      const inp = (this.state.inp = U.el('input', 'vui-cp-input', row));
      inp.type = 'color';
      inp.disabled = p.enabled === false;
      if (this.value === undefined) this.value = p.initial || '#ffffff';
      this.def.value.call(this, this.value);
      inp.onchange = () => this.def.pick.call(this, inp.value);
    },
    pick(c) {
      if (this.design || this.props.enabled === false) return;
      const rgb = hexRgb(c);
      this.setValue(c, { user: true });
      this.output('r', rgb[0]);
      this.output('g', rgb[1]);
      this.output('b', rgb[2]);
      this.sendTemplate('send', { value: c, r: rgb[0], g: rgb[1], b: rgb[2] });
      this.fire('change', { value: c, r: rgb[0], g: rgb[1], b: rgb[2] });
    },
    value(v) {
      const hex = Array.isArray(v) ? '#' + v.slice(0, 3).map((x) => (Number(x) & 255).toString(16).padStart(2, '0')).join('') : String(v || '');
      if (/^#[0-9a-f]{6}$/i.test(hex)) this.state.inp.value = hex;
    },
  });

  const hexRgb = (c) => {
    const m = /^#?([0-9a-f]{2})([0-9a-f]{2})([0-9a-f]{2})$/i.exec(String(c || '').trim());
    return m ? [parseInt(m[1], 16), parseInt(m[2], 16), parseInt(m[3], 16)] : [0, 0, 0];
  };

  W('keypad', {
    title: 'Keypad',
    category: 'Controls',
    icon: ICON.keypad,
    size: { w: 3, h: 5 },
    defaultEvent: 'submit',
    outputs: ['value'],
    props: [
      TXT('label', 'Label', 'Alarm code'),
      NUM('length', 'Digits (0: any number, ends with OK)', 4),
      BOOL('mask', 'Hide the digits', true),
      sendEvt('send', 'Event when the code is entered (data can use code and digits)', null),
    ],
    events: ['submit', 'key'],
    create(el) {
      const p = this.props;
      const s = this.state;
      s.code = '';
      el.classList.add('vui-keypad');
      U.el('div', 'vui-kp-label', el).textContent = p.label;
      s.disp = U.el('div', 'vui-kp-display', el);
      const grid = U.el('div', 'vui-kp-grid', el);
      for (const k of ['1', '2', '3', '4', '5', '6', '7', '8', '9', 'C', '0', 'OK']) {
        const b = U.el('button', 'vui-kp-key' + (k === 'C' || k === 'OK' ? ' vui-kp-fn' : ''), grid);
        b.type = 'button';
        b.textContent = k === 'C' ? '⌫' : k;
        b.disabled = p.enabled === false;
        b.onclick = () => this.def.key.call(this, k);
      }
      this.def.show.call(this);
    },
    key(k) {
      if (this.design) return;
      const s = this.state;
      const n = U.int(this.props.length, 4);
      if (k === 'C') s.code = s.code.slice(0, -1);
      else if (k === 'OK') return this.def.submit.call(this);
      else if (s.code.length < (n > 0 ? n : 16)) s.code += k;
      this.fire('key', { value: k });
      this.def.show.call(this);
      if (n > 0 && s.code.length === n) this.def.submit.call(this);
    },
    submit() {
      const s = this.state;
      if (!s.code) return;
      const code = s.code;
      s.code = '';
      this.def.show.call(this);
      this.setValue(code, { user: true });
      this.sendTemplate('send', { code, value: code, digits: Array.from(code).map(Number) });
      this.fire('submit', { value: code });
    },
    show() {
      const s = this.state;
      const n = U.int(this.props.length, 4);
      const shown = this.props.mask ? '●'.repeat(s.code.length) : s.code;
      s.disp.textContent = n > 0 ? shown + '○'.repeat(Math.max(0, n - s.code.length)) : shown || ' ';
    },
  });

  W('thermostat', {
    title: 'Thermostat',
    category: 'Controls',
    icon: ICON.thermostat,
    size: { w: 3, h: 3 },
    defaultEvent: 'change',
    outputs: ['value', 'setpoint'],
    props: [
      TXT('label', 'Label', 'Living room'),
      TXT('unit', 'Unit', '°C'),
      NUM('min', 'Lowest set point', 5),
      NUM('max', 'Highest set point', 30),
      NUM('step', 'Step', 0.5),
      NUM('initial', 'Set point at start', 21),
      NUM('delay', 'Send after the last press (ms)', 800),
      // CLASS1.SETVALUEZONE, temperature: index, zone, subzone, then the value
      // as a normalized integer in °C (unit 1) with one decimal
      sendEvt('send', 'Event for a new set point (data can use value)', {
        conn: '', vscpClass: 85, vscpType: 6, guid: '', data: '[0, 0, 0, ...meas(value, 1, 0, 1)]',
      }),
      source('source', 'Current temperature'),
      source('setSource', 'Set point from the device (optional)'),
    ],
    events: ['change'],
    create(el) {
      const p = this.props;
      const s = this.state;
      el.classList.add('vui-thermo');
      U.el('div', 'vui-thermo-label', el).textContent = p.label;
      s.cur = U.el('div', 'vui-thermo-cur', el);
      const row = U.el('div', 'vui-thermo-row', el);
      const minus = U.el('button', 'vui-stepper-btn', row);
      minus.type = 'button';
      minus.textContent = '−';
      const mid = U.el('div', 'vui-thermo-set', row);
      U.el('span', 'vui-thermo-set-label', mid).textContent = 'Set';
      s.set = U.el('span', 'vui-thermo-set-val', mid);
      const plus = U.el('button', 'vui-stepper-btn', row);
      plus.type = 'button';
      plus.textContent = '+';
      minus.disabled = plus.disabled = p.enabled === false;
      if (s.setpoint === undefined) s.setpoint = U.num(p.initial, 21);
      this.def.flush.call(this);
      const step = (dir) => {
        if (this.design) return;
        const st = Math.abs(U.num(p.step, 0.5)) || 0.5;
        s.setpoint = U.clamp(Math.round((s.setpoint + dir * st) / st) * st, U.num(p.min, 5), U.num(p.max, 30));
        s.setpoint = Number(s.setpoint.toFixed(4));
        this.output('setpoint', s.setpoint);
        this.app.queue(this);
        clearTimeout(s.t);
        s.t = setTimeout(() => {
          this.sendTemplate('send', { value: s.setpoint });
          this.fire('change', { value: s.setpoint });
        }, Math.max(0, U.int(p.delay, 800)));
      };
      minus.onclick = () => step(-1);
      plus.onclick = () => step(1);
    },
    getters: {
      setpoint() {
        return this.state.setpoint;
      },
    },
    setters: {
      setpoint(v) {
        this.state.setpoint = U.num(v, this.state.setpoint);
        this.app.queue(this);
      },
    },
    input(v, meta) {
      if (meta.source === 'setSource') {
        const n = Number(v);
        if (Number.isFinite(n)) this.state.setpoint = n;
        this.output('setpoint', this.state.setpoint);
        this.app.queue(this);
      } else this.setValue(v, meta);
    },
    flush() {
      const s = this.state;
      const u = this.props.unit;
      s.cur.textContent = show(this.value, 1) + (this.value !== undefined ? ' ' + u : '');
      s.set.textContent = U.fmt(s.setpoint, 1) + ' ' + u;
      const n = Number(this.value);
      this.el.classList.toggle('vui-thermo-heat', Number.isFinite(n) && n < s.setpoint - 0.25);
      this.el.classList.toggle('vui-thermo-cool', Number.isFinite(n) && n > s.setpoint + 0.25);
    },
    destroy() {
      clearTimeout(this.state.t);
    },
  });

  // ---- logic

  // A number from a value (true/false, on/off and numbers in text count)
  const toNum = (v) => (v === true || v === 'on' ? 1 : v === false || v === 'off' ? 0 : Number(v));

  W('compare', {
    title: 'Compare',
    category: 'Logic',
    icon: ICON.compare,
    visual: false,
    outputs: ['result', 'value'],
    props: [
      SEL('op', 'Is the value', ['>', '>=', '<', '<=', '==', '!=', 'between', 'outside'], '>'),
      NUM('a', 'than / from', 25),
      NUM('b', 'and (for between, outside)', 30),
      sendEvt('sendTrue', 'Event when it becomes true', null),
      sendEvt('sendFalse', 'Event when it becomes false', null),
      source(),
    ],
    events: ['true', 'false', 'change'],
    defaultEvent: 'change',
    input(v) {
      const n = toNum(v);
      if (!Number.isFinite(n)) return;
      const p = this.props;
      const a = U.num(p.a, 0);
      const b = U.num(p.b, 0);
      const lo = Math.min(a, b);
      const hi = Math.max(a, b);
      const r = {
        '>': n > a,
        '>=': n >= a,
        '<': n < a,
        '<=': n <= a,
        '==': n === a,
        '!=': n !== a,
        between: n >= lo && n <= hi,
        outside: n < lo || n > hi,
      }[p.op]
        ? 1
        : 0;
      this.output('value', n);
      if (r === this.state.r) return;
      this.state.r = r;
      this.value = r;
      this.output('result', r);
      this.sendTemplate(r ? 'sendTrue' : 'sendFalse', { value: n });
      this.fire(r ? 'true' : 'false', { value: n });
      this.fire('change', { value: r });
    },
  });

  W('filter', {
    title: 'Filter',
    category: 'Logic',
    icon: ICON.filter,
    visual: false,
    outputs: ['value'],
    props: [
      SEL('kind', 'Filter', ['moving average', 'median', 'exponential', 'deadband'], 'moving average'),
      NUM('n', 'Samples (average, median)', 10),
      NUM('alpha', 'Weight of a new value (exponential, 0–1)', 0.2),
      NUM('band', 'Pass only changes larger than (deadband)', 0.5),
      source(),
    ],
    events: ['change'],
    actions: {
      reset() {
        this.state.list = [];
        this.state.ema = undefined;
        this.state.last = undefined;
      },
    },
    input(v) {
      const n = Number(v);
      if (!Number.isFinite(n)) return;
      const p = this.props;
      const s = this.state;
      let r;
      if (p.kind === 'exponential') {
        const a = U.clamp(U.num(p.alpha, 0.2), 0, 1);
        s.ema = s.ema === undefined ? n : s.ema + a * (n - s.ema);
        r = s.ema;
      } else if (p.kind === 'deadband') {
        if (s.last !== undefined && Math.abs(n - s.last) <= Math.abs(U.num(p.band, 0))) return;
        r = s.last = n;
      } else {
        (s.list = s.list || []).push(n);
        while (s.list.length > Math.max(1, U.int(p.n, 10))) s.list.shift();
        if (p.kind === 'median') {
          const a = s.list.slice().sort((x, y) => x - y);
          const m = a.length >> 1;
          r = a.length % 2 ? a[m] : (a[m - 1] + a[m]) / 2;
        } else r = s.list.reduce((x, y) => x + y, 0) / s.list.length;
      }
      this.value = r;
      this.output('value', r);
      this.fire('change', { value: r });
    },
  });

  W('rate', {
    title: 'Rate of change',
    category: 'Logic',
    icon: ICON.rate,
    visual: false,
    outputs: ['rate'],
    props: [SEL('per', 'Change per', ['second', 'minute', 'hour'], 'minute'), NUM('min', 'Shortest time between values (s)', 1), source()],
    events: ['change'],
    input(v, meta) {
      const n = Number(v);
      if (!Number.isFinite(n)) return;
      const s = this.state;
      const t = (meta && meta.time) || Date.now();
      if (s.t !== undefined) {
        const dt = (t - s.t) / 1000;
        if (dt < Math.max(0.001, U.num(this.props.min, 1))) return;
        const per = { second: 1, minute: 60, hour: 3600 }[this.props.per] || 60;
        const r = ((n - s.v) / dt) * per;
        this.value = r;
        this.output('rate', r);
        this.fire('change', { value: r });
      }
      s.t = t;
      s.v = n;
    },
  });

  W('integrate', {
    title: 'Integrator',
    category: 'Logic',
    icon: ICON.integrate,
    visual: false,
    outputs: ['total'],
    props: [
      SEL('per', 'The value is per', ['hour', 'minute', 'second'], 'hour'),
      NUM('scale', 'Multiply the total by', 0.001),
      BOOL('persist', 'Remember the total in the browser', true),
      NUM('maxGap', 'Ignore gaps longer than (s)', 600),
      source(),
    ],
    events: ['change'],
    actions: {
      reset() {
        this.state.total = 0;
        this.def.publish.call(this);
      },
    },
    ready() {
      this.state.total = this.props.persist ? U.num(this.app.ui.store.get('int:' + this.name, 0), 0) : 0;
      this.output('total', this.state.total * U.num(this.props.scale, 1));
    },
    input(v, meta) {
      const n = Number(v);
      if (!Number.isFinite(n)) return;
      const s = this.state;
      const t = (meta && meta.time) || Date.now();
      if (s.t !== undefined) {
        const dt = (t - s.t) / 1000;
        // Trapezoid between the last two values
        if (dt > 0 && dt <= U.num(this.props.maxGap, 600)) {
          const per = { second: 1, minute: 60, hour: 3600 }[this.props.per] || 3600;
          s.total = (s.total || 0) + (((s.v + n) / 2) * dt) / per;
          this.def.publish.call(this);
        }
      }
      s.t = t;
      s.v = n;
    },
    publish() {
      const r = (this.state.total || 0) * U.num(this.props.scale, 1);
      if (this.props.persist) this.app.ui.store.set('int:' + this.name, this.state.total || 0);
      this.value = r;
      this.output('total', r);
      this.fire('change', { value: r });
    },
  });

  W('watchdog', {
    title: 'Watchdog',
    category: 'Logic',
    icon: ICON.watchdog,
    visual: false,
    outputs: ['alive', 'age'],
    props: [
      NUM('timeout', 'Alarm when no data for (s)', 120),
      sendEvt('sendLost', 'Event when the data stops', null),
      sendEvt('sendBack', 'Event when the data comes back', null),
      source(),
    ],
    events: ['timeout', 'back'],
    defaultEvent: 'timeout',
    ready() {
      this.state.last = Date.now();
      this.state.alive = 1;
      this.output('alive', 1);
      this.timers.push(
        setInterval(() => {
          const age = (Date.now() - this.state.last) / 1000;
          this.output('age', Math.round(age));
          if (this.state.alive && age > Math.max(1, U.num(this.props.timeout, 120))) {
            this.state.alive = 0;
            this.value = 0;
            this.output('alive', 0);
            this.sendTemplate('sendLost', { value: Math.round(age) });
            this.fire('timeout', { value: Math.round(age) });
          }
        }, 1000)
      );
    },
    input() {
      this.state.last = Date.now();
      this.output('age', 0);
      if (!this.state.alive) {
        this.state.alive = 1;
        this.value = 1;
        this.output('alive', 1);
        this.sendTemplate('sendBack', { value: 1 });
        this.fire('back', { value: 1 });
      }
    },
  });

  W('counter', {
    title: 'Counter',
    category: 'Logic',
    icon: ICON.counter,
    visual: false,
    outputs: ['count'],
    props: [
      SEL('count', 'Count', ['every event', 'rising edges (0 → not 0)', 'value as an amount'], 'every event'),
      NUM('start', 'Start at', 0),
      BOOL('persist', 'Remember the count in the browser', false),
      source(),
    ],
    events: ['change'],
    actions: {
      reset() {
        this.def.set.call(this, U.num(this.props.start, 0));
      },
      increment(n) {
        this.def.set.call(this, (this.state.n || 0) + U.num(n, 1));
      },
    },
    ready() {
      const st = U.num(this.props.start, 0);
      this.state.n = this.props.persist ? U.num(this.app.ui.store.get('cnt:' + this.name, st), st) : st;
      this.output('count', this.state.n);
    },
    input(v) {
      const p = this.props.count;
      const n = toNum(v);
      if (p.startsWith('rising')) {
        const on = Number.isFinite(n) ? n !== 0 : !!v;
        const was = this.state.on;
        this.state.on = on;
        if (!on || was) return;
        this.def.set.call(this, (this.state.n || 0) + 1);
      } else if (p.startsWith('value')) {
        if (Number.isFinite(n)) this.def.set.call(this, (this.state.n || 0) + n);
      } else this.def.set.call(this, (this.state.n || 0) + 1);
    },
    set(n) {
      this.state.n = n;
      if (this.props.persist) this.app.ui.store.set('cnt:' + this.name, n);
      this.value = n;
      this.output('count', n);
      this.fire('change', { value: n });
    },
  });

  W('gate', {
    title: 'Logic gate',
    category: 'Logic',
    icon: ICON.gate,
    visual: false,
    outputs: ['result'],
    props: [
      SEL('op', 'Gate', ['AND', 'OR', 'XOR', 'NAND', 'NOR', 'NOT (input A)'], 'AND'),
      sendEvt('sendTrue', 'Event when it becomes true', null),
      sendEvt('sendFalse', 'Event when it becomes false', null),
      source('source', 'Input A'),
      source('sourceB', 'Input B'),
      source('sourceC', 'Input C (optional)'),
      source('sourceD', 'Input D (optional)'),
    ],
    events: ['true', 'false', 'change'],
    defaultEvent: 'change',
    input(v, meta) {
      const s = (this.state.in = this.state.in || {});
      const n = toNum(v);
      s[meta.source || 'source'] = Number.isFinite(n) ? n !== 0 : !!v;
      const used = ['source', 'sourceB', 'sourceC', 'sourceD'].filter((k) => this.props[k] && this.props[k].mode && this.props[k].mode !== 'none');
      const ins = used.map((k) => !!s[k]);
      const a = !!s.source;
      const r = {
        AND: ins.every(Boolean),
        OR: ins.some(Boolean),
        XOR: ins.filter(Boolean).length % 2 === 1,
        NAND: !ins.every(Boolean),
        NOR: !ins.some(Boolean),
        'NOT (input A)': !a,
      }[this.props.op]
        ? 1
        : 0;
      if (r === this.state.r) return;
      this.state.r = r;
      this.value = r;
      this.output('result', r);
      this.sendTemplate(r ? 'sendTrue' : 'sendFalse', { value: r });
      this.fire(r ? 'true' : 'false', { value: r });
      this.fire('change', { value: r });
    },
  });

  W('schedule', {
    title: 'Schedule',
    category: 'Logic',
    icon: ICON.schedule,
    visual: false,
    outputs: ['value'],
    props: [
      AREA('times', 'Times', '07:00 1\n22:30 0', 'General', 'One "HH:MM value" per line; the value is sent with the event'),
      TXT('days', 'Days (1 = Monday ... 7 = Sunday)', '1,2,3,4,5,6,7'),
      sendEvt('send', 'Event at each time (data can use value)', control(5, '0, 0, 0')),
    ],
    events: ['time'],
    defaultEvent: 'time',
    ready() {
      this.state.done = '';
      this.timers.push(setInterval(() => this.def.check.call(this), 15000));
      this.def.check.call(this);
    },
    check() {
      const now = new Date();
      const day = ((now.getDay() + 6) % 7) + 1; // 1 = Monday
      const days = String(this.props.days || '')
        .split(/[ ,]+/)
        .map(Number)
        .filter(Boolean);
      if (days.length && !days.includes(day)) return;
      const hm = String(now.getHours()).padStart(2, '0') + ':' + String(now.getMinutes()).padStart(2, '0');
      for (const line of String(this.props.times || '').split('\n')) {
        const m = /^\s*(\d{1,2}):(\d{2})\s*(.*)$/.exec(line);
        if (!m) continue;
        const at = m[1].padStart(2, '0') + ':' + m[2];
        const key = now.toDateString() + ' ' + at;
        if (at !== hm || this.state.done.includes(key)) continue;
        this.state.done = key; // the last time that fired
        const raw = m[3].trim();
        const v = raw === '' ? 1 : Number.isFinite(Number(raw)) ? Number(raw) : raw;
        this.value = v;
        this.output('value', v);
        this.sendTemplate('send', { value: v });
        this.fire('time', { value: v, time: at });
      }
    },
  });
})(typeof window !== 'undefined' ? window : globalThis);
