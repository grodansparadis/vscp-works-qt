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
      NUM('decimals', 'Decimals', '', 'Data'),
      source(),
    ],
    create(el) {
      el.classList.add('vui-text');
      el.style.textAlign = this.props.align;
      el.style.fontWeight = this.props.weight;
      this.def.value.call(this, this.value, this.meta);
    },
    value(v, meta) {
      this.content.textContent = U.template(this.props.text, {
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
      NUM('decimals', 'Decimals', 1),
      SEL('layout', 'Layout', ['row', 'column'], 'row'),
      NUM('valueSize', 'Value size (px)', ''),
      AREA('colors', 'Value colours', '', 'Data', 'value:colour pairs, e.g. 0:#2196f3, 20:#4caf50, 30:#f44336'),
      TXT('empty', 'Text before any data', '–', 'Data'),
      source(),
    ],
    create(el) {
      const p = this.props;
      el.classList.add('vui-label', 'vui-label-' + p.layout);
      U.el('span', 'vui-label-text', el).textContent = p.label;
      const v = (this.state.v = U.el('span', 'vui-label-value', el));
      if (U.num(p.valueSize, 0) > 0) v.style.fontSize = p.valueSize + 'px';
      this.state.stops = U.stops(p.colors);
      v.textContent = p.empty;
    },
    value(v) {
      const p = this.props;
      this.state.v.textContent = v === undefined ? p.empty : U.fmt(v, p.decimals) + (p.unit ? ' ' + p.unit : '');
      if (this.state.stops.length && typeof v === 'number') this.state.v.style.color = U.stopColor(this.state.stops, v, '');
    },
  });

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
      this.content.innerHTML = U.template(this.props.html, { value: U.esc(U.fmt(v, this.props.decimals)) });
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

  W('gauge', {
    title: 'Gauge',
    category: 'Display',
    icon: ICON.gauge,
    size: { w: 3, h: 4 },
    defaultEvent: 'data',
    props: [
      TXT('label', 'Label', 'Gauge'),
      SEL('gaugeType', 'Type', ['arc', 'half', 'donut', 'linear', 'tank'], 'arc'),
      NUM('min', 'Minimum', 0),
      NUM('max', 'Maximum', 100),
      TXT('unit', 'Unit', ''),
      NUM('decimals', 'Decimals', 1),
      AREA('stops', 'Colours', '0:#2e9e4f\n70:#f0a020\n90:#d9302c', 'General', 'value:colour pairs; the colour of the highest value below the data is used'),
      BOOL('showMinMax', 'Show minimum and maximum', true),
      NUM('thickness', 'Thickness', 10, 'Appearance'),
      source(),
    ],
    create(el) {
      const p = this.props;
      const t = p.gaugeType;
      el.classList.add('vui-gauge', 'vui-gauge-' + t);
      this.state.stops = U.stops(p.stops);
      const th = U.clamp(U.num(p.thickness, 10), 2, 30);
      if (t === 'linear' || t === 'tank') {
        el.innerHTML =
          '<div class="vui-gauge-label"></div><div class="vui-gauge-track"><div class="vui-gauge-fill"></div></div>' +
          '<div class="vui-gauge-value"></div>' +
          (p.showMinMax ? '<div class="vui-gauge-minmax"><span></span><span></span></div>' : '');
        el.querySelector('.vui-gauge-track').style.setProperty('--th', th * 2 + 'px');
      } else {
        // Arcs: start and sweep angles in degrees, 0 = up, clockwise
        const sweep = t === 'half' ? 180 : t === 'donut' ? 359.99 : 240;
        const start = -sweep / 2;
        const r = 50 - th / 2 - 2;
        const pt = (a) => {
          const rad = ((a - 90) * Math.PI) / 180;
          return [60 + r * Math.cos(rad), 60 + r * Math.sin(rad)];
        };
        const [x0, y0] = pt(start);
        const [x1, y1] = pt(start + sweep);
        const d = 'M' + x0.toFixed(2) + ' ' + y0.toFixed(2) + ' A' + r + ' ' + r + ' 0 ' + (sweep > 180 ? 1 : 0) + ' 1 ' + x1.toFixed(2) + ' ' + y1.toFixed(2);
        const vb = t === 'half' ? '0 0 120 76' : '0 0 120 ' + (t === 'donut' ? 120 : 108);
        el.innerHTML =
          '<div class="vui-gauge-label"></div><svg class="vui-gauge-svg" viewBox="' +
          vb +
          '" preserveAspectRatio="xMidYMid meet"><path class="vui-g-bg" d="' +
          d +
          '" stroke-width="' +
          th +
          '"/><path class="vui-g-val" d="' +
          d +
          '" stroke-width="' +
          th +
          '" pathLength="1000" stroke-dasharray="0 1001"/><text class="vui-gauge-value" x="60" y="' +
          (t === 'half' ? 62 : 66) +
          '" text-anchor="middle"></text><text class="vui-gauge-unit" x="60" y="' +
          (t === 'half' ? 40 : 82) +
          '" text-anchor="middle"></text>' +
          (p.showMinMax && t !== 'donut'
            ? '<text class="vui-gauge-mm" x="' + x0.toFixed(1) + '" y="' + (y0 + 12).toFixed(1) + '" text-anchor="middle"></text>' +
              '<text class="vui-gauge-mm" x="' + x1.toFixed(1) + '" y="' + (y1 + 12).toFixed(1) + '" text-anchor="middle"></text>'
            : '') +
          '</svg>';
        el.querySelector('.vui-gauge-unit').textContent = p.unit;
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
      const min = U.num(p.min, 0);
      const max = U.num(p.max, 100);
      const n = typeof v === 'number' ? v : Number(v);
      const has = v !== undefined && Number.isFinite(n);
      const frac = has ? U.clamp((n - min) / (max - min || 1), 0, 1) : 0;
      const color = U.stopColor(this.state.stops, has ? n : min, 'var(--vui-primary)');
      const val = this.content.querySelector('.vui-gauge-value');
      const text = has ? U.fmt(n, p.decimals) : '–';
      if (p.gaugeType === 'linear' || p.gaugeType === 'tank') {
        const f = this.content.querySelector('.vui-gauge-fill');
        f.style[p.gaugeType === 'tank' ? 'height' : 'width'] = frac * 100 + '%';
        f.style.background = color;
        val.textContent = text + (p.unit ? ' ' + p.unit : '');
      } else {
        const a = this.content.querySelector('.vui-g-val');
        a.setAttribute('stroke-dasharray', (frac * 1000).toFixed(1) + ' 1001');
        a.style.strokeOpacity = frac > 0 ? '' : '0';
        a.style.stroke = color;
        val.textContent = text;
      }
    },
  });

  // ---- chart (uPlot)

  W('chart', {
    title: 'Chart',
    category: 'Display',
    icon: ICON.chart,
    size: { w: 6, h: 5 },
    outputs: [],
    props: [
      TXT('label', 'Label', ''),
      { name: 'series', label: 'Series', type: 'series', default: [{ label: 'Value', color: '#5794f2', source: null }], group: 'Data' },
      SEL('chartType', 'Type', ['line', 'area', 'step', 'bars', 'points'], 'area'),
      NUM('window', 'Time window (minutes)', 10, 'Data'),
      NUM('maxPoints', 'Most points kept', 2000, 'Data'),
      NUM('yMin', 'Y minimum (empty: automatic)', '', 'Axes'),
      NUM('yMax', 'Y maximum (empty: automatic)', '', 'Axes'),
      TXT('unit', 'Unit', '', 'Axes'),
      NUM('decimals', 'Decimals', 1, 'Axes'),
      BOOL('legend', 'Legend', true, 'Axes'),
      BOOL('smooth', 'Smooth lines', false, 'Appearance'),
      NUM('lineWidth', 'Line width', 2, 'Appearance'),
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
      const axisColor = css.getPropertyValue('--vui-muted').trim() || '#888';
      const gridColor = css.getPropertyValue('--vui-grid').trim() || 'rgba(128,128,128,.15)';
      const lw = U.num(p.lineWidth, 2);
      const paths =
        p.chartType === 'step'
          ? uPlot.paths.stepped({ align: 1 })
          : p.chartType === 'bars'
            ? uPlot.paths.bars({ size: [0.6, 30] })
            : p.smooth && uPlot.paths.spline
              ? uPlot.paths.spline()
              : undefined;
      const dec = U.int(p.decimals, 1);
      const series = [{}].concat(
        (p.series || []).map((sr, i) => {
          const color = sr.color || ['#5794f2', '#73bf69', '#f2cc0c', '#ff9830', '#f2495c', '#b877d9'][i % 6];
          return {
            label: sr.label || 'Series ' + (i + 1),
            stroke: color,
            width: lw,
            fill: p.chartType === 'area' || p.chartType === 'bars' ? color + (p.chartType === 'bars' ? 'bb' : '33') : undefined,
            paths,
            points: { show: p.chartType === 'points', size: 5, fill: color },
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
          { stroke: axisColor, grid: { stroke: gridColor, width: 1 }, ticks: { stroke: gridColor } },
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
      SEL('variant', 'Style', ['filled', 'tonal', 'outlined', 'text'], 'filled'),
      COL('buttonColor', 'Button colour', ''),
      SEL('sendOn', 'Send the event', ['click', 'press'], 'click', 'Send'),
      sendEvt('send', 'Event on click or press', control(5, '0, 0, 0')),
      sendEvt('release', 'Event on release', null),
      TXT('confirm', 'Ask before sending', '', 'Send'),
    ],
    events: ['click', 'press', 'release'],
    actions: {
      click() {
        this.state.b && this.state.b.click();
      },
    },
    create(el) {
      const p = this.props;
      const b = (this.state.b = U.el('button', 'vui-btn vui-btn-' + p.variant, el));
      b.type = 'button';
      b.innerHTML = (p.icon ? '<span class="vui-btn-icon">' + U.esc(p.icon) + '</span>' : '') + '<span>' + U.esc(p.text) + '</span>';
      if (p.buttonColor) b.style.setProperty('--vui-btn', p.buttonColor);
      b.disabled = p.enabled === false;
      if (this.design) return;
      const ok = () => !p.confirm || global.confirm(p.confirm);
      b.onclick = () => {
        if (p.sendOn === 'click') {
          if (!ok()) return;
          this.sendTemplate('send');
        }
        this.fire('click');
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

  W('buttongroup', {
    title: 'Button group',
    category: 'Controls',
    icon: ICON.buttongroup,
    frame: 'none',
    size: { w: 4, h: 1 },
    defaultEvent: 'change',
    outputs: ['value'],
    props: [
      AREA('options', 'Buttons', 'Off:0\nLow:1\nHigh:2', 'General', 'One label:value per line'),
      TXT('initial', 'Selected at start (value)', ''),
      SEL('orientation', 'Orientation', ['row', 'column'], 'row'),
      sendEvt('send', 'Event on change (data can use value)', control(22, 'value, 0, 0')),
      source('source', 'Data that selects a button'),
    ],
    events: ['change'],
    create(el) {
      const p = this.props;
      el.classList.add('vui-btngroup', 'vui-btngroup-' + p.orientation);
      this.state.btns = U.options(p.options).map((o) => {
        const b = U.el('button', 'vui-btngroup-btn', el);
        b.type = 'button';
        b.textContent = o.label;
        b.dataset.value = o.value;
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
      sendEvt('sendOn', 'Event when turned on', control(5, '0, 0, 0')),
      sendEvt('sendOff', 'Event when turned off', control(6, '0, 0, 0')),
      source('source', 'Data that sets the switch', { mode: 'vscp', value: 'onoff' }),
    ],
    events: ['change', 'on', 'off'],
    create(el) {
      const p = this.props;
      el.classList.add('vui-switch-wrap');
      const lab = U.el('label', 'vui-switch', el);
      U.el('span', 'vui-switch-label', lab).textContent = p.label;
      const cb = (this.state.cb = U.el('input', '', lab));
      cb.type = 'checkbox';
      cb.disabled = p.enabled === false;
      U.el('span', 'vui-switch-track', lab);
      if (this.value === undefined) this.value = p.initial ? 1 : 0;
      cb.checked = !!this.value;
      cb.onchange = () => {
        if (this.design) {
          cb.checked = !cb.checked;
          return;
        }
        const v = cb.checked ? 1 : 0;
        this.setValue(v, { user: true });
        this.sendTemplate(v ? 'sendOn' : 'sendOff', { value: v });
        this.fire('change', { value: v });
        this.fire(v ? 'on' : 'off', { value: v });
      };
    },
    value(v) {
      this.state.cb.checked = !!(typeof v === 'string' ? v !== 'off' && v !== '0' : v);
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
      TXT('unit', 'Unit', ''),
      SEL('orientation', 'Orientation', ['horizontal', 'vertical'], 'horizontal'),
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
      const r = (this.state.r = U.el('input', '', el));
      r.type = 'range';
      r.min = U.num(p.min, 0);
      r.max = U.num(p.max, 100);
      r.step = U.num(p.step, 1) || 'any';
      r.disabled = p.enabled === false;
      if (this.value === undefined) this.value = U.num(p.initial, 0);
      r.value = this.value;
      const show = () => out && (out.textContent = r.value + (p.unit ? ' ' + p.unit : ''));
      show();
      let last = 0;
      let timer = null;
      r.oninput = () => {
        show();
        if (this.design) return;
        const v = Number(r.value);
        this.state.dragging = true;
        this.fire('input', { value: v });
        if (p.sendWhen === 'drag') {
          const wait = U.int(p.throttle, 200) - (Date.now() - last);
          clearTimeout(timer);
          const go = () => {
            last = Date.now();
            this.setValue(Number(r.value), { user: true });
            this.sendTemplate('send', { value: Number(r.value) });
          };
          if (wait <= 0) go();
          else timer = setTimeout(go, wait);
        }
      };
      r.onchange = () => {
        this.state.dragging = false;
        if (this.design) return;
        const v = Number(r.value);
        clearTimeout(timer);
        this.setValue(v, { user: true });
        if (p.sendWhen !== 'drag' || Date.now() - last > 20) this.sendTemplate('send', { value: v });
        this.fire('change', { value: v });
      };
    },
    value(v) {
      // Data does not move the slider while the user drags it
      if (this.state.dragging) return;
      const n = Number(v);
      if (!Number.isFinite(n)) return;
      this.state.r.value = n;
      if (this.state.out) this.state.out.textContent = this.state.r.value + (this.props.unit ? ' ' + this.props.unit : '');
    },
  });

  W('input', {
    title: 'Input field',
    category: 'Controls',
    icon: ICON.input,
    size: { w: 3, h: 1 },
    defaultEvent: 'submit',
    outputs: ['value'],
    props: [
      TXT('label', 'Label', 'Set point'),
      SEL('inputType', 'Type', ['number', 'text', 'password'], 'number'),
      TXT('placeholder', 'Placeholder', ''),
      TXT('initial', 'Value at start', ''),
      SEL('sendWhen', 'Send the event', ['enter', 'change'], 'enter', 'Send'),
      sendEvt('send', 'Event (data can use value)', null),
      source('source', 'Data that sets the field'),
    ],
    events: ['change', 'submit'],
    getters: {
      value() {
        return this.state.i ? (this.props.inputType === 'number' ? Number(this.state.i.value) : this.state.i.value) : this.value;
      },
    },
    create(el) {
      const p = this.props;
      el.classList.add('vui-input');
      const lab = U.el('label', '', el);
      U.el('span', '', lab).textContent = p.label;
      const i = (this.state.i = U.el('input', '', lab));
      i.type = p.inputType;
      i.placeholder = p.placeholder;
      i.disabled = p.enabled === false;
      i.value = this.value !== undefined ? this.value : p.initial;
      if (this.design) return;
      const val = () => (p.inputType === 'number' ? Number(i.value) : i.value);
      const send = () => {
        this.setValue(val(), { user: true });
        this.sendTemplate('send', { value: val() });
      };
      i.onkeydown = (e) => {
        if (e.key === 'Enter') {
          if (p.sendWhen === 'enter') send();
          this.fire('submit', { value: val() });
        }
      };
      i.onchange = () => {
        if (p.sendWhen === 'change') send();
        this.fire('change', { value: val() });
      };
    },
    value(v) {
      if (document.activeElement !== this.state.i) this.state.i.value = v == null ? '' : v;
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
    outputs: ['min', 'max', 'avg', 'sum', 'count', 'last'],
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
      const out = l.length
        ? { min, max, sum, count: l.length, avg: sum / l.length, last: l[l.length - 1][1] }
        : { min: undefined, max: undefined, sum: 0, count: 0, avg: undefined, last: undefined };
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
    props: [NUM('interval', 'Interval (ms)', 1000), BOOL('autostart', 'Start with the page', true)],
    events: ['tick'],
    defaultEvent: 'tick',
    actions: {
      start() {
        clearInterval(this.state.t);
        this.state.t = setInterval(() => {
          this.state.n = (this.state.n || 0) + 1;
          this.output('tick', this.state.n);
          this.fire('tick', { value: this.state.n });
        }, Math.max(20, U.int(this.props.interval, 1000)));
      },
      stop() {
        clearInterval(this.state.t);
        this.state.t = null;
      },
      reset() {
        this.state.n = 0;
      },
    },
    ready() {
      if (this.props.autostart) this.def.actions.start.call(this);
    },
    destroy() {
      clearInterval(this.state.t);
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
})(typeof window !== 'undefined' ? window : globalThis);
