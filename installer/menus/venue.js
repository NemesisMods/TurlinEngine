// The venue select screen as a 2 x 12 grid: the 7 stock stages first, slots 7-23 locked tiles until a stage is added.
import * as bytes_1 from '@nemesismods/imperfectlab-core/bytes';
import * as errors_1 from '@nemesismods/imperfectlab-core/errors';
import * as aptle_1 from '@nemesismods/imperfectlab-core/xbox/aptle';
import * as big from '@nemesismods/imperfectlab-core/xbox/big';
import * as gshtool from '@nemesismods/imperfectlab-core/mnroi/gshtool';
import * as SHPX from '@nemesismods/imperfectlab-core/xbox/shpx';
import * as image_1 from '@nemesismods/imperfectlab-core/image/rgba';
const COLS = 12, ROWS = 2, SLOTS = COLS * ROWS, STOCK = 7;
const SX = 0.909, SY = 0.79;                    // tile scale (wider than tall: 79% height, grid ~40 px from the edges at 1920)
const TILE_W = 82.4, TILE_H = 60.5, PITCH0 = 75.27;   // stock tile size / stock spacing (tiles overlap a little)
const ROW_GAP = 3.0;
const last = (v) => v[v.length - 1];
const LOCKED_PIC = 'venues/llock.swf';      // the stock locked picture (venues/l7.big) is copied to llock.big
function openMovie(data) {
    const [files, tag] = (0, big.parseBig)(data);
    const d = new Map();
    for (const [n, b] of files) d.set(n.split('.').pop().toLowerCase(), [n, b]);
    const apt = d.get('apt'), cst = d.get('const');
    if (!apt || !cst) throw new errors_1.LabError('the venue movie archive has no .apt or .const');
    return [files, tag, new aptle_1.Apt(apt[1], cst[1])];
}
function rebuild(files, tag, a, c) {
    return (0, big.saveBig)(files.map(([n, b]) => { const e = n.split('.').pop().toLowerCase(); return [n, e === 'apt' ? a : e === 'const' ? c : b]; }), tag);
}
// ---- tile positions in the thumbs movie (its own coordinates; the screen attaches it at 160, 375) ----
const STOCK_CENTRE_X = 432 - 160, STOCK_TOP = 31.5 - 30.25;   // centred on the 864-unit-wide screen (the movie is attached at x 160);
// v40b: the grid starts where the stock row started (higher up it covered the stage name) and grows downward
function tilePos(slot) {
    const r = Math.floor(slot / COLS), c = slot % COLS;
    const p = PITCH0 * SX, w = TILE_W * SX, total = (COLS - 1) * p + w;
    const x0 = STOCK_CENTRE_X - total / 2 + w / 2;
    const ph = TILE_H * SY + ROW_GAP;
    return [x0 + c * p, STOCK_TOP + TILE_H * SY / 2 + r * ph];
}
export const tileSize = () => [TILE_W * SX, TILE_H * SY];
// ---- tiny ActionScript assembler (as in pcport/grid) ----
class Asm {
    constructor(apt, pool) { this.apt = apt; this.pool = pool; this.ins = []; }
    str(s) { let i = this.pool.indexOf(s); if (i < 0) { i = this.pool.length; this.pool.push(s); } return this.apt.constPool(i); }
    op(o) { this.ins.push({ op: o }); return this; }
    push(...vals) { this.ins.push({ push: vals.map((v) => (typeof v === 'string' ? this.str(v) : this.apt.constInt(v))) }); return this; }
    getVar(name) { return this.push(name).op(0x1c); }
    label(name) { this.ins.push({ strop: [0x8c, this.apt.appendStr(name)] }); return this; }   // gotoLabel
    skipIf(body) { const inner = new Asm(this.apt, this.pool); body(inner); this.ins.push({ skipIf: inner.ins }); return this; }
    fn(args, body, tail) {
        const inner = new Asm(this.apt, this.pool); body(inner);
        this.ins.push({ fn: [this.apt.appendStr(''), args.length, this.apt.appendU32s(args.map((s) => this.apt.appendStr(s))), tail[0], tail[1]], body: inner.ins });
        return this;
    }
}
function encode(apt, ins, at, out) {
    const w = (v) => out.push(v & 255, (v >>> 8) & 255, (v >>> 16) & 255, (v >>> 24) & 255);
    const align = () => { while ((at + out.length) % 4) out.push(0); };
    for (const i of ins) {
        if ('op' in i) out.push(i.op);
        else if ('strop' in i) { out.push(i.strop[0]); align(); w(i.strop[1]); }
        else if ('skipIf' in i) {            // EA BranchIfTrue (0x9D) over the body: offset from the end of the operand
            out.push(0x9d); align(); const offAt = out.length; w(0);
            const start = out.length; encode(apt, i.skipIf, at, out); const size = out.length - start;
            out[offAt] = size & 255; out[offAt + 1] = (size >>> 8) & 255; out[offAt + 2] = 0; out[offAt + 3] = 0;
        }
        else if ('push' in i) { out.push(0x96); align(); w(i.push.length); w(apt.appendU32s(i.push)); }
        else {
            out.push(0x9b); align();
            const [name, n, args, t0, t1] = i.fn;
            w(name); w(n); w(args); const sizeAt = out.length; w(0); w(t0); w(t1);
            const start = out.length; encode(apt, i.body, at, out); const size = out.length - start;
            out[sizeAt] = size & 255; out[sizeAt + 1] = (size >>> 8) & 255; out[sizeAt + 2] = (size >>> 16) & 255; out[sizeAt + 3] = 0;
        }
    }
}
function appendScript(apt, movie, b, pool, frame = 0) {
    const poolPtr = apt.appendU32s(pool.map((s) => apt.constStr(s)));
    const scratch = []; encode(apt, b.ins, 0, scratch);
    apt.pad((4 - (apt.length % 4)) % 4);
    const at = apt.length + 2 * scratch.length + 64;
    const code = [0x88];
    while ((at + code.length) % 4) code.push(0);
    code.push(pool.length & 255, (pool.length >>> 8) & 255, 0, 0, poolPtr & 255, (poolPtr >>> 8) & 255, (poolPtr >>> 16) & 255, (poolPtr >>> 24) & 255);
    encode(apt, b.ins, at, code);
    if (apt.length > at) throw new errors_1.LabError('venue screen: the new script did not fit where it was placed');
    apt.pad(at - apt.length);
    if (apt.append(Uint8Array.from(code), 1) !== at) throw new errors_1.LabError('venue screen: the new script landed off its address');
    apt.addFrameItem(movie, frame, apt.appendU32s([1, at]));
}
/** clashVenue.big: 24 venue objects / thumbs / colours, a 12-column menu, left/right/up/down move across the grid */
function patchVenueScreen(data) {
    const [files, tag, apt] = openMovie(data);
    const movie = apt.aptOff;
    const done = new Set();
    let tail = null;
    for (let f = 0; f < apt.u32(movie + 8); f++)
        for (const block of apt.frameActions(movie, f)) {
            if (apt.d[block] !== 0x88) continue;
            const pool = apt.pool(block);
            for (const [at, op] of apt.walk(block)) {
                if (op === 0x9b && !tail) { const p = (at + 4) & ~3; if (apt.u32(p + 4) === 1) tail = [apt.u32(p + 16), apt.u32(p + 20)]; }
                if (op !== 0x96) continue;
                const items = apt.getPush(at);
                const v = items.map((i) => apt.constValue(i, pool));
                const n = v.length, isList = typeof last(v) === 'number' && last(v) === n - 2;
                if (v[0] === 'g_oVenueObject' && isList && n - 2 === STOCK) {
                    apt.setPush(at, [items[0], ...new Array(SLOTS).fill(items[1]), apt.constInt(SLOTS)]); done.add('objects');
                } else if (v[0] === 'g_aVenueObject' && isList && n - 2 === STOCK) {
                    const t = []; for (let s = SLOTS - 1; s >= 0; s--) t.push(apt.pushStr(block, `thumb${s}`));
                    apt.setPush(at, [items[0], ...t, apt.constInt(SLOTS)]); done.add('thumbs');
                } else if (v[0] === 'g_aVenueColor' && isList && n - 2 === STOCK) {
                    apt.setPush(at, [items[0], ...new Array(SLOTS - STOCK).fill(apt.constInt(16777215)), ...items.slice(1, -1), apt.constInt(SLOTS)]); done.add('colours');
                } else if (v[0] === 'g_oMenu' && v[1] === 1 && v[2] === 'IsUnLockCB') {
                    apt.setPush(at, [items[0], apt.constInt(COLS), ...items.slice(2)]); done.add('columns');
                } else if (v.includes('venues/l7.swf')) {
                    // the locked picture: venues/l7.swf is stage 7's preview now (added stages use venues/l<slot>.swf)
                    apt.setPush(at, items.map((it, k) => v[k] === 'venues/l7.swf' ? apt.pushStr(block, LOCKED_PIC) : it)); done.add('locked');
                } else if (n === 4 && v[2] === 2 && v[3] === 'g_oMenu' && (v[0] === 'DOWN' || v[0] === 'UP') && !done.has('key' + v[0])) {
                    // keyRight sent DOWN and keyLeft sent UP (one column); on the grid they move sideways
                    apt.setPush(at, [apt.pushStr(block, v[0] === 'DOWN' ? 'RIGHT' : 'LEFT'), ...items.slice(1)]); done.add('key' + v[0]);
                }
            }
        }
    const missing = ['objects', 'thumbs', 'colours', 'columns', 'keyDOWN', 'keyUP', 'locked'].filter((k) => !done.has(k));
    if (missing.length) throw new errors_1.LabError(`venue screen: not found: ${missing.join(', ')}`);
    if (!tail) throw new errors_1.LabError('venue screen: no function to copy the header of');
    // keyUp / keyDown (the stock screen has none): move between the two rows
    const pool = [], b = new Asm(apt, pool);
    for (const [name, dir] of [['keyUp', 'UP'], ['keyDown', 'DOWN']]) {
        b.push(name);
        b.fn(['conP'], (c) => {
            c.getVar('FE_SFX_CURSOR_LEFTRIGHT').push(1, 'PlayFESound').op(0x3d).op(0x17);
            c.push(dir, 0, 2, 'g_oMenu').op(0x1c).push('keyEvent').op(0x52).op(0x17);
        }, tail);
        b.op(0x1d);
    }
    b.op(0x00);
    appendScript(apt, movie, b, pool);
    const [a, c] = apt.build();
    return rebuild(files, tag, a, c);
}
// ---- clashVenue_thumbs.big ----
const PLACE_SIZE = 64;
const f32 = (apt, o) => (0, bytes_1.f32le)(apt.d, o);
function setMatrix(apt, it, a, d, x, y) {
    const m = new Uint8Array(24);
    [a, 0, 0, d, x, y].forEach((v, k) => (0, bytes_1.putF32le)(m, 4 * k, v));
    for (let k = 0; k < 6; k++) apt.put32(it + 16 + 4 * k, (m[4 * k] | (m[4 * k + 1] << 8) | (m[4 * k + 2] << 16) | (m[4 * k + 3] << 24)) >>> 0);
}
// An added stage's own tile: a copy of the last stock tile sprite (locked / unselected / selected frames) whose two pictures are
// the stage's, with a new frame-0 script (the stock one keeps per-tile variable names, and function code is not copied).
function tileScriptTail(apt, sprite) {
    for (const block of apt.frameActions(sprite, 0)) {
        if (apt.d[block] !== 0x88) continue;
        for (const [at, op] of apt.walk(block)) if (op === 0x9b) { const p = (at + 4) & ~3; if (apt.u32(p + 4) === 1) return [apt.u32(p + 16), apt.u32(p + 20)]; }
    }
    return [0x98765432, 0x12345678];   // the fixed words every Apt function header carries (the tiles only use DefineFunction2)
}
function tileScript(apt, tail) {
    const pool = [], b = new Asm(apt, pool), V = 'bTurlinUnlocked';
    b.push('Select');
    b.fn(['b'], (c) => {
        c.getVar(V).skipIf((k) => k.label('locked'));
        c.getVar(V).op(0x12).skipIf((k) => { k.getVar('b').skipIf((q) => q.label('unselected')); k.getVar('b').op(0x12).skipIf((q) => q.label('selected')); });
    }, tail);
    b.op(0x1d);
    b.push('SetUnlock'); b.fn(['b'], (c) => { c.push(V).getVar('b').op(0x1d); }, tail); b.op(0x1d);
    b.push(V, 0).op(0x1d);
    b.op(0x07).op(0x00);
    const poolPtr = apt.appendU32s(pool.map((x) => apt.constStr(x)));
    const scratch = []; encode(apt, b.ins, 0, scratch);
    apt.pad((4 - (apt.length % 4)) % 4);
    const at = apt.length + 2 * scratch.length + 64;
    const code = [0x88];
    while ((at + code.length) % 4) code.push(0);
    code.push(pool.length & 255, (pool.length >>> 8) & 255, 0, 0, poolPtr & 255, (poolPtr >>> 8) & 255, (poolPtr >>> 16) & 255, (poolPtr >>> 24) & 255);
    encode(apt, b.ins, at, code);
    if (apt.length > at) throw new errors_1.LabError('venue thumbs: the tile script did not fit where it was placed');
    apt.pad(at - apt.length);
    if (apt.append(Uint8Array.from(code), 1) !== at) throw new errors_1.LabError('venue thumbs: the tile script landed off its address');
    return at;
}
function copyStopAction(apt, block) {
    const ops = apt.walk(block).map(([, op]) => op);
    if (!(ops.length <= 2 && ops[0] === 0x07)) throw new errors_1.LabError('venue thumbs: a tile frame script is not a plain stop()');
    apt.pad((4 - (apt.length % 4)) % 4);
    return apt.append(Uint8Array.from([0x07, 0x00]), 1);
}
function cloneTile(apt, ctx, srcId, pics) {
    const { table, records, bank } = ctx;
    const src = apt.character(srcId), nframes = apt.u32(src + 8);
    const shapeMap = new Map(), geoNew = ctx.geoNew;
    let made = 0;
    for (let f = 1; f < nframes; f++)
        for (const [it] of apt.framePlaces(src, f)) {
            const sh = apt.u32(it + 12);
            if (shapeMap.has(sh)) continue;
            const shp = apt.character(sh);
            if (apt.u32(shp) !== 1) throw new errors_1.LabError('venue thumbs: a tile picture is not a shape');
            const geoId = apt.u32(shp + 24);
            let tex = null;
            for (const [r, shapes] of records) if (r === geoId) { const t = shapes.flat().filter((x) => x.kind === 'texture'); if (shapes.length === 1 && t.length === 1) tex = t[0].tex; }
            if (tex === null) throw new errors_1.LabError(`venue thumbs: shape ${geoId} is not one picture`);
            const newShape = table.length; table.push(apt.append(apt.slice(shp, shp + 28))); apt.put32(table[newShape] + 24, newShape);
            const img = apt.character(tex);
            const newImg = table.length; table.push(apt.append(apt.slice(img, img + 12))); apt.put32(table[newImg] + 8, newImg);
            shapeMap.set(sh, newShape); geoNew.set(newShape, [geoId, new Map([[tex, newImg]])]);
            if (made > 1) throw new errors_1.LabError('venue thumbs: the tile has more than two pictures');
            const tpl = bank.recs.get(String(tex)), [w, h] = SHPX.recordSize(tpl), px = pics[made++];
            if (px.length !== w * h * 4) throw new errors_1.LabError(`venue thumbs: a tile picture must be ${w}x${h}`);
            bank.recs.set(String(newImg), SHPX.encodeRecord(tpl, new image_1.RgbaImage(w, h, px))); bank.names.push(String(newImg));
        }
    if (made !== 2) throw new errors_1.LabError(`venue thumbs: expected two tile pictures, found ${made}`);
    const sizes = { 1: 8, 2: 16, 3: 64, 4: 8 }, newFrames = [];
    for (let f = 0; f < nframes; f++) {
        const [n, items] = apt.frame(src, f), ptrs = [];
        for (let i = 0; i < n; i++) {
            const it = apt.u32(items + 4 * i), kind = apt.u32(it);
            if (!(kind in sizes)) throw new errors_1.LabError(`venue thumbs: tile frame item type ${kind} is not copied`);
            const r = apt.slice(it, it + sizes[kind]);
            if (kind === 1) (0, bytes_1.putU32le)(r, 4, f === 0 ? tileScript(apt, ctx.tail) : copyStopAction(apt, apt.u32(it + 4)));
            else if (kind === 3) {
                if (apt.u32(it + 60)) throw new errors_1.LabError('venue thumbs: a tile PlaceObject with clip actions is not copied');
                if (shapeMap.has(apt.u32(it + 12))) (0, bytes_1.putU32le)(r, 12, shapeMap.get(apt.u32(it + 12)));
                if (apt.u32(it + 52)) (0, bytes_1.putU32le)(r, 52, apt.appendStr(apt.s(apt.u32(it + 52))));
            } else if (kind === 2 && apt.u32(it + 4)) (0, bytes_1.putU32le)(r, 4, apt.appendStr(apt.s(apt.u32(it + 4))));
            ptrs.push(apt.append(r));
        }
        newFrames.push(n, apt.appendU32s(ptrs));
    }
    const fb = new Uint8Array(4 * newFrames.length);
    newFrames.forEach((v, i) => (0, bytes_1.putU32le)(fb, 4 * i, v));
    const spr = apt.slice(src, src + 20);
    (0, bytes_1.putU32le)(spr, 12, apt.append(fb));
    const id = table.length; table.push(apt.append(spr));
    return id;
}
/** a picture movie's (.big) first picture */
function decodePicture(data) {
    const [files] = (0, big.parseBig)(data), x = files.find(([n]) => /\.xsh$/i.test(n));
    if (!x) throw new errors_1.LabError('the picture movie has no .xsh');
    const b = SHPX.readBank(x[1]);
    return SHPX.decodeRecord(b.recs.get(b.names[0]));
}
// the placeholder tile pictures: the middle of a generic picture in the stock tile's shape, toned like the stock tiles (cyan)
function placeholderPictures(bank, texU, texS, pic) {
    const out = [];
    for (const [tex, sel] of [[texU, 0], [texS, 1]]) {
        const m = SHPX.decodeRecord(bank.recs.get(String(tex))), W = m.width, H = m.height, md = m.data;
        let x0 = W, y0 = H, x1 = 0, y1 = 0;
        for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) if (md[4 * (y * W + x) + 3]) { x0 = Math.min(x0, x); y0 = Math.min(y0, y); x1 = Math.max(x1, x + 1); y1 = Math.max(y1, y + 1); }
        const bw = x1 - x0, bh = y1 - y0, cw = Math.round(pic.width * 0.42), ch = Math.round(cw * bh / bw);
        const cx = Math.round((pic.width - cw) / 2), cy = Math.max(0, Math.round((pic.height - ch) * 0.35));
        const lum = new Float32Array(W * H); let lo = 255, hi = 0;
        for (let y = y0; y < y1; y++) for (let x = x0; x < x1; x++) {
            const sx = Math.min(pic.width - 1, cx + Math.floor((x - x0) * cw / bw)), sy = Math.min(pic.height - 1, cy + Math.floor((y - y0) * ch / bh)), q = 4 * (sy * pic.width + sx);
            const L = (pic.data[q] + pic.data[q + 1] + pic.data[q + 2]) / 3; lum[y * W + x] = L;
            if (md[4 * (y * W + x) + 3]) { lo = Math.min(lo, L); hi = Math.max(hi, L); }
        }
        const [p5, p95, r, g, b] = sel ? [10, 190, [0.9, -8], [1.05, 1], [1.07, 7]] : [18, 105, [0.75, -13], [1.08, 2], [1.15, 11]];
        const px = new Uint8Array(W * H * 4), cl = (v) => Math.max(0, Math.min(255, Math.round(v)));
        for (let i = 0; i < W * H; i++) {
            const a = md[4 * i + 3]; if (!a) continue;
            const Ls = Math.max(0, Math.min(1, (lum[i] - lo) / Math.max(hi - lo, 1))) * (p95 - p5) + p5;
            px.set([cl(r[0] * Ls + r[1]), cl(g[0] * Ls + g[1]), cl(b[0] * Ls + b[1]), a], 4 * i);
        }
        out.push(px);
    }
    return out;
}
// an .xtile payload from a tile's two encoded picture records: 'XTL1' + (BGRA palette[256] + swizzled indices[128x128]) x 2
function xtileOf(recU, recS) {
    const out = new Uint8Array(4 + 2 * 17408); out.set([0x58, 0x54, 0x4c, 0x31]);
    [recU, recS].forEach((r, k) => {
        const v = new DataView(r.buffer, r.byteOffset, r.byteLength); let p = 0, pix = -1, pal = -1;
        for (;;) { const t = r[p], po = v.getUint32(p + 8, true); if (t === 0x7b) pix = p + po; if (t === 0x2a) pal = p + po; const nx = v.getUint32(p + 4, true); if (!nx) break; p += nx; }
        out.set(r.subarray(pal, pal + 1024), 4 + k * 17408); out.set(r.subarray(pix, pix + 16384), 4 + k * 17408 + 1024);
    });
    return out;
}
/** clashVenue_thumbs.big: 24 tiles in 2 rows of 12. opts.from: the first slot that gets its own tile (added stages), with placeholder
 *  pictures made from opts.generic. Returns { data, tiles: { slot: [unselected, selected picture record ids] }, placeholder (.xtile) }. */
function patchVenueThumbs(data, opts = {}) {
    const [files, tag, apt] = openMovie(data);
    let tileIds = {}, placeholder = null, pics = null;
    const root = apt.aptOff;
    const places = apt.framePlaces(root, 0);
    const named = new Map(places.filter(([, nm]) => nm).map(([it, nm]) => [nm, it]));
    for (let s = 0; s < STOCK; s++) if (!named.has(`thumb${s}`)) throw new errors_1.LabError(`venue thumbs: thumb${s} not found`);
    if (!named.has('m_cursor')) throw new errors_1.LabError('venue thumbs: cursor not found');
    // free depths below the cursor for the new tiles (the cursor and the frame stay on top)
    const used = new Set(places.map(([it]) => (0, bytes_1.i32le)(apt.d, it + 8)));
    const cursorDepth = (0, bytes_1.i32le)(apt.d, named.get('m_cursor') + 8);
    const free = []; for (let dpt = 2; dpt < cursorDepth && free.length < SLOTS - STOCK; dpt++) if (!used.has(dpt)) free.push(dpt);
    if (free.length < SLOTS - STOCK) throw new errors_1.LabError('venue thumbs: no room for the new tiles');
    const template = named.get(`thumb${STOCK - 1}`);
    let ctx = null;
    for (let s = 0; s < SLOTS; s++) {
        let it = named.get(`thumb${s}`);
        if (it === undefined) {
            const rec = apt.slice(template, template + PLACE_SIZE);
            (0, bytes_1.putU32le)(rec, 8, free[s - STOCK] >>> 0);
            (0, bytes_1.putU32le)(rec, 52, apt.appendStr(`thumb${s}`));
            it = apt.append(rec); apt.addFrameItem(root, 0, it);
            if (opts.from !== undefined && s >= opts.from) {
                if (!ctx) {
                    const geo = files.find(([n]) => /\.geo$/i.test(n)), xsh = files.find(([n]) => /\.xsh$/i.test(n));
                    if (!geo || !xsh) throw new errors_1.LabError('venue thumbs: no .geo / .xsh');
                    const movie = apt.aptOff, nchars = apt.u32(movie + 20), chars = apt.u32(movie + 24);
                    ctx = { table: Array.from({ length: nchars }, (_, i) => apt.u32(chars + 4 * i)), records: gshtool.readGeo(geo[1]), bank: SHPX.readBank(xsh[1]),
                        geoNew: new Map(), tail: tileScriptTail(apt, apt.character(apt.i32(template + 12))) };
                }
                if (!pics) {
                    const src = apt.character(apt.i32(template + 12)), tex = [];
                    for (let f = 1; f < apt.u32(src + 8); f++) for (const [p] of apt.framePlaces(src, f)) {
                        const g = apt.u32(apt.character(apt.u32(p + 12)) + 24);
                        for (const [r, shapes] of ctx.records) if (r === g) for (const x of shapes.flat()) if (x.kind === 'texture' && !tex.includes(x.tex)) tex.push(x.tex);
                    }
                    pics = placeholderPictures(ctx.bank, tex[0], tex[1], opts.generic);
                }
                const before = ctx.table.length;
                apt.put32(it + 12, cloneTile(apt, ctx, apt.i32(template + 12), pics));
                const imgs = []; for (let c = before; c < ctx.table.length; c++) if (apt.u32(ctx.table[c]) === 7) imgs.push(c);
                tileIds[s] = imgs;
                if (!placeholder) placeholder = xtileOf(ctx.bank.recs.get(String(imgs[0])), ctx.bank.recs.get(String(imgs[1])));
            }
        }
        const [x, y] = tilePos(s); setMatrix(apt, it, SX, SY, x, y);
    }
    // the cursor shrinks with the tiles (its place is set by the screen's MoveCursor)
    const cur = named.get('m_cursor'); setMatrix(apt, cur, SX, SY, f32(apt, cur + 32), f32(apt, cur + 36));
    // the unnamed one-per-tile intro sparkle (one sprite placed 7 times, animated by later frames) is emptied,
    // the full-width frame graphic (drawn over the stock 7 tiles) is hidden
    const counts = new Map();
    for (const [it] of places) { const ch = apt.i32(it + 12); counts.set(ch, (counts.get(ch) ?? 0) + 1); }
    const sparkle = [...counts].find(([, k]) => k === STOCK)?.[0];
    if (sparkle !== undefined) { const sp = apt.character(sparkle); if (apt.u32(sp) === 5) for (let k = 0; k < apt.u32(sp + 8); k++) apt.put32(apt.frame(sp, k)[2], 0); }
    const [x0] = tilePos(0), [x1] = tilePos(COLS - 1), [, y0] = tilePos(0), [, y1] = tilePos(SLOTS - 1);
    const [w, h] = [TILE_W * SX, TILE_H * SY];
    const gl = x0 - w / 2 - 9, gr = x1 + w / 2 + 6.6, gt = y0 - h / 2 - 10.75, gb = y1 + h / 2 + 5.75;   // stock margins around the tiles
    for (const [it, nm] of places) {
        if (nm) continue;
        const ch = apt.character(apt.i32(it + 12));
        if (!ch || apt.u32(ch) !== 1) continue;            // a plain shape placed straight on the root: the frame
        const l = f32(apt, ch + 8), r = f32(apt, ch + 16);
        if (r - l < 300) continue;
        // v40b: hidden - stretched, its slanted dividers and dark band sat on top of the new tiles and the stage name
        setMatrix(apt, it, 0, 0, -1000, -1000); void gl; void gr; void gt; void gb;
    }
    if (ctx) { apt.put32(apt.aptOff + 24, apt.appendU32s(ctx.table)); apt.put32(apt.aptOff + 20, ctx.table.length); }
    const [a, c] = apt.build();
    if (!ctx) return { data: rebuild(files, tag, a, c), tiles: {}, placeholder: null };
    const geo = gshtool.buildGeo(gshtool.addShapes(ctx.records, ctx.geoNew)), xsh = SHPX.buildBank(ctx.bank);
    const out = (0, big.saveBig)(files.map(([n, b]) => { const e = n.split('.').pop().toLowerCase(); return [n, e === 'apt' ? a : e === 'const' ? c : e === 'geo' ? geo : e === 'xsh' ? xsh : b]; }), tag);
    return { data: out, tiles: tileIds, placeholder };
}
// ---- clashLoadscreenVersus.big ----
/** The versus load screen picks its picture and text colour from the stage's display text (7 stock cases; anything else got
 *  Daily Bugle's picture in magenta). Appended to the same frame: for an added stage (id 7+) white text and venues/lsx<id>.swf. */
function patchLoadscreen(data) {
    const [files, tag, apt] = openMovie(data);
    const movie = apt.aptOff;
    let frame = -1;
    for (let f = 0; f < apt.u32(movie + 8) && frame < 0; f++)
        for (const block of apt.frameActions(movie, f)) {
            if (apt.d[block] !== 0x88) continue;
            const pool = apt.pool(block);
            for (const [at, op] of apt.walk(block)) {
                if (op !== 0x96) continue;
                const v = apt.getPush(at).map((i) => apt.constValue(i, pool));
                if (v.includes('venues/ls6.swf')) { frame = f; break; }
            }
            if (frame >= 0) break;
        }
    if (frame < 0) throw new errors_1.LabError('versus load screen: the stage picture switch was not found');
    const pool = [], b = new Asm(apt, pool);
    const venueId = (c) => c.push(0, 'gData').op(0x1c).push('VS_GetVenueId').op(0x52);
    venueId(b); b.push(STOCK).op(0x48);              // id < 7
    b.skipIf((c) => {
        c.getVar('m_venue').push('theText').op(0x4e).push('textColor', 16777215).op(0x4f);
        c.push('venues/lsx'); venueId(c); c.op(0x47).push('.swf').op(0x47);
        c.push(1, 'm_background').op(0x1c).push('Load').op(0x52).op(0x17);
    });
    b.op(0x00);
    appendScript(apt, movie, b, pool, frame);
    const [a, c] = apt.build();
    return rebuild(files, tag, a, c);
}
/** A copy of a picture movie (.big) under another name: the files inside are named after the movie (l7.apt, l7.geo, ...). */
function renameBig(data, to) {
    const [files, tag] = (0, big.parseBig)(data);
    return (0, big.saveBig)(files.map(([n, b]) => { const slash = n.lastIndexOf('/') + 1, dot = n.indexOf('.', slash); return [n.slice(0, slash) + to + (dot >= 0 ? n.slice(dot) : ''), b]; }), tag);
}

export { COLS, ROWS, SLOTS, LOCKED_PIC, tilePos, patchVenueScreen, decodePicture, patchVenueThumbs, patchLoadscreen, renameBig }
