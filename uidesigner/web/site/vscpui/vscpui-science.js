/*
  VSCP UI runtime: scientific widgets

  XY plot with curve fitting, histogram, spectrum (FFT), polar plot and
  wind rose, heat map (over time, or a matrix such as a thermal sensor),
  oscilloscope with trigger, and a scientific value with SI prefixes and
  statistics. They draw on a canvas with the helpers below, which custom
  widgets can use too (VscpUI.science).

  Load order: vscpui-core.js, vscpui-conn.js, vscpui-widgets.js, then this file.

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
  const NUM = (name, label, dflt, group) => ({ name, label, type: 'number', default: dflt, group: group || 'General' });
  const TXT = (name, label, dflt, group) => ({ name, label, type: 'text', default: dflt, group: group || 'General' });
  const BOOL = (name, label, dflt, group) => ({ name, label, type: 'bool', default: dflt, group: group || 'General' });
  const SEL = (name, label, options, dflt, group) => ({ name, label, type: 'select', options, default: dflt, group: group || 'General' });
  const COL = (name, label, dflt, group) => ({ name, label, type: 'color', default: dflt, group: group || 'General' });
  const SERIES = (dflt) => ({ name: 'series', label: 'Values', type: 'series', default: dflt, group: 'Data' });
  const NOTATIONS = [
    { value: 'si', label: 'SI prefix (4.70 kΩ)' },
    { value: 'engineering', label: 'engineering (470×10³)' },
    { value: 'scientific', label: 'scientific (4.70×10⁵)' },
    { value: 'fixed', label: 'fixed (decimals)' },
  ];

  const svg = (body) =>
    '<svg viewBox="0 0 24 24" width="24" height="24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">' +
    body +
    '</svg>';
  const ICON = {
    xyplot: svg('<path d="M4 4v16h16"/><circle cx="8" cy="15" r="1" fill="currentColor"/><circle cx="11" cy="12" r="1" fill="currentColor"/><circle cx="14" cy="10" r="1" fill="currentColor"/><circle cx="17" cy="7" r="1" fill="currentColor"/><path d="M6 17L19 6" opacity=".5"/>'),
    histogram: svg('<path d="M3 20h18"/><path d="M5 20v-5h3v5M8 20V9h3v11M11 20V5h3v15M14 20v-8h3v8M17 20v-3h2v3"/>'),
    spectrum: svg('<path d="M3 20h18"/><path d="M4 18l2-2 2 1 2-11 2 9 2-3 2 4 2-1 3 1"/>'),
    polar: svg('<circle cx="12" cy="12" r="9"/><circle cx="12" cy="12" r="5" opacity=".5"/><path d="M12 3v18M3 12h18" opacity=".5"/><path d="M12 12l5-6"/>'),
    heatmap: svg('<rect x="3" y="3" width="6" height="6" fill="currentColor" opacity=".3"/><rect x="9" y="3" width="6" height="6" fill="currentColor" opacity=".7"/><rect x="15" y="3" width="6" height="6" fill="currentColor"/><rect x="3" y="9" width="6" height="6" fill="currentColor" opacity=".6"/><rect x="9" y="9" width="6" height="6" fill="currentColor" opacity=".2"/><rect x="15" y="9" width="6" height="6" fill="currentColor" opacity=".5"/><rect x="3" y="15" width="18" height="6" fill="currentColor" opacity=".4"/>'),
    scope: svg('<rect x="2" y="4" width="20" height="16" rx="2"/><path d="M5 14c2 0 2-6 4-6s2 8 4 8 2-6 4-6 1 4 2 4"/>'),
    scivalue: svg('<rect x="2" y="5" width="20" height="14" rx="2"/><path d="M6 14l2-4 2 4M7 13h2M13 10v4M15 12h3M14 10l-1 2 1 2" /><path d="M18 9.5v-1.5" opacity=".6"/>'),
  };
  VscpUI.icons = Object.assign(VscpUI.icons || {}, ICON);

  // ---------------------------------------------------------------------------
  // Maths
  // ---------------------------------------------------------------------------

  // Least squares polynomial of a degree: coefficients [c0, c1, ...]
  function polyfit(xs, ys, deg) {
    const n = deg + 1;
    const A = Array.from({ length: n }, () => new Array(n + 1).fill(0));
    for (let k = 0; k < xs.length; k++) {
      const p = [1];
      for (let i = 1; i <= 2 * deg; i++) p.push(p[i - 1] * xs[k]);
      for (let r = 0; r < n; r++) {
        for (let c = 0; c < n; c++) A[r][c] += p[r + c];
        A[r][n] += p[r] * ys[k];
      }
    }
    // Gaussian elimination with partial pivoting
    for (let c = 0; c < n; c++) {
      let best = c;
      for (let r = c + 1; r < n; r++) if (Math.abs(A[r][c]) > Math.abs(A[best][c])) best = r;
      [A[c], A[best]] = [A[best], A[c]];
      if (Math.abs(A[c][c]) < 1e-300) return null;
      for (let r = 0; r < n; r++) {
        if (r === c) continue;
        const f = A[r][c] / A[c][c];
        for (let k = c; k <= n; k++) A[r][k] -= f * A[c][k];
      }
    }
    return A.map((row, i) => row[n] / row[i]);
  }

  // Fit a model to points: {f(x), coef, r2, text} or null. Models: linear,
  // quadratic, cubic, exponential (y = a·e^bx), logarithmic (y = a + b·ln x),
  // power (y = a·x^b)
  function fit(model, xs, ys) {
    let X = xs;
    let Y = ys;
    const keep = (fx, fy) => {
      const px = [];
      const py = [];
      for (let i = 0; i < xs.length; i++) if (fx(xs[i]) && fy(ys[i])) (px.push(xs[i]), py.push(ys[i]));
      return [px, py];
    };
    const pos = (v) => v > 0;
    const any = () => true;
    let f;
    let coef;
    let text;
    // Plain numbers from 0.001 to 99999, else scientific
    const g = (v) => (v === 0 || (Math.abs(v) >= 1e-3 && Math.abs(v) < 1e5) ? String(Number(v.toPrecision(4))) : U.sci(v, 'scientific', 4));
    if (model === 'exponential') [X, Y] = keep(any, pos);
    else if (model === 'logarithmic') [X, Y] = keep(pos, any);
    else if (model === 'power') [X, Y] = keep(pos, pos);
    const deg = { linear: 1, quadratic: 2, cubic: 3 }[model];
    if (X.length < (deg || 1) + 1) return null;
    if (deg) {
      coef = polyfit(X, Y, deg);
      if (!coef) return null;
      f = (x) => coef.reduce((a, c, i) => a + c * Math.pow(x, i), 0);
      text = 'y = ' + coef.slice().reverse().map((c, k) => {
        const i = coef.length - 1 - k;
        const t = g(Math.abs(c)) + (i === 0 ? '' : i === 1 ? 'x' : 'x' + '⁰¹²³'[i]);
        return (k === 0 ? (c < 0 ? '−' : '') : c < 0 ? ' − ' : ' + ') + t;
      }).join('');
    } else if (model === 'exponential') {
      const c = polyfit(X, Y.map(Math.log), 1);
      if (!c) return null;
      coef = [Math.exp(c[0]), c[1]];
      f = (x) => coef[0] * Math.exp(coef[1] * x);
      text = 'y = ' + g(coef[0]) + '·e^(' + g(coef[1]) + 'x)';
    } else if (model === 'logarithmic') {
      const c = polyfit(X.map(Math.log), Y, 1);
      if (!c) return null;
      coef = c;
      f = (x) => coef[0] + coef[1] * Math.log(x);
      text = 'y = ' + g(coef[0]) + (coef[1] < 0 ? ' − ' : ' + ') + g(Math.abs(coef[1])) + '·ln x';
    } else if (model === 'power') {
      const c = polyfit(X.map(Math.log), Y.map(Math.log), 1);
      if (!c) return null;
      coef = [Math.exp(c[0]), c[1]];
      f = (x) => coef[0] * Math.pow(x, coef[1]);
      text = 'y = ' + g(coef[0]) + '·x^' + g(coef[1]);
    } else return null;
    // R² on the points the model could use
    const mean = Y.reduce((a, b) => a + b, 0) / Y.length;
    let ssr = 0;
    let sst = 0;
    for (let i = 0; i < X.length; i++) {
      ssr += (Y[i] - f(X[i])) ** 2;
      sst += (Y[i] - mean) ** 2;
    }
    return { f, coef, r2: sst > 0 ? 1 - ssr / sst : 1, text };
  }

  function stats(a) {
    const n = a.length;
    if (!n) return { n: 0 };
    let sum = 0;
    let min = Infinity;
    let max = -Infinity;
    for (const v of a) {
      sum += v;
      if (v < min) min = v;
      if (v > max) max = v;
    }
    const mean = sum / n;
    let sq = 0;
    for (const v of a) sq += (v - mean) ** 2;
    const s = a.slice().sort((x, y) => x - y);
    const q = (p) => {
      const i = (s.length - 1) * p;
      const lo = Math.floor(i);
      return s[lo] + (s[Math.min(lo + 1, s.length - 1)] - s[lo]) * (i - lo);
    };
    return { n, sum, min, max, mean, stddev: n > 1 ? Math.sqrt(sq / (n - 1)) : 0, median: q(0.5), q1: q(0.25), q3: q(0.75), rms: Math.sqrt(a.reduce((x, v) => x + v * v, 0) / n) };
  }

  // In-place radix-2 FFT of re/im arrays (length a power of two)
  function fft(re, im) {
    const n = re.length;
    for (let i = 1, j = 0; i < n; i++) {
      let bit = n >> 1;
      for (; j & bit; bit >>= 1) j ^= bit;
      j ^= bit;
      if (i < j) {
        [re[i], re[j]] = [re[j], re[i]];
        [im[i], im[j]] = [im[j], im[i]];
      }
    }
    for (let len = 2; len <= n; len <<= 1) {
      const ang = (-2 * Math.PI) / len;
      const wr = Math.cos(ang);
      const wi = Math.sin(ang);
      for (let i = 0; i < n; i += len) {
        let cr = 1;
        let ci = 0;
        for (let k = 0; k < len / 2; k++) {
          const ar = re[i + k + len / 2] * cr - im[i + k + len / 2] * ci;
          const ai = re[i + k + len / 2] * ci + im[i + k + len / 2] * cr;
          re[i + k + len / 2] = re[i + k] - ar;
          im[i + k + len / 2] = im[i + k] - ai;
          re[i + k] += ar;
          im[i + k] += ai;
          const t = cr * wr - ci * wi;
          ci = cr * wi + ci * wr;
          cr = t;
        }
      }
    }
  }

  const WINDOWS = {
    none: () => 1,
    hann: (i, n) => 0.5 - 0.5 * Math.cos((2 * Math.PI * i) / (n - 1)),
    hamming: (i, n) => 0.54 - 0.46 * Math.cos((2 * Math.PI * i) / (n - 1)),
    blackman: (i, n) => 0.42 - 0.5 * Math.cos((2 * Math.PI * i) / (n - 1)) + 0.08 * Math.cos((4 * Math.PI * i) / (n - 1)),
    'flat top': (i, n) => {
      const x = (2 * Math.PI * i) / (n - 1);
      return 0.21557895 - 0.41663158 * Math.cos(x) + 0.277263158 * Math.cos(2 * x) - 0.083578947 * Math.cos(3 * x) + 0.006947368 * Math.cos(4 * x);
    },
  };

  // The amplitude spectrum of samples taken at a rate (Hz):
  // {freq[], amp[], peak: {f, amp}}; amplitude in the unit of the samples
  function spectrum(samples, rate, windowName, removeDC) {
    const n = samples.length;
    const w = WINDOWS[windowName] || WINDOWS.hann;
    const mean = removeDC ? samples.reduce((a, b) => a + b, 0) / n : 0;
    const re = new Float64Array(n);
    const im = new Float64Array(n);
    let wsum = 0;
    for (let i = 0; i < n; i++) {
      const k = w(i, n);
      wsum += k;
      re[i] = (samples[i] - mean) * k;
    }
    fft(re, im);
    const half = n / 2;
    const freq = [];
    const amp = [];
    let peak = { f: 0, amp: -Infinity, i: 0 };
    for (let i = 0; i <= half; i++) {
      const a = (Math.hypot(re[i], im[i]) * (i === 0 || i === half ? 1 : 2)) / (wsum || 1);
      freq.push((i * rate) / n);
      amp.push(a);
      if (i > 0 && a > peak.amp) peak = { f: (i * rate) / n, amp: a, i };
    }
    // A better peak frequency from the bins around it (parabola)
    if (peak.i > 0 && peak.i < half) {
      const [a, b, c] = [amp[peak.i - 1], amp[peak.i], amp[peak.i + 1]];
      const d = a - 2 * b + c;
      if (d < 0) peak.f = ((peak.i + (0.5 * (a - c)) / d) * rate) / n;
    }
    return { freq, amp, peak };
  }

  // Ticks for an axis: about n round values between lo and hi
  function ticks(lo, hi, n) {
    if (!(hi > lo)) return [lo];
    const step0 = (hi - lo) / Math.max(1, n);
    const mag = Math.pow(10, Math.floor(Math.log10(step0)));
    const step = [1, 2, 2.5, 5, 10].map((m) => m * mag).find((s) => s >= step0) || 10 * mag;
    const out = [];
    for (let v = Math.ceil(lo / step) * step; v <= hi + step * 1e-9; v += step) out.push(Math.abs(v) < step * 1e-9 ? 0 : v);
    return out;
  }

  // Colour scales for heat maps: t from 0 to 1
  const SCALES = {
    viridis: ['#440154', '#3b528b', '#21918c', '#5ec962', '#fde725'],
    inferno: ['#000004', '#57106e', '#bc3754', '#f98e09', '#fcffa4'],
    'cool-warm': ['#3b4cc0', '#8db0fe', '#dddddd', '#f49a7b', '#b40426'],
    'green-red': ['#1a9850', '#91cf60', '#ffffbf', '#fc8d59', '#d73027'],
    grey: ['#111111', '#eeeeee'],
  };
  function scaleColor(name, t) {
    const s = (SCALES[name] || SCALES.viridis).map((h) => [1, 3, 5].map((i) => parseInt(h.slice(i, i + 2), 16)));
    t = U.clamp(Number.isFinite(t) ? t : 0, 0, 1) * (s.length - 1);
    const i = Math.min(Math.floor(t), s.length - 2);
    const f = t - i;
    return 'rgb(' + s[i].map((c, k) => Math.round(c + (s[i + 1][k] - c) * f)).join(',') + ')';
  }

  // ---------------------------------------------------------------------------
  // Canvas drawing
  // ---------------------------------------------------------------------------

  // A canvas that fills a box and is drawn again when the box changes size
  function canvasIn(w, box) {
    const c = U.el('canvas', 'vui-sci-canvas', box);
    w.state.canvas = c;
    if (w.state.ro) w.state.ro.disconnect();
    if (typeof ResizeObserver === 'function') {
      w.state.ro = new ResizeObserver(() => w.app.queue(w));
      w.state.ro.observe(box);
    }
    return c;
  }

  // Start drawing: {ctx, w, h, colors} in CSS pixels, or null when hidden
  function begin(w) {
    const c = w.state.canvas;
    if (!c || !c.parentNode) return null;
    const box = c.parentNode;
    const cw = Math.max(40, box.clientWidth);
    const ch = Math.max(40, box.clientHeight);
    const dpr = global.devicePixelRatio || 1;
    if (c.width !== Math.round(cw * dpr) || c.height !== Math.round(ch * dpr)) {
      c.width = Math.round(cw * dpr);
      c.height = Math.round(ch * dpr);
      c.style.width = cw + 'px';
      c.style.height = ch + 'px';
    }
    const ctx = c.getContext('2d');
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    ctx.clearRect(0, 0, cw, ch);
    const css = getComputedStyle(w.app.root);
    const v = (n, d) => css.getPropertyValue(n).trim() || d;
    return {
      ctx,
      w: cw,
      h: ch,
      colors: { text: v('--vui-text', '#222'), muted: v('--vui-muted', '#777'), grid: v('--vui-grid', 'rgba(128,128,128,.15)'), primary: v('--vui-primary', '#0b72b9'), accent: v('--vui-accent', '#ff9800'), surface: v('--vui-surface', '#fff') },
      font: v('--vui-font', 'sans-serif'),
    };
  }

  // Axes with grid and tick labels. o: {x0, x1, y0, y1, xLabel, yLabel,
  // xFmt, yFmt, logX, logY}. Returns {X(v), Y(v), left, right, top, bottom}
  function axes(g, o) {
    const { ctx, colors } = g;
    ctx.font = '11px ' + g.font;
    const tr = (v, log) => (log ? Math.log10(Math.max(v, 1e-300)) : v);
    // SI prefixes without trailing zeros after the point: 2.50 k -> 2.5 k, 100 stays 100
    const fx = o.xFmt || ((v) => U.sci(v, 'si', 3).replace(/(\.\d*?)0+(?=\D|$)/, '$1').replace(/\.(?=\D|$)/, ''));
    const fy = o.yFmt || fx;
    const yt = o.logY ? logTicks(o.y0, o.y1) : ticks(o.y0, o.y1, Math.max(2, Math.floor(g.h / 40)));
    const left = 8 + Math.max(...yt.map((v) => ctx.measureText(fy(v)).width), 10) + (o.yLabel ? 14 : 0);
    const right = g.w - 10;
    const top = 8;
    const bottom = g.h - 20 - (o.xLabel ? 13 : 0);
    const xt = o.logX ? logTicks(o.x0, o.x1) : ticks(o.x0, o.x1, Math.max(2, Math.floor((right - left) / 70)));
    const a0 = tr(o.x0, o.logX);
    const a1 = tr(o.x1, o.logX);
    const b0 = tr(o.y0, o.logY);
    const b1 = tr(o.y1, o.logY);
    const X = (v) => left + ((tr(v, o.logX) - a0) / (a1 - a0 || 1)) * (right - left);
    const Y = (v) => bottom - ((tr(v, o.logY) - b0) / (b1 - b0 || 1)) * (bottom - top);
    ctx.strokeStyle = colors.grid;
    ctx.lineWidth = 1;
    ctx.fillStyle = colors.muted;
    ctx.textAlign = 'right';
    ctx.textBaseline = 'middle';
    for (const v of yt) {
      const y = Math.round(Y(v)) + 0.5;
      if (y < top - 1 || y > bottom + 1) continue;
      ctx.beginPath();
      ctx.moveTo(left, y);
      ctx.lineTo(right, y);
      ctx.stroke();
      ctx.fillText(fy(v), left - 5, y);
    }
    ctx.textAlign = 'center';
    ctx.textBaseline = 'top';
    for (const v of xt) {
      const x = Math.round(X(v)) + 0.5;
      if (x < left - 1 || x > right + 1) continue;
      ctx.beginPath();
      ctx.moveTo(x, top);
      ctx.lineTo(x, bottom);
      ctx.stroke();
      ctx.fillText(fx(v), x, bottom + 4);
    }
    if (o.xLabel) ctx.fillText(o.xLabel, (left + right) / 2, g.h - 13);
    if (o.yLabel) {
      ctx.save();
      ctx.translate(9, (top + bottom) / 2);
      ctx.rotate(-Math.PI / 2);
      ctx.textBaseline = 'middle';
      ctx.fillText(o.yLabel, 0, 0);
      ctx.restore();
    }
    return { X, Y, left, right, top, bottom };
  }

  function logTicks(lo, hi) {
    const out = [];
    for (let e = Math.floor(Math.log10(Math.max(lo, 1e-300))); e <= Math.ceil(Math.log10(Math.max(hi, 1e-300))); e++) out.push(Math.pow(10, e));
    return out.filter((v) => v >= lo * 0.999 && v <= hi * 1.001);
  }

  // The range of values with a margin, unless fixed
  function range(vals, fixedLo, fixedHi, pad) {
    let lo = U.num(fixedLo, null);
    let hi = U.num(fixedHi, null);
    const f = vals.filter(Number.isFinite);
    const a = lo != null ? lo : f.length ? Math.min(...f) : 0;
    const b = hi != null ? hi : f.length ? Math.max(...f) : 1;
    if (a === b) return [a - 1, b + 1];
    const m = (b - a) * (pad == null ? 0.06 : pad);
    return [lo != null ? a : a - m, hi != null ? b : b + m];
  }

  function message(g, text) {
    g.ctx.fillStyle = g.colors.muted;
    g.ctx.font = '12px ' + g.font;
    g.ctx.textAlign = 'center';
    g.ctx.textBaseline = 'middle';
    g.ctx.fillText(text, g.w / 2, g.h / 2);
  }

  // A box for the plot, with a label and a line of text under it
  function frame(w, el, cls) {
    el.classList.add('vui-sci', cls);
    if (w.props.label) U.el('div', 'vui-chart-label', el).textContent = w.props.label;
    const box = U.el('div', 'vui-sci-box', el);
    w.state.info = U.el('div', 'vui-sci-info', el);
    canvasIn(w, box);
  }

  function cleanup() {
    if (this.state.ro) this.state.ro.disconnect();
    this.state.ro = null;
  }

  VscpUI.science = { polyfit, fit, stats, fft, spectrum, ticks, scaleColor, canvasIn, begin, axes, range, WINDOWS, SCALES };

  const num = (v) => (typeof v === 'number' ? v : Number(v));

  // ---------------------------------------------------------------------------
  // XY plot
  // ---------------------------------------------------------------------------

  W('xyplot', {
    title: 'XY plot',
    category: 'Science',
    icon: ICON.xyplot,
    size: { w: 6, h: 6 },
    outputs: ['slope', 'intercept', 'r2', 'count'],
    props: [
      TXT('label', 'Label', ''),
      source('xSource', 'X data'),
      source('ySource', 'Y data (a point with the last X for each Y)'),
      NUM('maxPoints', 'Most points kept', 500, 'Data'),
      SEL('fit', 'Curve fit', ['none', 'linear', 'quadratic', 'cubic', 'exponential', 'logarithmic', 'power'], 'linear'),
      BOOL('showEquation', 'Show the equation and R²', true),
      BOOL('connect', 'Lines between the points', false),
      TXT('xLabel', 'X axis label', 'X', 'Axes'),
      TXT('yLabel', 'Y axis label', 'Y', 'Axes'),
      NUM('xMin', 'X minimum (empty: automatic)', '', 'Axes'),
      NUM('xMax', 'X maximum', '', 'Axes'),
      NUM('yMin', 'Y minimum', '', 'Axes'),
      NUM('yMax', 'Y maximum', '', 'Axes'),
      BOOL('logX', 'Logarithmic X', false, 'Axes'),
      BOOL('logY', 'Logarithmic Y', false, 'Axes'),
      NUM('pointRadius', 'Point radius (px)', 3, 'Appearance'),
      COL('pointColor', 'Point colour', '', 'Appearance'),
      COL('fitColor', 'Fit colour', '', 'Appearance'),
      BOOL('fade', 'Older points fainter', true, 'Appearance'),
    ],
    actions: {
      // add(x, y), clear(), points()
      add(x, y) {
        this.def.addPoint.call(this, num(x), num(y));
      },
      clear() {
        this.state.pts = [];
        this.app.queue(this);
      },
      points() {
        return (this.state.pts || []).map((p) => p.slice());
      },
    },
    addPoint(x, y) {
      if (!Number.isFinite(x) || !Number.isFinite(y)) return;
      const s = this.state;
      (s.pts = s.pts || []).push([x, y]);
      const max = Math.max(2, U.int(this.props.maxPoints, 500));
      if (s.pts.length > max) s.pts.splice(0, s.pts.length - max);
      this.app.queue(this);
    },
    input(v, meta) {
      const n = num(v);
      if (meta.source === 'xSource') {
        this.state.x = n;
        return;
      }
      this.value = n;
      if (this.state.x !== undefined) this.def.addPoint.call(this, this.state.x, n);
    },
    create(el) {
      frame(this, el, 'vui-xyplot');
      if (!this.state.pts) {
        this.state.pts = [];
        if (this.design) for (let i = 0; i < 40; i++) this.state.pts.push([i, 3 + 0.8 * i + Math.sin(i * 1.7) * 3]);
      }
      this.app.queue(this);
    },
    flush() {
      const p = this.props;
      const g = begin(this);
      if (!g) return;
      const pts = this.state.pts.filter((q) => (!p.logX || q[0] > 0) && (!p.logY || q[1] > 0));
      if (!pts.length) {
        message(g, 'No data');
        this.state.info.textContent = '';
        return;
      }
      const xs = pts.map((q) => q[0]);
      const ys = pts.map((q) => q[1]);
      const [x0, x1] = range(xs, p.xMin, p.xMax);
      const [y0, y1] = range(ys, p.yMin, p.yMax, 0.1);
      const A = axes(g, { x0: p.logX ? Math.max(x0, Math.min(...xs) / 1.2) : x0, x1, y0: p.logY ? Math.max(y0, Math.min(...ys) / 1.2) : y0, y1, xLabel: p.xLabel, yLabel: p.yLabel, logX: p.logX, logY: p.logY });
      const ctx = g.ctx;
      ctx.save();
      ctx.beginPath();
      ctx.rect(A.left, A.top, A.right - A.left, A.bottom - A.top);
      ctx.clip();
      const color = p.pointColor || g.colors.primary;
      if (p.connect) {
        ctx.strokeStyle = color;
        ctx.globalAlpha = 0.5;
        ctx.lineWidth = 1.2;
        ctx.beginPath();
        pts.forEach((q, i) => (i ? ctx.lineTo(A.X(q[0]), A.Y(q[1])) : ctx.moveTo(A.X(q[0]), A.Y(q[1]))));
        ctx.stroke();
      }
      const r = U.clamp(U.num(p.pointRadius, 3), 1, 12);
      ctx.fillStyle = color;
      pts.forEach((q, i) => {
        ctx.globalAlpha = p.fade ? 0.25 + 0.75 * ((i + 1) / pts.length) : 0.85;
        ctx.beginPath();
        ctx.arc(A.X(q[0]), A.Y(q[1]), r, 0, Math.PI * 2);
        ctx.fill();
      });
      ctx.globalAlpha = 1;
      let info = 'n = ' + pts.length;
      const F = p.fit && p.fit !== 'none' ? fit(p.fit, xs, ys) : null;
      if (F) {
        ctx.strokeStyle = p.fitColor || g.colors.accent;
        ctx.lineWidth = 2;
        ctx.beginPath();
        const steps = 120;
        let first = true;
        const lo = p.logX ? Math.log10(Math.max(Math.min(...xs) / 1.2, 1e-300)) : x0;
        const hi = p.logX ? Math.log10(x1) : x1;
        for (let k = 0; k <= steps; k++) {
          const t = lo + ((hi - lo) * k) / steps;
          const x = p.logX ? Math.pow(10, t) : t;
          const y = F.f(x);
          if (!Number.isFinite(y) || (p.logY && y <= 0)) {
            first = true;
            continue;
          }
          const px = A.X(x);
          const py = U.clamp(A.Y(y), -1e4, 1e4);
          if (first) ctx.moveTo(px, py);
          else ctx.lineTo(px, py);
          first = false;
        }
        ctx.stroke();
        if (p.showEquation) info += '   ' + F.text + '   R² = ' + F.r2.toFixed(4);
        const lin = p.fit === 'linear' ? F.coef : polyfit(xs, ys, 1);
        if (lin) {
          this.output('slope', lin[1]);
          this.output('intercept', lin[0]);
        }
        this.output('r2', F.r2);
      }
      ctx.restore();
      this.output('count', pts.length);
      this.state.info.textContent = info;
    },
    destroy: cleanup,
  });

  // ---------------------------------------------------------------------------
  // Histogram
  // ---------------------------------------------------------------------------

  W('histogram', {
    title: 'Histogram',
    category: 'Science',
    icon: ICON.histogram,
    size: { w: 6, h: 5 },
    outputs: ['count', 'mean', 'stddev', 'median', 'min', 'max'],
    props: [
      TXT('label', 'Label', ''),
      SEL('mode', 'X axis', [{ value: 'bins', label: 'bins (numbers)' }, { value: 'categorical', label: 'categorical (each value)' }], 'bins'),
      NUM('bins', 'Bins', 20),
      NUM('min', 'Lowest bin starts at (empty: from the data)', ''),
      NUM('max', 'Highest bin ends at', ''),
      NUM('samples', 'Samples kept', 1000, 'Data'),
      NUM('seconds', 'Or the last seconds (0: no limit)', 0, 'Data'),
      TXT('unit', 'Unit', ''),
      BOOL('showStats', 'Show the statistics', true),
      BOOL('normal', 'Normal curve over the bars', true),
      BOOL('cumulative', 'Cumulative', false),
      BOOL('percent', 'Y axis in percent', false),
      COL('barColor', 'Bar colour', '', 'Appearance'),
      source(),
    ],
    actions: {
      add(v) {
        this.def.input.call(this, v, {});
      },
      clear() {
        this.state.list = [];
        this.app.queue(this);
      },
    },
    input(v) {
      const s = this.state;
      const cat = this.props.mode === 'categorical';
      const n = num(v);
      if (!cat && !Number.isFinite(n)) return;
      const now = Date.now();
      (s.list = s.list || []).push([now, cat ? String(v) : n]);
      const max = Math.max(1, U.int(this.props.samples, 1000));
      const secs = U.num(this.props.seconds, 0);
      while (s.list.length > max || (secs > 0 && s.list.length && s.list[0][0] < now - secs * 1000)) s.list.shift();
      this.value = v;
      this.app.queue(this);
    },
    create(el) {
      frame(this, el, 'vui-histogram');
      if (!this.state.list) {
        this.state.list = [];
        if (this.design) {
          for (let i = 0; i < 600; i++) {
            const g = Math.sqrt(-2 * Math.log(Math.random() + 1e-12)) * Math.cos(2 * Math.PI * Math.random());
            this.state.list.push([0, this.props.mode === 'categorical' ? ['A', 'B', 'C', 'D'][Math.floor(Math.random() * 4)] : 21 + g * 1.5]);
          }
        }
      }
      this.app.queue(this);
    },
    flush() {
      const p = this.props;
      const g = begin(this);
      if (!g) return;
      const ctx = g.ctx;
      const vals = this.state.list.map((x) => x[1]);
      if (!vals.length) {
        message(g, 'No data');
        this.state.info.textContent = '';
        return;
      }
      const color = p.barColor || g.colors.primary;
      let labels;
      let counts;
      let edges = null;
      if (p.mode === 'categorical') {
        const m = new Map();
        for (const v of vals) m.set(v, (m.get(v) || 0) + 1);
        labels = Array.from(m.keys()).sort((a, b) => (Number.isFinite(Number(a)) && Number.isFinite(Number(b)) ? a - b : String(a).localeCompare(String(b))));
        counts = labels.map((l) => m.get(l));
      } else {
        const nb = U.clamp(U.int(p.bins, 20), 1, 500);
        const st = stats(vals);
        let lo = U.num(p.min, st.min);
        let hi = U.num(p.max, st.max);
        if (hi <= lo) hi = lo + 1;
        counts = new Array(nb).fill(0);
        for (const v of vals) {
          if (v < lo || v > hi) continue;
          counts[Math.min(nb - 1, Math.floor(((v - lo) / (hi - lo)) * nb))]++;
        }
        edges = Array.from({ length: nb + 1 }, (_, i) => lo + ((hi - lo) * i) / nb);
        for (const [k, v] of Object.entries({ count: st.n, mean: st.mean, stddev: st.stddev, median: st.median, min: st.min, max: st.max })) this.output(k, v);
        if (p.showStats)
          this.state.info.textContent =
            'n = ' + st.n + '   x̄ = ' + U.sci(st.mean, 'si', 4, p.unit) + '   σ = ' + U.sci(st.stddev, 'si', 3, p.unit) + '   median ' + U.sci(st.median, 'si', 4) + '   ' + U.sci(st.min, 'si', 4) + ' … ' + U.sci(st.max, 'si', 4, p.unit);
        else this.state.info.textContent = '';
      }
      if (p.cumulative) for (let i = 1; i < counts.length; i++) counts[i] += counts[i - 1];
      const total = vals.length;
      const yv = (c) => (p.percent ? (c / total) * 100 : c);
      let top = Math.max(...counts.map(yv));
      if (edges && p.normal && !p.cumulative) {
        // Room for the top of the normal curve too
        const st = stats(vals);
        if (st.stddev > 0) top = Math.max(top, yv((total * (edges[1] - edges[0])) / (st.stddev * Math.sqrt(2 * Math.PI))));
      }
      const ymax = top * 1.1 || 1;
      const yFmt = (v) => (p.percent ? Math.round(v) + '%' : String(Math.round(v * 100) / 100));
      if (edges) {
        const A = axes(g, { x0: edges[0], x1: edges[edges.length - 1], y0: 0, y1: ymax, xLabel: p.unit, yFmt });
        ctx.fillStyle = color;
        counts.forEach((c, i) => {
          const x0 = A.X(edges[i]);
          const x1 = A.X(edges[i + 1]);
          ctx.globalAlpha = 0.85;
          ctx.fillRect(x0 + 0.5, A.Y(yv(c)), Math.max(1, x1 - x0 - 1), A.bottom - A.Y(yv(c)));
        });
        ctx.globalAlpha = 1;
        ctx.save();
        ctx.beginPath();
        ctx.rect(A.left, A.top, A.right - A.left, A.bottom - A.top);
        ctx.clip();
        if (p.normal && !p.cumulative) {
          const st = stats(vals);
          if (st.stddev > 0) {
            const bw = edges[1] - edges[0];
            ctx.strokeStyle = g.colors.accent;
            ctx.lineWidth = 2;
            ctx.beginPath();
            for (let k = 0; k <= 100; k++) {
              const x = edges[0] + ((edges[edges.length - 1] - edges[0]) * k) / 100;
              const d = Math.exp(-0.5 * ((x - st.mean) / st.stddev) ** 2) / (st.stddev * Math.sqrt(2 * Math.PI));
              const y = A.Y(yv(d * total * bw));
              if (k) ctx.lineTo(A.X(x), y);
              else ctx.moveTo(A.X(x), y);
            }
            ctx.stroke();
          }
        }
        ctx.restore();
      } else {
        // Categories: one bar per value
        const A = axes(g, { x0: 0, x1: labels.length, y0: 0, y1: ymax, yFmt, xFmt: () => '' });
        ctx.fillStyle = color;
        ctx.textAlign = 'center';
        ctx.textBaseline = 'top';
        const bw = (A.right - A.left) / labels.length;
        labels.forEach((l, i) => {
          ctx.fillStyle = color;
          ctx.globalAlpha = 0.85;
          ctx.fillRect(A.left + i * bw + bw * 0.15, A.Y(yv(counts[i])), bw * 0.7, A.bottom - A.Y(yv(counts[i])));
          ctx.globalAlpha = 1;
          ctx.fillStyle = g.colors.muted;
          ctx.fillText(String(l).slice(0, 12), A.left + (i + 0.5) * bw, A.bottom + 4);
        });
        this.output('count', total);
        this.state.info.textContent = p.showStats ? 'n = ' + total + '   ' + labels.length + ' values' : '';
      }
    },
    destroy: cleanup,
  });

  // ---------------------------------------------------------------------------
  // Spectrum (FFT)
  // ---------------------------------------------------------------------------

  W('spectrum', {
    title: 'Spectrum (FFT)',
    category: 'Science',
    icon: ICON.spectrum,
    size: { w: 6, h: 5 },
    outputs: ['peak', 'peakAmplitude', 'rate'],
    props: [
      TXT('label', 'Label', ''),
      SEL('size', 'Samples (FFT size)', ['32', '64', '128', '256', '512', '1024', '2048', '4096'], '256'),
      NUM('rate', 'Sample rate (Hz; empty: from the times of the data)', ''),
      SEL('window', 'Window', ['hann', 'hamming', 'blackman', 'flat top', 'none'], 'hann'),
      SEL('scale', 'Amplitude', [{ value: 'linear', label: 'linear' }, { value: 'db', label: 'dB (20·log₁₀)' }], 'linear'),
      BOOL('removeDC', 'Remove the mean (DC)', true),
      NUM('average', 'Spectra averaged', 1),
      NUM('fMax', 'Highest frequency shown (Hz; empty: all)', ''),
      BOOL('logF', 'Logarithmic frequency axis', false),
      TXT('unit', 'Unit of the samples', ''),
      BOOL('markPeak', 'Mark the peak', true),
      COL('lineColor', 'Line colour', '', 'Appearance'),
      source(),
    ],
    actions: {
      // add(value, [time in ms]), clear()
      add(v, t) {
        this.def.input.call(this, v, { time: t });
      },
      clear() {
        this.state.buf = [];
        this.state.avg = null;
        this.app.queue(this);
      },
    },
    input(v, meta) {
      const n = num(v);
      if (!Number.isFinite(n)) return;
      const s = this.state;
      const N = U.int(this.props.size, 256);
      (s.buf = s.buf || []).push([meta && meta.time ? meta.time : performance.now() + (performance.timeOrigin || 0), n]);
      if (s.buf.length > N) s.buf.splice(0, s.buf.length - N);
      s.fresh = (s.fresh || 0) + 1;
      this.value = n;
      this.app.queue(this);
    },
    create(el) {
      frame(this, el, 'vui-spectrum');
      const s = this.state;
      if (!s.buf) {
        s.buf = [];
        if (this.design) {
          // 50 Hz and 120 Hz in noise at 1 kHz
          for (let i = 0; i < U.int(this.props.size, 256); i++) s.buf.push([i, Math.sin((2 * Math.PI * 50 * i) / 1000) + 0.4 * Math.sin((2 * Math.PI * 120 * i) / 1000) + 0.2 * (Math.random() - 0.5)]);
          s.designRate = 1000;
        }
      }
      s.avg = null;
      this.app.queue(this);
    },
    flush() {
      const p = this.props;
      const s = this.state;
      const g = begin(this);
      if (!g) return;
      const N = U.int(p.size, 256);
      if (s.buf.length < N) {
        message(g, 'Waiting for samples: ' + s.buf.length + ' of ' + N);
        s.info.textContent = '';
        return;
      }
      let rate = U.num(p.rate, null);
      if (!rate) rate = s.designRate || ((N - 1) * 1000) / (s.buf[N - 1][0] - s.buf[0][0] || 1);
      const sp = spectrum(s.buf.map((x) => x[1]), rate, p.window, p.removeDC !== false);
      // Average the new spectrum with the last ones
      const k = Math.max(1, U.int(p.average, 1));
      if (k > 1 && s.avg && s.avg.length === sp.amp.length && s.fresh) {
        for (let i = 0; i < sp.amp.length; i++) s.avg[i] += (sp.amp[i] - s.avg[i]) / k;
      } else s.avg = sp.amp.slice();
      s.fresh = 0;
      const amp = s.avg;
      const db = p.scale === 'db';
      const yv = (a) => (db ? 20 * Math.log10(Math.max(a, 1e-12)) : a);
      const fMax = Math.min(U.num(p.fMax, rate / 2), rate / 2);
      const f0 = p.logF ? sp.freq[1] : 0;
      const idx = sp.freq.map((f, i) => i).filter((i) => sp.freq[i] <= fMax && sp.freq[i] >= f0);
      const ys = idx.map((i) => yv(amp[i]));
      const peakDb = Math.max(...ys);
      const [y0, y1] = db ? [Math.max(Math.min(...ys), peakDb - 100), peakDb + 6] : [0, Math.max(...ys) * 1.1 || 1];
      const A = axes(g, { x0: f0, x1: fMax, y0, y1, xLabel: 'Hz', yLabel: db ? 'dB' + (p.unit ? ' re 1 ' + p.unit : '') : p.unit, logX: p.logF, yFmt: db ? (v) => Math.round(v) + '' : undefined });
      const ctx = g.ctx;
      ctx.save();
      ctx.beginPath();
      ctx.rect(A.left, A.top, A.right - A.left, A.bottom - A.top);
      ctx.clip();
      const color = p.lineColor || g.colors.primary;
      ctx.strokeStyle = color;
      ctx.lineWidth = 1.5;
      ctx.beginPath();
      idx.forEach((i, j) => (j ? ctx.lineTo(A.X(sp.freq[i]), A.Y(ys[j])) : ctx.moveTo(A.X(sp.freq[i]), A.Y(ys[j]))));
      ctx.stroke();
      ctx.lineTo(A.X(sp.freq[idx[idx.length - 1]]), A.bottom);
      ctx.lineTo(A.X(sp.freq[idx[0]]), A.bottom);
      ctx.closePath();
      ctx.globalAlpha = 0.15;
      ctx.fillStyle = color;
      ctx.fill();
      ctx.globalAlpha = 1;
      // The peak of the averaged spectrum
      let pi = 1;
      for (let i = 1; i < amp.length; i++) if (amp[i] > amp[pi]) pi = i;
      const peakF = pi === sp.peak.i ? sp.peak.f : sp.freq[pi];
      if (p.markPeak && peakF <= fMax) {
        ctx.fillStyle = g.colors.accent;
        ctx.beginPath();
        ctx.arc(A.X(Math.max(peakF, f0)), A.Y(yv(amp[pi])), 4, 0, Math.PI * 2);
        ctx.fill();
      }
      ctx.restore();
      this.output('peak', peakF);
      this.output('peakAmplitude', amp[pi]);
      this.output('rate', rate);
      s.info.textContent =
        'peak ' + U.sci(peakF, 'si', 4, 'Hz') + ' (' + (db ? yv(amp[pi]).toFixed(1) + ' dB' : U.sci(amp[pi], 'si', 3, p.unit)) + ')   fs = ' + U.sci(rate, 'si', 4, 'Hz') + '   Δf = ' + U.sci(rate / N, 'si', 3, 'Hz');
    },
    destroy: cleanup,
  });

  // ---------------------------------------------------------------------------
  // Polar plot and wind rose
  // ---------------------------------------------------------------------------

  W('polar', {
    title: 'Polar plot',
    category: 'Science',
    icon: ICON.polar,
    size: { w: 5, h: 6 },
    outputs: ['meanAngle'],
    props: [
      TXT('label', 'Label', ''),
      SEL('mode', 'Plot', [{ value: 'points', label: 'points' }, { value: 'line', label: 'line' }, { value: 'rose', label: 'rose (sectors)' }], 'rose'),
      source('angleSource', 'Angle data (e.g. wind direction)'),
      source('radiusSource', 'Radius data (e.g. wind speed; none: count the angles)'),
      SEL('angleUnit', 'Angle unit', ['degrees', 'radians'], 'degrees'),
      SEL('zero', 'Zero angle at', ['north', 'east'], 'north'),
      SEL('direction', 'Angles grow', ['clockwise', 'counterclockwise'], 'clockwise'),
      NUM('sectors', 'Sectors (rose)', 16),
      SEL('roseValue', 'Sector size (rose)', [{ value: 'count', label: 'share of the values (%)' }, { value: 'mean', label: 'mean radius' }, { value: 'max', label: 'largest radius' }], 'count'),
      NUM('maxPoints', 'Most values kept', 720, 'Data'),
      NUM('rMax', 'Largest radius (empty: from the data)', '', 'Axes'),
      TXT('unit', 'Radius unit', '', 'Axes'),
      BOOL('cardinal', 'N, E, S, W', true, 'Axes'),
      COL('plotColor', 'Colour', '', 'Appearance'),
    ],
    actions: {
      add(angle, r) {
        this.def.addPoint.call(this, num(angle), r === undefined ? 1 : num(r));
      },
      clear() {
        this.state.pts = [];
        this.app.queue(this);
      },
    },
    addPoint(a, r) {
      if (!Number.isFinite(a) || !Number.isFinite(r)) return;
      const s = this.state;
      (s.pts = s.pts || []).push([a, r]);
      const max = Math.max(1, U.int(this.props.maxPoints, 720));
      if (s.pts.length > max) s.pts.splice(0, s.pts.length - max);
      this.app.queue(this);
    },
    input(v, meta) {
      const n = num(v);
      if (meta.source === 'angleSource') {
        this.state.a = n;
        if (!this.props.radiusSource) this.def.addPoint.call(this, n, 1);
        return;
      }
      this.value = n;
      if (this.state.a !== undefined) this.def.addPoint.call(this, this.state.a, n);
    },
    create(el) {
      frame(this, el, 'vui-polar');
      if (!this.state.pts) {
        this.state.pts = [];
        if (this.design) for (let i = 0; i < 300; i++) this.state.pts.push([(230 + 60 * Math.sin(i) * Math.random() + 360) % 360, 2 + 6 * Math.random()]);
      }
      this.app.queue(this);
    },
    flush() {
      const p = this.props;
      const g = begin(this);
      if (!g) return;
      const ctx = g.ctx;
      const deg = p.angleUnit !== 'radians';
      const toRad = (a) => (deg ? (a * Math.PI) / 180 : a);
      const cw = p.direction !== 'counterclockwise';
      // Screen angle: 0 = right, clockwise in canvas
      const scr = (a) => (p.zero === 'east' ? 0 : -Math.PI / 2) + (cw ? 1 : -1) * toRad(a);
      const cx = g.w / 2;
      const cy = g.h / 2;
      const R = Math.max(10, Math.min(g.w, g.h) / 2 - (p.cardinal ? 18 : 8));
      const pts = this.state.pts;
      const color = p.plotColor || g.colors.primary;
      let values;
      let rmax;
      const ns = U.clamp(U.int(p.sectors, 16), 4, 72);
      if (p.mode === 'rose') {
        const full = deg ? 360 : 2 * Math.PI;
        const acc = Array.from({ length: ns }, () => []);
        for (const [a, r] of pts) acc[Math.floor((((((a % full) + full) % full) / full) * ns + 0.5) % ns)].push(r);
        values = acc.map((l) => (!l.length ? 0 : p.roseValue === 'mean' ? l.reduce((x, y) => x + y, 0) / l.length : p.roseValue === 'max' ? Math.max(...l) : (l.length / Math.max(1, pts.length)) * 100));
        rmax = U.num(p.rMax, Math.max(...values, 1e-9));
      } else rmax = U.num(p.rMax, Math.max(...pts.map((q) => q[1]), 1e-9));
      // Rings and spokes
      ctx.strokeStyle = g.colors.grid;
      ctx.fillStyle = g.colors.muted;
      ctx.lineWidth = 1;
      ctx.font = '10px ' + g.font;
      const rt = ticks(0, rmax, 4).filter((v) => v > 0);
      for (const v of rt) {
        ctx.beginPath();
        ctx.arc(cx, cy, (v / rmax) * R, 0, Math.PI * 2);
        ctx.stroke();
        // The ring values along a line between the spokes, clear of N, E, S, W
        const la = scr((deg ? 360 : 2 * Math.PI) / 16);
        ctx.textAlign = 'left';
        ctx.textBaseline = 'middle';
        ctx.fillText(U.fmt(v) + (p.mode === 'rose' && p.roseValue === 'count' ? '%' : ''), cx + (v / rmax) * R * Math.cos(la) + 2, cy + (v / rmax) * R * Math.sin(la));
      }
      for (let k = 0; k < 8; k++) {
        const a = scr((k * (deg ? 360 : 2 * Math.PI)) / 8);
        ctx.beginPath();
        ctx.moveTo(cx, cy);
        ctx.lineTo(cx + R * Math.cos(a), cy + R * Math.sin(a));
        ctx.stroke();
      }
      if (p.cardinal) {
        ctx.fillStyle = g.colors.text;
        ctx.font = '600 11px ' + g.font;
        ctx.textAlign = 'center';
        ctx.textBaseline = 'middle';
        ['N', 'E', 'S', 'W'].forEach((t, k) => {
          const a = scr((k * (deg ? 360 : 2 * Math.PI)) / 4);
          ctx.fillText(t, cx + (R + 10) * Math.cos(a), cy + (R + 10) * Math.sin(a));
        });
      }
      ctx.fillStyle = color;
      ctx.strokeStyle = color;
      if (p.mode === 'rose') {
        const half = Math.PI / ns;
        values.forEach((v, k) => {
          if (!v) return;
          const mid = scr((k * (deg ? 360 : 2 * Math.PI)) / ns);
          ctx.globalAlpha = 0.75;
          ctx.beginPath();
          ctx.moveTo(cx, cy);
          ctx.arc(cx, cy, (Math.min(v, rmax) / rmax) * R, mid - half * 0.9, mid + half * 0.9);
          ctx.closePath();
          ctx.fill();
        });
        ctx.globalAlpha = 1;
      } else {
        ctx.lineWidth = 1.5;
        if (p.mode === 'line') ctx.beginPath();
        pts.forEach(([a, r], i) => {
          const x = cx + (Math.min(r, rmax) / rmax) * R * Math.cos(scr(a));
          const y = cy + (Math.min(r, rmax) / rmax) * R * Math.sin(scr(a));
          if (p.mode === 'line') i ? ctx.lineTo(x, y) : ctx.moveTo(x, y);
          else {
            ctx.globalAlpha = 0.3 + 0.7 * ((i + 1) / pts.length);
            ctx.beginPath();
            ctx.arc(x, y, 2.5, 0, Math.PI * 2);
            ctx.fill();
          }
        });
        if (p.mode === 'line') ctx.stroke();
        ctx.globalAlpha = 1;
      }
      // The mean direction (vector mean of the angles)
      if (pts.length) {
        let sx = 0;
        let sy = 0;
        for (const [a, r] of pts) {
          const w = this.props.radiusSource ? r : 1;
          sx += w * Math.cos(toRad(a));
          sy += w * Math.sin(toRad(a));
        }
        let m = Math.atan2(sy, sx);
        if (m < 0) m += 2 * Math.PI;
        const mean = deg ? (m * 180) / Math.PI : m;
        this.output('meanAngle', mean);
        this.state.info.textContent = 'n = ' + pts.length + '   mean direction ' + (deg ? mean.toFixed(0) + '°' : mean.toFixed(3) + ' rad');
      } else this.state.info.textContent = 'No data';
    },
    destroy: cleanup,
  });

  // ---------------------------------------------------------------------------
  // Heat map
  // ---------------------------------------------------------------------------

  W('heatmap', {
    title: 'Heat map',
    category: 'Science',
    icon: ICON.heatmap,
    size: { w: 6, h: 5 },
    props: [
      TXT('label', 'Label', ''),
      SEL('mode', 'Data', [{ value: 'time', label: 'values over time (a row per value)' }, { value: 'matrix', label: 'a matrix (a list of numbers, e.g. a thermal sensor)' }], 'time'),
      NUM('bucket', 'Seconds per column (over time)', 60),
      NUM('columns', 'Columns (over time)', 60),
      NUM('matrixColumns', 'Columns of the matrix', 8),
      BOOL('interpolate', 'Smooth the matrix', false),
      NUM('min', 'Value at the bottom of the scale (empty: from the data)', ''),
      NUM('max', 'Value at the top of the scale', ''),
      SEL('palette', 'Colours', Object.keys(SCALES), 'viridis'),
      TXT('unit', 'Unit', ''),
      NUM('decimals', 'Decimals', 1),
      BOOL('showScale', 'Colour scale', true),
      BOOL('showValues', 'Values in the cells (when they fit)', false),
      SERIES([
        { label: 'Floor 1', color: '', source: null },
        { label: 'Floor 2', color: '', source: null },
        { label: 'Attic', color: '', source: null },
      ]),
      source('source', 'Matrix data (an expression giving a list of numbers)'),
    ],
    events: ['data'],
    actions: {
      // add(row, value, [time in ms]) over time; set([numbers]) for a matrix
      add(i, v, t) {
        this.def.addValue.call(this, i, num(v), t || Date.now());
      },
      set(list) {
        this.def.input.call(this, list, {});
      },
      clear() {
        this.state.cells = {};
        this.state.matrix = null;
        this.app.queue(this);
      },
    },
    addValue(i, v, t) {
      if (!Number.isFinite(v)) return;
      const s = this.state;
      const b = Math.floor(t / 1000 / Math.max(1, U.num(this.props.bucket, 60)));
      const key = i + ':' + b;
      const c = (s.cells[key] = s.cells[key] || [0, 0]);
      c[0] += v;
      c[1]++;
      this.app.queue(this);
    },
    input(v) {
      const list = Array.isArray(v) ? v.map(Number) : typeof v === 'string' ? v.split(/[\s,;]+/).filter(Boolean).map(Number) : null;
      if (list) {
        this.state.matrix = list;
        this.value = list;
        this.app.queue(this);
      }
    },
    start() {
      (this.props.series || []).forEach((sr, i) => {
        if (sr && sr.source)
          this.unsubs.push(
            this.app.subscribe(sr.source, (v, meta) => {
              this.def.addValue.call(this, i, num(v), (meta && meta.time) || Date.now());
              this.fire('data', { value: v, index: i });
            }, this)
          );
      });
    },
    create(el) {
      frame(this, el, 'vui-heatmap');
      const s = this.state;
      s.cells = s.cells || {};
      if (this.design && !Object.keys(s.cells).length && !s.matrix) {
        if (this.props.mode === 'matrix') {
          const n = U.clamp(U.int(this.props.matrixColumns, 8), 1, 256);
          s.matrix = Array.from({ length: n * n }, (_, k) => 22 + 8 * Math.exp(-(((k % n) - n * 0.6) ** 2 + (Math.floor(k / n) - n * 0.4) ** 2) / (n * 0.8)));
        } else {
          const b = Math.floor(Date.now() / 1000 / Math.max(1, U.num(this.props.bucket, 60)));
          (this.props.series || []).forEach((sr, i) => {
            for (let k = 0; k < U.int(this.props.columns, 60); k++) s.cells[i + ':' + (b - k)] = [18 + i * 2 + 3 * Math.sin(k / 6 + i), 1];
          });
        }
      }
      this.app.queue(this);
    },
    flush() {
      const p = this.props;
      const s = this.state;
      const g = begin(this);
      if (!g) return;
      const ctx = g.ctx;
      ctx.font = '11px ' + g.font;
      let grid; // rows of values (NaN = none)
      let rowLabels = [];
      if (p.mode === 'matrix') {
        const m = s.matrix || [];
        const nc = U.clamp(U.int(p.matrixColumns, 8), 1, 1024);
        grid = [];
        for (let r = 0; r * nc < m.length; r++) grid.push(m.slice(r * nc, r * nc + nc));
      } else {
        const nb = U.clamp(U.int(p.columns, 60), 1, 1000);
        const b1 = Math.floor(Date.now() / 1000 / Math.max(1, U.num(p.bucket, 60)));
        rowLabels = (p.series || []).map((sr) => sr.label || '');
        grid = rowLabels.map((_, i) => Array.from({ length: nb }, (_, k) => {
          const c = s.cells[i + ':' + (b1 - nb + 1 + k)];
          return c ? c[0] / c[1] : NaN;
        }));
        // Forget the cells that are no longer shown
        for (const key of Object.keys(s.cells)) if (Number(key.split(':')[1]) < b1 - nb) delete s.cells[key];
      }
      const flat = grid.flat().filter(Number.isFinite);
      if (!flat.length) {
        message(g, 'No data');
        s.info.textContent = '';
        return;
      }
      const lo = U.num(p.min, Math.min(...flat));
      let hi = U.num(p.max, Math.max(...flat));
      if (hi <= lo) hi = lo + 1;
      const t = (v) => (v - lo) / (hi - lo);
      const labW = rowLabels.length ? Math.max(...rowLabels.map((l) => ctx.measureText(l).width)) + 8 : 0;
      const scaleW = p.showScale ? 46 : 0;
      const left = labW + 2;
      const right = g.w - scaleW - 2;
      const top = 2;
      const bottom = g.h - (p.mode === 'time' ? 16 : 2);
      const rows = grid.length;
      const cols = Math.max(...grid.map((r) => r.length));
      const cwid = (right - left) / cols;
      const chei = (bottom - top) / rows;
      const dec = U.int(p.decimals, 1);
      if (p.mode === 'matrix' && p.interpolate && rows > 1 && cols > 1) {
        // Bilinear, drawn as 4 × 4 small cells per cell
        const at = (r, c) => {
          const v = grid[Math.min(rows - 1, Math.max(0, r))][Math.min(cols - 1, Math.max(0, c))];
          return Number.isFinite(v) ? v : lo;
        };
        const sub = 4;
        for (let r = 0; r < rows * sub; r++) {
          for (let c = 0; c < cols * sub; c++) {
            const fr = (r + 0.5) / sub - 0.5;
            const fc = (c + 0.5) / sub - 0.5;
            const r0 = Math.floor(fr);
            const c0 = Math.floor(fc);
            const dr = fr - r0;
            const dc = fc - c0;
            const v = at(r0, c0) * (1 - dr) * (1 - dc) + at(r0, c0 + 1) * (1 - dr) * dc + at(r0 + 1, c0) * dr * (1 - dc) + at(r0 + 1, c0 + 1) * dr * dc;
            ctx.fillStyle = scaleColor(p.palette, t(v));
            ctx.fillRect(left + (c * cwid) / sub, top + (r * chei) / sub, cwid / sub + 0.6, chei / sub + 0.6);
          }
        }
      } else {
        grid.forEach((row, r) =>
          row.forEach((v, c) => {
            if (!Number.isFinite(v)) return;
            ctx.fillStyle = scaleColor(p.palette, t(v));
            ctx.fillRect(left + c * cwid, top + r * chei, cwid + 0.5, chei + 0.5);
          })
        );
      }
      if (p.showValues) {
        const sample = U.fmt(hi, dec);
        if (ctx.measureText(sample).width + 4 < cwid && chei > 13) {
          ctx.textAlign = 'center';
          ctx.textBaseline = 'middle';
          grid.forEach((row, r) =>
            row.forEach((v, c) => {
              if (!Number.isFinite(v)) return;
              ctx.fillStyle = t(v) > 0.6 ? '#000' : '#fff';
              ctx.fillText(U.fmt(v, dec), left + (c + 0.5) * cwid, top + (r + 0.5) * chei);
            })
          );
        }
      }
      ctx.fillStyle = g.colors.muted;
      ctx.textAlign = 'right';
      ctx.textBaseline = 'middle';
      rowLabels.forEach((l, r) => ctx.fillText(l, left - 6, top + (r + 0.5) * chei));
      if (p.mode === 'time') {
        const secs = cols * Math.max(1, U.num(p.bucket, 60));
        ctx.textBaseline = 'top';
        ctx.textAlign = 'left';
        ctx.fillText('−' + (secs >= 7200 ? (secs / 3600).toFixed(0) + ' h' : (secs / 60).toFixed(0) + ' min'), left, bottom + 3);
        ctx.textAlign = 'right';
        ctx.fillText('now', right, bottom + 3);
      }
      if (p.showScale) {
        const x = g.w - scaleW + 6;
        for (let y = top; y < bottom; y++) {
          ctx.fillStyle = scaleColor(p.palette, 1 - (y - top) / (bottom - top));
          ctx.fillRect(x, y, 10, 1.5);
        }
        ctx.fillStyle = g.colors.muted;
        ctx.textAlign = 'left';
        ctx.textBaseline = 'top';
        ctx.fillText(U.fmt(hi, dec), x + 13, top);
        ctx.textBaseline = 'bottom';
        ctx.fillText(U.fmt(lo, dec), x + 13, bottom);
      }
      const st = stats(flat);
      s.info.textContent = U.fmt(st.min, dec) + ' … ' + U.fmt(st.max, dec) + (p.unit ? ' ' + p.unit : '') + '   mean ' + U.fmt(st.mean, dec) + (p.unit ? ' ' + p.unit : '');
    },
    destroy: cleanup,
  });

  // ---------------------------------------------------------------------------
  // Oscilloscope
  // ---------------------------------------------------------------------------

  W('scope', {
    title: 'Oscilloscope',
    category: 'Science',
    icon: ICON.scope,
    size: { w: 6, h: 5 },
    outputs: ['frequency', 'peakToPeak', 'mean', 'rms'],
    props: [
      TXT('label', 'Label', ''),
      NUM('points', 'Samples on the screen', 200),
      SEL('trigger', 'Trigger', [{ value: 'auto', label: 'auto (free run without a trigger)' }, { value: 'rising', label: 'rising edge' }, { value: 'falling', label: 'falling edge' }, { value: 'none', label: 'none (roll)' }], 'auto'),
      NUM('level', 'Trigger level (empty: the mean)', ''),
      SEL('sweep', 'Sweep', ['continuous', 'single'], 'continuous'),
      NUM('persistence', 'Old traces kept (faded)', 0),
      NUM('yMin', 'Y minimum (empty: automatic)', '', 'Axes'),
      NUM('yMax', 'Y maximum', '', 'Axes'),
      TXT('unit', 'Unit', '', 'Axes'),
      BOOL('measure', 'Measurements (frequency, Vpp, mean, RMS)', true),
      COL('lineColor', 'Trace colour', '#2ecc71', 'Appearance'),
      BOOL('dark', 'Dark screen', true, 'Appearance'),
      source(),
    ],
    actions: {
      // arm() for a single sweep, add(value, [time]), clear()
      arm() {
        this.state.armed = true;
        this.state.frozen = null;
        this.app.queue(this);
      },
      add(v, t) {
        this.def.input.call(this, v, { time: t });
      },
      clear() {
        this.state.buf = [];
        this.state.traces = [];
        this.state.frozen = null;
        this.app.queue(this);
      },
    },
    input(v, meta) {
      const n = num(v);
      if (!Number.isFinite(n)) return;
      const s = this.state;
      const N = Math.max(8, U.int(this.props.points, 200));
      (s.buf = s.buf || []).push([meta && meta.time ? meta.time : Date.now(), n]);
      if (s.buf.length > N * 4) s.buf.splice(0, s.buf.length - N * 4);
      this.value = n;
      this.app.queue(this);
    },
    create(el) {
      frame(this, el, 'vui-scope');
      if (this.props.dark) el.classList.add('vui-scope-dark');
      const s = this.state;
      s.traces = [];
      s.armed = this.props.sweep === 'single';
      if (!s.buf) {
        s.buf = [];
        if (this.design) for (let i = 0; i < 800; i++) s.buf.push([i * 2, Math.sin(i / 9) + 0.25 * Math.sin(i / 2.1) + 0.05 * Math.random()]);
      }
      this.app.queue(this);
    },
    // The samples to show: after the last trigger that has a full screen behind it
    pick() {
      const p = this.props;
      const buf = this.state.buf;
      const N = Math.max(8, U.int(p.points, 200));
      if (buf.length < 2) return null;
      if (p.trigger === 'none') return { list: buf.slice(-N), trig: false };
      const vals = buf.map((x) => x[1]);
      const lvl = U.num(p.level, vals.reduce((a, b) => a + b, 0) / vals.length);
      for (let i = buf.length - N; i >= 1; i--) {
        const a = vals[i - 1];
        const b = vals[i];
        if ((p.trigger === 'falling' && a > lvl && b <= lvl) || (p.trigger !== 'falling' && a < lvl && b >= lvl)) return { list: buf.slice(i - 1, i - 1 + N), trig: true, level: lvl };
      }
      return p.trigger === 'auto' ? { list: buf.slice(-N), trig: false, level: lvl } : null;
    },
    flush() {
      const p = this.props;
      const s = this.state;
      const g = begin(this);
      if (!g) return;
      const ctx = g.ctx;
      const N = Math.max(8, U.int(p.points, 200));
      let shot = s.frozen;
      if (!shot) {
        shot = this.def.pick.call(this);
        if (shot && p.sweep === 'single') {
          // One sweep: keep the first triggered screen until armed again
          if (s.armed && shot.trig && shot.list.length >= N) {
            s.frozen = shot;
            s.armed = false;
          } else if (!s.armed && s.frozen === null && !this.design) shot = null;
        }
      }
      if (this.design && !shot) shot = { list: s.buf.slice(-N), trig: false };
      if (!shot || !shot.list.length) {
        message(g, p.sweep === 'single' ? (s.armed ? 'Armed, waiting for the trigger' : 'Stopped') : 'Waiting for the trigger');
        s.info.textContent = '';
        return;
      }
      const list = shot.list;
      const ys = list.map((x) => x[1]);
      if (U.int(p.persistence, 0) > 0 && s.lastShot !== list[0]) {
        s.traces.push(ys);
        s.lastShot = list[0];
        while (s.traces.length > U.int(p.persistence, 0) + 1) s.traces.shift();
      }
      const all = s.traces.flat().concat(ys);
      const [y0, y1] = range(all, p.yMin, p.yMax, 0.1);
      const A = axes(g, { x0: 0, x1: N - 1, y0, y1, xFmt: () => '' });
      ctx.save();
      ctx.beginPath();
      ctx.rect(A.left, A.top, A.right - A.left, A.bottom - A.top);
      ctx.clip();
      const color = p.lineColor || '#2ecc71';
      const draw = (arr, alpha) => {
        ctx.globalAlpha = alpha;
        ctx.strokeStyle = color;
        ctx.lineWidth = 1.6;
        ctx.beginPath();
        arr.forEach((v, i) => (i ? ctx.lineTo(A.X(i), A.Y(v)) : ctx.moveTo(A.X(i), A.Y(v))));
        ctx.stroke();
      };
      const old = s.traces.slice(0, -1);
      old.forEach((t, k) => draw(t, 0.12 + (0.3 * (k + 1)) / (old.length + 1)));
      draw(ys, 1);
      if (shot.level !== undefined && p.trigger !== 'none') {
        ctx.globalAlpha = 0.6;
        ctx.setLineDash([4, 4]);
        ctx.strokeStyle = g.colors.accent;
        ctx.beginPath();
        ctx.moveTo(A.left, A.Y(shot.level));
        ctx.lineTo(A.right, A.Y(shot.level));
        ctx.stroke();
        ctx.setLineDash([]);
      }
      ctx.restore();
      // Measurements
      const st = stats(ys);
      const ms = (list[list.length - 1][0] - list[0][0]) / Math.max(1, list.length - 1);
      let freq;
      const ups = [];
      for (let i = 1; i < list.length; i++) if (ys[i - 1] < st.mean && ys[i] >= st.mean) ups.push(list[i][0]);
      if (ups.length >= 2) freq = 1000 / ((ups[ups.length - 1] - ups[0]) / (ups.length - 1));
      this.output('frequency', freq);
      this.output('peakToPeak', st.max - st.min);
      this.output('mean', st.mean);
      this.output('rms', st.rms);
      s.info.textContent = p.measure
        ? (freq ? 'f = ' + U.sci(freq, 'si', 4, 'Hz') + '   ' : '') +
          'Vpp ' + U.sci(st.max - st.min, 'si', 3, p.unit) + '   mean ' + U.sci(st.mean, 'si', 3, p.unit) + '   RMS ' + U.sci(st.rms, 'si', 3, p.unit) +
          (ms > 0 ? '   ' + U.sci((ms * (N - 1)) / 1000, 'si', 3, 's') + '/screen' : '') + (shot.trig ? '   T' : '')
        : '';
    },
    destroy: cleanup,
  });

  // ---------------------------------------------------------------------------
  // Scientific value
  // ---------------------------------------------------------------------------

  W('scivalue', {
    title: 'Scientific value',
    category: 'Science',
    icon: ICON.scivalue,
    size: { w: 3, h: 2 },
    outputs: ['mean', 'stddev', 'min', 'max'],
    props: [
      TXT('label', 'Label', 'Resistance'),
      TXT('unit', 'Unit', 'Ω'),
      SEL('notation', 'Notation', NOTATIONS, 'si'),
      NUM('digits', 'Significant digits (or decimals for fixed)', 4),
      BOOL('showStats', 'Statistics under the value', true),
      BOOL('uncertainty', 'Show ± one standard deviation', false),
      SEL('show', 'Big number', [{ value: 'last', label: 'the last value' }, { value: 'mean', label: 'the mean' }], 'last'),
      NUM('samples', 'Samples for the statistics', 100, 'Data'),
      NUM('scale', 'Multiply by', 1, 'Data'),
      NUM('offset', 'Then add', 0, 'Data'),
      source(),
    ],
    actions: {
      reset() {
        this.state.list = [];
        this.app.queue(this);
      },
    },
    input(v, meta) {
      const n = num(v);
      if (!Number.isFinite(n)) return;
      const x = n * U.num(this.props.scale, 1) + U.num(this.props.offset, 0);
      const s = this.state;
      (s.list = s.list || []).push(x);
      const max = Math.max(1, U.int(this.props.samples, 100));
      if (s.list.length > max) s.list.splice(0, s.list.length - max);
      this.value = x;
      this.meta = meta;
      this.app.queue(this);
    },
    create(el) {
      const p = this.props;
      el.classList.add('vui-scivalue');
      U.el('div', 'vui-scivalue-label', el).textContent = p.label;
      this.state.v = U.el('div', 'vui-scivalue-value', el);
      this.state.st = p.showStats ? U.el('div', 'vui-scivalue-stats', el) : null;
      if (!this.state.list) this.state.list = this.design ? [4687, 4702, 4699, 4710, 4695] : [];
      if (this.design && this.value === undefined) this.value = 4699;
      this.def.flush.call(this);
    },
    flush() {
      const p = this.props;
      const s = this.state;
      if (!s.v) return;
      const st = stats(s.list || []);
      const f = (v, d) => U.sci(v, p.notation, d == null ? p.digits : d, p.unit);
      const big = p.show === 'mean' && st.n ? st.mean : this.value;
      s.v.textContent = big === undefined ? '–' : f(big) + (p.uncertainty && st.n > 1 ? ' ± ' + f(st.stddev, Math.max(1, U.int(p.digits, 4) - 2)) : '');
      if (st.n) {
        this.output('mean', st.mean);
        this.output('stddev', st.stddev);
        this.output('min', st.min);
        this.output('max', st.max);
      }
      if (s.st)
        s.st.textContent = st.n
          ? 'x̄ ' + f(st.mean) + '   σ ' + f(st.stddev, 2) + '   min ' + f(st.min) + '   max ' + f(st.max) + '   n ' + st.n
          : '';
    },
  });
})(typeof window !== 'undefined' ? window : globalThis);
