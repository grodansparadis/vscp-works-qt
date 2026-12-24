/*
  VSCP UI runtime: core

  Runs a user interface made with the VSCP Works UI designer. The whole
  interface is described by one project object: pages, widgets, their
  layout for phone, tablet and desktop, the connections (ws1, ws2, MQTT)
  and the event scripts.

  Load order: vscpui-core.js, vscpui-conn.js, vscpui-widgets.js, then
  app.js, which calls VscpUI.start(project).

  This file is part of VSCP Works (https://www.vscp.org)
  The MIT License (MIT)
  Copyright (c) 2000-2026 Ake Hedman, the VSCP project <info@vscp.org>
*/

(function (global) {
  'use strict';

  const VscpUI = (global.VscpUI = global.VscpUI || {});
  VscpUI.version = '1.0.0';
  VscpUI.FORMAT = 'vscp-ui/1';

  // Widget definitions, by type
  const defs = (VscpUI.defs = VscpUI.defs || {});

  // ---------------------------------------------------------------------------
  // Utilities
  // ---------------------------------------------------------------------------

  const U = (VscpUI.util = {
    esc(s) {
      return String(s == null ? '' : s).replace(
        /[&<>"']/g,
        (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' })[c]
      );
    },

    num(v, dflt) {
      if (v === '' || v == null) return dflt;
      const n = Number(v);
      return Number.isFinite(n) ? n : dflt;
    },

    // Integer from 12, "12" or "0x0C"; dflt when empty or not a number
    int(v, dflt) {
      if (v === '' || v == null) return dflt;
      if (typeof v === 'number') return Number.isFinite(v) ? Math.trunc(v) : dflt;
      const s = String(v).trim();
      const n = /^0x[0-9a-f]+$/i.test(s) ? parseInt(s, 16) : /^-?\d+$/.test(s) ? parseInt(s, 10) : NaN;
      return Number.isFinite(n) ? n : dflt;
    },

    clamp(v, lo, hi) {
      return Math.min(hi, Math.max(lo, v));
    },

    fmt(v, decimals) {
      if (v == null || v === '') return '';
      if (typeof v === 'number') {
        if (!Number.isFinite(v)) return String(v);
        const d = U.int(decimals, -1);
        return d >= 0 ? v.toFixed(d) : String(Math.round(v * 1e6) / 1e6);
      }
      if (typeof v === 'boolean') return v ? 'on' : 'off';
      return String(v);
    },

    el(tag, cls, parent, html) {
      const e = document.createElement(tag);
      if (cls) e.className = cls;
      if (html != null) e.innerHTML = html;
      if (parent) parent.appendChild(e);
      return e;
    },

    // "Off:0, Low:1" or one "label:value" per line -> [{label, value}]
    options(str) {
      return String(str || '')
        .split(/\n|,/)
        .map((s) => s.trim())
        .filter(Boolean)
        .map((s) => {
          const i = s.lastIndexOf(':');
          const label = i > 0 ? s.slice(0, i).trim() : s;
          const raw = i > 0 ? s.slice(i + 1).trim() : s;
          const n = Number(raw);
          return { label, value: raw !== '' && Number.isFinite(n) ? n : raw };
        });
    },

    // "0:#2e7d32, 70:#ef6c00" -> [{at, color}], sorted
    stops(str) {
      return String(str || '')
        .split(/\n|,/)
        .map((s) => s.trim())
        .filter(Boolean)
        .map((s) => {
          const i = s.indexOf(':');
          return { at: Number(s.slice(0, i)), color: s.slice(i + 1).trim() };
        })
        .filter((s) => Number.isFinite(s.at) && s.color)
        .sort((a, b) => a.at - b.at);
    },

    stopColor(stops, v, dflt) {
      let c = dflt;
      for (const s of stops) if (v >= s.at) c = s.color;
      return c;
    },

    // Replace ${name} or ${name:decimals} in a text
    template(str, vars) {
      return String(str == null ? '' : str).replace(
        /\$\{\s*([a-zA-Z_][\w.]*)\s*(?::\s*(\d+))?\s*\}/g,
        (m, name, dec) => {
          let v = vars;
          for (const p of name.split('.')) v = v == null ? undefined : v[p];
          if (v === undefined || v === null) return '';
          return dec != null && typeof v === 'number' ? v.toFixed(Number(dec)) : String(v);
        }
      );
    },

    // Identifier for a page in the URL
    slug(s) {
      return String(s || '')
        .trim()
        .replace(/\s+/g, '-')
        .replace(/[^\w-]/g, '')
        .toLowerCase();
    },

    uid(prefix) {
      return (prefix || 'id') + Math.random().toString(36).slice(2, 9);
    },

    clone(o) {
      return o === undefined ? undefined : JSON.parse(JSON.stringify(o));
    },
  });

  // ---------------------------------------------------------------------------
  // VSCP: events, measurements and data
  // ---------------------------------------------------------------------------

  const V = (VscpUI.vscp = {});

  V.ZERO_GUID = '00:00:00:00:00:00:00:00:00:00:00:00:00:00:00:00';

  // Canonical GUID text: 16 upper case hex bytes, colon separated.
  // "-" or empty is the zero GUID (the server fills in its own).
  V.normGuid = function (g) {
    if (Array.isArray(g)) return g.map((b) => (b & 255).toString(16).padStart(2, '0')).join(':').toUpperCase();
    const s = String(g || '').trim();
    if (!s || s === '-') return V.ZERO_GUID;
    const parts = s.split(':');
    if (parts.length !== 16) return s.toUpperCase();
    return parts.map((p) => p.padStart(2, '0')).join(':').toUpperCase();
  };

  V.guidBytes = function (g) {
    return V.normGuid(g)
      .split(':')
      .map((p) => parseInt(p, 16) & 255);
  };

  function beInt(b, signed) {
    let v = 0;
    for (const x of b) v = v * 256 + (x & 255);
    if (signed && b.length && b[0] & 0x80) v -= Math.pow(256, b.length);
    return v;
  }

  function beFloat(b, size) {
    if (b.length < size) return NaN;
    const dv = new DataView(new ArrayBuffer(size));
    for (let i = 0; i < size; i++) dv.setUint8(i, b[i]);
    return size === 4 ? dv.getFloat32(0, false) : dv.getFloat64(0, false);
  }

  function asText(b) {
    let s = '';
    for (const x of b) {
      if (!x) break;
      s += String.fromCharCode(x);
    }
    return s;
  }

  // Value of Level I coded data: b[0] is the data coding byte
  // (coding in bits 7-5, unit in bits 4-3, sensor index in bits 2-0).
  function coded(b) {
    const dc = b[0] & 255;
    const v = b.slice(1);
    const r = { unit: (dc >> 3) & 3, index: dc & 7, value: NaN };
    switch (dc & 0xe0) {
      case 0x00: // bits
      case 0x20: // bytes
        r.value = beInt(v, false);
        break;
      case 0x40: // string
        r.text = asText(v);
        r.value = parseFloat(r.text);
        break;
      case 0x60: // integer
        r.value = beInt(v, true);
        break;
      case 0x80: {
        // normalized integer: exponent byte, then a signed integer
        const exp = v[0] & 255;
        const n = beInt(v.slice(1), true);
        const p = Math.pow(10, exp & 0x7f);
        r.value = exp & 0x80 ? n / p : n * p;
        break;
      }
      case 0xa0: // single precision float
        r.value = beFloat(v, 4);
        break;
      case 0xc0: // double precision float
        r.value = beFloat(v, 8);
        break;
      default:
        return null;
    }
    return r;
  }

  // Level I events carried over Level II (class 512-1023) have the
  // interface GUID in their first 16 data bytes.
  V.level1 = function (ev) {
    if (ev.vscpClass >= 512 && ev.vscpClass < 1024 && ev.data.length >= 16)
      return { vscpClass: ev.vscpClass - 512, data: ev.data.slice(16) };
    return { vscpClass: ev.vscpClass, data: ev.data };
  };

  // A measurement in an event: {value, unit, index, zone, subzone, text}, or null
  V.measurement = function (ev) {
    if (ev._m !== undefined) return ev._m;
    const { vscpClass: c, data: d } = V.level1(ev);
    let m = null;
    if ((c === 10 || c === 15) && d.length >= 1) {
      m = coded(d);
      if (m) m.zone = m.subzone = 0;
    } else if ((c === 65 || c === 85) && d.length >= 4) {
      m = coded(d.slice(3));
      if (m) {
        m.index = d[0];
        m.zone = d[1];
        m.subzone = d[2];
      }
    } else if (c === 60 && d.length >= 8) {
      m = { value: beFloat(d, 8), unit: 0, index: 0, zone: 0, subzone: 0 };
    } else if (c === 70 && d.length >= 4) {
      m = { value: beFloat(d, 4), unit: 0, index: 0, zone: 0, subzone: 0 };
    } else if (c === 1040 && d.length >= 4) {
      const text = asText(d.slice(4));
      m = { value: parseFloat(text), text, index: d[0], zone: d[1], subzone: d[2], unit: d[3] };
    } else if (c === 1060 && d.length >= 12) {
      m = { value: beFloat(d.slice(4), 8), index: d[0], zone: d[1], subzone: d[2], unit: d[3] };
    }
    ev._m = m;
    return m;
  };

  // Sensor index, zone and subzone: from the measurement, or the common
  // Level I layout (data 0, 1, 2) for other events
  V.address = function (ev) {
    const m = V.measurement(ev);
    if (m) return m;
    const d = V.level1(ev).data;
    return { index: d[0], zone: d[1], subzone: d[2] };
  };

  // On/off state of an event: 1 for on, 0 for off, undefined otherwise
  V.onOff = function (ev) {
    const { vscpClass: c } = V.level1(ev);
    const t = ev.vscpType;
    if (c === 20) {
      if (t === 3) return 1; // INFORMATION ON
      if (t === 4) return 0; // INFORMATION OFF
    }
    if (c === 30) {
      if (t === 5) return 1; // CONTROL TURNON
      if (t === 6) return 0; // CONTROL TURNOFF
    }
    const m = V.measurement(ev);
    if (m && Number.isFinite(m.value)) return m.value ? 1 : 0;
    return undefined;
  };

  // Data helpers for event templates, returning byte arrays
  V.data = {
    u8: (v) => [Number(v) & 255],
    i8: (v) => [Number(v) & 255],
    u16: (v) => {
      v = Number(v) & 0xffff;
      return [v >> 8, v & 255];
    },
    i16: (v) => V.data.u16(v),
    u32: (v) => {
      v = Number(v) >>> 0;
      return [v >>> 24, (v >>> 16) & 255, (v >>> 8) & 255, v & 255];
    },
    i32: (v) => V.data.u32(v),
    f32: (v) => {
      const dv = new DataView(new ArrayBuffer(4));
      dv.setFloat32(0, Number(v), false);
      return [0, 1, 2, 3].map((i) => dv.getUint8(i));
    },
    f64: (v) => {
      const dv = new DataView(new ArrayBuffer(8));
      dv.setFloat64(0, Number(v), false);
      return [0, 1, 2, 3, 4, 5, 6, 7].map((i) => dv.getUint8(i));
    },
    str: (v) => Array.from(String(v)).map((c) => c.charCodeAt(0) & 255),
    // CLASS1.MEASUREMENT data: normalized integer with the given decimals
    meas: (v, unit, index, decimals) => {
      const d = U.int(decimals, 2);
      const n = Math.round(Number(v) * Math.pow(10, d));
      let bytes = 2;
      while (bytes < 6 && (n >= Math.pow(2, 8 * bytes - 1) || n < -Math.pow(2, 8 * bytes - 1))) bytes++;
      const out = [];
      let x = n < 0 ? Math.pow(256, bytes) + n : n;
      for (let i = 0; i < bytes; i++) {
        out.unshift(x % 256);
        x = Math.floor(x / 256);
      }
      return [0x80 | ((U.int(unit, 0) & 3) << 3) | (U.int(index, 0) & 7), 0x80 | (d & 0x7f), ...out];
    },
  };

  // Turn a data template into bytes. The template is a JavaScript
  // expression for a list, with the brackets optional:
  //   "0, zone, subzone"  or  "[value, ...u16(level)]"
  const dataFnCache = new Map();
  V.buildData = function (tmpl, vars) {
    const src = String(tmpl == null ? '' : tmpl).trim();
    if (!src) return [];
    let fn = dataFnCache.get(src);
    if (!fn) {
      const body = src.startsWith('[') ? src : '[' + src + ']';
      // eslint-disable-next-line no-new-func
      fn = new Function('v', 'with (v) { return ' + body + '; }');
      dataFnCache.set(src, fn);
    }
    // zone, subzone and index are 0 unless given (the presets use them)
    const scope = Object.assign(Object.create(null), V.data, { zone: 0, subzone: 0, index: 0 }, vars || {});
    const out = fn(scope);
    const flat = [];
    const push = (x) => {
      if (Array.isArray(x)) x.forEach(push);
      else flat.push(Number(x) & 255);
    };
    push(out);
    return flat;
  };

  // Make an event from an event template {conn, vscpClass, vscpType, guid, data}
  V.fromTemplate = function (t, vars) {
    if (!t || t.vscpClass === '' || t.vscpClass == null) return null;
    return {
      head: U.int(t.head, 0),
      vscpClass: U.int(t.vscpClass, 0),
      vscpType: U.int(t.vscpType, 0),
      guid: V.normGuid(U.template(t.guid, vars)),
      data: V.buildData(t.data, vars),
      conn: t.conn || '',
    };
  };

  // ---------------------------------------------------------------------------
  // Event bus: incoming VSCP events to the widgets that listen for them
  // ---------------------------------------------------------------------------

  class Bus {
    constructor() {
      this.byClass = new Map(); // class -> Set of subscriptions
      this.any = new Set(); // subscriptions for any class
    }

    // filter: {conn, vscpClass, vscpType, guid, index, zone, subzone, unit}
    // (an empty field matches anything)
    subscribe(filter, fn) {
      const f = {
        conn: filter.conn || '',
        vscpClass: U.int(filter.vscpClass, null),
        vscpType: U.int(filter.vscpType, null),
        guid: filter.guid && filter.guid !== '-' ? V.normGuid(filter.guid) : '',
        index: U.int(filter.index, null),
        zone: U.int(filter.zone, null),
        subzone: U.int(filter.subzone, null),
        unit: U.int(filter.unit, null),
      };
      const sub = { f, fn };
      const set = f.vscpClass == null ? this.any : this.byClass.get(f.vscpClass) || new Set();
      if (f.vscpClass != null) this.byClass.set(f.vscpClass, set);
      set.add(sub);
      return () => set.delete(sub);
    }

    static match(f, ev) {
      if (f.conn && f.conn !== ev.conn) return false;
      if (f.vscpType != null && f.vscpType !== ev.vscpType) return false;
      if (f.guid && f.guid !== ev.guid) return false;
      if (f.index != null || f.zone != null || f.subzone != null) {
        const a = V.address(ev);
        if (f.index != null && f.index !== a.index) return false;
        if (f.zone != null && f.zone !== a.zone && a.zone !== 255) return false;
        if (f.subzone != null && f.subzone !== a.subzone && a.subzone !== 255) return false;
      }
      if (f.unit != null) {
        const m = V.measurement(ev);
        if (!m || m.unit !== f.unit) return false;
      }
      return true;
    }

    dispatch(ev) {
      const l1 = V.level1(ev).vscpClass;
      const run = (set) => {
        if (!set) return;
        for (const s of set) {
          if (Bus.match(s.f, ev)) {
            try {
              s.fn(ev);
            } catch (e) {
              console.error('[vscpui] event handler:', e);
            }
          }
        }
      };
      run(this.byClass.get(ev.vscpClass));
      if (l1 !== ev.vscpClass) run(this.byClass.get(l1));
      run(this.any);
    }
  }
  VscpUI.Bus = Bus;

  // ---------------------------------------------------------------------------
  // Layout: a grid per device (phone, tablet, desktop)
  // ---------------------------------------------------------------------------

  const L = (VscpUI.layout = {
    DEVICES: ['phone', 'tablet', 'desktop'],

    settings(project) {
      const l = (project && project.layout) || {};
      return {
        cols: Object.assign({ phone: 4, tablet: 8, desktop: 12 }, l.cols),
        phoneMax: U.int(l.phoneMax, 599),
        tabletMax: U.int(l.tabletMax, 1023),
        rowHeight: U.int(l.rowHeight, 48),
        gap: U.int(l.gap, 8),
        maxWidth: U.int(l.maxWidth, 0),
      };
    },

    device(width, s) {
      if (width <= s.phoneMax) return 'phone';
      if (width <= s.tabletMax) return 'tablet';
      return 'desktop';
    },

    // Grid positions {x, y, w, h} by widget id for a device. A widget with
    // no layout of its own for the device gets one derived from the layout
    // of another device: scaled to the columns and packed in reading order.
    resolve(widgets, device, s) {
      const cols = s.cols[device];
      const out = {};
      const derived = [];
      const occupied = new Set();
      const mark = (r) => {
        for (let y = r.y; y < r.y + r.h; y++) for (let x = r.x; x < r.x + r.w; x++) occupied.add(y * 1000 + x);
      };
      const free = (x, y, w, h) => {
        for (let yy = y; yy < y + h; yy++) for (let xx = x; xx < x + w; xx++) if (occupied.has(yy * 1000 + xx)) return false;
        return true;
      };

      for (const w of widgets) {
        const own = w.layout && w.layout[device];
        if (own) {
          const r = { x: U.clamp(own.x | 0, 0, cols - 1), y: Math.max(0, own.y | 0), w: 0, h: Math.max(1, own.h | 0) };
          r.w = U.clamp(own.w | 0 || 1, 1, cols - r.x);
          out[w.id] = r;
          mark(r);
        } else derived.push(w);
      }

      const base = (w) => {
        for (const d of ['desktop', 'tablet', 'phone']) if (w.layout && w.layout[d]) return { d, r: w.layout[d] };
        return { d: 'desktop', r: { x: 0, y: 0, w: 3, h: 2 } };
      };
      // Placed in reading order: a widget never goes above or to the left
      // of the one placed before it, so headings and dividers keep their
      // widgets below them
      let minY = 0;
      let minX = 0;
      derived
        .map((w) => ({ w, b: base(w) }))
        .sort((a, b) => a.b.r.y - b.b.r.y || a.b.r.x - b.b.r.x)
        .forEach(({ w, b }) => {
          const scaled = (b.r.w * cols) / s.cols[b.d];
          // On a phone, widgets are either half or full width (wide ones full)
          const ww =
            device === 'phone' ? (scaled > cols / 3 ? cols : Math.max(1, Math.ceil(cols / 2))) : U.clamp(Math.round(scaled) || 1, 1, cols);
          const h = Math.max(1, b.r.h | 0);
          let y = minY;
          for (;;) {
            for (let x = y === minY ? minX : 0; x + ww <= cols; x++) {
              if (free(x, y, ww, h)) {
                const r = { x, y, w: ww, h };
                out[w.id] = r;
                mark(r);
                minY = y;
                minX = x + ww;
                return;
              }
            }
            y++;
          }
        });
      return out;
    },
  });

  // ---------------------------------------------------------------------------
  // Widget base
  // ---------------------------------------------------------------------------

  // Properties every visual widget has (the designer shows them last)
  const COMMON_PROPS = [
    { name: 'frame', label: 'Frame', type: 'select', options: ['card', 'none'], group: 'Appearance' },
    { name: 'title', label: 'Card title', type: 'text', default: '', group: 'Appearance' },
    { name: 'color', label: 'Text colour', type: 'color', default: '', group: 'Appearance' },
    { name: 'background', label: 'Background', type: 'color', default: '', group: 'Appearance' },
    { name: 'fontSize', label: 'Font size (px)', type: 'number', default: '', group: 'Appearance' },
    { name: 'tooltip', label: 'Tooltip', type: 'text', default: '', group: 'Appearance' },
    { name: 'cssClass', label: 'CSS class', type: 'text', default: '', group: 'Appearance' },
    { name: 'layer', label: 'Layer (z-order)', type: 'number', default: 0, group: 'Appearance' },
    { name: 'visible', label: 'Visible', type: 'bool', default: true, group: 'Behaviour' },
    { name: 'enabled', label: 'Enabled', type: 'bool', default: true, group: 'Behaviour' },
  ];

  // Register a widget type. See vscpui-widgets.js for the built-in ones
  // and the designer manual for writing your own.
  VscpUI.widget = function (type, def) {
    def.type = type;
    def.title = def.title || type;
    def.category = def.category || 'Custom';
    def.visual = def.visual !== false;
    def.props = def.props || [];
    def.events = def.events || [];
    def.actions = def.actions || {};
    def.outputs = def.outputs || [];
    def.size = def.size || { w: 3, h: 2 };
    if (def.visual && !def.slot) {
      const own = new Set(def.props.map((p) => p.name));
      def.allProps = def.props.concat(
        COMMON_PROPS.filter((p) => !own.has(p.name)).map((p) =>
          p.name === 'frame' ? Object.assign({}, p, { default: def.frame || 'card' }) : p
        )
      );
    } else {
      def.allProps = def.props.slice();
    }
    // Every widget with a data source can react on new data
    if (def.allProps.some((p) => p.type === 'source') && !def.events.includes('data')) def.events = def.events.concat(['data']);
    defs[type] = def;
    return def;
  };

  VscpUI.defaultProps = function (def) {
    const p = {};
    for (const x of def.allProps) if (x.default !== undefined) p[x.name] = U.clone(x.default);
    return p;
  };

  class Widget {
    constructor(app, cfg, page) {
      this.app = app;
      this.cfg = cfg;
      this.page = page;
      this.id = cfg.id;
      this.name = cfg.name || cfg.id;
      this.type = cfg.type;
      this.def = defs[cfg.type] || defs.unknown;
      this.props = Object.assign(VscpUI.defaultProps(this.def), U.clone(cfg.props) || {});
      this.value = undefined;
      this.meta = {};
      this.outputs = {};
      this.outSubs = {};
      this.unsubs = [];
      this.timers = [];
      this.state = {};
      this.el = null;
      this.body = null;
      this.api = this.makeApi();
    }

    get design() {
      return this.app.design;
    }

    mount(parent) {
      const d = this.def;
      if (d.visual) {
        const el = (this.el = U.el('div', 'vui-w vui-w-' + this.type));
        el.dataset.id = this.id;
        this.body = U.el('div', 'vui-body', el);
        parent.appendChild(el);
      }
      this.render();
      if (!this.design) this.bind();
    }

    // Build (or rebuild) the widget's content from its properties
    render() {
      const d = this.def;
      for (const t of this.timers) clearInterval(t);
      this.timers = [];
      if (d.destroy) {
        try {
          d.destroy.call(this);
        } catch (e) {
          /* ignore */
        }
      }
      if (d.visual) {
        const p = this.props;
        const el = this.el;
        el.className =
          'vui-w vui-w-' + this.type + (p.frame === 'none' || d.slot ? '' : ' vui-card') + (p.cssClass ? ' ' + p.cssClass : '');
        el.style.color = p.color || '';
        el.style.background = p.background || '';
        el.style.fontSize = U.num(p.fontSize, 0) > 0 ? p.fontSize + 'px' : '';
        el.style.zIndex = U.int(p.layer, 0) ? String(U.int(p.layer, 0)) : '';
        el.title = p.tooltip || '';
        el.classList.toggle('vui-hidden', p.visible === false && !this.design);
        el.classList.toggle('vui-disabled', p.enabled === false);
        this.body.innerHTML = '';
        if (p.title && !d.slot) U.el('div', 'vui-card-title', this.body).textContent = p.title;
        this.content = d.slot ? this.body : U.el('div', 'vui-content', this.body);
      }
      try {
        if (d.create) d.create.call(this, this.content);
        if (this.value !== undefined && d.value) d.value.call(this, this.value, this.meta);
      } catch (e) {
        console.error('[vscpui] widget ' + this.name + ':', e);
        if (this.content) this.content.textContent = 'Error: ' + e.message;
      }
    }

    // Connect the data sources
    bind() {
      for (const p of this.def.allProps) {
        if (p.type === 'source' && this.props[p.name]) {
          const name = p.name;
          this.unsubs.push(this.app.subscribe(this.props[name], (v, meta) => this.input(v, meta, name), this));
        }
      }
      if (this.def.start) this.def.start.call(this);
    }

    destroy() {
      for (const u of this.unsubs) u();
      this.unsubs = [];
      for (const t of this.timers) clearInterval(t);
      this.timers = [];
      if (this.def.destroy) {
        try {
          this.def.destroy.call(this);
        } catch (e) {
          /* ignore */
        }
      }
      if (this.el) this.el.remove();
    }

    // Data from a source. Widgets with more than one source get the
    // source's property name in 'source'.
    input(v, meta, source) {
      meta = meta || {};
      meta.source = source;
      if (this.def.input) this.def.input.call(this, v, meta);
      else this.setValue(v, meta);
      this.fire('data', { value: v, event: meta.event, source });
    }

    setValue(v, meta) {
      this.value = v;
      this.meta = meta || {};
      this.app.queue(this);
      for (const o of this.def.outputs) if (o === 'value') this.output('value', v);
    }

    // Called by the app once per animation frame after setValue
    flush() {
      const f = this.def.flush || this.def.value;
      if (f) {
        try {
          f.call(this, this.value, this.meta);
        } catch (e) {
          console.error('[vscpui] widget ' + this.name + ':', e);
        }
      }
    }

    get(name) {
      const g = this.def.getters && this.def.getters[name];
      if (g) return g.call(this);
      if (name === 'value') return this.value;
      if (name === 'name') return this.name;
      if (name in this.outputs) return this.outputs[name];
      return this.props[name];
    }

    set(name, v) {
      const s = this.def.setters && this.def.setters[name];
      if (s) return s.call(this, v);
      if (name === 'value') return this.setValue(v, { script: true });
      this.props[name] = v;
      if (this.def.update && this.def.update.call(this, name, v) !== false) return;
      this.render();
    }

    // Script event
    fire(evName, args) {
      this.app.runScript(this, evName, args || {});
    }

    // Logic widget output: tell the widgets that use it
    output(name, v) {
      this.outputs[name] = v;
      const subs = this.outSubs[name];
      if (subs) for (const fn of subs) fn(v, { widget: this.name, output: name });
    }

    // Send the event of an event template property
    sendTemplate(propName, vars) {
      const t = this.props[propName];
      if (!t || t.vscpClass === '' || t.vscpClass == null) return false;
      const all = Object.assign({ value: this.value, self: this.api }, this.props.vars || {}, vars || {});
      let ev;
      try {
        ev = V.fromTemplate(t, all);
      } catch (e) {
        this.app.log('error', 'Event data of ' + this.name + '.' + propName + ': ' + e.message);
        return false;
      }
      return ev ? this.app.send(ev) : false;
    }

    every(ms, fn) {
      const t = setInterval(fn, ms);
      this.timers.push(t);
      return t;
    }

    // What scripts see as w.<name>
    makeApi() {
      const self = this;
      const base = {
        show() {
          self.set('visible', true);
        },
        hide() {
          self.set('visible', false);
        },
        enable() {
          self.set('enabled', true);
        },
        disable() {
          self.set('enabled', false);
        },
        send(propName, vars) {
          return self.sendTemplate(propName || 'send', vars);
        },
        element() {
          return self.el;
        },
      };
      return new Proxy(
        {},
        {
          get(t, k) {
            if (typeof k !== 'string') return undefined;
            if (k in self.def.actions) return (...a) => self.def.actions[k].apply(self, a);
            if (k in base) return base[k];
            if (k === 'type') return self.type;
            if (k === 'id') return self.id;
            return self.get(k);
          },
          set(t, k, v) {
            self.set(k, v);
            return true;
          },
          has(t, k) {
            return k in self.props || k in self.def.actions || k === 'value';
          },
        }
      );
    }
  }
  VscpUI.Widget = Widget;

  // A widget type that is not known (a custom widget that failed to load)
  VscpUI.widget('unknown', {
    title: 'Unknown widget',
    category: 'Other',
    create(el) {
      el.innerHTML = '<div class="vui-unknown">Unknown widget type: ' + U.esc(this.cfg.type) + '</div>';
    },
  });

  // ---------------------------------------------------------------------------
  // The app: pages, navigation, connections and scripts
  // ---------------------------------------------------------------------------

  class App {
    constructor(project, opts) {
      this.project = project;
      this.opts = opts || {};
      this.design = !!this.opts.design;
      this.root = this.opts.root || document.body;
      this.bus = new Bus();
      this.widgets = new Map(); // id -> Widget
      this.byName = Object.create(null);
      this.pages = [];
      this.conns = Object.create(null);
      this.dirty = new Set();
      this.rafPending = false;
      this.scripts = new Map();
      this.vars = Object.create(null);
      this.layoutSettings = L.settings(project);
      this.device = null;
      this.current = null;
      this.history = [];
      this.future = [];
      this.logger = this.opts.log || null;
      this.ui = this.makeUi();
      this.w = new Proxy(
        {},
        {
          get: (t, k) => (typeof k === 'string' && this.byName[k] ? this.byName[k].api : undefined),
          has: (t, k) => k in this.byName,
        }
      );
    }

    log(level, ...args) {
      (console[level] || console.log)('[vscpui]', ...args);
      if (this.logger) this.logger(level, args.map((a) => (typeof a === 'string' ? a : JSON.stringify(a))).join(' '));
    }

    start() {
      const p = this.project;
      this.loadCustomWidgets();
      this.applyTheme();
      if (!this.design) document.title = p.title || p.name || 'VSCP';

      const app = (this.appEl = U.el('div', 'vui-app'));
      this.root.appendChild(app);
      this.drawer = U.el('nav', 'vui-drawer', app);
      this.scrim = U.el('div', 'vui-scrim', app);
      this.scrim.onclick = () => this.toggleDrawer(false);
      this.pagesEl = U.el('div', 'vui-pages', app);
      this.toasts = U.el('div', 'vui-toasts', app);

      const pages = this.design && this.opts.page ? p.pages.filter((pg) => pg.id === this.opts.page) : p.pages;
      for (const pg of pages) this.addPage(pg);
      this.buildDrawer();
      this.compileScripts();
      this.relayout(true);

      this.onResize = () => this.relayout();
      global.addEventListener('resize', this.onResize);

      if (this.design) {
        if (this.pages[0]) this.showPage(this.pages[0].cfg.id, true);
        return this;
      }

      this.onHash = () => this.routeFromHash();
      global.addEventListener('hashchange', this.onHash);
      const first = this.pageByRoute(location.hash.replace(/^#\/?/, '')) || this.startPage();
      if (first) this.showPage(first.cfg.id, true);

      for (const c of p.connections || []) {
        if (c.enabled === false) continue;
        const conn = VscpUI.connection(c, this);
        this.conns[c.name] = conn;
        if (c.autoConnect !== false) conn.connect();
      }

      this.runScript(null, 'start', {});
      for (const w of this.widgets.values()) if (w.def.visual === false && w.def.ready) w.def.ready.call(w);
      return this;
    }

    stop() {
      global.removeEventListener('resize', this.onResize);
      if (this.onHash) global.removeEventListener('hashchange', this.onHash);
      for (const c of Object.values(this.conns)) c.disconnect();
      for (const w of this.widgets.values()) w.destroy();
      for (const t of this.appTimers || []) clearInterval(t);
      if (this.appEl) this.appEl.remove();
    }

    loadCustomWidgets() {
      for (const cw of this.project.customWidgets || []) {
        if (!cw || !cw.source) continue;
        try {
          // eslint-disable-next-line no-new-func
          new Function('VscpUI', cw.source)(VscpUI);
        } catch (e) {
          this.log('error', 'Custom widget ' + (cw.name || '') + ': ' + e.message);
        }
      }
    }

    applyTheme() {
      const t = this.project.theme || {};
      const s = this.root.style;
      const dark = t.mode === 'dark';
      this.root.classList.toggle('vui-dark', dark);
      const set = (k, v) => (v ? s.setProperty(k, v) : s.removeProperty(k));
      set('--vui-primary', t.primary);
      set('--vui-on-primary', t.onPrimary);
      set('--vui-accent', t.accent);
      set('--vui-bg', t.background);
      set('--vui-surface', t.surface);
      set('--vui-text', t.text);
      set('--vui-font', t.font);
      set('--vui-radius', t.radius != null && t.radius !== '' ? t.radius + 'px' : '');
      const ls = this.layoutSettings;
      s.setProperty('--vui-row', ls.rowHeight + 'px');
      s.setProperty('--vui-gap', ls.gap + 'px');
      set('--vui-max-width', ls.maxWidth ? ls.maxWidth + 'px' : '');
      if (t.css) {
        if (!this.cssEl) this.cssEl = U.el('style', '', document.head);
        this.cssEl.textContent = t.css;
      }
    }

    addPage(cfg) {
      const el = U.el('section', 'vui-page');
      el.dataset.page = cfg.id;
      const page = { cfg, el, widgets: [], loaded: false };
      page.top = U.el('header', 'vui-slot-top', el);
      const main = U.el('main', 'vui-main', el);
      page.grid = U.el('div', 'vui-grid', main);
      page.bottom = U.el('footer', 'vui-slot-bottom', el);
      if (cfg.background) main.style.background = cfg.background;
      this.pagesEl.appendChild(el);
      this.pages.push(page);
      for (const wc of cfg.widgets || []) this.addWidget(wc, page);
      return page;
    }

    addWidget(wc, page) {
      const w = new Widget(this, wc, page);
      this.widgets.set(w.id, w);
      this.byName[w.name] = w;
      page.widgets.push(w);
      const parent = w.def.slot === 'top' ? page.top : w.def.slot === 'bottom' ? page.bottom : page.grid;
      if (w.def.visual) w.mount(parent);
      else w.mount(null);
      return w;
    }

    removeWidget(id) {
      const w = this.widgets.get(id);
      if (!w) return;
      w.destroy();
      this.widgets.delete(id);
      if (this.byName[w.name] === w) delete this.byName[w.name];
      w.page.widgets = w.page.widgets.filter((x) => x !== w);
    }

    pageOf(id) {
      return this.pages.find((p) => p.cfg.id === id);
    }

    pageByRoute(route) {
      if (!route) return null;
      route = decodeURIComponent(route);
      return this.pages.find((p) => U.slug(p.cfg.name) === U.slug(route) || p.cfg.id === route) || null;
    }

    startPage() {
      const id = this.project.startPage;
      return (id && this.pageOf(id)) || this.pages[0];
    }

    routeFromHash() {
      const p = this.pageByRoute(location.hash.replace(/^#\/?/, ''));
      if (p && p !== this.current) this.showPage(p.cfg.id, true);
    }

    // Show a page by id or name
    showPage(idOrName, fromRoute) {
      const page = this.pageOf(idOrName) || this.pages.find((p) => p.cfg.name === idOrName) || this.pageByRoute(idOrName);
      if (!page) return false;
      const prev = this.current;
      if (prev === page) return true;
      if (prev) {
        prev.el.classList.remove('vui-active');
        this.runScript(null, 'hide', {}, prev);
      }
      page.el.classList.add('vui-active');
      this.current = page;
      if (!this.design && !fromRoute) {
        if (prev) this.history.push(prev.cfg.id);
        this.future = [];
        const h = '#/' + encodeURIComponent(U.slug(page.cfg.name) || page.cfg.id);
        if (location.hash !== h) history.pushState(null, '', h);
      }
      if (!this.design) document.title = (page.cfg.title || page.cfg.name) + ' - ' + (this.project.title || '');
      for (const d of this.drawer.querySelectorAll('a')) d.classList.toggle('vui-current', d.dataset.page === page.cfg.id);
      // Widgets that need their size (charts, maps) are told the page is shown
      for (const w of page.widgets) if (w.def.shown) w.def.shown.call(w);
      if (!page.loaded) {
        page.loaded = true;
        this.runScript(null, 'load', {}, page);
      }
      this.runScript(null, 'show', {}, page);
      if (prev) this.runScript(null, 'pageChange', { from: prev.cfg.name, to: page.cfg.name });
      this.toggleDrawer(false);
      return true;
    }

    back() {
      if (this.design) return;
      history.back();
    }

    forward() {
      if (this.design) return;
      history.forward();
    }

    buildDrawer() {
      const d = this.drawer;
      d.innerHTML = '';
      U.el('div', 'vui-drawer-title', d).textContent = this.project.title || this.project.name || '';
      for (const p of this.pages) {
        if (p.cfg.showInNav === false) continue;
        const a = U.el('a', '', d);
        a.href = '#/' + encodeURIComponent(U.slug(p.cfg.name) || p.cfg.id);
        a.dataset.page = p.cfg.id;
        a.innerHTML = (p.cfg.icon ? '<span class="vui-nav-icon">' + U.esc(p.cfg.icon) + '</span>' : '') + U.esc(p.cfg.title || p.cfg.name);
        a.onclick = (e) => {
          e.preventDefault();
          this.showPage(p.cfg.id);
        };
      }
    }

    toggleDrawer(open) {
      const o = open === undefined ? !this.appEl.classList.contains('vui-drawer-open') : open;
      this.appEl.classList.toggle('vui-drawer-open', o && !this.design);
    }

    // Place the widgets for the device the window size gives
    relayout(force) {
      const ls = this.layoutSettings;
      const width = this.root === document.body ? global.innerWidth : this.root.clientWidth || global.innerWidth;
      const device = this.opts.device || L.device(width, ls);
      if (!force && device === this.device) return;
      this.device = device;
      this.root.dataset.device = device;
      for (const page of this.pages) {
        page.grid.style.gridTemplateColumns = 'repeat(' + ls.cols[device] + ', minmax(0, 1fr))';
        const visual = page.widgets.filter((w) => w.def.visual && !w.def.slot);
        const pos = L.resolve(
          visual.map((w) => w.cfg),
          device,
          ls
        );
        for (const w of visual) {
          const r = pos[w.id];
          if (!r) continue;
          w.pos = r;
          w.el.style.gridColumn = r.x + 1 + ' / span ' + r.w;
          w.el.style.gridRow = r.y + 1 + ' / span ' + r.h;
        }
        if (page === this.current || this.design) for (const w of page.widgets) if (w.def.resized) w.def.resized.call(w);
      }
    }

    // Repaint the widgets whose value changed, once per frame
    queue(w) {
      this.dirty.add(w);
      if (this.rafPending) return;
      this.rafPending = true;
      const run = () => {
        this.rafPending = false;
        const list = Array.from(this.dirty);
        this.dirty.clear();
        for (const x of list) x.flush();
      };
      if (typeof requestAnimationFrame === 'function' && !document.hidden) requestAnimationFrame(run);
      else setTimeout(run, 50);
    }

    // A data source: {mode:'vscp', ...filter, value, byte, expr} or
    // {mode:'widget', widget, output}. Calls fn(value, meta).
    subscribe(src, fn, owner) {
      if (!src || !src.mode || src.mode === 'none') return () => {};
      if (src.mode === 'widget') {
        let unsub = () => {};
        const hook = () => {
          const w = this.byName[src.widget];
          if (!w) return;
          const out = src.output || 'value';
          const subs = (w.outSubs[out] = w.outSubs[out] || new Set());
          subs.add(fn);
          unsub = () => subs.delete(fn);
          if (w.outputs[out] !== undefined) fn(w.outputs[out], { widget: w.name, output: out });
        };
        // The widget may be on a page that is made later
        if (this.byName[src.widget]) hook();
        else setTimeout(hook, 0);
        return () => unsub();
      }
      if (src.mode !== 'vscp') return () => {};
      const how = src.value || 'measurement';
      let exprFn = null;
      if (how === 'expr' && src.expr) {
        try {
          // eslint-disable-next-line no-new-func
          exprFn = new Function('event', 'data', 'm', 'ui', '"use strict"; return (' + src.expr + ');');
        } catch (e) {
          this.log('error', 'Value expression of ' + (owner ? owner.name : '') + ': ' + e.message);
        }
      }
      return this.bus.subscribe(src, (ev) => {
        const m = V.measurement(ev);
        let v;
        switch (how) {
          case 'measurement':
            if (!m) return;
            v = m.text !== undefined && !Number.isFinite(m.value) ? m.text : m.value;
            break;
          case 'onoff':
            v = V.onOff(ev);
            if (v === undefined) return;
            break;
          case 'byte':
            v = V.level1(ev).data[U.int(src.byte, 0)];
            if (v === undefined) return;
            break;
          case 'data':
            v = V.level1(ev).data;
            break;
          case 'type':
            v = ev.vscpType;
            break;
          case 'event':
            v = ev;
            break;
          case 'expr':
            if (!exprFn) return;
            try {
              v = exprFn(ev, V.level1(ev).data, m, this.ui);
            } catch (e) {
              this.log('error', 'Value expression: ' + e.message);
              return;
            }
            if (v === undefined) return;
            break;
          default:
            v = m ? m.value : undefined;
        }
        fn(v, { event: ev, unit: m ? m.unit : undefined, index: m ? m.index : undefined, time: Date.now() });
      });
    }

    // An event from a connection
    receive(ev) {
      ev.vscpClass = U.int(ev.vscpClass, 0);
      ev.vscpType = U.int(ev.vscpType, 0);
      ev.guid = V.normGuid(ev.guid);
      ev.data = Array.isArray(ev.data) ? ev.data : Array.from(ev.data || []);
      this.bus.dispatch(ev);
      if (this.hasAppEventScript) this.runScript(null, 'event', { event: ev });
      if (this.opts.onEvent) this.opts.onEvent(ev);
    }

    // Send an event: on the connection it names, or on the default one
    send(ev) {
      if (this.design) return false;
      if (this.opts.onSend) this.opts.onSend(ev);
      const list = Object.values(this.conns);
      let c = ev.conn ? this.conns[ev.conn] : null;
      if (!c) c = list.find((x) => x.cfg.default) || list[0];
      if (!c) {
        this.log('warn', 'No connection to send the event on');
        return false;
      }
      return c.send(ev);
    }

    connState() {
      const list = Object.values(this.conns);
      if (!list.length) return 'none';
      if (list.every((c) => c.state === 'connected')) return 'connected';
      if (list.some((c) => c.state === 'connected')) return 'partial';
      if (list.some((c) => c.state === 'connecting')) return 'connecting';
      return 'disconnected';
    }

    connChanged(conn) {
      this.root.dataset.conn = this.connState();
      for (const w of this.widgets.values()) if (w.def.connChanged) w.def.connChanged.call(w, conn);
      this.runScript(null, conn.state === 'connected' ? 'connect' : 'disconnect', { connection: conn.cfg.name });
    }

    toast(text, kind, ms) {
      const t = U.el('div', 'vui-toast vui-toast-' + (kind || 'info'), this.toasts);
      t.textContent = text;
      setTimeout(() => t.remove(), ms || 3500);
    }

    // ---- scripts

    // Scripts are stored as { "<event>": code } on the project (app
    // events), on each page and on each widget.
    compileScripts() {
      this.scripts.clear();
      const add = (key, code, where) => {
        if (!code || !String(code).trim()) return;
        try {
          // eslint-disable-next-line no-new-func
          const fn = new Function('ui', 'w', 'self', 'page', 'event', 'value', 'args', '"use strict";\n' + code);
          this.scripts.set(key, { fn, where });
        } catch (e) {
          this.log('error', 'Script ' + where + ': ' + e.message);
        }
      };
      for (const [ev, code] of Object.entries(this.project.scripts || {})) add('app:' + ev, code, 'app.' + ev);
      for (const page of this.pages) {
        for (const [ev, code] of Object.entries(page.cfg.scripts || {})) add('page:' + page.cfg.id + ':' + ev, code, page.cfg.name + '.' + ev);
        for (const w of page.widgets) for (const [ev, code] of Object.entries(w.cfg.scripts || {})) add('w:' + w.id + ':' + ev, code, w.name + '.' + ev);
      }
      this.hasAppEventScript = this.scripts.has('app:event');
      // The app "timer" script runs every project.timerInterval ms
      this.appTimers = this.appTimers || [];
      for (const t of this.appTimers) clearInterval(t);
      this.appTimers = [];
      if (!this.design && this.scripts.has('app:timer')) {
        const ms = Math.max(50, U.int(this.project.timerInterval, 1000));
        this.appTimers.push(setInterval(() => this.runScript(null, 'timer', {}), ms));
      }
    }

    // Run the script for an event of a widget, a page (page given) or the app
    runScript(widget, evName, args, page) {
      if (this.design) return;
      let key;
      if (widget) key = 'w:' + widget.id + ':' + evName;
      else if (page) key = 'page:' + page.cfg.id + ':' + evName;
      else key = 'app:' + evName;
      const s = this.scripts.get(key);
      if (!s) return;
      const pg = widget ? widget.page : page || this.current;
      try {
        return s.fn.call(
          widget ? widget.api : null,
          this.ui,
          this.w,
          widget ? widget.api : null,
          pg ? this.pageApi(pg) : null,
          args.event,
          args.value,
          args
        );
      } catch (e) {
        this.log('error', 'Script ' + s.where + ': ' + e.message);
      }
    }

    pageApi(page) {
      return {
        name: page.cfg.name,
        title: page.cfg.title,
        id: page.cfg.id,
        show: () => this.showPage(page.cfg.id),
        widgets: page.widgets.map((w) => w.api),
      };
    }

    // What scripts see as "ui"
    makeUi() {
      const app = this;
      return {
        get project() {
          return app.project;
        },
        get page() {
          return app.current ? app.pageApi(app.current) : null;
        },
        get device() {
          return app.device;
        },
        vars: app.vars,
        vscp: V,
        util: U,
        show: (name) => app.showPage(name),
        back: () => app.back(),
        forward: () => app.forward(),
        menu: (open) => app.toggleDrawer(open),
        send: (ev) => {
          if (!ev) return false;
          const e = Object.assign({}, ev);
          e.vscpClass = U.int(e.vscpClass != null ? e.vscpClass : e['class'], 0);
          e.vscpType = U.int(e.vscpType != null ? e.vscpType : e.type, 0);
          e.guid = V.normGuid(e.guid);
          e.data = typeof e.data === 'string' ? V.buildData(e.data, e.vars || {}) : Array.from(e.data || []);
          return app.send(e);
        },
        connection: (name) => {
          const c = app.conns[name];
          return c
            ? {
                get state() {
                  return c.state;
                },
                connect: () => c.connect(),
                disconnect: () => c.disconnect(),
                send: (ev) => c.send(ev),
                // MQTT only: publish a plain message
                publish: (topic, text, qos, retain) => (c.publish && c.state === 'connected' ? (c.publish(topic, String(text), qos, retain), true) : false),
              }
            : null;
        },
        get state() {
          return app.connState();
        },
        measurement: (ev) => V.measurement(ev),
        toast: (text, kind, ms) => app.toast(text, kind, ms),
        log: (...a) => app.log('log', ...a),
        store: {
          get(k, d) {
            try {
              const v = localStorage.getItem('vscpui:' + (app.project.name || '') + ':' + k);
              return v == null ? d : JSON.parse(v);
            } catch (e) {
              return d;
            }
          },
          set(k, v) {
            try {
              localStorage.setItem('vscpui:' + (app.project.name || '') + ':' + k, JSON.stringify(v));
            } catch (e) {
              /* storage full or not allowed */
            }
          },
        },
      };
    }
  }
  VscpUI.App = App;

  // ---------------------------------------------------------------------------
  // Entry points
  // ---------------------------------------------------------------------------

  // Base URL of the runtime files, for loading the libraries on demand
  VscpUI.base = (function () {
    const s = document.currentScript && document.currentScript.src;
    return s ? s.replace(/vscpui\/vscpui-core\.js.*$/, '') : '';
  })();

  // Load a script or stylesheet once
  const loaded = {};
  VscpUI.load = function (url) {
    if (loaded[url]) return loaded[url];
    loaded[url] = new Promise((resolve, reject) => {
      const css = /\.css(\?|$)/.test(url);
      const el = document.createElement(css ? 'link' : 'script');
      if (css) {
        el.rel = 'stylesheet';
        el.href = url;
      } else {
        el.src = url;
      }
      el.onload = () => resolve();
      el.onerror = () => reject(new Error('Could not load ' + url));
      document.head.appendChild(el);
    });
    return loaded[url];
  };

  VscpUI.lib = function (name) {
    const b = VscpUI.base + 'lib/';
    if (name === 'uplot') {
      if (global.uPlot) return Promise.resolve(global.uPlot);
      return Promise.all([VscpUI.load(b + 'uplot/uPlot.min.css'), VscpUI.load(b + 'uplot/uPlot.iife.min.js')]).then(() => global.uPlot);
    }
    if (name === 'leaflet') {
      if (global.L && global.L.map) return Promise.resolve(global.L);
      return Promise.all([VscpUI.load(b + 'leaflet/leaflet.css'), VscpUI.load(b + 'leaflet/leaflet.js')]).then(() => global.L);
    }
    return Promise.reject(new Error('Unknown library ' + name));
  };

  // Start a user interface. opts: {root, design, page, device, log, onEvent, onSend}
  VscpUI.start = function (project, opts) {
    if (!project || !Array.isArray(project.pages)) throw new Error('Not a VSCP UI project');
    const run = () => {
      const app = new App(project, opts);
      VscpUI.app = app;
      app.start();
      return app;
    };
    if (document.readyState === 'loading' && !(opts && opts.root)) {
      return new Promise((resolve) => document.addEventListener('DOMContentLoaded', () => resolve(run())));
    }
    return run();
  };
})(typeof window !== 'undefined' ? window : globalThis);
