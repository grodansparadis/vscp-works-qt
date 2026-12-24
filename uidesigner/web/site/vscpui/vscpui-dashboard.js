/*
  VSCP UI runtime: widgets after the Node-RED Dashboard 2 set

  Radio group (ui-radio-group), form (ui-form), table (ui-table), markdown
  (ui-markdown), notification (ui-notification), progress (ui-progress),
  spacer (ui-spacer), file input (ui-file-input), audio (ui-audio) and the
  pie and doughnut chart of ui-chart. The properties have the names and
  choices of the Node-RED widgets where VSCP Works has no name of its own.

  Load order: vscpui-core.js, vscpui-conn.js, vscpui-widgets.js, this file.

  This file is part of VSCP Works (https://www.vscp.org)
  The MIT License (MIT)
  Copyright (c) 2000-2026 Ake Hedman, the VSCP project <info@vscp.org>
*/

(function (global) {
  'use strict';

  const VscpUI = global.VscpUI;
  const U = VscpUI.util;
  const W = VscpUI.widget;

  const source = (name, label, dflt) => ({ name: name || 'source', label: label || 'Data source', type: 'source', default: dflt || null, group: 'Data' });
  const sendEvt = (name, label, dflt) => ({ name, label, type: 'event', default: dflt || null, group: 'Send' });
  const control = (type, data) => ({ conn: '', vscpClass: 30, vscpType: type, guid: '', data });
  const NUM = (name, label, dflt, group) => ({ name, label, type: 'number', default: dflt, group: group || 'General' });
  const TXT = (name, label, dflt, group) => ({ name, label, type: 'text', default: dflt, group: group || 'General' });
  const BOOL = (name, label, dflt, group) => ({ name, label, type: 'bool', default: dflt, group: group || 'General' });
  const SEL = (name, label, options, dflt, group) => ({ name, label, type: 'select', options, default: dflt, group: group || 'General' });
  const COL = (name, label, dflt, group) => ({ name, label, type: 'color', default: dflt, group: group || 'General' });
  const AREA = (name, label, dflt, group, hint) => ({ name, label, type: 'textarea', default: dflt, group: group || 'General', hint });
  const SERIES = (dflt) => ({ name: 'series', label: 'Values', type: 'series', default: dflt, group: 'Data' });
  const PALETTE = ['#5794f2', '#73bf69', '#f2cc0c', '#ff9830', '#f2495c', '#b877d9', '#8ab8ff', '#96d98d'];

  const svg = (body) =>
    '<svg viewBox="0 0 24 24" width="24" height="24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">' +
    body +
    '</svg>';
  const ICON = {
    radio: svg('<circle cx="7" cy="8" r="3"/><circle cx="7" cy="8" r="1" fill="currentColor"/><circle cx="7" cy="16" r="3"/><path d="M13 8h8M13 16h8"/>'),
    form: svg('<rect x="3" y="3" width="18" height="18" rx="2"/><path d="M7 8h10M7 12h10M7 16h5"/>'),
    table: svg('<rect x="3" y="4" width="18" height="16" rx="2"/><path d="M3 9h18M3 14h18M9 9v11M15 9v11"/>'),
    markdown: svg('<rect x="2" y="5" width="20" height="14" rx="2"/><path d="M6 15V9l2.5 3L11 9v6M15 9v6M13 13l2 2 2-2"/>'),
    notification: svg('<path d="M6 9a6 6 0 0 1 12 0c0 6 2 7 2 7H4s2-1 2-7"/><path d="M10 20a2 2 0 0 0 4 0"/>'),
    progress: svg('<rect x="2" y="9" width="20" height="6" rx="3"/><path d="M4 12h9" stroke-width="3"/>'),
    spacer: svg('<path d="M4 12h16M4 8v8M20 8v8" stroke-dasharray="2 2"/>'),
    fileinput: svg('<path d="M21 11l-8.5 8.5a5 5 0 0 1-7-7L14 4a3.5 3.5 0 0 1 5 5l-8.5 8.5a2 2 0 0 1-3-3L15 7"/>'),
    audio: svg('<path d="M4 9v6h4l5 4V5L8 9z"/><path d="M16 9a4 4 0 0 1 0 6M18.5 6.5a7.5 7.5 0 0 1 0 11"/>'),
    pie: svg('<path d="M12 3v9h9a9 9 0 1 1-9-9z"/><path d="M15 3.5A9 9 0 0 1 20.5 9H15z"/>'),
  };
  VscpUI.icons = Object.assign(VscpUI.icons || {}, ICON);

  // A value from text: numbers become numbers
  const typed = (s) => (s !== '' && s != null && Number.isFinite(Number(s)) ? Number(s) : s);

  // ---------------------------------------------------------------------------
  // Radio group (ui-radio-group)
  // ---------------------------------------------------------------------------

  W('radio', {
    title: 'Radio group',
    category: 'Controls',
    icon: ICON.radio,
    size: { w: 3, h: 2 },
    defaultEvent: 'change',
    outputs: ['value'],
    props: [
      TXT('label', 'Label', 'Mode'),
      AREA('options', 'Choices', 'Auto:0\nOn:1\nOff:2', 'General', 'One label:value per line'),
      NUM('columns', 'Columns', 1),
      TXT('initial', 'Selected at start (value)', ''),
      sendEvt('send', 'Event on change (data can use value)', control(28, 'value, 0, 0')),
      source('source', 'Data that selects a choice'),
    ],
    events: ['change'],
    create(el) {
      const p = this.props;
      el.classList.add('vui-radio');
      if (p.label) U.el('div', 'vui-radio-label', el).textContent = p.label;
      const grid = U.el('div', 'vui-radio-grid', el);
      grid.style.gridTemplateColumns = 'repeat(' + U.clamp(U.int(p.columns, 1), 1, 12) + ', minmax(0, 1fr))';
      grid.setAttribute('role', 'radiogroup');
      const name = U.uid('rg');
      this.state.inputs = U.options(p.options).map((o) => {
        const lab = U.el('label', 'vui-radio-item', grid);
        const i = U.el('input', '', lab);
        i.type = 'radio';
        i.name = name;
        i.value = o.value;
        i.disabled = p.enabled === false;
        U.el('span', '', lab).textContent = o.label;
        i.onchange = () => {
          if (this.design || !i.checked) return;
          this.setValue(o.value, { user: true });
          this.sendTemplate('send', { value: o.value });
          this.fire('change', { value: o.value });
        };
        return i;
      });
      if (this.value === undefined && p.initial !== '') this.value = typed(p.initial);
      this.def.value.call(this, this.value);
    },
    value(v) {
      // An empty value clears the group, as in Node-RED
      for (const i of this.state.inputs) i.checked = v !== undefined && v !== '' && String(i.value) === String(v);
    },
  });

  // ---------------------------------------------------------------------------
  // Form (ui-form)
  // ---------------------------------------------------------------------------

  const FIELD_TYPES = ['text', 'multiline', 'password', 'email', 'number', 'checkbox', 'switch', 'dropdown', 'multiselect', 'date', 'time', 'color'];

  // "name | Label | type | required | choices" per line; the choices for
  // dropdown and multiselect as label=value, comma separated
  function parseFields(str) {
    return String(str || '')
      .split('\n')
      .map((l) => l.trim())
      .filter((l) => l && !l.startsWith('#'))
      .map((l) => {
        const [name, label, type, req, opts] = l.split('|').map((x) => (x || '').trim());
        return {
          name,
          label: label || name,
          type: FIELD_TYPES.includes(type) ? type : 'text',
          required: /^(required|yes|true|1|\*)$/i.test(req || ''),
          options: String(opts || '')
            .split(',')
            .map((x) => x.trim())
            .filter(Boolean)
            .map((x) => {
              const i = x.indexOf('=');
              return i > 0 ? { label: x.slice(0, i).trim(), value: typed(x.slice(i + 1).trim()) } : { label: x, value: typed(x) };
            }),
        };
      })
      .filter((f) => /^[A-Za-z_$][\w$]*$/.test(f.name));
  }

  W('form', {
    title: 'Form',
    category: 'Controls',
    icon: ICON.form,
    size: { w: 4, h: 6 },
    defaultEvent: 'submit',
    outputs: ['value'],
    props: [
      TXT('label', 'Label', ''),
      AREA(
        'fields',
        'Fields',
        'zone | Zone | number | required\nlevel | Level (%) | number | required\nmode | Mode | dropdown | | Off=0, Eco=1, Comfort=2\nnote | Note | multiline',
        'General',
        'One field per line: name | label | type | required | choices. Types: ' + FIELD_TYPES.join(', ') + '. Choices: label=value, ...'
      ),
      TXT('submitText', 'Submit button', 'Submit'),
      TXT('cancelText', 'Clear button (empty: none)', 'Clear'),
      BOOL('twoColumns', 'Two columns', false),
      BOOL('resetOnSubmit', 'Clear after submit', false),
      sendEvt('send', 'Event on submit (data can use the field names)', null),
      source('source', 'Data that fills in the form (an object)'),
    ],
    events: ['submit', 'cancel'],
    getters: {
      value() {
        return this.state.read ? this.state.read() : this.value;
      },
    },
    actions: {
      // fill({name: value, ...}), reset(), submit()
      fill(obj) {
        this.state.fill && this.state.fill(obj || {});
      },
      reset() {
        this.state.fill && this.state.fill({}, true);
      },
      submit() {
        this.state.form && this.state.form.requestSubmit();
      },
    },
    create(el) {
      const p = this.props;
      el.classList.add('vui-form-wrap');
      if (p.label) U.el('div', 'vui-form-label', el).textContent = p.label;
      const form = (this.state.form = U.el('form', 'vui-form' + (p.twoColumns ? ' vui-form-2' : ''), el));
      form.noValidate = false;
      const fields = (this.state.fields = parseFields(p.fields));
      const inputs = {};
      for (const f of fields) {
        const row = U.el('label', 'vui-form-row vui-form-' + f.type, form);
        const cap = U.el('span', 'vui-form-cap', row);
        cap.textContent = f.label + (f.required ? ' *' : '');
        let i;
        if (f.type === 'multiline') {
          i = U.el('textarea', '', row);
          i.rows = 3;
        } else if (f.type === 'dropdown' || f.type === 'multiselect') {
          i = U.el('select', '', row);
          i.multiple = f.type === 'multiselect';
          if (f.type === 'dropdown') U.el('option', '', i).value = '';
          for (const o of f.options) {
            const opt = U.el('option', '', i);
            opt.value = o.value;
            opt.textContent = o.label;
          }
        } else {
          i = U.el('input', '', row);
          i.type = f.type === 'switch' ? 'checkbox' : f.type;
          if (f.type === 'number') i.step = 'any';
          if (f.type === 'switch') {
            row.classList.add('vui-switch');
            U.el('span', 'vui-switch-track', row);
          }
        }
        i.name = f.name;
        i.required = f.required && f.type !== 'checkbox' && f.type !== 'switch';
        i.disabled = p.enabled === false;
        inputs[f.name] = i;
      }
      const btns = U.el('div', 'vui-form-buttons', form);
      if (p.cancelText) {
        const c = U.el('button', 'vui-btn vui-btn-outlined', btns);
        c.type = 'button';
        c.textContent = p.cancelText;
        c.onclick = () => {
          if (this.design) return;
          this.state.fill({}, true);
          this.fire('cancel');
        };
      }
      const s = U.el('button', 'vui-btn', btns);
      s.type = 'submit';
      s.textContent = p.submitText || 'Submit';
      s.disabled = p.enabled === false;
      const read = (this.state.read = () => {
        const out = {};
        for (const f of fields) {
          const i = inputs[f.name];
          if (f.type === 'checkbox' || f.type === 'switch') out[f.name] = i.checked;
          else if (f.type === 'number') out[f.name] = i.value === '' ? null : Number(i.value);
          else if (f.type === 'multiselect') out[f.name] = Array.from(i.selectedOptions).map((o) => typed(o.value));
          else if (f.type === 'dropdown') out[f.name] = i.value === '' ? null : typed(i.value);
          else out[f.name] = i.value;
        }
        return out;
      });
      this.state.fill = (obj, all) => {
        for (const f of fields) {
          if (!all && !(f.name in obj)) continue;
          const i = inputs[f.name];
          const v = obj[f.name];
          if (f.type === 'checkbox' || f.type === 'switch') i.checked = !!v;
          else if (f.type === 'multiselect') {
            // One value is a list of one, as in Node-RED
            const list = (Array.isArray(v) ? v : v == null ? [] : [v]).map(String);
            for (const o of i.options) o.selected = list.includes(o.value);
          } else i.value = v == null ? '' : v;
        }
      };
      if (this.value && typeof this.value === 'object') this.state.fill(this.value);
      form.onsubmit = (e) => {
        e.preventDefault();
        if (this.design) return;
        const v = read();
        this.value = v;
        for (const o of this.def.outputs) this.output(o, v);
        this.sendTemplate('send', Object.assign({}, v, { value: v }));
        this.fire('submit', { value: v });
        if (p.resetOnSubmit) this.state.fill({}, true);
      };
    },
    value(v) {
      if (v && typeof v === 'object' && this.state.fill) this.state.fill(v);
    },
  });

  // ---------------------------------------------------------------------------
  // Table (ui-table)
  // ---------------------------------------------------------------------------

  const CELL_TYPES = ['text', 'number', 'html', 'link', 'color', 'tick', 'progress', 'sparkline', 'sparkbar', 'button', 'rownumber', 'image', 'datetime', 'date', 'time'];

  // "key | Label | type | width | align" per line
  function parseColumns(str) {
    return String(str || '')
      .split('\n')
      .map((l) => l.trim())
      .filter((l) => l && !l.startsWith('#'))
      .map((l) => {
        const [key, label, type, width, align] = l.split('|').map((x) => (x || '').trim());
        return { key, label: label || key, type: CELL_TYPES.includes(type) ? type : 'text', width, align: ['left', 'center', 'right'].includes(align) ? align : '' };
      });
  }

  const dateOf = (v) => {
    if (v instanceof Date) return v;
    if (typeof v === 'number') return new Date(v < 1e11 ? v * 1000 : v); // seconds or milliseconds
    const d = new Date(v);
    return isNaN(d) ? null : d;
  };

  function sparkline(values, bars) {
    const a = (Array.isArray(values) ? values : []).map(Number).filter(Number.isFinite);
    if (a.length < 2 && !bars) return '';
    const lo = Math.min(...a);
    const hi = Math.max(...a);
    const sy = (v) => (hi === lo ? 10 : 18 - ((v - lo) / (hi - lo)) * 16);
    if (bars) {
      const w = 60 / Math.max(1, a.length);
      return (
        '<svg class="vui-spark" viewBox="0 0 60 20" preserveAspectRatio="none">' +
        a.map((v, i) => '<rect x="' + (i * w + w * 0.1).toFixed(2) + '" y="' + sy(v).toFixed(2) + '" width="' + (w * 0.8).toFixed(2) + '" height="' + (20 - sy(v)).toFixed(2) + '"/>').join('') +
        '</svg>'
      );
    }
    const pts = a.map((v, i) => ((i / (a.length - 1)) * 60).toFixed(2) + ',' + sy(v).toFixed(2)).join(' ');
    return '<svg class="vui-spark" viewBox="0 0 60 20" preserveAspectRatio="none"><polyline points="' + pts + '"/></svg>';
  }

  const safeUrl = (u) => (/^(https?:|mailto:|\/|\.|#|data:image\/)/i.test(String(u || '').trim()) ? String(u).trim() : '');

  W('table', {
    title: 'Table',
    category: 'Display',
    icon: ICON.table,
    size: { w: 6, h: 6 },
    outputs: ['selected', 'count'],
    props: [
      TXT('label', 'Label', ''),
      AREA(
        'columns',
        'Columns (empty: from the data)',
        'node | Node | text\nvalue | Value | number | | right\ntime | Time | time',
        'General',
        'One column per line: key | label | type | width | align. Types: ' + CELL_TYPES.join(', ')
      ),
      SEL('action', 'New data', [{ value: 'append', label: 'append rows' }, { value: 'replace', label: 'replace all rows' }], 'append', 'Data'),
      TXT('uniqueKey', 'Unique key (a row with the same key is replaced)', 'node', 'Data'),
      NUM('maxKeep', 'Rows kept', 200, 'Data'),
      BOOL('newestFirst', 'Newest row first', true, 'Data'),
      NUM('maxRows', 'Rows per page (0: no pages)', 0),
      SEL('selection', 'Selection', ['none', 'click'], 'none'),
      BOOL('search', 'Search field', false),
      BOOL('deselect', 'Clear the selection when the rows are replaced', true),
      NUM('decimals', 'Decimals (number columns)', 1),
      AREA('rows', 'Rows at start (JSON list)', '', 'Data'),
      source('source', 'Data: a row object, or a list of rows (use an expression)'),
    ],
    events: ['rowClick', 'buttonClick'],
    actions: {
      // add(row or rows), set(rows), clear(), rows()
      add(r) {
        this.def.put.call(this, r, 'append');
      },
      set(r) {
        this.def.put.call(this, r, 'replace');
      },
      clear() {
        this.def.put.call(this, [], 'replace');
      },
      rows() {
        return U.clone(this.state.rows || []);
      },
    },
    put(data, action) {
      const p = this.props;
      const s = this.state;
      const list = Array.isArray(data) ? data : data && typeof data === 'object' ? [data] : [];
      let rows = s.rows || [];
      // An empty list clears the table, as in Node-RED
      if (action === 'replace' || (Array.isArray(data) && !data.length)) {
        rows = list.slice();
        if (p.deselect) s.selected = null;
      } else {
        for (const r of list) {
          const k = p.uniqueKey;
          const i = k && r[k] !== undefined ? rows.findIndex((x) => x[k] === r[k]) : -1;
          if (i >= 0) rows[i] = r;
          else if (p.newestFirst) rows.unshift(r);
          else rows.push(r);
        }
      }
      const max = Math.max(1, U.int(p.maxKeep, 200));
      if (rows.length > max) rows = p.newestFirst ? rows.slice(0, max) : rows.slice(rows.length - max);
      s.rows = rows;
      this.output('count', rows.length);
      this.app.queue(this);
    },
    input(v, meta) {
      this.value = v;
      this.def.put.call(this, v, this.props.action);
    },
    create(el) {
      const p = this.props;
      const s = this.state;
      el.classList.add('vui-table-wrap');
      if (p.label) U.el('div', 'vui-table-label', el).textContent = p.label;
      if (!s.rows) {
        s.rows = [];
        try {
          if (String(p.rows || '').trim()) s.rows = JSON.parse(p.rows);
        } catch (e) {
          el.textContent = 'Rows at start: ' + e.message;
          return;
        }
        if (this.design && !s.rows.length) {
          const now = Date.now();
          s.rows = [
            { node: 'Kitchen', value: 21.4, time: now, ok: true, level: 64, trend: [3, 4, 3, 5, 6, 5, 7] },
            { node: 'Hall', value: 19.8, time: now - 60000, ok: true, level: 30, trend: [5, 4, 4, 3, 4, 3, 2] },
            { node: 'Garage', value: 8.1, time: now - 300000, ok: false, level: 90, trend: [1, 2, 2, 3, 2, 1, 1] },
          ];
        }
      }
      s.page = 0;
      s.q = '';
      if (p.search) {
        const f = U.el('input', 'vui-table-search', el);
        f.placeholder = 'Search';
        f.oninput = () => {
          s.q = f.value;
          s.page = 0;
          this.def.draw.call(this);
        };
      }
      s.scroll = U.el('div', 'vui-table-scroll', el);
      s.pager = U.el('div', 'vui-table-pager', el);
      this.def.draw.call(this);
    },
    flush() {
      this.def.draw.call(this);
    },
    draw() {
      const p = this.props;
      const s = this.state;
      if (!s.scroll) return;
      let cols = parseColumns(p.columns);
      if (!cols.length) {
        const keys = [];
        for (const r of s.rows.slice(0, 50)) for (const k of Object.keys(r || {})) if (!keys.includes(k)) keys.push(k);
        cols = keys.map((k) => ({ key: k, label: k, type: 'text', width: '', align: '' }));
      }
      let rows = s.rows;
      // Search on the values, not on the text shown, as in Node-RED
      if (s.q) {
        const q = s.q.toLowerCase();
        rows = rows.filter((r) => cols.some((c) => r && r[c.key] != null && String(r[c.key]).toLowerCase().includes(q)));
      }
      const per = Math.max(0, U.int(p.maxRows, 0));
      const pages = per ? Math.max(1, Math.ceil(rows.length / per)) : 1;
      s.page = U.clamp(s.page, 0, pages - 1);
      const from = per ? s.page * per : 0;
      const shown = per ? rows.slice(from, from + per) : rows;
      const dec = U.int(p.decimals, 1);
      const cell = (c, r, idx) => {
        const v = r ? r[c.key] : undefined;
        switch (c.type) {
          case 'rownumber':
            return String(idx + 1);
          case 'number':
            return typeof v === 'number' ? U.esc(v.toFixed(dec)) : U.esc(v);
          case 'html':
            return v == null ? '' : String(v);
          case 'link': {
            const u = safeUrl(v);
            return u ? '<a href="' + U.esc(u) + '" target="_blank" rel="noopener">' + U.esc(v) + '</a>' : U.esc(v);
          }
          case 'color':
            return '<span class="vui-table-swatch" style="background:' + U.esc(String(v || '').replace(/[;"'<>]/g, '')) + '"></span>';
          case 'tick':
            return v ? '<span class="vui-table-tick">✓</span>' : '<span class="vui-table-cross">✗</span>';
          case 'progress': {
            const n = U.clamp(Number(v) || 0, 0, 100);
            return '<span class="vui-table-progress"><span style="width:' + n + '%"></span></span>';
          }
          case 'sparkline':
          case 'sparkbar':
            return sparkline(v, c.type === 'sparkbar');
          case 'button':
            return '<button type="button" class="vui-btn vui-btn-tonal vui-table-btn" data-key="' + U.esc(c.key) + '">' + U.esc(v == null || v === '' ? c.label : v) + '</button>';
          case 'image': {
            const u = safeUrl(v);
            return u ? '<img class="vui-table-img" alt="" src="' + U.esc(u) + '">' : '';
          }
          case 'datetime':
          case 'date':
          case 'time': {
            const d = v == null || v === '' ? null : dateOf(v);
            if (!d) return U.esc(v);
            return U.esc(c.type === 'date' ? d.toLocaleDateString() : c.type === 'time' ? d.toLocaleTimeString() : d.toLocaleString());
          }
          default:
            return U.esc(v == null ? '' : typeof v === 'object' ? JSON.stringify(v) : v);
        }
      };
      let html = '<table class="vui-table"><thead><tr>';
      for (const c of cols) html += '<th style="' + (c.width ? 'width:' + U.esc(c.width) + ';' : '') + (c.align ? 'text-align:' + c.align : '') + '">' + U.esc(c.label) + '</th>';
      html += '</tr></thead><tbody>';
      shown.forEach((r, i) => {
        const at = s.rows.indexOf(r);
        html += '<tr data-i="' + at + '"' + (s.selected === r ? ' class="vui-selected"' : '') + '>';
        for (const c of cols) html += '<td' + (c.align ? ' style="text-align:' + c.align + '"' : '') + '>' + cell(c, r, from + i) + '</td>';
        html += '</tr>';
      });
      if (!shown.length) html += '<tr><td class="vui-table-empty" colspan="' + Math.max(1, cols.length) + '">No data</td></tr>';
      html += '</tbody></table>';
      s.scroll.innerHTML = html;
      s.scroll.querySelector('table').onclick = (e) => {
        if (this.design) return;
        const tr = e.target.closest('tr[data-i]');
        if (!tr) return;
        const row = s.rows[Number(tr.dataset.i)];
        const btn = e.target.closest('.vui-table-btn');
        if (btn) {
          this.fire('buttonClick', { row, column: btn.dataset.key, value: row });
          return;
        }
        if (p.selection === 'click') {
          s.selected = row;
          this.output('selected', row);
          for (const x of s.scroll.querySelectorAll('tr.vui-selected')) x.classList.remove('vui-selected');
          tr.classList.add('vui-selected');
          this.fire('rowClick', { row, value: row });
        }
      };
      s.pager.innerHTML = '';
      s.pager.style.display = pages > 1 ? '' : 'none';
      if (pages > 1) {
        const b = (t, go, off) => {
          const x = U.el('button', 'vui-table-page', s.pager);
          x.type = 'button';
          x.textContent = t;
          x.disabled = off;
          x.onclick = () => {
            s.page = go;
            this.def.draw.call(this);
          };
        };
        b('‹', s.page - 1, s.page === 0);
        U.el('span', '', s.pager).textContent = s.page + 1 + ' / ' + pages + ' (' + rows.length + ')';
        b('›', s.page + 1, s.page >= pages - 1);
      }
    },
  });

  // ---------------------------------------------------------------------------
  // Markdown (ui-markdown)
  // ---------------------------------------------------------------------------

  // A small markdown renderer: headings, paragraphs, **bold**, *italic*,
  // `code`, code blocks, links, images, lists, quotes, rules and tables.
  // The text is escaped first, so the data cannot add HTML.
  function markdown(src) {
    const inline = (t) =>
      U.esc(t)
        .replace(/`([^`]+)`/g, (m, c) => '<code>' + c + '</code>')
        .replace(/!\[([^\]]*)\]\(([^)\s]+)\)/g, (m, alt, u) => (safeUrl(u.replace(/&amp;/g, '&')) ? '<img alt="' + alt + '" src="' + u + '">' : m))
        .replace(/\[([^\]]+)\]\(([^)\s]+)\)/g, (m, t, u) => (safeUrl(u.replace(/&amp;/g, '&')) ? '<a href="' + u + '" target="_blank" rel="noopener">' + t + '</a>' : t))
        .replace(/\*\*([^*]+)\*\*/g, '<strong>$1</strong>')
        .replace(/__([^_]+)__/g, '<strong>$1</strong>')
        .replace(/(^|[^*])\*([^*\s][^*]*)\*/g, '$1<em>$2</em>')
        .replace(/(^|\W)_([^_\s][^_]*)_(?=\W|$)/g, '$1<em>$2</em>')
        .replace(/~~([^~]+)~~/g, '<del>$1</del>');
    const lines = String(src || '').replace(/\r/g, '').split('\n');
    let out = '';
    let i = 0;
    const isTable = (k) => /^\s*\|.*\|\s*$/.test(lines[k] || '') && /^\s*\|?\s*:?-{2,}/.test(lines[k + 1] || '');
    while (i < lines.length) {
      const l = lines[i];
      if (/^```/.test(l)) {
        const body = [];
        i++;
        while (i < lines.length && !/^```/.test(lines[i])) body.push(lines[i++]);
        i++;
        out += '<pre><code>' + U.esc(body.join('\n')) + '</code></pre>';
        continue;
      }
      let m;
      if ((m = /^(#{1,6})\s+(.*)$/.exec(l))) {
        out += '<h' + m[1].length + '>' + inline(m[2]) + '</h' + m[1].length + '>';
        i++;
        continue;
      }
      if (/^\s*([-*_])(\s*\1){2,}\s*$/.test(l)) {
        out += '<hr>';
        i++;
        continue;
      }
      if (isTable(i)) {
        const cells = (s) => s.trim().replace(/^\||\|$/g, '').split('|').map((x) => x.trim());
        const aligns = cells(lines[i + 1]).map((x) => (/^:-+:$/.test(x) ? 'center' : /-+:$/.test(x) ? 'right' : ''));
        out += '<table><thead><tr>' + cells(l).map((c, k) => '<th' + (aligns[k] ? ' style="text-align:' + aligns[k] + '"' : '') + '>' + inline(c) + '</th>').join('') + '</tr></thead><tbody>';
        i += 2;
        while (i < lines.length && /^\s*\|/.test(lines[i])) {
          out += '<tr>' + cells(lines[i]).map((c, k) => '<td' + (aligns[k] ? ' style="text-align:' + aligns[k] + '"' : '') + '>' + inline(c) + '</td>').join('') + '</tr>';
          i++;
        }
        out += '</tbody></table>';
        continue;
      }
      if (/^\s*>/.test(l)) {
        const body = [];
        while (i < lines.length && /^\s*>/.test(lines[i])) body.push(lines[i++].replace(/^\s*>\s?/, ''));
        out += '<blockquote>' + markdown(body.join('\n')) + '</blockquote>';
        continue;
      }
      if (/^\s*([-*+]|\d+[.)])\s+/.test(l)) {
        const ordered = /^\s*\d/.test(l);
        out += ordered ? '<ol>' : '<ul>';
        while (i < lines.length && /^\s*([-*+]|\d+[.)])\s+/.test(lines[i])) {
          const t = lines[i++].replace(/^\s*([-*+]|\d+[.)])\s+/, '');
          const task = /^\[([ xX])\]\s+/.exec(t);
          out += '<li>' + (task ? (task[1] === ' ' ? '☐ ' : '☑ ') + inline(t.slice(task[0].length)) : inline(t)) + '</li>';
        }
        out += ordered ? '</ol>' : '</ul>';
        continue;
      }
      if (!l.trim()) {
        i++;
        continue;
      }
      const para = [];
      while (i < lines.length && lines[i].trim() && !/^(#{1,6}\s|```|\s*>|\s*([-*+]|\d+[.)])\s+)/.test(lines[i]) && !isTable(i)) para.push(lines[i++]);
      out += '<p>' + para.map(inline).join('<br>') + '</p>';
    }
    return out;
  }
  VscpUI.util.markdown = markdown;

  W('markdown', {
    title: 'Markdown',
    category: 'Display',
    icon: ICON.markdown,
    size: { w: 4, h: 4 },
    props: [
      AREA(
        'content',
        'Content',
        '## Boiler\n\nThe water is **${value} °C**.\n\n| Zone | State |\n| --- | --- |\n| Floor | heating |\n| Radiators | off |',
        'General',
        'Markdown. ${value}, ${unit} and ${time} are replaced by the data, ${value:1} with one decimal'
      ),
      NUM('decimals', 'Decimals', '', 'Data'),
      source(),
    ],
    create(el) {
      el.classList.add('vui-markdown');
      this.def.value.call(this, this.value, this.meta);
    },
    value(v, meta) {
      const p = this.props;
      const vars = {
        value: v === undefined ? (this.design ? '42.0' : '–') : typeof v === 'number' ? Number(U.fmt(v, p.decimals)) : v,
        unit: meta && meta.unitText != null ? meta.unitText : '',
        time: new Date().toLocaleTimeString(),
        vars: this.app.vars,
      };
      // The data goes into the markdown before it is turned into HTML; it is escaped there
      this.content.innerHTML = markdown(U.template(p.content, vars));
    },
  });

  // ---------------------------------------------------------------------------
  // Notification (ui-notification)
  // ---------------------------------------------------------------------------

  const POSITIONS = ['top right', 'top center', 'top left', 'bottom right', 'bottom center', 'bottom left', 'center center'];

  W('notification', {
    title: 'Notification',
    category: 'Display',
    icon: ICON.notification,
    visual: false,
    props: [
      AREA('text', 'Text', '${value}', 'General', '${value}, ${unit} and ${time} are replaced by the data'),
      SEL('showOn', 'Show', [{ value: 'every', label: 'on every value' }, { value: 'change', label: 'when the value changes' }, { value: 'true', label: 'when the value is on / not 0' }, { value: 'never', label: 'only from a script (show)' }], 'every'),
      SEL('position', 'Position', POSITIONS, 'top right'),
      COL('notifyColor', 'Colour (border)', ''),
      NUM('timeout', 'Close after (s, 0: stays)', 5),
      BOOL('showCountdown', 'Countdown bar', true),
      BOOL('allowDismiss', 'Close button', true),
      TXT('dismissText', 'Close button text', 'Close'),
      BOOL('allowConfirm', 'Confirm button', false),
      TXT('confirmText', 'Confirm button text', 'OK'),
      BOOL('showInput', 'Input field', false),
      SEL('inputType', 'Input type', ['text', 'number', 'email', 'password', 'date', 'time'], 'text'),
      TXT('inputLabel', 'Input label', ''),
      BOOL('raw', 'The text is HTML', false),
      sendEvt('sendConfirm', 'Event on confirm (data can use value = the input)', null),
      sendEvt('sendDismiss', 'Event on close', null),
      source('source', 'Data that shows the notification'),
    ],
    events: ['show', 'confirm', 'dismiss', 'timeout'],
    actions: {
      // show(text), close()
      show(text) {
        this.def.open.call(this, text === undefined ? U.template(this.props.text, { value: U.fmt(this.value) }) : String(text));
      },
      close() {
        this.def.shut.call(this, null);
      },
    },
    input(v, meta) {
      const p = this.props;
      const prev = this.value;
      this.value = v;
      this.meta = meta || {};
      const on = v === true || v === 'on' || (typeof v === 'number' && v !== 0) || (typeof v === 'string' && v !== '' && v !== '0' && v !== 'off');
      if (p.showOn === 'never' || (p.showOn === 'change' && prev !== undefined && String(prev) === String(v)) || (p.showOn === 'true' && !on)) return;
      this.def.open.call(this, U.template(p.text, { value: U.fmt(v), unit: this.meta.unitText || '', time: new Date().toLocaleTimeString(), vars: this.app.vars }));
    },
    open(text) {
      const p = this.props;
      this.def.shut.call(this, null);
      const host = this.app.root;
      let stack = host.querySelector(':scope > .vui-notify-stack-' + p.position.replace(' ', '-'));
      if (!stack) stack = U.el('div', 'vui-notify-stack vui-notify-stack-' + p.position.replace(' ', '-'), host);
      const n = (this.state.n = U.el('div', 'vui-notify', stack));
      n.setAttribute('role', 'alert');
      if (p.notifyColor) n.style.borderColor = p.notifyColor;
      const body = U.el('div', 'vui-notify-text', n);
      if (p.raw) body.innerHTML = text;
      else body.textContent = text;
      let input = null;
      if (p.showInput) {
        const lab = U.el('label', 'vui-notify-input', n);
        if (p.inputLabel) U.el('span', '', lab).textContent = p.inputLabel;
        input = U.el('input', '', lab);
        input.type = p.inputType;
      }
      const val = () => (!input ? undefined : input.value === '' ? null : p.inputType === 'number' ? Number(input.value) : input.value);
      if (p.allowDismiss || p.allowConfirm) {
        const btns = U.el('div', 'vui-notify-buttons', n);
        if (p.allowDismiss) {
          const b = U.el('button', 'vui-btn vui-btn-text', btns);
          b.type = 'button';
          b.textContent = p.dismissText || 'Close';
          b.onclick = () => this.def.shut.call(this, 'dismiss');
        }
        if (p.allowConfirm) {
          const b = U.el('button', 'vui-btn vui-btn-text vui-notify-confirm', btns);
          b.type = 'button';
          b.textContent = p.confirmText || 'OK';
          b.onclick = () => this.def.shut.call(this, 'confirm', val());
        }
      }
      const secs = U.num(p.timeout, 5);
      if (secs > 0) {
        if (p.showCountdown) {
          const bar = U.el('div', 'vui-notify-bar', n);
          if (p.notifyColor) bar.style.background = p.notifyColor;
          bar.style.animationDuration = secs + 's';
        }
        this.state.t = setTimeout(() => this.def.shut.call(this, 'timeout'), secs * 1000);
      }
      this.fire('show', { value: this.value, text });
    },
    shut(why, value) {
      clearTimeout(this.state.t);
      const n = this.state.n;
      if (!n) return;
      this.state.n = null;
      n.remove();
      if (why === 'confirm') {
        this.sendTemplate('sendConfirm', { value: value === undefined ? this.value : value });
        this.fire('confirm', { value });
      } else if (why === 'dismiss') {
        this.sendTemplate('sendDismiss', {});
        this.fire('dismiss', {});
      } else if (why === 'timeout') this.fire('timeout', {});
    },
    destroy() {
      this.def.shut.call(this, null);
    },
  });

  // ---------------------------------------------------------------------------
  // Progress (ui-progress)
  // ---------------------------------------------------------------------------

  // Node-RED's colour names: the theme colours, success, warning, error and info
  const THEME_COLORS = { primary: 'var(--vui-primary)', secondary: 'var(--vui-accent)', accent: 'var(--vui-accent)', success: '#2e9e4f', warning: '#f0a020', error: '#d9302c', info: '#2196f3' };
  const colorOf = (c) => THEME_COLORS[String(c || '').trim()] || c || 'var(--vui-primary)';

  W('progress', {
    title: 'Progress',
    category: 'Display',
    icon: ICON.progress,
    size: { w: 4, h: 1 },
    props: [
      TXT('label', 'Label', 'Progress'),
      NUM('min', 'Value at 0 %', 0),
      NUM('max', 'Value at 100 %', 100),
      TXT('barColor', 'Colour (a colour, or primary, success, warning, error, info)', 'primary'),
      AREA('stops', 'Colour by value', '', 'General', 'from:colour pairs, used instead of the colour'),
      BOOL('showPercent', 'Show the percent', true),
      BOOL('striped', 'Striped', false, 'Appearance'),
      NUM('barHeight', 'Bar height (px)', 8, 'Appearance'),
      source(),
    ],
    create(el) {
      const p = this.props;
      el.classList.add('vui-progress');
      this.state.text = U.el('div', 'vui-progress-text', el);
      const tr = U.el('div', 'vui-progress-track', el);
      tr.style.height = U.clamp(U.num(p.barHeight, 8), 2, 60) + 'px';
      this.state.bar = U.el('div', 'vui-progress-bar' + (p.striped ? ' vui-progress-striped' : ''), tr);
      this.state.stops = U.stops(p.stops);
      this.def.value.call(this, this.value === undefined && this.design ? 40 : this.value);
    },
    value(v) {
      const p = this.props;
      const lo = U.num(p.min, 0);
      const hi = U.num(p.max, 100);
      const n = Number(v);
      const has = v !== undefined && v !== null && v !== '' && Number.isFinite(n);
      // The value is limited to 0 - 100 %, as in Node-RED
      const pct = has ? U.clamp(((n - lo) / (hi - lo || 1)) * 100, 0, 100) : 0;
      this.state.bar.style.width = pct + '%';
      this.state.bar.style.background = this.state.stops.length ? U.stopColor(this.state.stops, has ? n : lo, colorOf(p.barColor)) : colorOf(p.barColor);
      this.state.text.textContent = (p.label || '') + (p.showPercent ? (p.label ? ': ' : '') + (has ? Math.round(pct) + '%' : '–') : '');
    },
  });

  // ---------------------------------------------------------------------------
  // Spacer (ui-spacer)
  // ---------------------------------------------------------------------------

  W('spacer', {
    title: 'Spacer',
    category: 'Layout',
    icon: ICON.spacer,
    frame: 'none',
    size: { w: 1, h: 1 },
    props: [],
    create(el) {
      el.classList.add('vui-spacer');
      if (this.design) el.classList.add('vui-spacer-design');
    },
  });

  // ---------------------------------------------------------------------------
  // File input (ui-file-input)
  // ---------------------------------------------------------------------------

  W('fileinput', {
    title: 'File input',
    category: 'Controls',
    icon: ICON.fileinput,
    size: { w: 3, h: 1 },
    defaultEvent: 'file',
    outputs: ['value'],
    props: [
      TXT('label', 'Label', 'Choose a file'),
      TXT('icon', 'Icon (a character or emoji)', '📎'),
      TXT('accept', 'File types (e.g. .csv,.json or image/*)', ''),
      BOOL('multiple', 'More than one file (one file event each)', false),
      SEL('readAs', 'Give the script the file as', [{ value: 'text', label: 'text' }, { value: 'arraybuffer', label: 'bytes (ArrayBuffer)' }, { value: 'dataurl', label: 'data URL' }, { value: 'none', label: 'name only' }], 'text'),
      NUM('maxSize', 'Largest file (MB)', 5),
    ],
    events: ['file', 'error'],
    create(el) {
      const p = this.props;
      el.classList.add('vui-file');
      const lab = U.el('label', 'vui-btn vui-btn-tonal vui-file-btn', el);
      lab.innerHTML = (p.icon ? '<span class="vui-btn-icon">' + U.esc(p.icon) + '</span>' : '') + '<span>' + U.esc(p.label) + '</span>';
      const i = U.el('input', '', lab);
      i.type = 'file';
      i.accept = p.accept || '';
      i.multiple = !!p.multiple;
      i.disabled = p.enabled === false || this.design;
      const name = (this.state.name = U.el('span', 'vui-file-name', el));
      name.textContent = this.value ? String(this.value) : '';
      i.onchange = () => {
        const files = Array.from(i.files || []);
        const max = U.num(p.maxSize, 5) * 1024 * 1024;
        for (const f of files) {
          const info = { name: f.name, type: f.type, size: f.size };
          if (max > 0 && f.size > max) {
            this.fire('error', Object.assign({ message: 'The file is larger than ' + p.maxSize + ' MB' }, info));
            continue;
          }
          const done = (data) => {
            this.setValue(f.name, { user: true });
            this.fire('file', Object.assign({ value: data, data, file: info }, info));
          };
          if (p.readAs === 'none') {
            done(null);
            continue;
          }
          const r = new FileReader();
          r.onload = () => done(r.result);
          r.onerror = () => this.fire('error', Object.assign({ message: String(r.error) }, info));
          if (p.readAs === 'arraybuffer') r.readAsArrayBuffer(f);
          else if (p.readAs === 'dataurl') r.readAsDataURL(f);
          else r.readAsText(f);
        }
        name.textContent = files.map((f) => f.name).join(', ');
        i.value = '';
      };
    },
    value(v) {
      if (this.state.name) this.state.name.textContent = v == null ? '' : String(v);
    },
  });

  // ---------------------------------------------------------------------------
  // Audio (ui-audio): an audio player, or text to speech
  // ---------------------------------------------------------------------------

  W('audio', {
    title: 'Audio',
    category: 'Display',
    icon: ICON.audio,
    size: { w: 3, h: 1 },
    props: [
      SEL('mode', 'Mode', [{ value: 'player', label: 'audio player' }, { value: 'tts', label: 'text to speech' }], 'tts'),
      TXT('src', 'Sound URL (player)', ''),
      BOOL('autoplay', 'Play when the source is set (player)', true),
      BOOL('loop', 'Loop (player)', false),
      BOOL('muted', 'Muted (player)', false),
      BOOL('controls', 'Show the player', true),
      AREA('text', 'Text to say (speech)', '${value}', 'General', '${value}, ${unit} and ${time} are replaced by the data'),
      SEL('speakOn', 'Say it', [{ value: 'every', label: 'on every value' }, { value: 'change', label: 'when the value changes' }, { value: 'never', label: 'only from a script (speak)' }], 'change'),
      TXT('voice', 'Voice (name or number; empty: the browser default)', ''),
      TXT('lang', 'Language (e.g. en-GB, sv-SE)', ''),
      NUM('rate', 'Rate (0.1 - 10)', 1),
      NUM('pitch', 'Pitch (0 - 2)', 1),
      NUM('volume', 'Volume (0 - 1)', 1),
      source('source', 'Data: a sound URL (player) or what to say (speech)'),
    ],
    events: ['play', 'ended', 'spoken'],
    actions: {
      // play([url]), pause(), stop(), speak(text or {text, voice, rate, pitch, volume, lang})
      play(url) {
        const a = this.state.a;
        if (!a) return;
        if (url) a.src = url;
        return a.play().catch(() => {});
      },
      pause() {
        if (this.state.a) this.state.a.pause();
      },
      stop() {
        if (this.state.a) {
          this.state.a.pause();
          this.state.a.currentTime = 0;
        }
        if (global.speechSynthesis) global.speechSynthesis.cancel();
      },
      speak(what) {
        this.def.say.call(this, what);
      },
    },
    create(el) {
      const p = this.props;
      el.classList.add('vui-audio');
      if (p.mode === 'player') {
        const a = (this.state.a = U.el('audio', '', el));
        a.controls = p.controls !== false;
        a.loop = !!p.loop;
        a.muted = !!p.muted;
        a.preload = 'none';
        if (p.src) a.src = p.src;
        a.onplay = () => this.fire('play', {});
        a.onended = () => this.fire('ended', {});
        if (!a.controls) U.el('span', 'vui-audio-label', el).textContent = '🔊';
      } else {
        // Browsers speak only after a click on the page; the button gives one and tests the voice
        const b = U.el('button', 'vui-btn vui-btn-tonal vui-audio-test', el);
        b.type = 'button';
        b.textContent = '🔊 Speech';
        b.title = 'Say the text now';
        b.onclick = () => {
          if (!this.design) this.def.say.call(this, U.template(p.text, { value: U.fmt(this.value), time: new Date().toLocaleTimeString() }) || 'Speech is on');
        };
        if (!global.speechSynthesis) b.disabled = true;
      }
    },
    input(v, meta) {
      const p = this.props;
      const prev = this.value;
      this.value = v;
      this.meta = meta || {};
      if (p.mode === 'player') {
        if (typeof v === 'string' && v && this.state.a) {
          this.state.a.src = v;
          if (p.autoplay) this.state.a.play().catch(() => {});
        }
        return;
      }
      if (p.speakOn === 'never' || (p.speakOn === 'change' && prev !== undefined && String(prev) === String(v))) return;
      this.def.say.call(this, U.template(p.text, { value: U.fmt(v), unit: this.meta.unitText || '', time: new Date().toLocaleTimeString() }));
    },
    say(what) {
      const ss = global.speechSynthesis;
      if (!ss || !global.SpeechSynthesisUtterance) return;
      const p = this.props;
      const o = what && typeof what === 'object' ? what : { text: String(what == null ? '' : what) };
      if (!o.text) return;
      const u = new global.SpeechSynthesisUtterance(o.text);
      const voices = ss.getVoices();
      const want = o.voice !== undefined ? o.voice : p.voice;
      if (want !== '' && want != null) {
        const n = Number(want);
        u.voice = Number.isInteger(n) && voices[n] ? voices[n] : voices.find((x) => x.name === want) || null;
      }
      if (o.lang || p.lang) u.lang = o.lang || p.lang;
      u.rate = U.clamp(U.num(o.rate, U.num(p.rate, 1)), 0.1, 10);
      u.pitch = U.clamp(U.num(o.pitch, U.num(p.pitch, 1)), 0, 2);
      u.volume = U.clamp(U.num(o.volume, U.num(p.volume, 1)), 0, 1);
      u.onend = () => this.fire('spoken', { text: o.text });
      ss.speak(u);
    },
    destroy() {
      if (this.state.a) this.state.a.pause();
    },
  });

  // ---------------------------------------------------------------------------
  // Pie and doughnut (ui-chart types pie and doughnut)
  // ---------------------------------------------------------------------------

  W('pie', {
    title: 'Pie chart',
    category: 'Display',
    icon: ICON.pie,
    size: { w: 4, h: 5 },
    props: [
      TXT('label', 'Label', ''),
      SEL('kind', 'Type', ['pie', 'doughnut'], 'doughnut'),
      SEL('showValues', 'Values on the slices', ['none', 'value', 'percent'], 'percent'),
      BOOL('legend', 'Legend', true),
      TXT('unit', 'Unit', 'kWh'),
      NUM('decimals', 'Decimals', 1),
      TXT('center', 'Text in the middle (doughnut)', '${total}', 'General'),
      SERIES([
        { label: 'Heating', color: '#f2495c', source: null },
        { label: 'Water', color: '#5794f2', source: null },
        { label: 'Car', color: '#73bf69', source: null },
        { label: 'Other', color: '#b877d9', source: null },
      ]),
    ],
    events: ['data'],
    actions: {
      // set(index, value)
      set(i, v) {
        const s = this.state;
        if (!s.vals) return;
        s.vals[i] = Number(v);
        this.app.queue(this);
      },
    },
    create(el) {
      const p = this.props;
      el.classList.add('vui-pie');
      const n = (p.series || []).length;
      if (!this.state.vals || this.state.vals.length !== n) this.state.vals = (p.series || []).map((sr, i) => (this.design ? [40, 25, 20, 15, 10, 8][i % 6] : undefined));
      if (p.label) U.el('div', 'vui-chart-label', el).textContent = p.label;
      const row = U.el('div', 'vui-pie-row', el);
      this.state.svg = U.el('div', 'vui-pie-svg', row);
      this.state.legend = p.legend ? U.el('div', 'vui-pie-legend', row) : null;
      this.def.flush.call(this);
    },
    start() {
      (this.props.series || []).forEach((sr, i) => {
        if (sr && sr.source)
          this.unsubs.push(
            this.app.subscribe(sr.source, (v) => {
              this.state.vals[i] = Number(v);
              this.app.queue(this);
              this.fire('data', { value: v, index: i });
            }, this)
          );
      });
    },
    flush() {
      const p = this.props;
      const s = this.state;
      if (!s.svg) return;
      const series = p.series || [];
      const vals = s.vals.map((v) => (Number.isFinite(v) && v > 0 ? v : 0));
      const total = vals.reduce((a, b) => a + b, 0);
      const dec = U.int(p.decimals, 1);
      const unit = p.unit ? ' ' + p.unit : '';
      const r = 48;
      const inner = p.kind === 'doughnut' ? 28 : 0;
      let a = -Math.PI / 2;
      let body = '';
      const pt = (ang, rr) => [60 + rr * Math.cos(ang), 60 + rr * Math.sin(ang)];
      vals.forEach((v, i) => {
        if (!total || !v) return;
        const sweep = (v / total) * Math.PI * 2;
        const color = U.esc(series[i].color || PALETTE[i % PALETTE.length]);
        const a1 = a + Math.min(sweep, Math.PI * 2 - 1e-4);
        const big = sweep > Math.PI ? 1 : 0;
        const [x0, y0] = pt(a, r);
        const [x1, y1] = pt(a1, r);
        let d = 'M' + x0.toFixed(2) + ' ' + y0.toFixed(2) + 'A' + r + ' ' + r + ' 0 ' + big + ' 1 ' + x1.toFixed(2) + ' ' + y1.toFixed(2);
        if (inner) {
          const [x2, y2] = pt(a1, inner);
          const [x3, y3] = pt(a, inner);
          d += 'L' + x2.toFixed(2) + ' ' + y2.toFixed(2) + 'A' + inner + ' ' + inner + ' 0 ' + big + ' 0 ' + x3.toFixed(2) + ' ' + y3.toFixed(2) + 'Z';
        } else d += 'L60 60Z';
        body += '<path d="' + d + '" fill="' + color + '"><title>' + U.esc(series[i].label) + ': ' + v.toFixed(dec) + U.esc(unit) + '</title></path>';
        if (p.showValues !== 'none' && sweep > 0.3) {
          const [tx, ty] = pt(a + sweep / 2, inner ? (r + inner) / 2 : r * 0.62);
          const t = p.showValues === 'percent' ? Math.round((v / total) * 100) + '%' : v.toFixed(dec);
          body += '<text x="' + tx.toFixed(1) + '" y="' + (ty + 3).toFixed(1) + '" text-anchor="middle" class="vui-pie-val">' + U.esc(t) + '</text>';
        }
        a += sweep;
      });
      if (!total)
        body = inner
          ? '<circle cx="60" cy="60" r="' + (r + inner) / 2 + '" class="vui-pie-empty vui-pie-ring" stroke-width="' + (r - inner) + '"/>'
          : '<circle cx="60" cy="60" r="' + r + '" class="vui-pie-empty"/>';
      if (inner && p.center) body += '<text x="60" y="64" text-anchor="middle" class="vui-pie-center">' + U.esc(U.template(p.center, { total: total.toFixed(dec) + unit })) + '</text>';
      s.svg.innerHTML = '<svg viewBox="0 0 120 120" preserveAspectRatio="xMidYMid meet">' + body + '</svg>';
      if (s.legend)
        s.legend.innerHTML = series
          .map(
            (sr, i) =>
              '<div class="vui-pie-item"><span class="vui-pie-dot" style="background:' +
              U.esc(sr.color || PALETTE[i % PALETTE.length]) +
              '"></span><span class="vui-pie-name">' +
              U.esc(sr.label) +
              '</span><span class="vui-pie-num">' +
              (Number.isFinite(s.vals[i]) ? U.esc(s.vals[i].toFixed(dec) + unit) : '–') +
              '</span></div>'
          )
          .join('');
    },
  });
})(typeof window !== 'undefined' ? window : globalThis);
