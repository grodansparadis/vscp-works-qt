/*
  VSCP UI runtime: connections

  ws1 and ws2: the VSCP websocket protocols (vscpl2drv-websocksrv and the
  VSCP daemons). MQTT: MQTT 3.1.1 over a websocket, with VSCP events as
  JSON payloads. variable: the variables of the VSCP variable driver
  (vscpl2drv-variable) as ui.vars.

  This file is part of VSCP Works (https://www.vscp.org)
  The MIT License (MIT)
  Copyright (c) 2000-2026 Ake Hedman, the VSCP project <info@vscp.org>
*/

(function (global) {
  'use strict';

  const VscpUI = global.VscpUI;
  const U = VscpUI.util;
  const V = VscpUI.vscp;

  // ---------------------------------------------------------------------------
  // AES-128 encryption (CBC, zero padding) for the ws1/ws2 login.
  // Written out here because crypto.subtle only exists on https pages,
  // and a user interface is often served over plain http on a local network.
  // ---------------------------------------------------------------------------

  const SBOX = (() => {
    const s = new Uint8Array(256);
    const rotl = (x, n) => ((x << n) | (x >> (8 - n))) & 255;
    let p = 1;
    let q = 1;
    do {
      p = (p ^ ((p << 1) & 255) ^ (p & 0x80 ? 0x1b : 0)) & 255; // p * 3
      q ^= q << 1;
      q ^= q << 2;
      q ^= q << 4;
      q &= 255;
      if (q & 0x80) q ^= 0x09; // q / 3
      s[p] = q ^ rotl(q, 1) ^ rotl(q, 2) ^ rotl(q, 3) ^ rotl(q, 4) ^ 0x63;
    } while (p !== 1);
    s[0] = 0x63;
    return s;
  })();

  const xtime = (x) => ((x << 1) ^ (x & 0x80 ? 0x1b : 0)) & 255;

  function expandKey(key) {
    const w = new Uint8Array(176);
    w.set(key);
    let rcon = 1;
    for (let i = 16; i < 176; i += 4) {
      let t = [w[i - 4], w[i - 3], w[i - 2], w[i - 1]];
      if (i % 16 === 0) {
        t = [SBOX[t[1]] ^ rcon, SBOX[t[2]], SBOX[t[3]], SBOX[t[0]]];
        rcon = xtime(rcon);
      }
      for (let j = 0; j < 4; j++) w[i + j] = w[i - 16 + j] ^ t[j];
    }
    return w;
  }

  function encryptBlock(rk, input) {
    const s = Uint8Array.from(input);
    const addKey = (r) => {
      for (let i = 0; i < 16; i++) s[i] ^= rk[r * 16 + i];
    };
    addKey(0);
    for (let r = 1; r <= 10; r++) {
      for (let i = 0; i < 16; i++) s[i] = SBOX[s[i]];
      const t = Uint8Array.from(s);
      for (let c = 0; c < 4; c++) for (let row = 0; row < 4; row++) s[row + 4 * c] = t[row + 4 * ((c + row) % 4)];
      if (r < 10) {
        for (let c = 0; c < 4; c++) {
          const a0 = s[4 * c];
          const a1 = s[4 * c + 1];
          const a2 = s[4 * c + 2];
          const a3 = s[4 * c + 3];
          const all = a0 ^ a1 ^ a2 ^ a3;
          s[4 * c] ^= all ^ xtime(a0 ^ a1);
          s[4 * c + 1] ^= all ^ xtime(a1 ^ a2);
          s[4 * c + 2] ^= all ^ xtime(a2 ^ a3);
          s[4 * c + 3] ^= all ^ xtime(a3 ^ a0);
        }
      }
      addKey(r);
    }
    return s;
  }

  const hexBytes = (h) => {
    const s = String(h || '').replace(/[^0-9a-f]/gi, '');
    const out = new Uint8Array(s.length >> 1);
    for (let i = 0; i < out.length; i++) out[i] = parseInt(s.substr(i * 2, 2), 16);
    return out;
  };
  const bytesHex = (b) => Array.from(b, (x) => x.toString(16).padStart(2, '0')).join('').toUpperCase();

  // AES-128-CBC of the text, zero padded; hex out
  function aesCbcZeroHex(keyHex, ivHex, text) {
    const key = hexBytes(keyHex);
    const iv = hexBytes(ivHex);
    if (key.length !== 16) throw new Error('The VSCP key must be 16 bytes (32 hex characters)');
    if (iv.length !== 16) throw new Error('The session id from the server is not 16 bytes');
    const plain = new TextEncoder().encode(text);
    const len = Math.ceil(plain.length / 16) * 16 || 16;
    const buf = new Uint8Array(len);
    buf.set(plain);
    const rk = expandKey(key);
    const out = new Uint8Array(len);
    let prev = iv;
    for (let o = 0; o < len; o += 16) {
      const x = new Uint8Array(16);
      for (let i = 0; i < 16; i++) x[i] = buf[o + i] ^ prev[i];
      prev = encryptBlock(rk, x);
      out.set(prev, o);
    }
    return bytesHex(out);
  }
  VscpUI.aesCbcZeroHex = aesCbcZeroHex;

  // ---------------------------------------------------------------------------
  // Event text and JSON forms
  // ---------------------------------------------------------------------------

  // "head,class,type,obid,datetime,timestamp,GUID,data0,data1,..."
  V.parseEventString = function (s) {
    const f = String(s).split(',');
    if (f.length < 7) return null;
    return {
      head: U.int(f[0], 0),
      vscpClass: U.int(f[1], 0),
      vscpType: U.int(f[2], 0),
      obid: U.int(f[3], 0),
      datetime: f[4],
      timestamp: U.int(f[5], 0),
      guid: f[6],
      data: f
        .slice(7)
        .map((x) => U.int(x.trim(), NaN))
        .filter((x) => Number.isFinite(x))
        .map((x) => x & 255),
    };
  };

  const isoNow = () => new Date().toISOString().replace(/\.\d+Z$/, 'Z');

  V.eventString = function (ev) {
    return [U.int(ev.head, 0), ev.vscpClass, ev.vscpType, 0, isoNow(), 0, V.normGuid(ev.guid)].concat(ev.data || []).join(',');
  };

  // JSON event of the VSCP daemons (either naming)
  V.parseEventJson = function (o) {
    if (!o || typeof o !== 'object') return null;
    const pick = (...k) => {
      for (const x of k) if (o[x] !== undefined) return o[x];
      return undefined;
    };
    const cls = pick('class', 'vscpClass');
    const type = pick('type', 'vscpType');
    if (cls === undefined || type === undefined) return null;
    let data = pick('data', 'vscpData') || [];
    if (typeof data === 'string') data = data.split(',').map((x) => U.int(x.trim(), 0));
    return {
      head: U.int(pick('head', 'vscpHead'), 0),
      vscpClass: U.int(cls, 0),
      vscpType: U.int(type, 0),
      obid: U.int(pick('obid', 'vscpObId'), 0),
      datetime: pick('datetime', 'vscpDateTime') || '',
      timestamp: pick('timestamp', 'timestamp_ns', 'vscpTimeStamp') || 0,
      guid: pick('guid', 'vscpGuid') || '',
      data: data.map((x) => U.int(x, 0) & 255),
      note: pick('note', 'vscpNote') || '',
    };
  };

  V.eventJson = function (ev) {
    return {
      head: U.int(ev.head, 0),
      obid: 0,
      datetime: isoNow(),
      timestamp: 0,
      class: ev.vscpClass,
      type: ev.vscpType,
      guid: V.normGuid(ev.guid),
      data: Array.from(ev.data || []),
      note: ev.note || '',
    };
  };

  // ---------------------------------------------------------------------------
  // Connection base: state, reconnect and login details
  // ---------------------------------------------------------------------------

  class Conn {
    constructor(cfg, app) {
      this.cfg = cfg;
      this.app = app;
      this.state = 'disconnected';
      this.stopped = true;
      this.retryMs = 1000;
      this.ws = null;
      this.rxCount = 0;
      this.txCount = 0;
    }

    get name() {
      return this.cfg.name;
    }

    // Connections that send and get VSCP events (the variable driver does not)
    get carriesEvents() {
      return true;
    }

    setState(s, info) {
      if (info) this.app.log(s === 'error' ? 'warn' : 'info', this.cfg.name + ': ' + info);
      if (s === this.state) return;
      this.state = s;
      if (s === 'connected') this.retryMs = 1000;
      this.app.connChanged(this);
    }

    url(defPath) {
      // In an Android or iOS app made from the project, the server set in
      // the app takes the place of a missing or local host: on a phone,
      // "localhost" is the phone
      const appHost = VscpUI.appHost();
      if (this.cfg.url) {
        if (!appHost) return this.cfg.url;
        return this.cfg.url.replace(/^(wss?:\/\/)(localhost|127\.0\.0\.1|\[::1\])(?=[:/]|$)/i, '$1' + appHost);
      }
      const proto = location.protocol === 'https:' ? 'wss://' : 'ws://';
      return proto + (appHost || location.hostname || 'localhost') + defPath;
    }

    // User name and password: from the project, or asked for once per
    // browser session when the project says so
    credentials() {
      if (!this.cfg.askCredentials) return Promise.resolve({ user: this.cfg.user || '', password: this.cfg.password || '' });
      const key = 'vscpui-login:' + (this.app.project.name || '') + ':' + this.cfg.name;
      try {
        const saved = sessionStorage.getItem(key);
        if (saved) return Promise.resolve(JSON.parse(saved));
      } catch (e) {
        /* no storage */
      }
      return VscpUI.login(this.cfg, this.app).then((c) => {
        try {
          sessionStorage.setItem(key, JSON.stringify(c));
        } catch (e) {
          /* no storage */
        }
        return c;
      });
    }

    forgetCredentials() {
      try {
        sessionStorage.removeItem('vscpui-login:' + (this.app.project.name || '') + ':' + this.cfg.name);
      } catch (e) {
        /* no storage */
      }
    }

    connect() {
      this.stopped = false;
      clearTimeout(this.retryTimer);
      if (this.ws) return;
      this.setState('connecting');
      this.credentials()
        .then((c) => {
          if (this.stopped) return;
          this.login = c;
          this.open();
        })
        .catch((e) => this.setState('error', e.message));
    }

    disconnect() {
      this.stopped = true;
      clearTimeout(this.retryTimer);
      clearInterval(this.pingTimer);
      if (this.ws) {
        const ws = this.ws;
        this.ws = null;
        try {
          this.goodbye();
        } catch (e) {
          /* closing anyway */
        }
        ws.onclose = null;
        ws.close();
      }
      this.setState('disconnected');
    }

    goodbye() {}

    socket(url, protocols) {
      let ws;
      try {
        ws = new WebSocket(url, protocols);
      } catch (e) {
        this.setState('error', e.message);
        this.retry();
        return null;
      }
      ws.binaryType = 'arraybuffer';
      this.ws = ws;
      ws.onclose = (e) => {
        if (this.ws !== ws) return;
        this.ws = null;
        clearInterval(this.pingTimer);
        this.setState(this.stopped ? 'disconnected' : 'error', 'closed (' + e.code + (e.reason ? ', ' + e.reason : '') + ')');
        this.retry();
      };
      ws.onerror = () => {
        /* onclose follows */
      };
      return ws;
    }

    retry() {
      if (this.stopped) return;
      clearTimeout(this.retryTimer);
      this.retryTimer = setTimeout(() => this.connect(), this.retryMs);
      this.retryMs = Math.min(30000, this.retryMs * 2);
    }

    fail(why) {
      // A login that fails is not retried: the user must fix it
      this.app.log('error', this.cfg.name + ': ' + why);
      this.app.toast(this.cfg.name + ': ' + why, 'error', 6000);
      this.forgetCredentials();
      this.stopped = true;
      if (this.ws) {
        this.ws.onclose = null;
        this.ws.close();
        this.ws = null;
      }
      this.setState('error');
    }

    deliver(ev) {
      if (!ev) return;
      ev.conn = this.cfg.name;
      this.rxCount++;
      this.app.receive(ev);
    }

    send(ev) {
      if (this.state !== 'connected' || !this.ws) {
        this.app.toast(this.cfg.name + ' is not connected', 'warn');
        return false;
      }
      if (!ev.guid || ev.guid === V.ZERO_GUID) ev = Object.assign({}, ev, { guid: this.cfg.guid || V.ZERO_GUID });
      this.txCount++;
      return this.write(ev);
    }
  }

  // ---------------------------------------------------------------------------
  // ws1: text protocol, "C;COMMAND", "+;...", "-;...", "E;event"
  // ---------------------------------------------------------------------------

  class Ws1 extends Conn {
    open() {
      const ws = this.socket(this.url(':8884/ws1'));
      if (!ws) return;
      this.authed = false;
      ws.onmessage = (m) => {
        const text = typeof m.data === 'string' ? m.data : new TextDecoder().decode(m.data);
        for (const line of text.split(/\r?\n/)) if (line.trim()) this.handle(line.trim());
      };
    }

    handle(msg) {
      const p = msg.split(';');
      if (p[0] === 'E') {
        this.deliver(V.parseEventString(msg.slice(2)));
        return;
      }
      if (p[0] === '+') {
        if (p[1] === 'AUTH0') {
          let cipher;
          try {
            cipher = aesCbcZeroHex(this.cfg.key || VscpUI.DEFAULT_KEY, p[2], this.login.user + ':' + this.login.password);
          } catch (e) {
            this.fail(e.message);
            return;
          }
          this.ws.send('C;AUTH;' + p[2] + ';' + cipher);
        } else if (p[1] === 'AUTH1') {
          this.authed = true;
          this.ws.send('C;OPEN');
        } else if (p[1] === 'OPEN') {
          this.setState('connected', 'connected');
          // Keep the connection alive through proxies
          this.pingTimer = setInterval(() => this.ws && this.ws.send('C;NOOP'), 30000);
        }
        return;
      }
      if (p[0] === '-') {
        if (!this.authed) this.fail('login failed (' + p.slice(1).join(' ') + ')');
        else this.app.log('warn', this.cfg.name + ': ' + p.slice(1).join(' '));
      }
    }

    write(ev) {
      this.ws.send('E;' + V.eventString(ev));
      return true;
    }

    goodbye() {
      this.ws.send('C;CLOSE');
    }
  }

  // ---------------------------------------------------------------------------
  // ws2: JSON protocol
  // ---------------------------------------------------------------------------

  class Ws2 extends Conn {
    open() {
      const ws = this.socket(this.url(':8884/ws2'));
      if (!ws) return;
      this.authed = false;
      ws.onmessage = (m) => {
        const text = typeof m.data === 'string' ? m.data : new TextDecoder().decode(m.data);
        let o;
        try {
          o = JSON.parse(text);
        } catch (e) {
          this.app.log('warn', this.cfg.name + ': not JSON: ' + text.slice(0, 80));
          return;
        }
        this.handle(o);
      };
    }

    cmd(command, args) {
      this.ws.send(JSON.stringify({ type: 'CMD', command, args: args === undefined ? null : args }));
    }

    handle(o) {
      const type = o.type;
      if (type === 'EVENT' || type === 'E') {
        this.deliver(V.parseEventJson(o.event));
        return;
      }
      if (type === '+') {
        // The server's greeting has no command: {type:'+', args:['AUTH0', sid]}
        if ((!o.command || o.command === 'AUTH') && Array.isArray(o.args) && o.args[0] === 'AUTH0') {
          let cipher;
          try {
            cipher = aesCbcZeroHex(this.cfg.key || VscpUI.DEFAULT_KEY, o.args[1], this.login.user + ':' + this.login.password);
          } catch (e) {
            this.fail(e.message);
            return;
          }
          this.cmd('AUTH', { iv: o.args[1], crypto: cipher });
        } else if (o.command === 'AUTH') {
          this.authed = true;
          this.cmd('OPEN');
        } else if (o.command === 'OPEN') {
          this.setState('connected', 'connected');
          this.pingTimer = setInterval(() => this.ws && this.cmd('NOOP'), 30000);
        }
        return;
      }
      if (type === '-') {
        const why = (o.command || '') + ' ' + (o.errstr || o.errcode || '');
        if (!this.authed) this.fail('login failed (' + why.trim() + ')');
        else this.app.log('warn', this.cfg.name + ': ' + why);
      }
    }

    write(ev) {
      this.ws.send(JSON.stringify({ type: 'EVENT', event: V.eventJson(ev) }));
      return true;
    }

    goodbye() {
      this.cmd('CLOSE');
    }
  }

  // ---------------------------------------------------------------------------
  // MQTT 3.1.1 over websocket
  // ---------------------------------------------------------------------------

  const enc = new TextEncoder();
  const dec = new TextDecoder();

  function mqStr(s) {
    const b = enc.encode(s);
    return [b.length >> 8, b.length & 255, ...b];
  }

  function mqPacket(first, body) {
    const len = [];
    let n = body.length;
    do {
      let d = n % 128;
      n = Math.floor(n / 128);
      if (n > 0) d |= 128;
      len.push(d);
    } while (n > 0);
    return Uint8Array.from([first, ...len, ...body]);
  }

  // MQTT topic filter match ("+" and "#")
  function topicMatch(filter, topic) {
    const f = filter.split('/');
    const t = topic.split('/');
    for (let i = 0; i < f.length; i++) {
      if (f[i] === '#') return true;
      if (i >= t.length) return false;
      if (f[i] !== '+' && f[i] !== t[i]) return false;
    }
    return f.length === t.length;
  }
  VscpUI.topicMatch = topicMatch;

  class Mqtt extends Conn {
    open() {
      const ws = this.socket(this.url(':9001/mqtt'), ['mqtt']);
      if (!ws) return;
      this.buf = new Uint8Array(0);
      this.pid = 1;
      ws.onopen = () => {
        const user = this.login.user;
        const pass = this.login.password;
        let flags = 0x02; // clean session
        if (user) flags |= 0x80;
        if (pass) flags |= 0x40;
        const keep = U.int(this.cfg.keepalive, 60);
        const id = this.cfg.clientId || 'vscpui-' + Math.random().toString(16).slice(2, 10);
        const body = [...mqStr('MQTT'), 4, flags, keep >> 8, keep & 255, ...mqStr(id)];
        if (user) body.push(...mqStr(user));
        if (pass) body.push(...mqStr(pass));
        ws.send(mqPacket(0x10, body));
        if (keep > 0) this.pingTimer = setInterval(() => this.ws && this.ws.send(Uint8Array.from([0xc0, 0])), (keep * 1000) / 2);
      };
      ws.onmessage = (m) => {
        const chunk = new Uint8Array(m.data);
        const b = new Uint8Array(this.buf.length + chunk.length);
        b.set(this.buf);
        b.set(chunk, this.buf.length);
        this.buf = b;
        this.parse();
      };
    }

    parse() {
      for (;;) {
        const b = this.buf;
        if (b.length < 2) return;
        let len = 0;
        let mul = 1;
        let i = 1;
        let d;
        do {
          if (i >= b.length) return;
          d = b[i++];
          len += (d & 127) * mul;
          mul *= 128;
        } while (d & 128);
        if (b.length < i + len) return;
        this.packet(b[0], b.subarray(i, i + len));
        this.buf = b.slice(i + len);
      }
    }

    packet(first, p) {
      const type = first >> 4;
      if (type === 2) {
        // CONNACK
        if (p[1] !== 0) {
          const why = ['', 'bad protocol version', 'client id rejected', 'server unavailable', 'bad user name or password', 'not authorized'][p[1]] || 'refused (' + p[1] + ')';
          this.fail('login failed (' + why + ')');
          return;
        }
        const topics = this.subscriptions();
        if (topics.length) {
          const body = [this.pid >> 8, this.pid & 255];
          this.pid++;
          for (const t of topics) body.push(...mqStr(t), Math.min(1, U.int(this.cfg.qos, 0)));
          this.ws.send(mqPacket(0x82, body));
        }
        this.setState('connected', 'connected');
      } else if (type === 3) {
        // PUBLISH
        const qos = (first >> 1) & 3;
        const tl = (p[0] << 8) | p[1];
        const topic = dec.decode(p.subarray(2, 2 + tl));
        let o = 2 + tl;
        if (qos > 0) {
          const id = [p[o], p[o + 1]];
          o += 2;
          this.ws.send(Uint8Array.from([0x40, 2, ...id]));
        }
        this.message(topic, p.subarray(o));
      }
      // SUBACK, PUBACK and PINGRESP need nothing
    }

    subscriptions() {
      const s = this.cfg.subscribe;
      const list = Array.isArray(s) ? s : String(s == null ? 'vscp/#' : s).split(/\n|,/);
      return list.map((x) => x.trim()).filter(Boolean);
    }

    message(topic, payload) {
      const text = dec.decode(payload);
      let ev = null;
      const t = text.trim();
      if (t.startsWith('{')) {
        try {
          ev = V.parseEventJson(JSON.parse(t));
        } catch (e) {
          ev = null;
        }
      } else if (/^\d+,\d+,\d+,/.test(t)) {
        ev = V.parseEventString(t);
      }
      if (ev) {
        ev.topic = topic;
        this.deliver(ev);
      } else if (this.app.opts.onMqtt) {
        this.app.opts.onMqtt(topic, text, this);
      }
      // Scripts can listen for plain MQTT messages too
      this.app.runScript(null, 'mqtt', { topic, value: text, connection: this.cfg.name });
    }

    topicFor(ev) {
      const g = V.guidBytes(ev.guid);
      const vars = {
        guid: V.normGuid(ev.guid),
        class: ev.vscpClass,
        type: ev.vscpType,
        nickname: (g[14] << 8) | g[15],
        index: (V.address(ev).index || 0),
      };
      return String(this.cfg.publish || 'vscp/{{guid}}/{{class}}/{{type}}').replace(/\{\{\s*(\w+)\s*\}\}/g, (m, k) =>
        vars[k] !== undefined ? String(vars[k]) : m
      );
    }

    write(ev) {
      this.publish(this.topicFor(ev), JSON.stringify(V.eventJson(ev)));
      return true;
    }

    publish(topic, text, qos, retain) {
      const q = Math.min(1, U.int(qos != null ? qos : this.cfg.pubQos, 0));
      const body = [...mqStr(topic)];
      if (q) {
        body.push(this.pid >> 8, this.pid & 255);
        this.pid = (this.pid % 65535) + 1;
      }
      body.push(...enc.encode(text));
      this.ws.send(mqPacket(0x30 | (q << 1) | ((retain != null ? retain : this.cfg.retain) ? 1 : 0), body));
    }

    goodbye() {
      this.ws.send(Uint8Array.from([0xe0, 0]));
    }
  }


  // ---------------------------------------------------------------------------
  // variable: the variables of vscpl2drv-variable, the VSCP variable driver.
  // Its websocket interface speaks JSON: {cmd: 'get', name, id} gets
  // {id, ok, variable}, and updates come as {event: 'update', variable}.
  // Project variables linked to the connection (conn, remote) and, with
  // mirror, every variable of the driver are ui.vars: widgets show them and
  // a value a widget or script sets is written to the driver.
  // ---------------------------------------------------------------------------

  const REQUEST_TIMEOUT_MS = 10000;

  class VarConn extends Conn {
    constructor(cfg, app) {
      super(cfg, app);
      this.remote = Object.create(null); // Driver name -> the variable as the driver sends it
      this.pending = new Map(); // Request id -> { resolve, reject, timer }
      this.nextId = 1;
      this.setSeq = Object.create(null); // Driver name -> number of the last set
      this.access = null; // 'read', 'write' or 'create' after a login; null without users
    }

    get carriesEvents() {
      return false;
    }

    // The name a driver variable has in ui.vars when the driver is mirrored
    mirrorName(remoteName) {
      return (this.cfg.prefix || '') + String(remoteName).replace(/[^\w$]/g, '_');
    }

    // ui.vars name -> driver name, for the project variables linked here
    links() {
      const m = new Map();
      for (const d of this.app.project.variables || []) {
        if (d && d.name && d.conn === this.cfg.name) m.set(d.name, String(d.remote || d.name).trim());
      }
      return m;
    }

    // The ui.vars names that show a driver variable
    uiNames(remoteName) {
      const out = [];
      for (const [ui, r] of this.links()) if (r === remoteName) out.push(ui);
      if (this.cfg.mirror) {
        const n = this.mirrorName(remoteName);
        if (!out.includes(n)) out.push(n);
      }
      return out;
    }

    // The driver variable a ui.vars name shows, or null
    remoteName(uiName) {
      const l = this.links().get(uiName);
      if (l) return l;
      if (this.cfg.mirror) for (const r of Object.keys(this.remote)) if (this.mirrorName(r) === uiName) return r;
      return null;
    }

    open() {
      let url = this.url(':8885/variables');
      // Browsers can not set an Authorization header on a websocket
      if (this.cfg.token) url += (url.includes('?') ? '&' : '?') + 'token=' + encodeURIComponent(this.cfg.token);
      const ws = this.socket(url);
      if (!ws) return;
      const closed = ws.onclose;
      ws.onclose = (e) => {
        this.rejectAll('the connection closed');
        closed(e);
      };
      ws.onopen = () => this.start(ws);
      ws.onmessage = (m) => {
        const text = typeof m.data === 'string' ? m.data : new TextDecoder().decode(m.data);
        if (!text.startsWith('{')) return; // The answer to the text command NOOP (keep alive)
        let o;
        try {
          o = JSON.parse(text);
        } catch (e) {
          this.app.log('warn', this.cfg.name + ': not JSON: ' + text.slice(0, 80));
          return;
        }
        this.handle(o);
      };
    }

    // Log in, get the variables and their values, and ask for updates
    async start(ws) {
      try {
        this.access = null;
        if (this.login && this.login.user) {
          const r = await this.request({ cmd: 'login', user: this.login.user, password: this.login.password }, true);
          if (!r.ok) {
            this.fail('login failed (' + (r.error || 'refused') + ')');
            return;
          }
          this.access = r.access || null;
        }
        const l = await this.request({ cmd: 'list' }, true);
        if (!l.ok) {
          this.fail(l.error || 'the variables could not be listed');
          return;
        }
        this.remote = Object.create(null);
        for (const v of l.variables || []) if (v && v.name) this.remote[v.name] = v;
        const linked = [...new Set(this.links().values())];
        for (const n of linked) if (!this.remote[n]) this.app.log('warn', this.cfg.name + ': the driver has no variable ' + n);
        const names = linked.filter((n) => this.remote[n]);
        // All variables when they are mirrored (then also created and deleted ones), else the linked ones
        if (this.cfg.mirror || names.length) {
          const r = await this.request(this.cfg.mirror ? { cmd: 'subscribe', mode: 'change' } : { cmd: 'subscribe', names, mode: 'change' }, true);
          if (!r.ok) this.app.log('warn', this.cfg.name + ': ' + (r.error || 'subscribe failed'));
        }
        if (this.ws !== ws) return;
        for (const v of Object.values(this.remote)) this.show(v);
        this.setState('connected', 'connected' + (this.access ? ' (' + this.access + ')' : ''));
        clearInterval(this.pingTimer);
        // Keep the connection alive through proxies
        this.pingTimer = setInterval(() => this.ws && this.ws.readyState === 1 && this.ws.send('NOOP'), 30000);
      } catch (e) {
        if (this.ws === ws) this.setState('error', e.message);
      }
    }

    // A request; the promise gets the driver's response ({ ok, error, ... })
    request(o, starting) {
      return new Promise((resolve, reject) => {
        if (!this.ws || this.ws.readyState !== 1 || (!starting && this.state !== 'connected')) {
          reject(new Error(this.cfg.name + ' is not connected'));
          return;
        }
        const id = this.nextId++;
        const timer = setTimeout(() => {
          this.pending.delete(id);
          reject(new Error(this.cfg.name + ': no answer to ' + o.cmd));
        }, REQUEST_TIMEOUT_MS);
        this.pending.set(id, { resolve, reject, timer });
        this.ws.send(JSON.stringify(Object.assign({}, o, { id })));
      });
    }

    rejectAll(why) {
      for (const p of this.pending.values()) {
        clearTimeout(p.timer);
        p.reject(new Error(this.cfg.name + ': ' + why));
      }
      this.pending.clear();
    }

    handle(o) {
      if (o.event) {
        if ((o.event === 'update' || o.event === 'timer' || o.event === 'created') && o.variable && o.variable.name) {
          this.remote[o.variable.name] = o.variable;
          this.show(o.variable);
        } else if (o.event === 'deleted' && o.name) {
          delete this.remote[o.name];
          this.app.log('info', this.cfg.name + ': the variable ' + o.name + ' was deleted');
        }
        return;
      }
      const p = o.id != null ? this.pending.get(o.id) : null;
      if (p) {
        this.pending.delete(o.id);
        clearTimeout(p.timer);
        p.resolve(o);
      }
    }

    // A value of the driver into ui.vars (not written back to the driver)
    show(v) {
      for (const n of this.uiNames(v.name)) this.app.setFromRemote(n, v.value);
    }

    // Show the driver's value again (a write that was refused)
    restore(remoteName) {
      setTimeout(() => {
        const v = this.remote[remoteName];
        if (v) this.show(v);
      }, 0);
    }

    // A ui.vars value was set by a widget or a script: write it to the driver
    localChange(uiName, value) {
      const r = this.remoteName(uiName);
      if (!r) return;
      const v = this.remote[r];
      if (this.state !== 'connected') {
        this.app.log('warn', this.cfg.name + ' is not connected: ' + r + ' is not written');
        return;
      }
      if ((v && v.access !== 'rw') || this.access === 'read') {
        this.app.toast(r + (v && v.access !== 'rw' ? ' is read only' : ': no right to write'), 'warn');
        this.restore(r);
        return;
      }
      const seq = (this.setSeq[r] = (this.setSeq[r] || 0) + 1);
      this.write1(r, value)
        .then((res) => {
          if (!res.ok) {
            this.app.log('warn', this.cfg.name + ': ' + r + ': ' + res.error);
            this.app.toast(r + ': ' + res.error, 'warn');
            this.restore(r);
            return;
          }
          this.remote[r] = res.variable;
          // The driver may have changed the value (rounded it to its type): show what it has,
          // unless a newer write is on its way
          if (seq === this.setSeq[r]) this.show(res.variable);
        })
        .catch((e) => this.app.log('warn', e.message));
    }

    write1(name, value) {
      return this.request({ cmd: 'set', name, value });
    }

    write() {
      this.app.log('warn', this.cfg.name + ' is a variable driver connection: it does not send VSCP events');
      return false;
    }

    disconnect() {
      super.disconnect();
      this.rejectAll('disconnected');
    }

    // ui.connection('variables') in scripts
    scriptApi() {
      const ok = (r) => {
        if (!r.ok) throw new Error(r.error || 'refused');
        return r;
      };
      const copy = (v) => (v ? JSON.parse(JSON.stringify(v)) : null);
      const keep = (r) => {
        if (r.variable && r.variable.name) this.remote[r.variable.name] = r.variable;
        return r;
      };
      return {
        // The variables as the driver last sent them (name, type, value, access, ...)
        variables: () => Object.values(this.remote).map(copy),
        variable: (name) => copy(this.remote[name]),
        access: () => this.access,
        get: (name) => this.request({ cmd: 'get', name }).then(ok).then(keep).then((r) => r.variable.value),
        set: (name, value) => this.write1(name, value).then(ok).then(keep).then((r) => r.variable.value),
        // options: type, size, persistent, value, description, unit
        create: (name, options) => this.request(Object.assign({}, options || {}, { cmd: 'create', name })).then(ok).then(keep).then((r) => copy(r.variable)),
        remove: (name) => this.request({ cmd: 'delete', name }).then(ok).then(() => true),
        // Send variables at an interval (seconds, 0 stops); no names: all
        timer: (names, seconds) => {
          const o = { cmd: 'timer', interval: Number(seconds) || 0 };
          if (names != null && names !== '*') o.names = [].concat(names);
          return this.request(o).then(ok).then((r) => r.timers);
        },
        mdf: () => this.request({ cmd: 'mdf' }).then(ok).then((r) => r.mdf),
        request: (o) => this.request(o),
      };
    }
  }

  // Default key of the VSCP websocket servers (change it on your server!)
  VscpUI.DEFAULT_KEY = '2DBB079A38985AF00EBEEFE22F9FFA0E';

  // The app made from the project (Android or iOS) gives the page the object
  // VscpAppNative: host() is the server set in the app's settings,
  // openSettings() opens them. Outside an app there is no such object.
  VscpUI.inApp = function () {
    return typeof window !== 'undefined' && !!window.VscpAppNative;
  };
  VscpUI.appHost = function () {
    try {
      if (!VscpUI.inApp() || typeof window.VscpAppNative.host !== 'function') return '';
      const h = String(window.VscpAppNative.host() || '').trim();
      // A host name, an IPv4 address or an [IPv6] address, nothing more
      return /^(\[[0-9a-f:.]+\]|[a-z0-9.-]+)$/i.test(h) ? h : '';
    } catch (e) {
      return '';
    }
  };
  VscpUI.appSettings = function () {
    if (VscpUI.inApp() && typeof window.VscpAppNative.openSettings === 'function') window.VscpAppNative.openSettings();
  };

  VscpUI.connectionTypes = { ws1: Ws1, ws2: Ws2, mqtt: Mqtt, variable: VarConn };

  VscpUI.connection = function (cfg, app) {
    const C = VscpUI.connectionTypes[cfg.type] || Ws2;
    const c = new C(cfg, app);
    // Raw MQTT publishing for scripts: ui.connection('broker').publish(...)
    return c;
  };

  // Ask for a user name and password
  VscpUI.login = function (cfg, app) {
    return new Promise((resolve, reject) => {
      const box = U.el('div', 'vui-login', app.appEl || document.body);
      box.innerHTML =
        '<form class="vui-card vui-login-form"><div class="vui-login-title"></div>' +
        '<label>User name<input name="u" autocomplete="username"></label>' +
        '<label>Password<input name="p" type="password" autocomplete="current-password"></label>' +
        '<div class="vui-login-buttons"><button type="button" class="vui-btn vui-btn-text" data-cancel>Cancel</button>' +
        '<button class="vui-btn">Log in</button></div></form>';
      box.querySelector('.vui-login-title').textContent = 'Log in to ' + cfg.name;
      const f = box.querySelector('form');
      f.u.value = cfg.user || '';
      f.onsubmit = (e) => {
        e.preventDefault();
        box.remove();
        resolve({ user: f.u.value, password: f.p.value });
      };
      box.querySelector('[data-cancel]').onclick = () => {
        box.remove();
        reject(new Error('login cancelled'));
      };
      (cfg.user ? f.p : f.u).focus();
    });
  };
})(typeof window !== 'undefined' ? window : globalThis);
