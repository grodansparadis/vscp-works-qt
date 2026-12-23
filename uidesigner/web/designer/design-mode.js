/*
  VSCP UI designer: the design canvas (runs in the canvas iframe)

  Draws one page of the project with the real runtime in design mode, and
  handles selecting, moving and resizing widgets on the grid, and dropping
  new ones from the widget sidebar. All changes go to the designer (the
  parent window) through VscpDesign.host; the designer owns the project.

  This file is part of VSCP Works (https://www.vscp.org)
  The MIT License (MIT)
  Copyright (c) 2000-2026 Ake Hedman, the VSCP project <info@vscp.org>
*/

(function () {
  'use strict';

  const U = VscpUI.util;

  const D = (window.VscpDesign = {
    host: null, // set by the designer
    app: null,
    selected: null,
    mode: 'design',
  });

  function host(name, ...args) {
    if (D.host && D.host[name]) return D.host[name](...args);
    return undefined;
  }

  // ---- drawing

  D.render = function (project, pageId, device, selected) {
    if (D.app) D.app.stop();
    D.mode = 'design';
    document.body.classList.add('vd-design');
    D.app = new VscpUI.App(project, { root: document.body, design: true, page: pageId, device, log: (l, m) => host('log', l, m) });
    VscpUI.app = D.app;
    D.app.start();
    D.selected = selected || null;
    D.decorate();
  };

  // Run the project for real (the designer's "Run" mode)
  D.run = function (project, pageId) {
    if (D.app) D.app.stop();
    D.mode = 'run';
    document.body.classList.remove('vd-design');
    D.app = new VscpUI.App(project, {
      root: document.body,
      log: (l, m) => host('log', l, m),
      onEvent: (ev) => host('event', ev),
      onSend: (ev) => host('sent', ev),
    });
    VscpUI.app = D.app;
    D.app.start();
    if (pageId) D.app.showPage(pageId);
  };

  // A widget's properties or name changed
  D.update = function (id) {
    const w = D.app && D.app.widgets.get(id);
    if (!w) return;
    const cfg = w.cfg;
    if (w.name !== cfg.name) {
      if (D.app.byName[w.name] === w) delete D.app.byName[w.name];
      w.name = cfg.name;
      D.app.byName[w.name] = w;
    }
    w.props = Object.assign(VscpUI.defaultProps(w.def), U.clone(cfg.props) || {});
    w.render();
    D.relayout();
  };

  // Positions changed
  D.relayout = function () {
    if (!D.app) return;
    D.app.layoutSettings = VscpUI.layout.settings(D.app.project);
    D.app.applyTheme();
    D.app.relayout(true);
    D.decorate();
  };

  D.select = function (id) {
    D.selected = id;
    D.decorate();
    const w = id && D.app && D.app.widgets.get(id);
    if (w && w.el) w.el.scrollIntoView({ block: 'nearest', behavior: 'smooth' });
  };

  function page() {
    return D.app && D.app.pages[0];
  }

  function settings() {
    return D.app.layoutSettings;
  }

  function cols() {
    return settings().cols[D.app.device];
  }

  // Guides, selection and the resize handle
  D.decorate = function () {
    const pg = page();
    if (!pg || D.mode !== 'design') return;
    const s = settings();
    const grid = pg.grid;
    let guides = grid.querySelector(':scope > .vd-guides');
    if (!guides) {
      guides = document.createElement('div');
      guides.className = 'vd-guides';
      grid.prepend(guides);
    }
    const n = cols();
    if (guides.childElementCount !== n) {
      guides.innerHTML = '';
      for (let i = 0; i < n; i++) guides.appendChild(document.createElement('div'));
    }
    guides.style.gridTemplateColumns = 'repeat(' + n + ', minmax(0, 1fr))';
    let maxY = 0;
    for (const w of pg.widgets) if (w.pos) maxY = Math.max(maxY, w.pos.y + w.pos.h);
    const rows = Math.max(maxY + 6, Math.ceil((window.innerHeight - 120) / (s.rowHeight + s.gap)));
    guides.style.gridRow = '1 / span ' + rows;
    grid.style.minHeight = rows * (s.rowHeight + s.gap) - s.gap + 'px';

    let empty = grid.querySelector(':scope > .vd-empty');
    const visual = pg.widgets.filter((w) => w.def.visual && !w.def.slot);
    if (!visual.length) {
      if (!empty) {
        empty = document.createElement('div');
        empty.className = 'vd-empty';
        empty.textContent = 'Drag widgets here from the sidebar, or click one there to add it.';
        grid.appendChild(empty);
      }
    } else if (empty) empty.remove();

    for (const w of pg.widgets) {
      if (!w.el) continue;
      w.el.classList.toggle('vui-hidden-design', w.props.visible === false);
      const sel = w.id === D.selected;
      w.el.classList.toggle('vd-sel', sel);
      let h = w.el.querySelector(':scope > .vd-handle');
      if (sel && !w.def.slot) {
        if (!h) {
          h = document.createElement('div');
          h.className = 'vd-handle';
          h.title = 'Drag to resize';
          w.el.appendChild(h);
        }
      } else if (h) h.remove();
    }
  };

  // ---- grid geometry

  function cellAt(clientX, clientY) {
    const s = settings();
    const r = page().grid.getBoundingClientRect();
    const n = cols();
    const colW = (r.width - s.gap * (n - 1)) / n;
    return {
      x: Math.floor((clientX - r.left + s.gap / 2) / (colW + s.gap)),
      y: Math.floor((clientY - r.top + s.gap / 2) / (s.rowHeight + s.gap)),
    };
  }

  function clampRect(r) {
    const n = cols();
    const w = U.clamp(r.w, 1, n);
    return { x: U.clamp(r.x, 0, n - w), y: Math.max(0, r.y), w, h: Math.max(1, r.h) };
  }

  let ghost = null;
  function showGhost(r) {
    const grid = page().grid;
    if (!ghost) {
      ghost = document.createElement('div');
      ghost.className = 'vd-ghost';
    }
    if (ghost.parentNode !== grid) grid.appendChild(ghost);
    ghost.style.gridColumn = r.x + 1 + ' / span ' + r.w;
    ghost.style.gridRow = r.y + 1 + ' / span ' + r.h;
  }

  function hideGhost() {
    if (ghost) ghost.remove();
  }

  // ---- pointer: select, move and resize

  let drag = null;

  document.addEventListener(
    'pointerdown',
    (e) => {
      if (D.mode !== 'design' || e.button !== 0) return;
      const handle = e.target.closest('.vd-handle');
      const el = e.target.closest('.vui-w');
      if (!el) {
        if (e.target.closest('.vui-page')) {
          D.select(null);
          host('select', null);
        }
        return;
      }
      e.preventDefault();
      const id = el.dataset.id;
      const w = D.app.widgets.get(id);
      if (D.selected !== id) {
        D.select(id);
        host('select', id);
      }
      if (!w || w.def.slot || !w.pos) return;
      const c = cellAt(e.clientX, e.clientY);
      drag = { id, w, mode: handle ? 'resize' : 'move', start: [e.clientX, e.clientY], dx: c.x - w.pos.x, dy: c.y - w.pos.y, active: false, rect: null };
      try {
        document.body.setPointerCapture(e.pointerId);
      } catch (err) {
        /* not capturable */
      }
    },
    true
  );

  document.addEventListener('pointermove', (e) => {
    if (!drag) return;
    if (!drag.active) {
      if (Math.hypot(e.clientX - drag.start[0], e.clientY - drag.start[1]) < 4) return;
      drag.active = true;
    }
    const c = cellAt(e.clientX, e.clientY);
    const p = drag.w.pos;
    const r =
      drag.mode === 'move'
        ? clampRect({ x: c.x - drag.dx, y: c.y - drag.dy, w: p.w, h: p.h })
        : clampRect({ x: p.x, y: p.y, w: c.x - p.x + 1, h: c.y - p.y + 1 });
    drag.rect = r;
    showGhost(r);
  });

  function endDrag() {
    if (!drag) return;
    const d = drag;
    drag = null;
    hideGhost();
    if (d.active && d.rect) {
      const p = d.w.pos;
      if (d.rect.x !== p.x || d.rect.y !== p.y || d.rect.w !== p.w || d.rect.h !== p.h) host('move', d.id, d.rect);
    }
  }
  document.addEventListener('pointerup', endDrag);
  document.addEventListener('pointercancel', endDrag);

  document.addEventListener('dblclick', (e) => {
    if (D.mode !== 'design') return;
    const el = e.target.closest('.vui-w');
    if (el) host('dblclick', el.dataset.id);
  });

  document.addEventListener('contextmenu', (e) => {
    if (D.mode !== 'design') return;
    const el = e.target.closest('.vui-w');
    if (!el) return;
    e.preventDefault();
    D.select(el.dataset.id);
    host('select', el.dataset.id);
    host('context', el.dataset.id, e.clientX, e.clientY);
  });

  // ---- drop from the widget sidebar

  function dragSize() {
    const t = host('dragType');
    const def = t && VscpUI.defs[t];
    return def ? { type: t, def } : null;
  }

  document.addEventListener('dragover', (e) => {
    if (D.mode !== 'design') return;
    const d = dragSize();
    if (!d) return;
    e.preventDefault();
    e.dataTransfer.dropEffect = 'copy';
    if (!d.def.visual || d.def.slot) {
      hideGhost();
      return;
    }
    const c = cellAt(e.clientX, e.clientY);
    const sz = d.def.size;
    showGhost(clampRect({ x: c.x, y: c.y, w: Math.min(sz.w, cols()), h: sz.h }));
  });

  document.addEventListener('dragleave', (e) => {
    if (!e.relatedTarget) hideGhost();
  });

  document.addEventListener('drop', (e) => {
    if (D.mode !== 'design') return;
    const d = dragSize();
    hideGhost();
    if (!d) return;
    e.preventDefault();
    if (!d.def.visual || d.def.slot) {
      host('drop', d.type, null);
      return;
    }
    const c = cellAt(e.clientX, e.clientY);
    const sz = d.def.size;
    host('drop', d.type, clampRect({ x: c.x, y: c.y, w: Math.min(sz.w, cols()), h: sz.h }));
  });

  // ---- keys go to the designer

  document.addEventListener('keydown', (e) => {
    if (D.mode !== 'design') return;
    if (host('key', { key: e.key, ctrlKey: e.ctrlKey, metaKey: e.metaKey, shiftKey: e.shiftKey, altKey: e.altKey })) e.preventDefault();
  });

  window.addEventListener('resize', () => D.mode === 'design' && D.decorate());

  // Tell the designer the canvas is ready
  if (window.parent && window.parent !== window && window.parent.VscpDesigner) window.parent.VscpDesigner.canvasReady(window);
})();
