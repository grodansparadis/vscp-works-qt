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
  Copyright (c) 2000-2027 Ake Hedman, the VSCP project <info@vscp.org>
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

    // A number in a notation: 'fixed' (digits = decimals), 'scientific'
    // (1.23×10⁻⁴), 'engineering' (exponent a multiple of 3: 123×10⁻⁶) or
    // 'si' (12.3 k, 4.70 µ). For the last three, digits = significant digits.
    // With a unit, 'si' puts the prefix before it: 4.70 kΩ.
    sci(v, notation, digits, unit) {
      const n = typeof v === 'number' ? v : Number(v);
      const u = unit ? (notation === 'si' ? '' : ' ') + unit : '';
      if (v === undefined || v === null || v === '' || !Number.isFinite(n)) return v == null || v === '' ? '–' : String(v);
      if (!notation || notation === 'fixed') return U.fmt(n, digits) + (unit ? ' ' + unit : '');
      const sig = U.clamp(U.int(digits, 4), 1, 15);
      if (n === 0) return (0).toPrecision(sig) + (notation === 'si' ? (unit ? ' ' + unit : '') : u);
      const sup = (e) => String(e).replace(/[-0-9]/g, (c) => '⁻⁰¹²³⁴⁵⁶⁷⁸⁹'['-0123456789'.indexOf(c)]);
      let e = Math.floor(Math.log10(Math.abs(n)));
      if (notation === 'scientific') {
        let m = Number((n / Math.pow(10, e)).toPrecision(sig));
        if (Math.abs(m) >= 10) {
          m /= 10;
          e++;
        }
        return m.toFixed(sig - 1) + (e ? '×10' + sup(e) : '') + u;
      }
      e = Math.floor(e / 3) * 3;
      let m = n / Math.pow(10, e);
      // Rounding can carry over to the next group: 999.96 -> 1000 -> 1.000 k
      if (Math.abs(Number(m.toPrecision(sig))) >= 1000) {
        e += 3;
        m /= 1000;
      }
      m = Number(m.toPrecision(sig));
      const intDigits = Math.floor(Math.log10(Math.abs(m))) + 1;
      const txt = m.toFixed(Math.max(0, sig - intDigits));
      if (notation === 'engineering') return txt + (e ? '×10' + sup(e) : '') + u;
      const PREFIX = { '-24': 'y', '-21': 'z', '-18': 'a', '-15': 'f', '-12': 'p', '-9': 'n', '-6': 'µ', '-3': 'm', 0: '', 3: 'k', 6: 'M', 9: 'G', 12: 'T', 15: 'P', 18: 'E', 21: 'Z', 24: 'Y' };
      if (!(String(e) in PREFIX)) return txt + '×10' + sup(e) + (unit ? ' ' + unit : '');
      const pre = PREFIX[e];
      return txt + (pre || unit ? ' ' : '') + pre + (unit || '');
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

    // "12" -> 12, "true" -> true, "[1,2]" -> [1, 2], other text stays text
    typed(s) {
      if (typeof s !== 'string') return s;
      const t = s.trim();
      if (t === '') return '';
      if (/^-?(\d+\.?\d*|\.\d+)(e[-+]?\d+)?$/i.test(t)) return Number(t);
      if (t === 'true' || t === 'false') return t === 'true';
      if (t === 'null') return null;
      if (/^[[{"]/.test(t)) {
        try {
          return JSON.parse(t);
        } catch (e) {
          /* text */
        }
      }
      return s;
    },

    cookieName(project, name) {
      return 'vscpui_' + U.slug((project && project.name) || 'ui').replace(/-/g, '_') + '_' + name;
    },

    cookie: {
      get(name) {
        const m = document.cookie.split('; ').find((c) => c.slice(0, c.indexOf('=')) === encodeURIComponent(name));
        return m === undefined ? null : decodeURIComponent(m.slice(m.indexOf('=') + 1));
      },
      // days 0: until the browser closes
      set(name, value, days, opts) {
        const o = opts || {};
        let c = encodeURIComponent(name) + '=' + encodeURIComponent(value == null ? '' : String(value)) + '; path=' + (o.path || '/') + '; SameSite=' + (o.sameSite || 'Lax');
        if (days) c += '; max-age=' + Math.round(days * 86400);
        if (o.secure || location.protocol === 'https:') c += '; Secure';
        document.cookie = c;
      },
      remove(name, opts) {
        document.cookie = encodeURIComponent(name) + '=; path=' + ((opts && opts.path) || '/') + '; max-age=0';
      },
      list() {
        const out = {};
        for (const c of document.cookie ? document.cookie.split('; ') : []) {
          const i = c.indexOf('=');
          out[decodeURIComponent(c.slice(0, i))] = decodeURIComponent(c.slice(i + 1));
        }
        return out;
      },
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
    {
      name: 'action',
      label: 'On click',
      type: 'select',
      options: [
        { value: '', label: 'nothing more' },
        { value: 'page', label: 'show a page' },
        { value: 'back', label: 'go back' },
        { value: 'forward', label: 'go forward' },
        { value: 'menu', label: 'open the menu' },
        { value: 'appSettings', label: 'open the app settings (Android and iOS app)' },
        { value: 'function', label: 'call a function' },
        { value: 'variable', label: 'set a variable' },
        { value: 'toggle', label: 'toggle a variable' },
        { value: 'url', label: 'open a web address' },
      ],
      default: '',
      group: 'Click',
    },
    { name: 'actionTarget', label: 'Page, function, variable or address', type: 'text', default: '', group: 'Click', hint: 'A page name; a function such as greet or cookies.showBanner; a variable name; or https://...' },
    { name: 'actionValue', label: 'Arguments or value', type: 'text', default: '', group: 'Click', hint: 'Arguments of the function (value, vars.level, "text"), the value of the variable (an expression), or _self for an address' },
  ];

  // Script events every visual widget has, as the controls of Visual Basic.
  // A widget that fires one of them itself keeps its own meaning of it.
  const COMMON_EVENTS = ['load', 'unload', 'click', 'dblClick', 'mouseDown', 'mouseUp', 'mouseMove', 'mouseEnter', 'mouseLeave', 'gotFocus', 'lostFocus', 'keyDown', 'keyUp', 'keyPress', 'resize'];
  VscpUI.COMMON_EVENTS = COMMON_EVENTS;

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
    def.ownEvents = new Set(def.events);
    if (def.visual) def.events = def.events.concat(COMMON_EVENTS.filter((e) => !def.ownEvents.has(e)));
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

  // Register an extension: a set of functions (and settings) a project can
  // switch on. def: {title, description, settings: [props], events: [app
  // events it fires], always, create(app, settings) -> api}. Scripts reach
  // the api as ui.ext.<name>, and "On click" can call ui.ext.<name>.<fn>.
  VscpUI.extensions = VscpUI.extensions || Object.create(null);
  VscpUI.extension = function (name, def) {
    def.name = name;
    def.title = def.title || name;
    def.settings = def.settings || [];
    def.events = def.events || [];
    VscpUI.extensions[name] = def;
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
      if (!this.design) {
        this.bind();
        if (d.visual) this.listen();
      }
    }

    // The common events: a script runs when it exists. A script that
    // returns false stops the browser's own handling (as KeyAscii = 0).
    listen() {
      const el = this.el;
      const own = this.def.ownEvents;
      const has = (ev) => this.app.scripts.has('w:' + this.id + ':' + ev);
      const mouse = (e) => {
        const r = el.getBoundingClientRect();
        return { x: Math.round(e.clientX - r.left), y: Math.round(e.clientY - r.top), button: [1, 4, 2][e.button] || 0, shift: (e.shiftKey ? 1 : 0) | (e.ctrlKey ? 2 : 0) | (e.altKey ? 4 : 0) };
      };
      const key = (e) => ({ key: e.key, code: e.code, keyCode: e.keyCode, shift: (e.shiftKey ? 1 : 0) | (e.ctrlKey ? 2 : 0) | (e.altKey ? 4 : 0) });
      const on = (dom, ev, argsOf, test) =>
        el.addEventListener(dom, (e) => {
          if (own.has(ev) || !has(ev) || this.props.enabled === false || (test && !test(e))) return;
          const r = this.app.runScript(this, ev, argsOf(e));
          if (r === false) {
            e.preventDefault();
            e.stopPropagation();
          }
        });
      on('click', 'click', mouse);
      on('dblclick', 'dblClick', mouse);
      on('pointerdown', 'mouseDown', mouse);
      on('pointerup', 'mouseUp', mouse);
      on('pointermove', 'mouseMove', mouse);
      on('pointerenter', 'mouseEnter', mouse);
      on('pointerleave', 'mouseLeave', mouse);
      on('focusin', 'gotFocus', () => ({}), (e) => !el.contains(e.relatedTarget));
      on('focusout', 'lostFocus', () => ({}), (e) => !el.contains(e.relatedTarget));
      on('keydown', 'keyDown', key);
      on('keyup', 'keyUp', key);
      on('keydown', 'keyPress', key, (e) => e.key.length === 1);
      // The "On click" property of every widget; a button does it itself, after its confirm question
      if (!this.def.ownClickAction) {
        el.addEventListener('click', () => {
          if (this.props.action && this.props.enabled !== false) this.app.runAction(this);
        });
        if (this.props.action) el.classList.add('vui-clickable');
      }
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
      if (this.loaded) this.app.runScript(this, 'unload', {});
      if (this.ro) this.ro.disconnect();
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
      const all = Object.assign({ value: this.value, self: this.api, vars: this.app.vars }, this.props.vars || {}, vars || {});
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
      this.makeVars();
      this.ext = Object.create(null); // extensions by name
      this.guards = []; // fn(page) -> false to stop a page from being shown
      this.userTimers = new Set();
      this.fn = Object.create(null); // the functions of the (General) declarations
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
      if (!this.design) this.loadVars();
      for (const pg of pages) this.addPage(pg);
      this.buildDrawer();
      this.compileScripts();
      this.relayout(true);

      this.onResize = () => {
        this.relayout();
        if (this.design) return;
        const a = { width: global.innerWidth, height: global.innerHeight, device: this.device };
        this.runScript(null, 'resize', a);
        if (this.current) this.runScript(null, 'resize', a, this.current);
      };
      global.addEventListener('resize', this.onResize);

      if (this.design) {
        if (this.pages[0]) this.showPage(this.pages[0].cfg.id, true);
        return this;
      }

      this.onHash = () => this.routeFromHash();
      global.addEventListener('hashchange', this.onHash);
      this.initExtensions();
      this.listenApp();
      const first = this.pageByRoute(location.hash.replace(/^#\/?/, '')) || this.startPage();
      if (first) this.showPage(first.cfg.id, true);

      for (const c of p.connections || []) {
        if (c.enabled === false) continue;
        const conn = VscpUI.connection(c, this);
        this.conns[c.name] = conn;
        if (c.autoConnect !== false) conn.connect();
      }

      this.started = true;
      this.runScript(null, 'start', {});
      // After the start script of the app, as Form_Load comes before the controls are used
      for (const w of this.widgets.values()) this.widgetLoaded(w);
      for (const w of this.widgets.values()) if (w.def.visual === false && w.def.ready) w.def.ready.call(w);
      return this;
    }

    stop() {
      this.runScript(null, 'unload', {});
      for (const t of this.userTimers) t.stop();
      for (const [ev, fn] of this.appListeners || []) (ev.startsWith('doc:') ? document : global).removeEventListener(ev.replace(/^doc:/, ''), fn);
      for (const x of Object.values(this.ext)) if (x && typeof x.destroy === 'function') x.destroy();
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
      if (this.started) this.widgetLoaded(w);
      return w;
    }

    // A widget is ready: its load script, and its resize script when its size changes
    widgetLoaded(w) {
      if (this.design || w.loaded) return;
      w.loaded = true;
      this.runScript(w, 'load', {});
      if (w.el && this.scripts.has('w:' + w.id + ':resize') && typeof ResizeObserver === 'function') {
        w.ro = new ResizeObserver(() => this.runScript(w, 'resize', { width: w.el.clientWidth, height: w.el.clientHeight }));
        w.ro.observe(w.el);
      }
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
      // Extensions (security) may stop a page; they show it later themselves
      if (!this.design) for (const g of this.guards) if (g(page, fromRoute) === false) return false;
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
      // In the Android or iOS app: its settings (the VSCP server)
      if (!this.design && VscpUI.inApp && VscpUI.inApp()) {
        const a = U.el('a', 'vui-drawer-settings', d);
        a.href = '#';
        a.textContent = 'Settings';
        a.onclick = (e) => {
          e.preventDefault();
          this.toggleDrawer(false);
          VscpUI.appSettings();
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
      if (src.mode === 'var') {
        const name = String(src.name || '').trim();
        if (!name) return () => {};
        const subs = (this.varSubs[name] = this.varSubs[name] || new Set());
        subs.add(fn);
        if (this.varStore[name] !== undefined) setTimeout(() => subs.has(fn) && fn(this.varStore[name], { variable: name }), 0);
        return () => subs.delete(fn);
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
      const list = Object.values(this.conns).filter((x) => x.carriesEvents !== false);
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
      // (General) declarations: functions every script can call by name,
      // as the module of a Visual Basic project
      const names = this.design ? [] : this.compileDeclarations();
      const values = names.map((n) => this.fn[n]);
      const AsyncFunction = Object.getPrototypeOf(async function () {}).constructor;
      const add = (key, code, where) => {
        if (!code || !String(code).trim()) return;
        try {
          // A script with await runs as an async function
          const F = /\bawait\b/.test(code) ? AsyncFunction : Function;
          const f = new F('ui', 'w', 'self', 'page', 'event', 'value', 'args', ...names, '"use strict";\n' + code);
          const fn = function (...a) {
            return f.apply(this, a.concat(values));
          };
          this.scripts.set(key, { fn, where });
        } catch (e) {
          this.log('error', 'Script ' + where + ': ' + e.message);
        }
      };
      for (const [ev, code] of Object.entries(this.project.scripts || {})) if (ev !== 'declarations') add('app:' + ev, code, 'app.' + ev);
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

    // The (General) declarations: run once; the functions they declare are
    // kept in this.fn (ui.fn in scripts) and their names returned
    compileDeclarations() {
      const code = (this.project.scripts || {}).declarations;
      this.fn = Object.create(null);
      if (!code || !String(code).trim()) return [];
      const names = [];
      const re = /^[ \t]*(?:export\s+)?(?:async\s+)?function\s*\*?\s*([A-Za-z_$][\w$]*)|^(?:const|let|var)\s+([A-Za-z_$][\w$]*)\s*=\s*(?:async\s*)?(?:function\b|\([^)]*\)\s*=>|[A-Za-z_$][\w$]*\s*=>)/gm;
      let m;
      while ((m = re.exec(code))) {
        const n = m[1] || m[2];
        if (!names.includes(n) && !['ui', 'w', 'self', 'page', 'event', 'value', 'args'].includes(n)) names.push(n);
      }
      try {
        // eslint-disable-next-line no-new-func
        const out = new Function('ui', 'w', '"use strict";\n' + code.replace(/^([ \t]*)export\s+/gm, '$1') + '\n;return {' + names.join(',') + '};')(this.ui, this.w);
        Object.assign(this.fn, out);
      } catch (e) {
        this.log('error', 'Script (General) declarations: ' + e.message);
        this.runScript(null, 'error', { message: e.message, where: '(General)' });
        return [];
      }
      return names;
    }

    // Do the "On click" of a widget
    runAction(w) {
      const p = w.props;
      const t = String(p.actionTarget || '').trim();
      const expr = (code, fallback) => {
        if (!String(code || '').trim()) return fallback;
        // eslint-disable-next-line no-new-func
        return new Function('value', 'vars', 'ui', 'w', 'self', '"use strict"; return [' + code + '];')(w.value, this.vars, this.ui, this.w, w.api);
      };
      try {
        switch (p.action) {
          case 'page':
            return this.showPage(t);
          case 'back':
            return this.back();
          case 'forward':
            return this.forward();
          case 'menu':
            return this.toggleDrawer(true);
          case 'appSettings':
            if (VscpUI.inApp && VscpUI.inApp()) VscpUI.appSettings();
            else this.toast('The settings are in the Android and iOS app');
            return;
          case 'function':
            return this.callFunction(t, expr(p.actionValue, []), w);
          case 'variable':
            this.vars[t] = expr(p.actionValue, [w.value])[0];
            return;
          case 'toggle':
            this.vars[t] = !this.vars[t];
            return;
          case 'url':
            if (/^(https?:\/\/|\/|\.|#|mailto:)/i.test(t)) global.open(t, p.actionValue === '_self' ? '_self' : '_blank', 'noopener');
            else this.log('warn', 'Not a web address: ' + t);
            return;
        }
      } catch (e) {
        this.log('error', 'On click of ' + w.name + ': ' + e.message);
      }
    }

    // Call "name" (a function of the declarations) or "extension.name"
    callFunction(name, args, w) {
      const i = name.indexOf('.');
      let f;
      let self = null;
      if (i > 0) {
        self = this.ext[name.slice(0, i)];
        f = self && self[name.slice(i + 1)];
      } else f = this.fn[name];
      if (typeof f !== 'function') {
        this.log('error', 'No function ' + name + (w ? ' (On click of ' + w.name + ')' : ''));
        return undefined;
      }
      const r = f.apply(self, args || []);
      if (r && typeof r.catch === 'function') r.catch((e) => this.log('error', name + ': ' + (e && e.message)));
      return r;
    }

    // ---- variables

    // ui.vars: values every script, event and text can use. Setting one
    // saves it (when it is declared with a place to keep it), tells the
    // widgets that show it, and runs the varChange script.
    makeVars() {
      const store = (this.varStore = Object.create(null));
      this.varSubs = Object.create(null);
      this.vars = new Proxy(store, {
        set: (t, k, v) => {
          const old = t[k];
          t[k] = v;
          if (typeof k !== 'string' || old === v) return true;
          this.saveVar(k);
          // Written to the variable driver it shows (not a value that came from there)
          if (this.remoteSetting !== k) this.varToRemote(k, v);
          for (const fn of this.varSubs[k] || []) fn(v, { variable: k });
          if (this.started) this.runScript(null, 'varChange', { name: k, value: v, old });
          return true;
        },
        deleteProperty: (t, k) => {
          delete t[k];
          return true;
        },
      });
    }

    // A value from a variable driver connection: shown as any other, but not written back
    setFromRemote(name, value) {
      const was = this.remoteSetting;
      this.remoteSetting = name;
      try {
        this.vars[name] = value;
      } finally {
        this.remoteSetting = was;
      }
    }

    varToRemote(name, value) {
      if (this.design) return;
      for (const c of Object.values(this.conns)) if (typeof c.localChange === 'function') c.localChange(name, value);
    }

    varDef(name) {
      return (this.project.variables || []).find((v) => v && v.name === name);
    }

    // The place a variable is kept may need consent (the cookies extension)
    mayKeep(d) {
      if (!d || !d.persist || d.persist === 'none' || d.persist === 'session') return true;
      return this.ext.cookies && typeof this.ext.cookies.hasConsent === 'function' ? this.ext.cookies.hasConsent(d.category || 'preferences') : true;
    }

    varKey(name) {
      return 'vscpui:' + (this.project.name || '') + ':var:' + name;
    }

    saveVar(name) {
      const d = this.varDef(name);
      if (!d || !d.persist || d.persist === 'none' || this.design || !this.mayKeep(d)) return;
      const v = JSON.stringify(this.varStore[name]);
      try {
        if (d.persist === 'local') localStorage.setItem(this.varKey(name), v);
        else if (d.persist === 'session') sessionStorage.setItem(this.varKey(name), v);
        else if (d.persist === 'cookie') U.cookie.set(U.cookieName(this.project, name), v, U.num(d.days, 365));
      } catch (e) {
        this.log('warn', 'Could not keep the variable ' + name + ': ' + e.message);
      }
    }

    loadVars() {
      for (const d of this.project.variables || []) {
        if (!d || !d.name) continue;
        let v = U.typed(d.initial);
        try {
          let raw = null;
          if (d.persist === 'local') raw = localStorage.getItem(this.varKey(d.name));
          else if (d.persist === 'session') raw = sessionStorage.getItem(this.varKey(d.name));
          else if (d.persist === 'cookie') raw = U.cookie.get(U.cookieName(this.project, d.name));
          if (raw != null) v = JSON.parse(raw);
        } catch (e) {
          /* keep the initial value */
        }
        this.varStore[d.name] = v;
      }
    }

    // ---- app wide events: keys, visibility, network, leaving the page

    listenApp() {
      this.appListeners = [];
      const add = (ev, fn) => {
        (ev.startsWith('doc:') ? document : global).addEventListener(ev.replace(/^doc:/, ''), fn);
        this.appListeners.push([ev, fn]);
      };
      const key = (name) => (e) => {
        const a = { key: e.key, code: e.code, keyCode: e.keyCode, shift: (e.shiftKey ? 1 : 0) | (e.ctrlKey ? 2 : 0) | (e.altKey ? 4 : 0) };
        // The page first, as a form with KeyPreview, then the app
        const r1 = this.current ? this.runScript(null, name, a, this.current) : undefined;
        const r2 = r1 === false ? false : this.runScript(null, name, a);
        if (r1 === false || r2 === false) e.preventDefault();
      };
      add('doc:keydown', key('keyDown'));
      add('doc:keyup', key('keyUp'));
      add('doc:visibilitychange', () => this.runScript(null, 'visibility', { visible: !document.hidden, value: !document.hidden }));
      add('online', () => this.runScript(null, 'network', { online: true, value: true }));
      add('offline', () => this.runScript(null, 'network', { online: false, value: false }));
      add('pagehide', () => this.runScript(null, 'unload', {}));
    }

    // ---- extensions

    initExtensions() {
      const cfg = this.project.extensions || {};
      for (const [name, def] of Object.entries(VscpUI.extensions)) {
        const c = cfg[name];
        if (!(c && c.enabled) && !def.always) continue;
        const settings = Object.assign({}, VscpUI.defaultProps({ allProps: def.settings || [] }), c || {});
        try {
          this.ext[name] = def.create(this, settings) || {};
        } catch (e) {
          this.log('error', 'Extension ' + name + ': ' + e.message);
        }
      }
    }

    // ---- timers for scripts

    timer(ms, fn, once) {
      const app = this;
      let id = null;
      let interval = Math.max(once ? 0 : 10, U.num(ms, 1000));
      const run = () => {
        if (once) {
          h.running = false;
          app.userTimers.delete(h);
        }
        try {
          const r = fn(h);
          if (r && typeof r.catch === 'function') r.catch((e) => app.scriptError(e, 'timer'));
        } catch (e) {
          app.scriptError(e, 'timer');
        }
      };
      const h = {
        running: false,
        get interval() {
          return interval;
        },
        start() {
          h.stop();
          h.running = true;
          app.userTimers.add(h);
          id = once ? setTimeout(run, interval) : setInterval(run, interval);
          return h;
        },
        stop() {
          if (id !== null) (once ? clearTimeout : clearInterval)(id);
          id = null;
          h.running = false;
          app.userTimers.delete(h);
          return h;
        },
        restart(newMs) {
          if (newMs !== undefined) interval = Math.max(once ? 0 : 10, U.num(newMs, interval));
          return h.start();
        },
      };
      return h.start();
    }

    scriptError(e, where) {
      if (e && e.vscpuiStop) return;
      const msg = (e && e.message) || String(e);
      this.log('error', 'Script ' + where + ': ' + msg);
      if (!this.inErrorScript) {
        this.inErrorScript = true;
        try {
          this.runScript(null, 'error', { message: msg, where, value: msg });
        } finally {
          this.inErrorScript = false;
        }
      }
    }

    // The next VSCP event that matches a filter, or null after ms
    waitFor(filter, ms) {
      return new Promise((resolve) => {
        let t = null;
        const unsub = this.bus.subscribe(filter || {}, (ev) => {
          clearTimeout(t);
          unsub();
          resolve(ev);
        });
        if (ms > 0)
          t = setTimeout(() => {
            unsub();
            resolve(null);
          }, ms);
      });
    }

    // Run a self-contained function in a web worker (heavy maths), as a promise
    compute(fn, args) {
      const src = 'onmessage = async (e) => { try { postMessage({ ok: await (' + fn.toString() + ')(...e.data) }); } catch (x) { postMessage({ err: String(x && x.message || x) }); } };';
      if (typeof Worker !== 'function' || typeof Blob !== 'function') return Promise.resolve().then(() => fn(...args));
      return new Promise((resolve, reject) => {
        let w;
        let url;
        try {
          url = URL.createObjectURL(new Blob([src], { type: 'text/javascript' }));
          w = new Worker(url);
        } catch (e) {
          // No workers from blob URLs (file://, strict CSP): run it here
          if (url) URL.revokeObjectURL(url);
          return resolve(Promise.resolve().then(() => fn(...args)));
        }
        w.onmessage = (e) => {
          w.terminate();
          URL.revokeObjectURL(url);
          if ('err' in e.data) reject(new Error(e.data.err));
          else resolve(e.data.ok);
        };
        w.onerror = (e) => {
          w.terminate();
          URL.revokeObjectURL(url);
          reject(new Error(e.message || 'worker error'));
        };
        w.postMessage(args);
      });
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
        const r = s.fn.call(
          widget ? widget.api : null,
          this.ui,
          this.w,
          widget ? widget.api : null,
          pg ? this.pageApi(pg) : null,
          args.event,
          args.value,
          args
        );
        // An async script: its errors are reported when they happen
        if (r && typeof r.then === 'function') return r.catch((e) => this.scriptError(e, s.where));
        return r;
      } catch (e) {
        if (evName === 'error') {
          this.log('error', 'Script ' + s.where + ': ' + e.message);
          return undefined;
        }
        this.scriptError(e, s.where);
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
        // Functions of the (General) declarations, and the extensions
        get fn() {
          return app.fn;
        },
        get ext() {
          return app.ext;
        },
        call: (name, ...a) => app.callFunction(name, a),
        // Timers: once after ms, or every ms. Both give {stop(), restart(ms), running}
        after: (ms, fn) => app.timer(ms, fn, true),
        every: (ms, fn) => app.timer(ms, fn, false),
        stopTimers: () => {
          for (const t of Array.from(app.userTimers)) t.stop();
        },
        // In a script with await: wait, wait for an event, run maths in the background
        sleep: (ms) => new Promise((r) => setTimeout(r, Math.max(0, U.num(ms, 0)))),
        waitFor: (filter, ms) => app.waitFor(filter, U.num(ms, 0)),
        compute: (fn, ...a) => app.compute(fn, a),
        variables: {
          // Save, load again or reset declared variables (all without a name)
          save(name) {
            for (const d of app.project.variables || []) if (!name || d.name === name) app.saveVar(d.name);
          },
          load(name) {
            const keep = Object.assign({}, app.varStore);
            app.loadVars();
            for (const k of Object.keys(app.varStore)) {
              if (name && k !== name) app.varStore[k] = keep[k];
              else if (keep[k] !== app.varStore[k]) {
                const v = app.varStore[k];
                app.varStore[k] = keep[k];
                app.vars[k] = v;
              }
            }
          },
          reset(name) {
            for (const d of app.project.variables || []) {
              if (name && d.name !== name) continue;
              try {
                localStorage.removeItem(app.varKey(d.name));
                sessionStorage.removeItem(app.varKey(d.name));
                U.cookie.remove(U.cookieName(app.project, d.name));
              } catch (e) {
                /* not allowed */
              }
              app.vars[d.name] = U.typed(d.initial);
            }
          },
          list() {
            return Object.assign({}, app.varStore);
          },
        },
        show: (name) => app.showPage(name),
        back: () => app.back(),
        forward: () => app.forward(),
        menu: (open) => app.toggleDrawer(open),
        appSettings: () => VscpUI.appSettings && VscpUI.appSettings(),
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
          if (!c) return null;
          const api = {
            get state() {
              return c.state;
            },
            connect: () => c.connect(),
            disconnect: () => c.disconnect(),
            send: (ev) => c.send(ev),
            // MQTT only: publish a plain message
            publish: (topic, text, qos, retain) => (c.publish && c.state === 'connected' ? (c.publish(topic, String(text), qos, retain), true) : false),
          };
          // The variable driver: get, set, create, remove, timer, variables, ...
          return typeof c.scriptApi === 'function' ? Object.assign(api, c.scriptApi()) : api;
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
