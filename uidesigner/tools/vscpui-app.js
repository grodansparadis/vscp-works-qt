#!/usr/bin/env node
/*
  Make the Android and iOS app projects of a VSCP Works UI designer project,
  as the designer does (Export, Android and iOS app).

    node vscpui-app.js <project.json> <folder> [options]

    --name <text>         the app name (default: the project's title)
    --id <id>             the app id, as org.example.home
    --version <x.y.z>     the version shown to people (default 1.0)
    --build <n>           the build number (default 1)
    --server <host>       the VSCP server, for connections without one
    --team <id>           the Apple team id (10 characters)
    --icon-color <#rgb>   the icon colour (default: the theme's primary)
    --screen-may-sleep    do not keep the screen on

  This file is part of VSCP Works (https://www.vscp.org)
  The MIT License (MIT)
  Copyright (c) 2000-2026 Ake Hedman, the VSCP project <info@vscp.org>
*/

'use strict';

const fs = require('fs');
const os = require('os');
const path = require('path');
const zlib = require('zlib');

const WEB = path.join(__dirname, '..', 'web');
const AppGen = require(path.join(WEB, 'mobile', 'appgen.js'));

function usage(msg) {
  if (msg) console.error(msg);
  console.error('Usage: node vscpui-app.js <project.json> <folder> [--name text] [--id org.example.app] [--version 1.0] [--build 1] [--server host] [--team id] [--icon-color #1f60c4] [--screen-may-sleep]');
  process.exit(2);
}

function siteFiles(base) {
  const out = [];
  const walk = (dir) => {
    for (const e of fs.readdirSync(dir, { withFileTypes: true })) {
      const full = path.join(dir, e.name);
      if (e.isDirectory()) walk(full);
      else if (e.isFile()) out.push(path.relative(base, full).split(path.sep).join('/'));
    }
  };
  walk(base);
  return out.sort();
}

async function main() {
  const args = process.argv.slice(2);
  const pos = [];
  const opt = {};
  const flags = { '--name': 'appName', '--id': 'appId', '--version': 'versionName', '--build': 'versionCode', '--server': 'server', '--team': 'iosTeam', '--icon-color': 'iconColor' };
  for (let i = 0; i < args.length; i++) {
    const a = args[i];
    if (a === '-h' || a === '--help') usage();
    else if (a === '--screen-may-sleep') opt.keepScreenOn = false;
    else if (flags[a]) {
      if (i + 1 >= args.length) usage('No value for ' + a);
      opt[flags[a]] = args[++i];
    } else if (a.startsWith('--')) usage('Unknown option ' + a);
    else pos.push(a);
  }
  if (pos.length !== 2) usage();

  const project = JSON.parse(fs.readFileSync(pos[0], 'utf8'));
  if (!project || !Array.isArray(project.pages)) usage('Not a VSCP UI project: ' + pos[0]);
  const out = path.resolve(pos[1]);
  if (out === path.parse(out).root || out === os.homedir()) usage('Choose a folder of its own for the app');

  const options = Object.assign(AppGen.defaults(project), opt);
  const c = AppGen.check(options);
  if (c.errors) usage(c.errors.join('\n'));

  const siteBase = path.join(WEB, 'site');
  const site = siteFiles(siteBase).map((p) => ({ path: p, data: fs.readFileSync(path.join(siteBase, p)) }));
  site.push({ path: 'app.js', data: '// Made with the VSCP Works UI designer\n// Project: ' + project.name + ', ' + new Date().toISOString() + '\nVscpUI.start(' + JSON.stringify(project) + ');\n' });

  const files = await AppGen.generate({
    project,
    options: c.opts,
    site,
    template: async (t) => fs.readFileSync(path.join(WEB, 'mobile', t), 'utf8'),
    deflate: async (d) => zlib.deflateSync(d, { level: 9 }),
  });
  for (const f of files) {
    const target = path.join(out, ...f.path.split('/'));
    fs.mkdirSync(path.dirname(target), { recursive: true });
    fs.writeFileSync(target, f.data);
  }
  console.log(files.length + ' files written to ' + out);
}

main().catch((e) => {
  console.error(e.message);
  process.exit(1);
});
