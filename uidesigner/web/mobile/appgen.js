/*
  VSCP Works UI designer: Android and iOS apps from a project

  generate() makes the files of a folder with
    www/       the exported web site (index.html, app.js and the runtime)
    android/   an Android Studio project (Kotlin): the site in the WebView
    ios/       an Xcode project (Swift): the site in a WKWebView
    .github/workflows/build.yml   builds both on GitHub
    README.md  how to build and install them

  The same file runs in the designer (a browser) and in Node
  (tools/vscpui-app.js).

  This file is part of VSCP Works (https://www.vscp.org)
  The MIT License (MIT)
  Copyright (c) 2000-2027 Ake Hedman, the VSCP project <info@vscp.org>
*/

(function (root, factory) {
  if (typeof module === 'object' && module.exports) module.exports = factory();
  else root.VscpAppGen = factory();
})(typeof self !== 'undefined' ? self : this, function () {
  'use strict';

  // The template files, in the mobile folder next to this file
  const TEMPLATES = [
    'android/gitignore',
    'android/build.gradle.kts',
    'android/gradle.properties',
    'android/gradle/wrapper/gradle-wrapper.properties',
    'android/settings.gradle.kts',
    'android/app/build.gradle.kts',
    'android/app/src/main/AndroidManifest.xml',
    'android/app/src/main/java/__PACKAGE_PATH__/MainActivity.kt',
    'android/app/src/main/res/drawable/ic_launcher_foreground.xml',
    'android/app/src/main/res/values/config.xml',
    'android/app/src/main/res/values/strings.xml',
    'android/app/src/main/res/values/themes.xml',
    'android/app/src/main/res/xml/network_security_config.xml',
    'android/app/src/main/res/xml/shortcuts.xml',
    'ios/gitignore',
    'ios/VscpApp.xcodeproj/project.pbxproj',
    'ios/VscpApp.xcodeproj/project.xcworkspace/contents.xcworkspacedata',
    'ios/VscpApp.xcodeproj/xcshareddata/xcschemes/VscpApp.xcscheme',
    'ios/VscpApp/Assets.xcassets/AppIcon.appiconset/Contents.json',
    'ios/VscpApp/Assets.xcassets/Contents.json',
    'ios/VscpApp/Info.plist',
    'ios/VscpApp/Settings.bundle/Root.plist',
    'ios/VscpApp/VscpApp.swift',
    'ios/VscpApp/WebViewController.swift',
    'github-build.yml',
    'README.md',
  ];

  // Words Java or Kotlin do not take as a part of a package name
  const KEYWORDS = new Set(
    (
      'abstract as assert boolean break byte case catch char class const continue default do double else enum extends false final finally float for fun goto if implements import in instanceof int interface is long native new null object package private protected public return short static strictfp super switch synchronized this throw throws transient true try typealias typeof val var void volatile when while'
    ).split(' ')
  );

  const HOST_RE = /^(\[[0-9A-Fa-f:.]+\]|[A-Za-z0-9.-]+)$/;
  const LOCAL_RE = /^wss?:\/\/(localhost|127\.0\.0\.1|\[::1\])(?=[:/]|$)/i;

  function slug(s) {
    let r = String(s || '')
      .toLowerCase()
      .replace(/[^a-z0-9]+/g, '');
    if (!r) r = 'app';
    if (/^[0-9]/.test(r)) r = 'app' + r;
    return r;
  }

  function color(c, def) {
    c = String(c || '').trim();
    if (/^#[0-9a-f]{3}$/i.test(c)) c = '#' + c[1] + c[1] + c[2] + c[2] + c[3] + c[3];
    return /^#[0-9a-f]{6}$/i.test(c) ? c.toUpperCase() : def;
  }

  // Do the connections of the project need a server set in the app?
  function needsServer(project) {
    const conns = (project && project.connections) || [];
    return conns.some((c) => !String(c.url || '').trim() || LOCAL_RE.test(String(c.url).trim()));
  }

  // The settings of the apps, from the project (and what was chosen before)
  function defaults(project) {
    const p = project || {};
    const t = p.theme || {};
    const saved = p.mobileApp || {};
    const name = String(p.title || p.name || 'VSCP').trim();
    const d = {
      appName: name,
      appId: 'org.vscp.ui.' + slug(p.name || name),
      versionName: '1.0',
      versionCode: 1,
      server: '',
      keepScreenOn: true,
      iconColor: color(t.primary, '#1F60C4'),
      iosTeam: '',
    };
    for (const k of Object.keys(d)) if (saved[k] !== undefined && saved[k] !== null) d[k] = saved[k];
    return d;
  }

  // The settings with the errors in them, or { opts } when they are right
  function check(o) {
    const e = [];
    const r = Object.assign({}, o);
    r.appName = String(r.appName || '')
      .replace(/[\u0000-\u001f\u007f]/g, ' ')
      .trim();
    if (!r.appName) e.push('Give the app a name');
    if (r.appName.length > 50) e.push('The app name is long: at most 50 characters');
    r.appId = String(r.appId || '').trim();
    const parts = r.appId.split('.');
    if (!/^[A-Za-z][A-Za-z0-9_]*(\.[A-Za-z][A-Za-z0-9_]*)+$/.test(r.appId))
      e.push('The app id is words with dots between them, as org.example.myhome: letters, digits and _, each word starting with a letter');
    else if (parts.some((w) => KEYWORDS.has(w))) e.push('The app id has a word Android does not take in it: ' + parts.filter((w) => KEYWORDS.has(w)).join(', '));
    r.versionName = String(r.versionName || '').trim();
    if (!/^[0-9]+(\.[0-9]+){0,2}$/.test(r.versionName)) e.push('The version is as 1.0 or 1.2.3');
    r.versionCode = Number(r.versionCode);
    if (!Number.isInteger(r.versionCode) || r.versionCode < 1 || r.versionCode > 2100000000) e.push('The build number is a whole number from 1');
    r.server = String(r.server || '').trim();
    if (r.server && !HOST_RE.test(r.server)) e.push('The server is a name or an address, as 192.168.1.10 or vscp.local, without ws:// and without a port');
    r.keepScreenOn = r.keepScreenOn !== false;
    r.iconColor = color(r.iconColor, '');
    if (!r.iconColor) e.push('The icon colour is as #1f60c4');
    r.iosTeam = String(r.iosTeam || '')
      .trim()
      .toUpperCase();
    if (r.iosTeam && !/^[A-Z0-9]{10}$/.test(r.iosTeam)) e.push('The Apple team id is 10 letters and digits (Xcode: Settings, Accounts)');
    return e.length ? { errors: e } : { opts: r };
  }

  function xml(s) {
    return String(s).replace(/[&<>"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&apos;' })[c]);
  }

  // A string resource of Android: XML, and \ ' " @ ? have meanings
  function androidString(s) {
    let r = String(s)
      .replace(/\\/g, '\\\\')
      .replace(/'/g, "\\'")
      .replace(/"/g, '\\"');
    r = xml(r).replace(/&apos;/g, "'").replace(/&quot;/g, '"');
    if (/^[@?]/.test(r)) r = '\\' + r;
    return r;
  }

  function fill(text, vals) {
    return text.replace(/\{\{([A-Z_]+)\}\}/g, (m, k) => {
      if (!(k in vals)) throw new Error('No value for ' + m);
      return String(vals[k]);
    });
  }

  ///////////////////////////////////////////////////////////////////////////
  // The default icon: a white gauge on the icon colour
  //
  // Drawn in the 108 x 108 units of an Android adaptive icon (the vector
  // in ic_launcher_foreground.xml); size px shows the square from..to.

  function drawGauge(size, rgb, from, to) {
    const px = new Uint8Array(size * size * 3);
    const scale = (to - from) / size;
    const segDist = (x, y, ax, ay, bx, by) => {
      const dx = bx - ax;
      const dy = by - ay;
      let t = ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy);
      t = Math.max(0, Math.min(1, t));
      return Math.hypot(x - ax - t * dx, y - ay - t * dy);
    };
    const inside = (x, y) => {
      // The arc: centre 54,62, radius 20, the upper half, 5 wide, round ends
      const r = Math.hypot(x - 54, y - 62);
      if (y <= 62 && Math.abs(r - 20) <= 2.5) return true;
      if (Math.hypot(x - 34, y - 62) <= 2.5 || Math.hypot(x - 74, y - 62) <= 2.5) return true;
      // The needle and its hub
      if (segDist(x, y, 54, 62, 65, 47) <= 2) return true;
      return r <= 4;
    };
    const N = 3;
    for (let j = 0; j < size; j++) {
      for (let i = 0; i < size; i++) {
        let hit = 0;
        for (let sy = 0; sy < N; sy++)
          for (let sx = 0; sx < N; sx++) if (inside(from + (i + (sx + 0.5) / N) * scale, from + (j + (sy + 0.5) / N) * scale)) hit++;
        const a = hit / (N * N);
        const o = (j * size + i) * 3;
        for (let c = 0; c < 3; c++) px[o + c] = Math.round(rgb[c] * (1 - a) + 255 * a);
      }
    }
    return px;
  }

  const CRC = (() => {
    const t = new Uint32Array(256);
    for (let n = 0; n < 256; n++) {
      let c = n;
      for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
      t[n] = c >>> 0;
    }
    return t;
  })();
  function crc32(d, c) {
    c = c === undefined ? 0xffffffff : c;
    for (let i = 0; i < d.length; i++) c = CRC[(c ^ d[i]) & 255] ^ (c >>> 8);
    return c;
  }

  // zlib data without compression, when nothing better is at hand
  function storedZlib(d) {
    const blocks = Math.max(1, Math.ceil(d.length / 65535));
    const out = new Uint8Array(2 + blocks * 5 + d.length + 4);
    out[0] = 0x78;
    out[1] = 0x01;
    let o = 2;
    for (let b = 0; b < blocks; b++) {
      const part = d.subarray(b * 65535, Math.min(d.length, (b + 1) * 65535));
      out[o++] = b === blocks - 1 ? 1 : 0;
      out[o++] = part.length & 255;
      out[o++] = part.length >> 8;
      out[o++] = ~part.length & 255;
      out[o++] = (~part.length >> 8) & 255;
      out.set(part, o);
      o += part.length;
    }
    let a = 1;
    let b2 = 0;
    for (let i = 0; i < d.length; i++) {
      a = (a + d[i]) % 65521;
      b2 = (b2 + a) % 65521;
    }
    const adler = ((b2 << 16) | a) >>> 0;
    out[o++] = adler >>> 24;
    out[o++] = (adler >>> 16) & 255;
    out[o++] = (adler >>> 8) & 255;
    out[o++] = adler & 255;
    return out;
  }

  // An RGB picture as a PNG file; deflate (optional) gives zlib data
  async function png(size, rgb, deflate) {
    const raw = new Uint8Array(size * (size * 3 + 1));
    for (let y = 0; y < size; y++) raw.set(rgb.subarray(y * size * 3, (y + 1) * size * 3), y * (size * 3 + 1) + 1);
    const z = deflate ? await deflate(raw) : storedZlib(raw);
    const chunks = [];
    const chunk = (type, data) => {
      const head = new Uint8Array(8);
      const dv = new DataView(head.buffer);
      dv.setUint32(0, data.length);
      for (let i = 0; i < 4; i++) head[4 + i] = type.charCodeAt(i);
      const crc = (crc32(data, crc32(head.subarray(4))) ^ 0xffffffff) >>> 0;
      const tail = new Uint8Array(4);
      new DataView(tail.buffer).setUint32(0, crc);
      chunks.push(head, data, tail);
    };
    const ihdr = new Uint8Array(13);
    const dv = new DataView(ihdr.buffer);
    dv.setUint32(0, size);
    dv.setUint32(4, size);
    ihdr[8] = 8; // bits
    ihdr[9] = 2; // RGB
    chunk('IHDR', ihdr);
    chunk('IDAT', z);
    chunk('IEND', new Uint8Array(0));
    const sig = new Uint8Array([137, 80, 78, 71, 13, 10, 26, 10]);
    const all = new Uint8Array(sig.length + chunks.reduce((n, c) => n + c.length, 0));
    all.set(sig, 0);
    let o = sig.length;
    for (const c of chunks) {
      all.set(c, o);
      o += c.length;
    }
    return all;
  }

  function hexRgb(c) {
    return [1, 3, 5].map((i) => parseInt(c.substr(i, 2), 16));
  }

  ///////////////////////////////////////////////////////////////////////////
  // generate
  //
  // a.project     the project (an object)
  // a.options     the app settings (see defaults and check)
  // a.site        the web site: [{ path, data }] (index.html, app.js, ...)
  // a.template    async (path) => text of a template file
  // a.deflate     optional: async (bytes) => zlib data
  // a.icon        optional: { android: PNG 432 x 432 with transparency,
  //               ios: PNG 1024 x 1024 without } made from a picture
  //
  // Returns [{ path, data }], data a string or bytes.

  async function generate(a) {
    const c = check(a.options || defaults(a.project));
    if (c.errors) throw new Error(c.errors.join('. '));
    const o = c.opts;
    const p = a.project || {};
    const dark = (p.theme || {}).mode === 'dark';
    const windowBg = color((p.theme || {}).background, dark ? '#111217' : '#EEF1F4');
    const needs = needsServer(p) && !o.server;
    const vals = {
      APP_NAME: o.appName,
      APP_NAME_ANDROID: androidString(o.appName),
      APP_NAME_PLIST: xml(o.appName),
      APP_ID: o.appId,
      PROJECT_SLUG: slug(p.name || o.appName),
      VERSION_NAME: o.versionName,
      VERSION_CODE: String(o.versionCode),
      DEFAULT_SERVER: o.server,
      NEEDS_SERVER: needs ? 'true' : 'false',
      KEEP_SCREEN_ON: o.keepScreenOn ? 'true' : 'false',
      ICON_COLOR: o.iconColor,
      WINDOW_BG: windowBg,
      THEME_PARENT: dark ? 'android:Theme.Material.NoActionBar' : 'android:Theme.Material.Light.NoActionBar',
      IOS_STYLE: dark ? 'Dark' : 'Light',
      IOS_TEAM: o.iosTeam,
      SERVER_TEXT: o.server
        ? 'The connections without a server of their own (or with localhost) go to ' + o.server + ', which can be changed in the app.'
        : needs
          ? 'The app asks for the VSCP server at the first start: a connection of the interface has no server of its own, or has localhost (on a phone, localhost is the phone).'
          : 'The connections of the interface have servers of their own.',
      DATE: new Date().toISOString().slice(0, 10),
    };
    const files = [];
    for (const t of TEMPLATES) {
      let path = t;
      if (t === 'github-build.yml') path = '.github/workflows/build.yml';
      // Kept without the dot here: the designer's server serves no dot files
      if (/(^|\/)gitignore$/.test(t)) path = t.replace(/gitignore$/, '.gitignore');
      path = path.replace('__PACKAGE_PATH__', o.appId.replace(/\./g, '/'));
      files.push({ path, data: fill(await a.template(t), vals) });
    }

    // Android icon: the gauge (a vector, also the monochrome icon), or a picture
    const fg = a.icon && a.icon.android ? '@drawable/ic_launcher_image' : '@drawable/ic_launcher_foreground';
    files.push({
      path: 'android/app/src/main/res/mipmap-anydpi-v26/ic_launcher.xml',
      data:
        '<?xml version="1.0" encoding="utf-8"?>\n<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">\n' +
        '    <background android:drawable="@color/ic_launcher_background" />\n' +
        '    <foreground android:drawable="' +
        fg +
        '" />\n' +
        (a.icon && a.icon.android ? '' : '    <monochrome android:drawable="' + fg + '" />\n') +
        '</adaptive-icon>\n',
    });
    if (a.icon && a.icon.android) files.push({ path: 'android/app/src/main/res/drawable-nodpi/ic_launcher_image.png', data: a.icon.android });

    // iOS icon: 1024 x 1024 without transparency; iOS rounds the corners
    const ios = a.icon && a.icon.ios ? a.icon.ios : await png(1024, drawGauge(1024, hexRgb(o.iconColor), 18, 90), a.deflate);
    files.push({ path: 'ios/VscpApp/Assets.xcassets/AppIcon.appiconset/icon-1024.png', data: ios });

    for (const f of a.site) files.push({ path: 'www/' + f.path, data: f.data });
    return files;
  }

  return { TEMPLATES, defaults, check, needsServer, generate, slug, png, drawGauge };
});
