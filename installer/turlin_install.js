#!/usr/bin/env node
// node turlin_install.js "<port folder>" [--uninstall] [--no-exe] [--heap 512]
// Game code is only generated and compiled on the player's PC, from the port's own recompiled code (see README.md).
'use strict';
const fs = require('fs'), path = require('path'), cp = require('child_process'), crypto = require('crypto');

const HERE = __dirname, SRC = path.join(HERE, 'src');
const args = process.argv.slice(2);
const PORT = path.resolve(args.find(a => !a.startsWith('--')) || process.cwd());
const opt = n => args.includes('--' + n);
const HEAP_MB = +(args[args.indexOf('--heap') + 1] || 512) || 512;
const C = path.join(PORT, 'compiler'), W = path.join(C, 'work', 'MarvelNemesis');
const BK = path.join(PORT, 'turlin_backup'), BUILD = path.join(PORT, 'turlin_build');
const LOG = [];
function log(...a) { const s = a.join(' '); LOG.push(s); console.log(s); }
function die(msg) {
  log('\nSTOPPED: ' + msg + '\nNothing in the port was changed by this step.');
  try { fs.mkdirSync(BUILD, { recursive: true }); fs.writeFileSync(path.join(BUILD, 'install_log.txt'), LOG.join('\n')); } catch (e) {}
  process.exit(1);
}
const rd = p => fs.readFileSync(p, 'latin1');
const sha256 = p => crypto.createHash('sha256').update(fs.readFileSync(p)).digest('hex');

// ------------------------------------------------------------------ uninstall
if (opt('uninstall')) {
  for (const f of ['MarvelNemesis.dll', 'MarvelNemesis.exe', 'manifest.json']) {
    const b = path.join(BK, f);
    if (fs.existsSync(b)) { fs.copyFileSync(b, path.join(PORT, f)); log('restored', f); }
  }
  const t = path.join(BK, 'exe_mtime.txt');
  if (fs.existsSync(t)) { const ms = +rd(t); fs.utimesSync(path.join(PORT, 'MarvelNemesis.exe'), new Date(ms), new Date(ms)); }
  const mf = path.join(BK, 'menu_files.txt');
  if (fs.existsSync(mf)) {
    // only files still as we wrote them: a mod that rewrote one owns it now
    const hp = path.join(BK, 'menu_hashes.json'), hs = fs.existsSync(hp) ? JSON.parse(rd(hp)) : null;
    for (const r of rd(mf).split(/\r?\n/).filter(Boolean)) {
      const f = path.join(PORT, r), h = hs && hs[path.normalize(r).toLowerCase()];
      try { if (!hs || !h || h === sha256(f) || /clashvenue_thumbs\.big$|clashmp\.nsc$|clashcharselect(_thumbs)?\.big$|clash[\\/]main(be)?\.big$/i.test(r)) fs.unlinkSync(f); } catch (e) {}
    }
    fs.unlinkSync(mf); try { fs.unlinkSync(path.join(BK, 'menu_hashes.json')); } catch (e) {} log('removed the select screens and shaders'); }
  // the shared files joined for self-contained characters; the characters' own files stay
  const rt = path.join(PORT, 'mods', 'characters', 'roster.txt');
  if (fs.existsSync(rt) && rd(rt).startsWith('# built by Turlin Engine')) {
    for (const r of ['Misc/Global.not', 'Misc/game.nfx', 'Misc/nvblist.txt', 'HUD/hudENG.1.xsh', 'HUD/hudFRA.1.xsh', 'HUD/hudGER.1.xsh', 'HUD/hudITA.1.xsh',
      'characters/roster.txt', 'characters/zbutton.txt', 'characters/gun.bin', 'characters/laser.bin', 'characters/health.bin', 'characters/shield.bin',
      'Materials/Shaders/turlin.nsa', 'Apt/clash/gamelib/bg_main.big'])
      try { fs.unlinkSync(path.join(PORT, 'mods', ...r.split('/'))); } catch (e) {}
    log('removed the files the engine joined for the added characters (the characters themselves are still in mods\\characters)');
  }
  // the menus' sound bank with the added characters' selection sounds: the engine's has its 75-entry pool before the samples
  try {
    const f = path.join(PORT, 'mods', 'Sounds', 'SFX_FE.abk'), b = fs.readFileSync(f);
    if (b.readUInt32LE(b.readUInt32LE(0x20) - 0x400) === 75) { fs.unlinkSync(f); log('removed the menu sound bank with the added characters\' selection sounds'); }
  } catch (e) {}
  if (fs.existsSync(path.join(PORT, 'mods', 'HUD', 'turlin_overlays.txt'))) {
    for (const r of ['hudENG.2.xsh', 'turlin_overlays.txt']) try { fs.unlinkSync(path.join(PORT, 'mods', 'HUD', r)); } catch (e) {}
    log('removed the HUD overlay file the engine joined for the added stages (their own pieces are still in mods\\Stages)');
  }
  log('Turlin Engine removed (the rest of mods/ left as it is).'); process.exit(0);
}

// ------------------------------------------------------------------ checks
log('Turlin Engine installer\nport:', PORT);
if (!fs.existsSync(path.join(PORT, 'MarvelNemesis.exe'))) die('MarvelNemesis.exe not found - run this on the port folder.');
if (!fs.existsSync(path.join(W, 'exports.def')) || !fs.existsSync(path.join(W, 'x86_recomp.0.obj')))
  die('the port has not prepared its game code yet. Run MarvelNemesis.exe once, let the preparation window finish, then run this again.');
const nparts = fs.readdirSync(W).filter(f => /^x86_recomp\.\d+\.obj$/.test(f)).length;
const CPPS = {};
for (let i = 0; i < nparts; i++) { const f = path.join(W, `x86_recomp.${i}.cpp`); if (!fs.existsSync(f)) die('missing ' + f); }
const cpp = i => (CPPS[i] = CPPS[i] || rd(path.join(W, `x86_recomp.${i}.cpp`)));
const exeSha = sha256(path.join(PORT, 'MarvelNemesis.exe'));
log('game code partitions:', nparts, '| exe sha256', exeSha.slice(0, 16));

function tool(name) {
  for (const c of [path.join(C, name + '.exe'), path.join(C, name)]) if (fs.existsSync(c)) return c;
  const alt = { 'clang': ['clang++', 'clang'], 'lld-link': ['lld-link'] }[name] || [name];
  for (const a of alt) { try { cp.execFileSync(a, ['--version'], { stdio: 'ignore' }); return a; } catch (e) {} }
  die(`the port's ${name} was not found in compiler/`);
}

// ------------------------------------------------------------------ 1. generate overrides from the player's own code
const FUNC_RE = /^X86_FUNC\(__imp__sub_([0-9A-F]{8})\)/gm;
function functions(src) {           // [{name, start, end}] - a function runs to its X86_WEAK_FUNC line / the next X86_FUNC
  const st = []; let m; FUNC_RE.lastIndex = 0;
  while ((m = FUNC_RE.exec(src))) st.push({ name: m[1], start: m.index });
  for (let k = 0; k < st.length; k++) {
    const nx = k + 1 < st.length ? st[k + 1].start : src.length;
    const w = src.indexOf('\nX86_WEAK_FUNC(', st[k].start);
    st[k].end = (w >= 0 && w < nx) ? w : nx;
  }
  return st;
}
let FUNC_INDEX = null;
function findFunc(name) {           // -> {part, body} (body = text after the X86_FUNC header)
  if (!FUNC_INDEX) {
    FUNC_INDEX = {};
    for (let i = 0; i < nparts; i++) for (const f of functions(cpp(i))) FUNC_INDEX[f.name] = { part: i, f };
  }
  const e = FUNC_INDEX[name]; if (!e) die(`guest function ${name} not found in this port's code (unsupported release?)`);
  const s = cpp(e.part); const head = `X86_FUNC(__imp__sub_${name})`;
  return { part: e.part, full: s.slice(e.f.start, e.f.end), body: s.slice(e.f.start + head.length, e.f.end) };
}
const strong = (txt, name) => txt.replace(`X86_FUNC(__imp__sub_${name})`, `X86_FUNC(sub_${name})`);

// 1a. roster tables
function genOverrides() {
  const NAMES = '0002ACF0 0002AD10 00090E30 00090E60 00090EF0 000E2890 000E37A0 000E3AB0 000E3AC9 000E4020 000E7D50 000E7F50 000E8530 000E87A0 000E881A 000E8B40 000E8EF0 000FFA20 000FFFA0 00100002 0010000D 00100011 00100014 00100017 0010F490 0010F4ED 0010F660 0010FC30 0010FC70 0010FCB0 0010FF60 00091270'.split(' ');   // 91270: the chronicle (.nsc) loader, so stages are read before clashMP.nsc opens
  // stage list (0x481AF0, 7 x 65 B): moved and grown by the DLL; profile save/load keep the 7 stock stages so saves don't change
  const STAGE = 0x481AF0, S_END = STAGE + 7 * 65, PROFILE = new Set(['0010F490', '0010F4ED', '0010F660']);
  const S_REMAP = { [STAGE]: 'S_TBL', [STAGE + 0x20]: '(S_TBL+0x20u)', [STAGE + 0x40]: '(S_TBL+0x40u)', [STAGE - 0x21]: '(S_TBL-0x21u)', [STAGE - 1]: '(S_TBL-1u)' };
  const S_LEAVE = new Set([S_END + 1]);
  const S_LIMITS = { 0xFFD4E: [7, 'S_N'] };
  const doneS = new Set();
  const NORM = 0x480F80, ALT = 0x481510, ORD = 0x481AA0;
  const REMAP = { [NORM]: 'R_NORM', [NORM + 0x46]: '(R_NORM+0x46u)', [ALT]: 'R_ALT', [ALT + 0x46]: '(R_ALT+0x46u)', [ORD]: 'R_ORD', [ORD + 4]: '(R_ORD+4u)' };
  const LEAVE = new Set();
  const NORM_END = new Set([0x2AD05, 0xE3ABB, 0xE40D5]);
  const LIMITS = { 0xE28D0: [0x12, 'R_N18'], 0xE37B2: [0x12, 'R_N18'], 0xE7D7B: [0x14, 'R_T'], 0xE81DA: [0x14, 'R_T'], 0xE81E8: [0x14, 'R_T'],
    0xE8200: [0x14, 'R_T'], 0xE8421: [0x14, 'R_T'], 0xE865A: [0x14, 'R_T'], 0x10F4CC: [0x14, 'R_T'], 0x100011: [0x14, 'R_T'], 0x10FFB8: [0x58C, '(R_T*71u)'] };
  const doneL = new Set(), doneE = new Set();
  const out = ['// generated by the Turlin Engine installer from this port\'s own code - do not edit\n#include "x86_recomp_shared.h"\n#include "roster_ext.h"\n'];
  for (const name of NAMES.slice().sort()) {
    const { body } = findFunc(name);
    let cur = null; const res = [];
    for (const l of body.split('\n')) {
      const s = l.trim();
      if (s.startsWith('// ') && /^\/\/ [0-9A-F]{8} /.test(s)) { cur = parseInt(s.slice(3, 11), 16); res.push(l); continue; }
      res.push(l.replace(/\b0x([0-9A-F]+)u\b/g, (m0, h) => {
        const v = parseInt(h, 16);
        if (NORM_END.has(cur) && v === ALT + 0x42) { doneE.add(cur); return '(R_NORM+R_T*71u+0x46u)'; }
        if (LIMITS[cur] && v === LIMITS[cur][0]) { doneL.add(cur); return LIMITS[cur][1]; }
        if (REMAP[v] !== undefined) return REMAP[v];
        if (S_LIMITS[cur] && v === S_LIMITS[cur][0]) { doneS.add(cur); return S_LIMITS[cur][1]; }
        if (S_REMAP[v] !== undefined) return S_REMAP[v];
        if (v === S_END) return PROFILE.has(name) ? '(S_TBL+455u)' : '(S_TBL+S_N*65u)';
        if (v === S_END + 0x40) return PROFILE.has(name) ? '(S_TBL+0x40u+455u)' : '(S_TBL+0x40u+S_N*65u)';
        if (v >= NORM && v < S_END + 0x41 && !LEAVE.has(v) && !S_LEAVE.has(v)) die(`unhandled roster/stage constant 0x${v.toString(16)} in ${name} (unsupported release?)`);
        return m0;
      }));
    }
    const b = res.join('\n').replace('{', `{\n\troster_ensure_at(0x${name});`);
    out.push(`X86_FUNC(sub_${name})${b}\n`);
  }
  const missL = Object.keys(LIMITS).filter(k => !doneL.has(+k)).concat(Object.keys(S_LIMITS).filter(k => !doneS.has(+k))), missE = [...NORM_END].filter(k => !doneE.has(k));
  if (missL.length || missE.length) die('roster limits not found: ' + missL.concat(missE).map(x => (+x).toString(16)).join(' '));
  log('  roster/stage functions', NAMES.length, '| limits', doneL.size + doneS.size, '| end sites', doneE.size);
  return out.join('\n');
}

// 1b. effect cache, nvblist buffer, gameplay fields, Bullet Time rate
function genEffects() {
  const out = ['// generated by the Turlin Engine installer from this port\'s own code - do not edit\n#include "x86_recomp_shared.h"\nextern "C" double z_rate_mul(uint8_t* base, uint32_t actor);\nextern "C" void turlin_boot();   // joins the characters before the first shared file is read\nextern uint32_t E_CACHE;            // the effect cache size (450000, more when the added effects need it)\n'];
  const boot = (txt) => txt.replace(/^(X86_FUNC\(sub_[0-9A-F]{8}\) \{\n)/m, '$1\tturlin_boot();\n');
  // effect cache: every function in partition 65 that compares/pushes 0x493E0
  let sites = 0; { const s = cpp(65);
    for (const f of functions(s)) {
      // the whole segment up to the next X86_FUNC
      const nx = s.slice(f.start + 10).search(/^X86_FUNC\(/m); const end = nx < 0 ? s.length : f.start + 10 + nx;
      let body = s.slice(f.start, end);
      if (!body.includes('0x493E0u')) continue;
      let cur = '', n = 0;
      body = body.split('\n').map(l => {
        const st = l.trim(); if (/^\/\/ [0-9A-F]{8} /.test(st)) cur = st;
        if (l.includes('0x493E0u') && /(cmp e[a-z]{2}, |push )0x493E0$/.test(cur)) { n++; return l.split('0x493E0u').join('E_CACHE'); }
        return l;
      }).join('\n');
      const fn = boot(strong(body, f.name)); if (!fn.includes('turlin_boot();')) die('effect cache function ' + f.name + ' has an unexpected start');
      out.push(fn.replace(/\s+$/, '') + '\n'); sites += n;
    } }
  if (!sites) die('effect cache sites not found');
  // nvblist buffer 0x200 -> 0x1000
  { const s = cpp(74); const a = s.indexOf('X86_FUNC(__imp__sub_0027DDC0)'); if (a < 0) die('sub_0027DDC0 not found');
    const b = s.indexOf('\nX86_FUNC(', a + 10); let body = s.slice(a, b);
    const ED = { '0027DDC6': ['0x400u', '0x1200u'], '0027DDD9': ['0x7Fu', '0x3FFu'], '0027DE21': ['0x214u', '0x1014u'], '0027DE3E': ['0x210u', '0x1010u'], '0027DE55': ['0x210u', '0x1010u'] };
    let cur = null; const done = new Set();
    body = body.split('\n').map(l => { const m = /^\t\/\/ ([0-9A-F]{8}) /.exec(l); if (m) cur = m[1];
      else if (ED[cur] && l.includes(ED[cur][0])) { l = l.replace(ED[cur][0], ED[cur][1]); done.add(cur); } return l; }).join('\n');
    if (done.size !== Object.keys(ED).length) die('nvblist edits missing');
    const fn = boot(strong(body, '0027DDC0')); if (!fn.includes('turlin_boot();')) die('the tuning-list function has an unexpected start');
    out.push(fn.replace(/\s+$/, '') + '\n'); }
  // gameplay fields (charge rate field 245, throw damage field 217) and Bullet Time timers
  const CHARGE = '\t{ uint32_t t_ = X86_MEM32(ctx.ecx + 0x184u); if (t_) { uint32_t p_ = X86_MEM32(X86_MEM32(t_ + 0x24u) + (245u * 9u + X86_MEM32(ctx.ecx + 0x188u)) * 4u + 8u); if (p_) X86_MEMF32(ctx.ecx + 0x3E0u) = X86_MEMF32(ctx.ecx + 0x3E0u) + X86_MEMF32(p_); } }';
  function patchFns(part, marker, edit) {
    const s = cpp(part), names = [];
    const starts = []; let m; const re = /^X86_FUNC\(__imp__sub_([0-9A-F]{8})\)/gm;
    while ((m = re.exec(s))) starts.push([m.index, m[1]]);
    starts.push([s.length, null]);
    for (let k = 0; k + 1 < starts.length; k++) {
      const body = s.slice(starts[k][0], starts[k + 1][0]); if (!body.includes(marker)) continue;
      const L = body.split('\n'); const i = L.findIndex(l => l.trim() === marker.trim());
      edit(L, i); out.push(strong(L.join('\n'), starts[k][1]).replace(/\s+$/, '') + '\n'); names.push(starts[k][1]);
    }
    return names;
  }
  const charge = (L, i) => { if (!L[i + 1].includes('X86_MEMF32(ea) = (float)X87_ST(0); x87_pop(ctx);')) die('charge-rate site changed'); L.splice(i + 2, 0, CHARGE); };
  const thr = (L, i) => { if (L[i + 1].trim() !== '{ uint32_t v = (uint32_t)(0x17u); X86_PUSH32(v); }') die('throw-damage site changed');
    L[i + 1] = '\t{ uint32_t v = X86_MEM32(ctx.ebp + 0x10u) == 5u ? 0xD9u : 0x17u; X86_PUSH32(v); }'; };
  const c = patchFns(10, '// 000A3234 fstp [ecx+0x3E0]', charge).concat(patchFns(17, '// 000A3234 fstp [ecx+0x3E0]', charge));
  const t = patchFns(22, '// 000D7452 push 0x17', thr);
  if (!c.length || !t.length) die('gameplay sites missing');
  const RATE = ['000B521B', '000B525B', '000B687E', '000B864B', '000BA8C0', '000BD3DE'];
  const rate = (L, i) => { const old = 'double s = (double)X86_MEMF32(ea);'; if (!L[i + 1].includes(old)) die('Bullet Time site changed');
    L[i + 1] = L[i + 1].replace(old, 'double s = (double)X86_MEMF32(ea) * z_rate_mul(base, ea - 0x2FCu);'); };
  let doneRate = [];
  for (const a of RATE) for (let p = 0; p < nparts; p++) {
    const m = new RegExp(`\\t// ${a} fdiv \\[e[a-z]{2}\\+0x2FC\\]`).exec(cpp(p)); if (!m) continue;
    doneRate = doneRate.concat(patchFns(p, m[0].trim(), rate));
  }
  if (doneRate.length < RATE.length - 2) die('Bullet Time sites missing');
  log('  effect cache sites', sites, '| charge', c.length, '| throw', t.length, '| bullet time', doneRate.length);
  return out.join('\n');
}

// 1c. gun pick: a pick of 86 stays 86
function genGunpick(eff) {
  const SITES = [[20, '000C0900', '000C099A'], [20, '000C1AD0', '000C1C2B'], [21, '000C4140', '000C42A5'], [22, '000D6B30', '000D6F82']];
  const out = ['// generated by the Turlin Engine installer from this port\'s own code - do not edit\n#include "x86_recomp_shared.h"\n'];
  for (const [part, fn, site] of SITES) {
    const old = `\t// ${site} mov eax, 0x03\n\t{ ctx.eax = (uint32_t)(0x3u); }`;
    const neu = `\t// ${site} mov eax, 0x03 (gun: a pick of 86 stays 86, its bullets cost nothing more)\n\tif (ctx.eax == 86u) { X86_MEMF32(ctx.esi + 0x434u) = 0.f; } else { ctx.eax = (uint32_t)(0x3u); }`;
    const tag = `X86_FUNC(sub_${fn})`;
    if (eff.includes(tag)) {
      const a = eff.indexOf(tag); let b = eff.indexOf('\nX86_FUNC(', a + 10); if (b < 0) b = eff.length;
      const body = eff.slice(a, b); if (body.includes('(gun: a pick of 86')) continue;
      if (!body.includes(old)) die(`gun site ${site} not found`);
      eff = eff.slice(0, a) + body.replace(old, neu) + eff.slice(b); continue;
    }
    const s = cpp(part); const a = s.indexOf(`X86_FUNC(__imp__sub_${fn})`); if (a < 0) die(`gun function ${fn} not found`);
    const b = s.indexOf('\nX86_FUNC(', a + 10); let body = s.slice(a, b);
    if (!body.includes(old)) die(`gun site ${site} not found`);
    if (!body.slice(body.indexOf(old) + old.length).slice(0, 400).includes('+ 0x429u')) die(`gun site ${site}: unexpected code after it`);
    out.push(strong(body.replace(old, neu), fn));
  }
  log('  gun pick sites', SITES.length);
  return [eff, out.join('\n')];
}

// 1d. gliding (GameCube glide.s): each site's line, checked, and what replaces it
function genGlide() {
  const SITES = [
    ['000BBA10', '000BBE0D mov ebx, 0x01', '\t{ ctx.ebx = (uint32_t)(0x1u); }', '\t{ ctx.ebx = glide_on(base, ctx.esi) ? 0u : 1u; }'],
    ['000C12D0', '000C13ED call 0x000BFBC0', '\tX86_PUSH32(0xC13F2u); sub_000BFBC0(ctx, base);', '\tif (glide_on(base, ctx.esi)) { ctx.ebx = 0u; goto loc_000C140D; }\n\tX86_PUSH32(0xC13F2u); sub_000BFBC0(ctx, base);'],
    ['000C12D0', '000C14C4 mov eax, [esi+0x100]', '\t{ uint32_t ea = (uint32_t)(ctx.esi + 0x100u); ctx.eax = (uint32_t)(X86_MEM32(ea)); }',
      '\tif (glide_on(base, ctx.esi)) { X86_MEM32(ctx.esp + 0x10u) = 0u; X86_MEM32(ctx.esp + 0x2Cu) = 0u; }\n\t{ uint32_t ea = (uint32_t)(ctx.esi + 0x100u); ctx.eax = (uint32_t)(X86_MEM32(ea)); }'],
    ['000C12D0', '000C160F mov ecx, [esi+0xEC]', '\t{ uint32_t ea = (uint32_t)(ctx.esi + 0xECu); ctx.ecx = (uint32_t)(X86_MEM32(ea)); }',
      '\t{ uint32_t ea = (uint32_t)(ctx.esi + 0xECu); ctx.ecx = (uint32_t)(X86_MEM32(ea)); }\n\tif (glide_on(base, ctx.esi) && X86_MEMF32(ctx.esi + 0xECu) > 0.f) ctx.ecx = 0u;'],
    ['000C6190', '000C6359 call 0x000B5C30', '\tX86_PUSH32(0xC635Eu); sub_000B5C30(ctx, base);', '\tif (!glide_super(ctx, base, ctx.esi)) { X86_PUSH32(0xC635Eu); sub_000B5C30(ctx, base); }'],
    ['000C6190', '000C68B9 mov eax, [esp+0x18]', '\t{ uint32_t ea = (uint32_t)(ctx.esp + 0x18u); ctx.eax = (uint32_t)(X86_MEM32(ea)); }',
      '\t{ uint32_t ea = (uint32_t)(ctx.esp + 0x18u); ctx.eax = (uint32_t)(X86_MEM32(ea)); }\n\tif (glide_on(base, ctx.esi)) ctx.eax = 0u;'],
  ];
  const out = ['// generated by the Turlin Engine installer from this port\'s own code - do not edit\n#include "x86_recomp_shared.h"\nextern "C" int glide_on(uint8_t* base, uint32_t ctrl);\nextern "C" int glide_super(X86Context& ctx, uint8_t* base, uint32_t ctrl);\n'];
  for (const name of [...new Set(SITES.map((s) => s[0]))]) {
    const L = findFunc(name).full.split('\n');
    for (const [, marker, old, neu] of SITES.filter((s) => s[0] === name)) {
      const i = L.findIndex((l) => l === `\t// ${marker}`);
      if (i < 0 || L[i + 1] !== old) die(`glide site ${marker} changed`);
      L[i + 1] = neu;
    }
    out.push(strong(L.join('\n'), name).replace(/\s+$/, '') + '\n');
  }
  log('  glide sites', SITES.length);
  return out.join('\n');
}

// 1e. cloth under Z (GameCube zactions.s cloth_update): the owner's fade, hidden below 1, before the cloth update's step
function genCloth() {
  const name = '0022E7D0', marker = '0022E7F1 push edi', old = '\t{ uint32_t v = (uint32_t)(ctx.edi); X86_PUSH32(v); }';
  const L = findFunc(name).full.split('\n');
  const i = L.findIndex((l) => l === `\t// ${marker}`);
  if (i < 0 || L[i + 1] !== old) die(`cloth site ${marker} changed`);
  L[i + 1] = '\tcloth_fade(ctx, base, ctx.esi);\n' + old;
  log('  cloth sites 1');
  return '// generated by the Turlin Engine installer from this port\'s own code - do not edit\n#include "x86_recomp_shared.h"\nextern "C" void cloth_fade(X86Context& ctx, uint8_t* base, uint32_t fx);\n\n' + strong(L.join('\n'), name).replace(/\s+$/, '') + '\n';
}

// ------------------------------------------------------------------ 2-3. build the DLL
function buildDll() {
  fs.mkdirSync(BUILD, { recursive: true });
  log('\n[1/5] generating overrides from this port\'s code');
  const ov = genOverrides(); let eff = genEffects(); let gun; [eff, gun] = genGunpick(eff);
  fs.writeFileSync(path.join(BUILD, 'overrides.cpp'), ov, 'latin1');
  fs.writeFileSync(path.join(BUILD, 'effect_overrides.cpp'), eff, 'latin1');
  fs.writeFileSync(path.join(BUILD, 'gunpick.cpp'), gun, 'latin1');
  fs.writeFileSync(path.join(BUILD, 'glide.cpp'), genGlide(), 'latin1');
  fs.writeFileSync(path.join(BUILD, 'cloth.cpp'), genCloth(), 'latin1');
  for (const f of ['roster_ext.cpp', 'roster_ext.h']) fs.copyFileSync(path.join(SRC, f), path.join(BUILD, f));
  log('[2/5] compiling');
  const clang = tool('clang'), lld = tool('lld-link');
  const FL = ['--driver-mode=g++', '-target', 'x86_64-pc-windows-msvc', '-fms-compatibility-version=19.40', '-std=c++20', '-O2', '-march=x86-64-v2',
    '-fno-strict-aliasing', '-DNDEBUG', '-DX86_GAME_CODE', '-nostdinc', '-nostdinc++', '-w', '-I' + path.join(C, 'include'),
    '-I' + path.join(C, 'include', 'freestanding'), '-I' + W, '-I' + BUILD];
  for (const s of ['overrides', 'roster_ext', 'effect_overrides', 'gunpick', 'glide', 'cloth']) {
    try { cp.execFileSync(clang, [...FL, '-c', path.join(BUILD, s + '.cpp'), '-o', path.join(BUILD, s + '.obj')], { stdio: ['ignore', 'pipe', 'pipe'] }); }
    catch (e) { log(String(e.stderr || e).slice(0, 4000)); die(`${s}.cpp did not compile against this release (its runtime may have changed)`); }
  }
  log('[3/5] linking');
  const objs = [path.join(W, 'x86_func_mapping.obj')]; for (let i = 0; i < nparts; i++) objs.push(path.join(W, `x86_recomp.${i}.obj`));
  const out = path.join(BUILD, 'MarvelNemesis.dll'), map = path.join(BUILD, 'map.txt');
  try { cp.execFileSync(lld, ['/dll', '/noentry', '/nodefaultlib', '/machine:x64', '/opt:noicf', '/def:' + path.join(W, 'exports.def'),
    '/implib:' + path.join(BUILD, 'code.lib'), '/out:' + out, '/map:' + map, ...objs,
    ...['overrides', 'roster_ext', 'effect_overrides', 'gunpick', 'glide', 'cloth'].map(s => path.join(BUILD, s + '.obj')),
    path.join(C, 'MarvelNemesis.lib'), path.join(SRC, 'kernel32.lib')], { stdio: ['ignore', 'pipe', 'pipe'] }); }
  catch (e) { log(String(e.stdout || '') + String(e.stderr || e)); die('linking failed'); }
  // heap: sub_00276CF0 sets up the 22,544,384-byte "default" heap (four immediates)
  const m = new RegExp('__imp__sub_00276CF0\\s+([0-9a-f]+)').exec(rd(map)); if (!m) die('heap function not in the map');
  const va = BigInt('0x' + m[1]); const d = fs.readFileSync(out);
  const pe = d.readUInt32LE(0x3c), optsz = d.readUInt16LE(pe + 20), sec = pe + 24 + optsz;
  const rva = d.readUInt32LE(sec + 12), ra = d.readUInt32LE(sec + 20), base = d.readBigUInt64LE(pe + 24 + 24);
  const start = Number(va - base) - rva + ra, found = [];
  for (let o = start; o < start + 0x600; o++) if (d.readUInt32LE(o) === 22544384) found.push(o);
  if (found.length !== 4) die('heap size sites: expected 4, found ' + found.length);
  for (const o of found) d.writeUInt32LE(HEAP_MB << 20, o);
  fs.writeFileSync(out, d);
  log(`  built MarvelNemesis.dll (${d.length} bytes, heap ${HEAP_MB} MB)`);
  return out;
}

// ------------------------------------------------------------------ 4. exe memory patch by pattern
// Each site: the instruction bytes around an immediate, as found in the 2026-10 release. A site must match exactly once.
const EXE_SITES = require(path.join(SRC, 'exe_sites.json'));
function patchExe(inp) {
  const d = Buffer.from(fs.readFileSync(inp));
  const all = (buf, pat, lo = 0, hi = buf.length) => { const r = []; for (let o = buf.indexOf(pat, lo); o >= 0 && o < hi; o = buf.indexOf(pat, o + 1)) r.push(o); return r; };
  const unsupported = why => die(`memory patch: ${why} - this port release isn't supported for the memory upgrade yet. The exe was left alone. ` +
    `To install everything else, run "Install Turlin Engine (no memory upgrade).bat", and send turlin_build\\install_log.txt so the release can be added.`);
  // pass 1: whole windows (instruction + surrounding bytes, as in the 2026-10 release)
  const res = EXE_SITES.sites.map(s => {
    const w = all(d, Buffer.from(s.pattern, 'hex')), wp = all(d, Buffer.from(s.patched, 'hex'));
    if (w.length === 1) return { s, at: w[0], buf: Buffer.from(s.patched, 'hex'), how: 'exact' };
    if (w.length === 0 && wp.length === 1) return { s, done: true, was: wp[0] };
    return { s, missing: true };
  });
  // an update over an installed engine finds every site already patched
  const anchors = res.filter(r => r.at !== undefined || r.was !== undefined).map(r => r.at !== undefined ? r.at : r.was);
  if (anchors.length < EXE_SITES.sites.length / 2) unsupported(`only ${anchors.length} of ${EXE_SITES.sites.length} sites recognised`);
  const lo = Math.min(...anchors) - 0x3000, hi = Math.max(...anchors) + 0x3000;   // the memory code sits together: search near it only
  // pass 2: a site whose surroundings changed - find the instruction itself (or just its operand) once, inside that area.
  // A site may list "alts": other encodings of the same instruction that another compiler build produced (e.g. the Direct3D 11 build of the exe).
  for (const r of res) {
    if (!r.missing) continue;
    const s = r.s;
    if (s.what.startsWith('skip')) unsupported(`"${s.what}" changed (a jump that must match exactly)`);
    const variants = [{ insn: s.insn, insn_patched: s.insn_patched }, ...(s.alts || [])].map(v => ({ ins: Buffer.from(v.insn, 'hex'), insP: Buffer.from(v.insn_patched, 'hex') }));
    // 1) the exact instruction (any listed encoding) once in the area, or already patched once
    for (const v of variants) {
      const h = all(d, v.ins, lo, hi);
      if (h.length === 1) { r.at = h[0]; r.buf = v.insP; r.how = 'instruction'; r.missing = false; break; }
      if (h.length === 0 && all(d, v.insP, lo, hi).length === 1) { r.done = true; r.missing = false; break; }
    }
    if (!r.missing) continue;
    // 2) operand only: the 4-byte value, preceded by a mov/cmp/and opcode, exactly once in the area
    let count = 0;
    for (const v of variants) {
      const k = v.ins.length - 4, imm = v.ins.subarray(k), immP = v.insP.subarray(k);
      const h = all(d, imm, lo, hi).filter(o => [0xC7, 0x81, 0x25, 0xB8, 0xB9, 0xBA, 0xBB, 0xBC, 0xBD, 0xBE, 0xBF].some(op => d.subarray(Math.max(0, o - 4), o).includes(op)));
      count = h.length;
      if (h.length === 1) { r.at = h[0]; r.buf = Buffer.from(immP); r.how = 'operand'; r.missing = false; break; }
    }
    if (r.missing) unsupported(`site "${s.what}" found ${count} times (expected once)`);
  }
  const todo = res.filter(r => r.at !== undefined);
  for (const r of res) if (r.how && r.how !== 'exact') log(`  site ${r.s.what}: matched by ${r.how} at 0x${r.at.toString(16)}`);
  if (!todo.length) { log('  exe already has the memory upgrade'); return false; }
  if (todo.length !== res.length) die('memory patch: the exe is partly patched - restore MarvelNemesis.exe.original first');
  for (const r of todo) r.buf.copy(d, r.at);
  return d;
}


// ------------------------------------------------------------------ menus: the wide 15 x 3 select screen, every empty slot a locked tile
// Built from the player's own game files in assets\. Stages are read by the DLL at every start (README.md has the .stage format).
const NSC_MARK = '// ---- added by Turlin Engine from mods\\Stages ----';
function buildStages(entry, foreign, modsPath, P, VEN) {
  const out = [];
  const nscP = 'Misc/clashMP.nsc';
  let base = entry(nscP);
  if (foreign(nscP)) {   // someone else's mission list: it is the base (an earlier DLL-merged one has the marker: cut there)
    const t = fs.readFileSync(modsPath(nscP)).toString('latin1'), i = t.indexOf(NSC_MARK);
    base = Buffer.from(i >= 0 ? t.slice(0, i) : t, 'latin1');
    log('  mods already has clashMP.nsc: added stages go on the end of it');
  }
  fs.writeFileSync(path.join(BK, 'clashMP.base.nsc'), base);
  out.push([nscP, base]);
  const pv = entry(P + 'venues/l7.big'), ld = entry(P + 'venues/ls7.big');   // ls7: the stock generic skyline (unused by the 7 stock stages)
  fs.writeFileSync(path.join(BK, 'stage_preview.big'), pv);
  fs.writeFileSync(path.join(BK, 'stage_load.big'), ld);
  for (let slot = 7; slot < VEN.SLOTS; slot++) {
    out.push([P + `venues/l${slot}.big`, VEN.renameBig(pv, `l${slot}`)]);
    out.push([P + `venues/lsx${slot}.big`, VEN.renameBig(ld, `lsx${slot}`)]);
  }
  // stage materials: mods\Stages\*.nsa are joined into this file by the DLL at every start (created now so the folder exists)
  if (!fs.existsSync(modsPath('Materials/Shaders/turlin.nsa'))) out.push(['Materials/Shaders/turlin.nsa', Buffer.from('; built by Turlin Engine at every start from mods\\Stages\\*.nsa - do not edit\r\n', 'latin1')]);
  const SD = path.join(PORT, 'mods', 'Stages');
  const n = fs.existsSync(SD) ? fs.readdirSync(SD).filter(f => /\.stage$/i.test(f)).length : 0;
  log(`  stage slots 7-${VEN.SLOTS - 1}: ${n} stage file(s) in mods\\Stages (read by the game at every start)`);
  return out;
}

function buildMenus() {
  const { GRID, SEL, VEN, BGT, VOX, XboxDisc } = require(path.join(HERE, 'menus.cjs'));
  const P = 'Apt/clash/', NEW_ID = 18;   // ImperfectLab build/ui.ts NEW_ID
  const modsPath = p => path.join(PORT, 'mods', ...p.split('/'));
  const A = path.join(PORT, 'assets');
  let entry;
  const iso = fs.existsSync(A) && fs.readdirSync(A).find(f => /\.iso$/i.test(f));
  if (iso) {
    const fd = fs.openSync(path.join(A, iso), 'r'), size = fs.fstatSync(fd).size;
    const disc = new XboxDisc({ size, read(o, n) { const b = Buffer.alloc(n); fs.readSync(fd, b, 0, n, o); return new Uint8Array(b.buffer, b.byteOffset, n); } });
    entry = p => disc.entry(p);
  } else if (fs.existsSync(path.join(A, 'Apt'))) entry = p => new Uint8Array(fs.readFileSync(path.join(A, ...p.split('/'))));
  else { log('  no game files in assets\\ - menus not built'); return []; }
  const files = [];
  // files an earlier install made are rebuilt while unchanged; anything else in mods\ is left alone
  const mhp = path.join(BK, 'menu_hashes.json'), ours = fs.existsSync(mhp) ? JSON.parse(rd(mhp)) : {};
  const key = p => path.normalize(path.relative(PORT, modsPath(p))).toLowerCase();
  const MARK = { 'clashvenue_thumbs.big': 'bTurlinUnlocked', 'clashmp.nsc': NSC_MARK };   // files the DLL edits at start
  const foreign = p => {
    if (!fs.existsSync(modsPath(p)) || ours[key(p)] === sha256(modsPath(p))) return false;
    const m = MARK[path.basename(p).toLowerCase()];
    return !(m && ours[key(p)] && fs.readFileSync(modsPath(p)).includes(Buffer.from(m, 'latin1')));
  };
  // character select, 15 x 3: templates go to turlin_backup\select and the DLL fills them in at every start (menus/select.ts)
  try {
    const SD = path.join(BK, 'select'); fs.mkdirSync(SD, { recursive: true });
    const main = SEL.mainTemplate(entry(P + 'main.big')), mainBE = SEL.mainTemplate(entry(P + 'mainBE.big'));
    const cs = SEL.charselectTemplate(entry(P + 'screens/clashCharSelect.big'));
    const th = SEL.thumbsTemplate(entry(P + 'screens/clashCharSelect_thumbs.big'));
    fs.writeFileSync(path.join(SD, 'main.big'), main); fs.writeFileSync(path.join(SD, 'mainBE.big'), mainBE);
    fs.writeFileSync(path.join(SD, 'charselect.big'), cs); fs.writeFileSync(path.join(SD, 'thumbs.big'), th.data);
    fs.writeFileSync(path.join(SD, 'placeholder.ctile'), th.placeholder);
    fs.writeFileSync(path.join(SD, 'tiles.txt'), '# select id, unselected picture record, selected picture record, record length (clashCharSelect_thumbs.big)\r\n' +
      Object.entries(th.tiles).map(([id, [a, b]]) => `${id} ${a} ${b} ${th.recordLength}\r\n`).join(''));
    // the first copies in mods (no added characters); the game rewrites them from the roster when it starts
    files.push([P + 'main.big', SEL.resolveMain(main, [])], [P + 'mainBE.big', SEL.resolveMain(mainBE, [])]);
    files.push([P + 'screens/clashCharSelect.big', SEL.resolveCharselect(cs, [])], [P + 'screens/clashCharSelect_thumbs.big', SEL.resolveThumbs(th, [])]);
    for (const [from, kind, name] of [['c4_p0', 'p0', i => `c${i}_p0`], ['c4_p1', 'p1', i => `c${i}_p1`], ['ccs4', 'ccs', i => `ccs${i}`], ['csm4', 'csm', i => `csm${i}`]]) {
      const t = entry(P + `portraits/${from}.big`);
      fs.writeFileSync(path.join(SD, `blank_${kind}.big`), GRID.blankPortrait(t, 0, from, from));
      for (let id = NEW_ID; id < GRID.SLOTS; id++) {
        const f = P + `portraits/${name(id)}.big`;
        if (!fs.existsSync(modsPath(f))) { files.push([f, GRID.blankPortrait(t, id, from, name(id))]); }
      }
    }
    log(`  character select: templates for ${GRID.SLOTS - NEW_ID} added slots (${NEW_ID}-${GRID.SLOTS - 1}); the game fills them from mods\\characters at every start`);
  } catch (e) { log('  select screen: ' + (e.message || e)); die('could not build the wide select screen from your game files'); }
  // the select background behind each added character, colored by the engine from its .character TINT line
  try {
    fs.writeFileSync(path.join(BK, 'select', 'bg_main.big'), BGT.bgTintTemplate(entry(P + 'gamelib/bg_main.big')));
    log('  character select: background color template for the added slots');
  } catch (e) { log('  select background colors: ' + (e.message || e) + ' - added characters keep the gray background'); }
  // the menus' sound bank with a slot per added character for its own selection sound (<internal>_voice.ima)
  try {
    fs.writeFileSync(path.join(BK, 'select', 'SFX_FE.abk'), VOX.voicesTemplate(entry('Sounds/SFX_FE.abk')));
    log('  character select: sound bank template for the added slots');
  } catch (e) { log('  selection sounds: ' + (e.message || e) + ' - added characters cannot have their own'); }
  // venue (stage) select: 2 x 12 (24 slots), the 7 stock stages first in the top row
  const vs = [P + 'screens/clashVenue.big', P + 'screens/clashVenue_thumbs.big'];
  if (vs.some(foreign)) log('  mods already has venue-select files: left as they are');
  else {
    const n0 = files.length;
    try {
      files.push([vs[0], VEN.patchVenueScreen(entry(vs[0]))]);
      // every added-stage slot gets its own tile with two picture records (a placeholder until the DLL writes a stage's tile in)
      const generic = VEN.decodePicture(entry(P + 'venues/l7.big'));
      const th = VEN.patchVenueThumbs(entry(vs[1]), { from: 7, generic });
      files.push([vs[1], th.data]);
      fs.writeFileSync(path.join(BK, 'venue_tiles.txt'), '# slot, unselected picture, selected picture (records in clashVenue_thumbs.big)\r\n' +
        Object.entries(th.tiles).map(([sl, [u, v]]) => `${sl} ${u} ${v}\r\n`).join(''));
      fs.writeFileSync(path.join(BK, 'tile_placeholder.xtile'), th.placeholder);
    } catch (e) { log('  venue screen: ' + (e.message || e)); die('could not build the 24-slot venue screen from your game files'); }
    // the stock locked picture moves to llock.big (venues/l7.swf is stage slot 7's preview now)
    files.push([P + 'venues/llock.big', VEN.renameBig(entry(P + 'venues/l7.big'), 'llock')]);
    log(`  venue screen: ${files.length - n0} files, ${VEN.COLS} x ${VEN.ROWS} = ${VEN.SLOTS} stage slots (7-${VEN.SLOTS - 1} locked until a stage is added)`);
  }
  // versus load screen: added stages get their own picture (venues/lsx<slot>.swf) instead of Daily Bugle's
  const lsv = P + 'screens/clashLoadscreenVersus.big';
  if (foreign(lsv)) log('  mods already has the versus load screen: left as it is');
  else {
    try { files.push([lsv, VEN.patchLoadscreen(entry(lsv))]); }
    catch (e) { log('  load screen: ' + (e.message || e)); die('could not patch the versus load screen from your game files'); }
  }
  // self-contained characters: the game's own copies of the files their pieces are added to (joined by the DLL at every start)
  try {
    const ST = path.join(BK, 'stock'); fs.mkdirSync(ST, { recursive: true });
    for (const f of ['Misc/Global.not', 'Misc/game.nfx', 'Misc/nvblist.txt', 'HUD/hudENG.1.xsh', 'HUD/hudFRA.1.xsh', 'HUD/hudGER.1.xsh', 'HUD/hudITA.1.xsh', 'HUD/hudENG.2.xsh'])
      fs.writeFileSync(path.join(ST, path.basename(f)), entry(f));
    log('  characters: the game\'s own templates, effects, tuning list and HUD pictures kept in turlin_backup\\stock (each character\'s pieces are added to them at every start)');
  } catch (e) { log('  stock files: ' + (e.message || e)); die('could not read the game\'s own files for the character joins'); }
  // added stages (read by the DLL at start): the base mission list, default pictures, picture files for every slot
  files.push(...buildStages(entry, foreign, modsPath, P, VEN));
  return files.map(([p, d]) => [modsPath(p), d]);
}

// ------------------------------------------------------------------ run
function backup(f) { const b = path.join(BK, f); if (!fs.existsSync(b)) fs.copyFileSync(path.join(PORT, f), b); }
fs.mkdirSync(BK, { recursive: true });
const dll = buildDll();
let exeBuf = false;
if (!opt('no-exe')) { log('[4/5] memory upgrade (exe)'); exeBuf = patchExe(path.join(PORT, 'MarvelNemesis.exe')); }
log('[5/5] select screens (characters, stages), cel shading');
const menuFiles = opt('no-menus') ? [] : buildMenus();
for (const [p, d] of require(path.join(HERE, 'menus.cjs')).CEL.files()) menuFiles.push([path.join(PORT, 'mods', ...p.split('/')), d]);
// everything checked: now change the port
backup('MarvelNemesis.dll'); fs.copyFileSync(dll, path.join(PORT, 'MarvelNemesis.dll'));
if (exeBuf) {
  const exe = path.join(PORT, 'MarvelNemesis.exe'); backup('MarvelNemesis.exe'); backup('manifest.json');
  const st = fs.statSync(exe); fs.writeFileSync(path.join(BK, 'exe_mtime.txt'), String(st.mtimeMs));
  fs.writeFileSync(exe, exeBuf); fs.utimesSync(exe, st.atime, st.mtime);      // keep the time the port's DLL cache is keyed on
  const mp = path.join(PORT, 'manifest.json');
  if (fs.existsSync(mp)) { const j = JSON.parse(rd(mp)); const e = j.find(x => x.path === 'MarvelNemesis.exe'); if (e) e.sha256 = sha256(exe);
    fs.writeFileSync(mp, JSON.stringify(j, null, 2) + '\n'); }
  log('  exe patched to 256 MB, manifest.json updated');
}
fs.mkdirSync(path.join(PORT, 'mods'), { recursive: true });
for (const [p, d] of menuFiles) { fs.mkdirSync(path.dirname(p), { recursive: true }); fs.writeFileSync(p, d); }
if (menuFiles.length) {   // keep the files an earlier install recorded (a re-install only adds what was missing)
  const mf = path.join(BK, 'menu_files.txt'), prev = fs.existsSync(mf) ? rd(mf).split(/\r?\n/).filter(Boolean) : [];
  fs.writeFileSync(mf, [...new Set([...prev, ...menuFiles.map(([p]) => path.relative(PORT, p))])].join('\n'));
  const mh = path.join(BK, 'menu_hashes.json'), hs = fs.existsSync(mh) ? JSON.parse(rd(mh)) : {};
  for (const [p] of menuFiles) hs[path.normalize(path.relative(PORT, p)).toLowerCase()] = sha256(p);
  fs.writeFileSync(mh, JSON.stringify(hs, null, 1));
}
fs.writeFileSync(path.join(BUILD, 'install_log.txt'), LOG.join('\n'));
log('\nTurlin Engine installed. Originals are in turlin_backup/ ("Uninstall Turlin Engine.bat" puts them back).');
