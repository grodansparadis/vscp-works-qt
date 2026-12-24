/*
  VSCP UI runtime: the built-in extensions

  cookies   Cookies and consent: a consent banner with categories, and
            functions to read and write cookies. Variables kept in cookies
            or in the browser storage wait for consent.
  security  Users, roles and passwords (or PIN codes) for pages and
            widgets, with a login box, logout after a time without use,
            and a lock after wrong passwords.

  An extension is switched on in the project settings (Extensions). Scripts
  reach it as ui.ext.<name>, and "On click" can call ui.ext.<name>.<function>
  as "<name>.<function>". Write your own with VscpUI.extension(name, def),
  see "Extensions" in the scripting manual.

  Load order: vscpui-core.js, then this file (before the project starts).

  This file is part of VSCP Works (https://www.vscp.org)
  The MIT License (MIT)
  Copyright (c) 2000-2026 Ake Hedman, the VSCP project <info@vscp.org>
*/

(function (global) {
  'use strict';

  const VscpUI = global.VscpUI;
  const U = VscpUI.util;

  const NUM = (name, label, dflt, hint) => ({ name, label, type: 'number', default: dflt, hint });
  const TXT = (name, label, dflt, hint) => ({ name, label, type: 'text', default: dflt, hint });
  const BOOL = (name, label, dflt, hint) => ({ name, label, type: 'bool', default: dflt, hint });
  const SEL = (name, label, options, dflt, hint) => ({ name, label, type: 'select', options, default: dflt, hint });
  const AREA = (name, label, dflt, hint) => ({ name, label, type: 'textarea', default: dflt, hint });

  // A modal box over the app: {box, close()}
  function modal(app, cls) {
    const back = U.el('div', 'vui-modal-back ' + (cls || ''), app.root);
    const box = U.el('div', 'vui-modal', back);
    box.setAttribute('role', 'dialog');
    box.setAttribute('aria-modal', 'true');
    return { back, box, close: () => back.remove() };
  }

  // ---------------------------------------------------------------------------
  // cookies
  // ---------------------------------------------------------------------------

  const CATEGORIES = [
    { id: 'necessary', label: 'Necessary', text: 'Needed for the interface to work, such as the login. Always on.' },
    { id: 'preferences', label: 'Preferences', text: 'Remembers your settings and choices, such as set points and the last page.' },
    { id: 'statistics', label: 'Statistics', text: 'Counts how the interface is used.' },
  ];

  VscpUI.extension('cookies', {
    title: 'Cookies and consent',
    description:
      'A consent banner, and ui.ext.cookies.get/set/remove/list. Variables kept in cookies or in the browser storage (project settings, Variables) are saved only with consent for Preferences.',
    events: ['consent'],
    settings: [
      BOOL('requireConsent', 'Ask for consent', true, 'Without consent, only necessary cookies are written'),
      AREA('text', 'Banner text', 'This interface uses cookies and the storage of your browser to remember your settings.'),
      BOOL('preferences', 'Ask for "Preferences"', true),
      BOOL('statistics', 'Ask for "Statistics"', false),
      TXT('policyUrl', 'Address of the privacy policy', ''),
      TXT('policyText', 'Link text', 'Privacy policy'),
      TXT('acceptText', 'Accept button', 'Accept all'),
      TXT('rejectText', 'Reject button', 'Only necessary'),
      TXT('chooseText', 'Choose button', 'Choose'),
      SEL('position', 'Banner position', ['bottom', 'top', 'center'], 'bottom'),
      NUM('days', 'Keep the consent (days)', 180),
    ],
    create(app, cfg) {
      const KEY = U.cookieName(app.project, 'consent');
      let banner = null;
      const read = () => {
        try {
          const c = JSON.parse(U.cookie.get(KEY) || 'null');
          return c && typeof c === 'object' ? c : null;
        } catch (e) {
          return null;
        }
      };
      let consent = read();
      const asked = () => CATEGORIES.filter((c) => c.id === 'necessary' || cfg[c.id]);
      const store = (c) => {
        consent = Object.assign({ necessary: true }, c, { time: new Date().toISOString() });
        U.cookie.set(KEY, JSON.stringify(consent), U.num(cfg.days, 180));
        if (banner) banner.close();
        banner = null;
        // The variables that waited for consent are written now
        if (consent.preferences) app.ui.variables.save();
        app.runScript(null, 'consent', { consent: Object.assign({}, consent), value: consent });
      };
      const api = {
        get: (name) => U.cookie.get(name),
        // set(name, value, days, category): not written without consent for the category
        set(name, value, days, category) {
          if (!api.hasConsent(category || 'preferences')) return false;
          U.cookie.set(name, value, days === undefined ? 365 : days);
          return true;
        },
        remove: (name) => U.cookie.remove(name),
        list: () => U.cookie.list(),
        consent: () => (consent ? Object.assign({}, consent) : null),
        hasConsent(category) {
          if (!cfg.requireConsent || !category || category === 'necessary') return true;
          return !!(consent && consent[category]);
        },
        // accept() all, accept(['preferences']) some
        accept(list) {
          const c = {};
          for (const x of asked()) c[x.id] = Array.isArray(list) ? x.id === 'necessary' || list.includes(x.id) : true;
          store(c);
        },
        reject() {
          store({ necessary: true });
        },
        // Take the consent back: the banner is shown again, kept variables are removed
        withdraw() {
          U.cookie.remove(KEY);
          consent = null;
          for (const d of app.project.variables || []) {
            if (d.persist === 'cookie') U.cookie.remove(U.cookieName(app.project, d.name));
            if (d.persist === 'local')
              try {
                localStorage.removeItem(app.varKey(d.name));
              } catch (e) {
                /* not allowed */
              }
          }
          api.showBanner();
        },
        showBanner() {
          if (banner) return;
          const m = modal(app, 'vui-consent vui-consent-' + (cfg.position || 'bottom'));
          banner = m;
          const t = U.el('div', 'vui-consent-text', m.box);
          t.textContent = cfg.text;
          if (cfg.policyUrl && /^(https?:|\/|\.|#)/i.test(cfg.policyUrl)) {
            t.append(' ');
            const a = U.el('a', '', t);
            a.href = cfg.policyUrl;
            a.target = '_blank';
            a.rel = 'noopener';
            a.textContent = cfg.policyText || 'Privacy policy';
          }
          const choices = U.el('div', 'vui-consent-choices', m.box);
          choices.hidden = true;
          const boxes = {};
          for (const c of asked()) {
            const lab = U.el('label', 'vui-consent-choice', choices);
            const cb = U.el('input', '', lab);
            cb.type = 'checkbox';
            cb.checked = c.id === 'necessary' || !!(consent && consent[c.id]);
            cb.disabled = c.id === 'necessary';
            boxes[c.id] = cb;
            const d = U.el('span', '', lab);
            U.el('b', '', d).textContent = c.label;
            U.el('div', 'vui-consent-hint', d).textContent = c.text;
          }
          const btns = U.el('div', 'vui-consent-buttons', m.box);
          const b = (text, cls, fn) => {
            const x = U.el('button', 'vui-btn ' + cls, btns);
            x.type = 'button';
            x.textContent = text;
            x.onclick = fn;
            return x;
          };
          const choose = b(cfg.chooseText || 'Choose', 'vui-btn-text', () => {
            if (choices.hidden) {
              choices.hidden = false;
              choose.textContent = 'Save';
            } else api.accept(Object.keys(boxes).filter((k) => boxes[k].checked));
          });
          b(cfg.rejectText || 'Only necessary', 'vui-btn-outlined', () => api.reject());
          b(cfg.acceptText || 'Accept all', '', () => api.accept()).focus();
        },
        destroy() {
          if (banner) banner.close();
        },
      };
      if (cfg.requireConsent && !consent) setTimeout(() => api.showBanner(), 0);
      return api;
    },
  });

  // ---------------------------------------------------------------------------
  // security: SHA-256 and PBKDF2 in JavaScript, as crypto.subtle is only
  // there on https and localhost, and the interface is often on plain http
  // ---------------------------------------------------------------------------

  const K = new Uint32Array([
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
  ]);

  function sha256(bytes) {
    const n = bytes.length;
    const len = ((n + 9 + 63) >> 6) << 6;
    const m = new Uint8Array(len);
    m.set(bytes);
    m[n] = 0x80;
    const bits = n * 8;
    const dv = new DataView(m.buffer);
    dv.setUint32(len - 4, bits >>> 0);
    dv.setUint32(len - 8, Math.floor(bits / 0x100000000));
    const H = new Uint32Array([0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19]);
    const w = new Uint32Array(64);
    for (let o = 0; o < len; o += 64) {
      for (let i = 0; i < 16; i++) w[i] = dv.getUint32(o + i * 4);
      for (let i = 16; i < 64; i++) {
        const a = w[i - 15];
        const b = w[i - 2];
        const s0 = ((a >>> 7) | (a << 25)) ^ ((a >>> 18) | (a << 14)) ^ (a >>> 3);
        const s1 = ((b >>> 17) | (b << 15)) ^ ((b >>> 19) | (b << 13)) ^ (b >>> 10);
        w[i] = (w[i - 16] + s0 + w[i - 7] + s1) | 0;
      }
      let [a, b, c, d, e, f, g, h] = H;
      for (let i = 0; i < 64; i++) {
        const S1 = ((e >>> 6) | (e << 26)) ^ ((e >>> 11) | (e << 21)) ^ ((e >>> 25) | (e << 7));
        const t1 = (h + S1 + ((e & f) ^ (~e & g)) + K[i] + w[i]) | 0;
        const S0 = ((a >>> 2) | (a << 30)) ^ ((a >>> 13) | (a << 19)) ^ ((a >>> 22) | (a << 10));
        const t2 = (S0 + ((a & b) ^ (a & c) ^ (b & c))) | 0;
        h = g;
        g = f;
        f = e;
        e = (d + t1) | 0;
        d = c;
        c = b;
        b = a;
        a = (t1 + t2) | 0;
      }
      H[0] += a;
      H[1] += b;
      H[2] += c;
      H[3] += d;
      H[4] += e;
      H[5] += f;
      H[6] += g;
      H[7] += h;
    }
    const out = new Uint8Array(32);
    const ov = new DataView(out.buffer);
    for (let i = 0; i < 8; i++) ov.setUint32(i * 4, H[i]);
    return out;
  }

  function hmac(key, msg) {
    if (key.length > 64) key = sha256(key);
    const k = new Uint8Array(64);
    k.set(key);
    const ipad = new Uint8Array(64 + msg.length);
    const opad = new Uint8Array(64 + 32);
    for (let i = 0; i < 64; i++) {
      ipad[i] = k[i] ^ 0x36;
      opad[i] = k[i] ^ 0x5c;
    }
    ipad.set(msg, 64);
    opad.set(sha256(ipad), 64);
    return sha256(opad);
  }

  // PBKDF2-HMAC-SHA256, one block (32 bytes)
  function pbkdf2(pass, salt, iterations) {
    const s = new Uint8Array(salt.length + 4);
    s.set(salt);
    s[salt.length + 3] = 1;
    let u = hmac(pass, s);
    const t = u.slice();
    for (let i = 1; i < iterations; i++) {
      u = hmac(pass, u);
      for (let j = 0; j < 32; j++) t[j] ^= u[j];
    }
    return t;
  }

  const utf8 = (s) => new TextEncoder().encode(String(s));
  const b64 = (a) => btoa(String.fromCharCode(...a));
  const unb64 = (s) => Uint8Array.from(atob(s), (c) => c.charCodeAt(0));
  const hex = (a) => Array.from(a, (b) => b.toString(16).padStart(2, '0')).join('');
  const ITER = 20000;

  // PBKDF2 with the browser's crypto when there is one (https, localhost), else in JavaScript
  async function derive(pass, salt, iterations) {
    const sub = global.crypto && global.crypto.subtle;
    if (sub) {
      try {
        const key = await sub.importKey('raw', utf8(pass), 'PBKDF2', false, ['deriveBits']);
        return new Uint8Array(await sub.deriveBits({ name: 'PBKDF2', hash: 'SHA-256', salt, iterations }, key, 256));
      } catch (e) {
        /* fall back */
      }
    }
    return pbkdf2(utf8(pass), salt, iterations);
  }

  // "pbkdf2-sha256$iterations$salt$hash" for a password
  async function hashPassword(pass, saltBytes) {
    const salt = saltBytes || (global.crypto && crypto.getRandomValues ? crypto.getRandomValues(new Uint8Array(16)) : Uint8Array.from({ length: 16 }, () => Math.floor(Math.random() * 256)));
    return 'pbkdf2-sha256$' + ITER + '$' + b64(salt) + '$' + b64(await derive(pass, salt, ITER));
  }

  async function checkPassword(pass, stored) {
    const p = String(stored || '').split('$');
    if (p[0] === 'pbkdf2-sha256' && p.length === 4) {
      const want = unb64(p[3]);
      const got = await derive(pass, unb64(p[2]), U.clamp(U.int(p[1], ITER), 1, 1000000));
      let diff = want.length ^ got.length;
      for (let i = 0; i < Math.min(want.length, got.length); i++) diff |= want[i] ^ got[i];
      return diff === 0;
    }
    if (p[0] === 'sha256' && p.length === 2) return hex(sha256(utf8(pass))) === p[1].toLowerCase();
    return false;
  }

  VscpUI.crypto = { sha256: (s) => hex(sha256(typeof s === 'string' ? utf8(s) : s)), hmac, pbkdf2, hashPassword, checkPassword };

  // "a | b, c | d" lines -> [[a, "b, c", d], ...]
  const lines = (str) =>
    String(str || '')
      .split('\n')
      .map((l) => l.trim())
      .filter((l) => l && !l.startsWith('#'))
      .map((l) => l.split('|').map((x) => x.trim()));
  const roleList = (s) =>
    String(s || '')
      .split(',')
      .map((x) => x.trim())
      .filter(Boolean);

  VscpUI.extension('security', {
    title: 'Security (users and roles)',
    description:
      'Users with roles and passwords or PIN codes; pages and widgets that need a role; a login box, logout after a time without use, and a lock after wrong passwords. ' +
      'This protects the interface in the browser. It does not protect the files of the web site or the VSCP events: use the login of the connection and of the web server for that.',
    events: ['login', 'logout', 'loginFailed'],
    settings: [
      AREA('users', 'Users', '', 'One per line: name | roles | password hash. Make the hash below. Role * may open everything'),
      AREA('pages', 'Pages that need a role', '', 'One per line: page name | roles, e.g. Settings | admin'),
      AREA('widgets', 'Widgets that need a role', '', 'One per line: widget name | roles. Hidden for others'),
      BOOL('loginAtStart', 'Log in before anything is shown', false),
      SEL('ask', 'Ask for', [{ value: 'password', label: 'user name and password' }, { value: 'pin', label: 'a PIN code only' }], 'password'),
      NUM('idleMinutes', 'Log out after minutes without use (0: never)', 15),
      NUM('maxAttempts', 'Wrong tries before a lock', 5),
      NUM('lockSeconds', 'Lock time (s)', 60),
      BOOL('remember', 'Stay logged in when the page is reloaded (this browser tab)', true),
      TXT('title', 'Login box title', 'Log in'),
    ],
    // The designer shows this under the settings: a way to make a hash
    designer(body, cfg, h) {
      const row = U.el('div', 'd-field', body);
      U.el('label', '', row).textContent = 'Make a password hash';
      const box = U.el('div', '', row);
      box.style.display = 'flex';
      box.style.gap = '6px';
      const user = U.el('input', 'd-input', box);
      user.placeholder = 'user';
      const roles = U.el('input', 'd-input', box);
      roles.placeholder = 'roles (admin, user)';
      const pw = U.el('input', 'd-input', box);
      pw.type = 'password';
      pw.placeholder = 'password or PIN';
      const go = U.el('button', 'd-btn', box);
      go.type = 'button';
      go.textContent = 'Add user';
      go.onclick = async () => {
        if (!user.value.trim() || !pw.value) return;
        const line = user.value.trim() + ' | ' + (roles.value.trim() || 'user') + ' | ' + (await hashPassword(pw.value));
        h.set('users', (cfg.users ? cfg.users.replace(/\n*$/, '\n') : '') + line);
        pw.value = '';
        h.refresh();
      };
    },
    create(app, cfg) {
      const users = lines(cfg.users).map(([name, roles, hash]) => ({ name, roles: roleList(roles), hash }));
      const pageRoles = new Map(lines(cfg.pages).map(([n, r]) => [n, roleList(r)]));
      const widgetRoles = lines(cfg.widgets).map(([n, r]) => [n, roleList(r)]);
      const SKEY = 'vscpui:' + (app.project.name || '') + ':login';
      let user = null;
      let fails = 0;
      let lockedUntil = 0;
      let idle = null;
      let dlg = null;

      const may = (roles) => !roles || !roles.length || (user && (user.roles.includes('*') || roles.some((r) => user.roles.includes(r))));
      const pageNeeds = (page) => {
        if (cfg.loginAtStart && !user) return ['*any'];
        return pageRoles.get(page.cfg.name) || pageRoles.get(page.cfg.id) || null;
      };
      const allowed = (page) => {
        const need = pageNeeds(page);
        if (!need) return true;
        if (need[0] === '*any') return !!user;
        return may(need);
      };
      const applyWidgets = () => {
        for (const [name, roles] of widgetRoles) {
          const w = app.byName[name];
          if (w && w.el) w.el.classList.toggle('vui-hidden', !may(roles) || w.props.visible === false);
        }
      };
      const touch = () => {
        clearTimeout(idle);
        const m = U.num(cfg.idleMinutes, 0);
        if (user && m > 0) idle = setTimeout(() => api.logout('idle'), m * 60000);
      };
      const set = (u) => {
        user = u;
        try {
          if (u && cfg.remember) sessionStorage.setItem(SKEY, u.name);
          else sessionStorage.removeItem(SKEY);
        } catch (e) {
          /* not allowed */
        }
        applyWidgets();
        touch();
      };

      const api = {
        get user() {
          return user ? user.name : null;
        },
        get roles() {
          return user ? user.roles.slice() : [];
        },
        hasRole: (r) => !!user && (user.roles.includes('*') || user.roles.includes(r)),
        canShow: (name) => {
          const pg = app.pages.find((p) => p.cfg.name === name || p.cfg.id === name);
          return pg ? allowed(pg) : false;
        },
        // login(user, password) or login(pin): true when right
        async login(name, pass) {
          if (Date.now() < lockedUntil) return false;
          if (pass === undefined) {
            pass = name;
            name = null;
          }
          let found = null;
          for (const u of users) if ((name == null || u.name === name) && (await checkPassword(pass, u.hash))) {
            found = u;
            break;
          }
          if (!found) {
            fails++;
            if (fails >= Math.max(1, U.int(cfg.maxAttempts, 5))) {
              lockedUntil = Date.now() + U.num(cfg.lockSeconds, 60) * 1000;
              fails = 0;
            }
            app.runScript(null, 'loginFailed', { user: name, value: name });
            return false;
          }
          fails = 0;
          set(found);
          app.runScript(null, 'login', { user: found.name, value: found.name, roles: found.roles.slice() });
          return true;
        },
        logout(why) {
          if (!user) return;
          const was = user.name;
          set(null);
          app.runScript(null, 'logout', { user: was, value: was, reason: why || 'logout' });
          // Off a page the user may no longer see
          if (app.current && !allowed(app.current)) {
            const free = app.pages.find((p) => allowed(p));
            app.current.el.classList.remove('vui-active');
            app.current = null;
            if (free) app.showPage(free.cfg.id);
            else api.showLogin();
          }
        },
        // The login box; then(ok) gets true after a good login
        showLogin(then, why) {
          if (dlg) return;
          const m = modal(app, 'vui-login-modal');
          dlg = m;
          const f = U.el('form', 'vui-login-form', m.box);
          U.el('div', 'vui-login-title', f).textContent = cfg.title || 'Log in';
          if (why) U.el('div', 'vui-login-why', f).textContent = why;
          let nameEl = null;
          if (cfg.ask !== 'pin') {
            const l1 = U.el('label', '', f);
            l1.textContent = 'User';
            nameEl = U.el('input', '', l1);
            nameEl.autocomplete = 'username';
          }
          const l2 = U.el('label', '', f);
          l2.textContent = cfg.ask === 'pin' ? 'PIN code' : 'Password';
          const pw = U.el('input', '', l2);
          pw.type = 'password';
          pw.autocomplete = 'current-password';
          if (cfg.ask === 'pin') pw.inputMode = 'numeric';
          const msg = U.el('div', 'vui-login-msg', f);
          const btns = U.el('div', 'vui-login-buttons', f);
          const cancel = U.el('button', 'vui-btn vui-btn-text', btns);
          cancel.type = 'button';
          cancel.textContent = 'Cancel';
          const ok = U.el('button', 'vui-btn', btns);
          ok.type = 'submit';
          ok.textContent = 'Log in';
          const done = (v) => {
            m.close();
            dlg = null;
            if (then) then(v);
          };
          cancel.onclick = () => done(false);
          cancel.hidden = !!cfg.loginAtStart && !user;
          f.onsubmit = async (e) => {
            e.preventDefault();
            if (Date.now() < lockedUntil) {
              msg.textContent = 'Locked. Try again in ' + Math.ceil((lockedUntil - Date.now()) / 1000) + ' s.';
              return;
            }
            ok.disabled = true;
            const good = await api.login(nameEl ? nameEl.value.trim() : null, pw.value);
            ok.disabled = false;
            if (good) done(true);
            else {
              msg.textContent = Date.now() < lockedUntil ? 'Too many wrong tries. Locked for ' + U.num(cfg.lockSeconds, 60) + ' s.' : 'Wrong ' + (cfg.ask === 'pin' ? 'PIN code' : 'user name or password') + '.';
              pw.value = '';
              pw.focus();
            }
          };
          setTimeout(() => (nameEl || pw).focus(), 0);
        },
        // Resolves true when the user has the role, after a login if needed
        require(role) {
          if (api.hasRole(role)) return Promise.resolve(true);
          return new Promise((resolve) => api.showLogin((ok) => resolve(ok && api.hasRole(role)), 'This needs the role ' + role + '.'));
        },
        hash: (pass) => hashPassword(pass),
        check: (pass, hash) => checkPassword(pass, hash),
        destroy() {
          clearTimeout(idle);
          for (const [ev, fn] of acts) document.removeEventListener(ev, fn, true);
          if (dlg) dlg.close();
        },
      };

      // Stay logged in on a reload of the same tab
      try {
        const n = cfg.remember && sessionStorage.getItem(SKEY);
        const u = n && users.find((x) => x.name === n);
        if (u) user = u;
      } catch (e) {
        /* not allowed */
      }
      // A page that needs a role asks for a login first
      app.guards.push((page) => {
        if (allowed(page)) return true;
        setTimeout(() => api.showLogin((ok) => ok && allowed(page) && app.showPage(page.cfg.id), cfg.loginAtStart && !user ? '' : 'The page ' + page.cfg.name + ' needs a login.'), 0);
        return false;
      });
      const acts = [
        ['pointerdown', touch],
        ['keydown', touch],
      ];
      for (const [ev, fn] of acts) document.addEventListener(ev, fn, true);
      setTimeout(applyWidgets, 0);
      touch();
      return api;
    },
  });
})(typeof window !== 'undefined' ? window : globalThis);
