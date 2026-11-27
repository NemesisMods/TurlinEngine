// The 15 x 3 select grid: the 18 originals in the middle nine columns, ids 18-26 the middle of the third row, 27-44 three
// columns each side. An empty slot is a locked tile (aIsUnLocked1 has no entry). Tiles are 11% smaller to fit 16:9.
import { f32le, i32le, putF32le, putU32le } from '@nemesismods/imperfectlab-core/bytes'
import { LabError } from '@nemesismods/imperfectlab-core/errors'
import { RgbaImage } from '@nemesismods/imperfectlab-core/image/rgba'
import { Apt, type ConstValue } from '@nemesismods/imperfectlab-core/xbox/aptle'
import { parseBig, saveBig } from '@nemesismods/imperfectlab-core/xbox/big'
import { openMovie, rebuildMovie as rebuild } from '@nemesismods/imperfectlab-core/xbox/movie'
import * as SX from '@nemesismods/imperfectlab-core/xbox/shpx'

export const COLS = 15, ROWS = 3, SLOTS = COLS * ROWS
const SCALE = 0.89
// the stock grid: row 0 column 3 at x 3.15, each row 30.9 lower and 6.5 further left, columns 61.14 apart
const X0 = [3.15, -3.35, -9.85], Y0 = 1.95, ROW = 30.9, PITCH = 61.14, CX = 276, CY = Y0

/** grid cell [row, column] of a select id */
export function cell(id: number): [number, number] {
  if (id < 9) return [0, 3 + id]
  if (id < 18) return [1, 3 + id - 9]
  if (id < 27) return [2, 3 + id - 18]
  const k = id - 27, row = Math.floor(k / 6), j = k % 6   // per row: the three left columns, then the three right ones
  return [row, j < 3 ? j : 9 + j]
}
/** select id in each grid slot, row by row */
export function order(): number[] {
  const out = new Array<number>(SLOTS)
  for (let id = 0; id < SLOTS; id++) { const [r, c] = cell(id); out[r * COLS + c] = id }
  return out
}
/** where the tile of select id sits in the thumbs holder: [x, y], already scaled */
export function tilePos(id: number): [number, number] {
  const [r, c] = cell(id)
  const x = X0[r] + (c - 3) * PITCH, y = Y0 + r * ROW
  return [CX + (x - CX) * SCALE, CY + (y - CY) * SCALE]
}

const last = (v: ConstValue[]) => v[v.length - 1]
/** a pushed number: ints are type 7, a few (0) are stored as float bits (type 6) */
const num = (x: ConstValue): number | null => typeof x === 'number' ? x : Array.isArray(x) && x[0] === 6 ? new Float32Array(new Uint32Array([x[1]]).buffer)[0] : null

// ---- the select screen's script (clashCharSelect.big) ----
// A tiny assembler for one action block with its own constant pool. Instructions are collected first; the arrays they
// point at (pool, push lists, argument names) are appended to the movie, then the code, aligned for where it lands.
type Ins = { op: number } | { push: number[] } | { fn: [number, number, number, number, number]; body: Ins[] }
class Asm {
  ins: Ins[] = []
  private apt: Apt
  private pool: string[]
  constructor(apt: Apt, pool: string[]) { this.apt = apt; this.pool = pool }
  private str(s: string) { let i = this.pool.indexOf(s); if (i < 0) { i = this.pool.length; this.pool.push(s) } return this.apt.constPool(i) }
  op(o: number) { this.ins.push({ op: o }); return this }
  push(...vals: (string | number)[]) { this.ins.push({ push: vals.map((v) => (typeof v === 'string' ? this.str(v) : this.apt.constInt(v))) }); return this }
  getVar(name: string) { return this.push(name).op(0x1c) }
  /** DefineFunction ''(args) { body }, with the two trailing header words of a stock one */
  fn(args: string[], body: (a: Asm) => void, tail: [number, number]) {
    const inner = new Asm(this.apt, this.pool); body(inner)
    this.ins.push({ fn: [this.apt.appendStr(''), args.length, this.apt.appendU32s(args.map((s) => this.apt.appendStr(s))), tail[0], tail[1]], body: inner.ins })
    return this
  }
}
function encode(apt: Apt, ins: Ins[], at: number, out: number[]) {
  const w = (v: number) => out.push(v & 255, (v >>> 8) & 255, (v >>> 16) & 255, (v >>> 24) & 255)
  const align = () => { while ((at + out.length) % 4) out.push(0) }
  for (const i of ins) {
    if ('op' in i) out.push(i.op)
    else if ('push' in i) { out.push(0x96); align(); w(i.push.length); w(apt.appendU32s(i.push)) }
    else {
      out.push(0x9b); align()
      const [name, n, args, t0, t1] = i.fn
      w(name); w(n); w(args); const sizeAt = out.length; w(0); w(t0); w(t1)
      const start = out.length
      encode(apt, i.body, at, out)
      const size = out.length - start
      out[sizeAt] = size & 255; out[sizeAt + 1] = (size >>> 8) & 255; out[sizeAt + 2] = (size >>> 16) & 255; out[sizeAt + 3] = 0
    }
  }
}

/** CMenu.SelectFirst(conP, ind) is called with a character id (on the stock grid slot = id); the wide grid needs the slot */
function addSelectFirstById(apt: Apt, movie: number) {
  // the trailing header words of a stock two-argument DefineFunction (CMenu.prototype.UnSelect)
  let tail: [number, number] | null = null
  for (let f = 0; f < apt.u32(movie + 8) && !tail; f++) for (const block of apt.frameActions(movie, f)) {
    for (const [at, op] of apt.walk(block)) if (op === 0x9b) { const p = (at + 4) & ~3; if (apt.u32(p + 4) === 2) { tail = [apt.u32(p + 16), apt.u32(p + 20)]; break } }
    if (tail) break
  }
  if (!tail) throw new LabError('select screen: no function to copy the header of')
  const pool: string[] = []
  const b = new Asm(apt, pool)
  // CMenu.prototype.SelectFirstSlot = CMenu.prototype.SelectFirst
  b.getVar('CMenu').push('prototype').op(0x4e).push('SelectFirstSlot')
  b.getVar('CMenu').push('prototype').op(0x4e).push('SelectFirst').op(0x4e).op(0x4f)
  // CMenu.prototype.SelectFirst = function (conP, ind) { this.SelectFirstSlot(conP, this.GetIndexByCharId(ind)) }
  b.getVar('CMenu').push('prototype').op(0x4e).push('SelectFirst')
  b.fn(['conP', 'ind'], (c) => {
    c.getVar('ind').push(1, 'this').op(0x1c).push('GetIndexByCharId').op(0x52)
    c.getVar('conP').push(2, 'this').op(0x1c).push('SelectFirstSlot').op(0x52).op(0x17)
  }, tail)
  b.op(0x4f).op(0x00)
  const poolPtr = apt.appendU32s(pool.map((s) => apt.constStr(s)))
  // push arrays are appended while encoding; encode once to make them, measure, then place the code past them
  const scratch: number[] = []
  const before = apt.length
  encode(apt, b.ins, 0, scratch)
  void before
  apt.pad((4 - (apt.length % 4)) % 4)
  const at = apt.length + 2 * scratch.length + 64   // room for the second pass's arrays
  const code: number[] = [0x88]
  while ((at + code.length) % 4) code.push(0)
  code.push(pool.length & 255, (pool.length >>> 8) & 255, 0, 0, poolPtr & 255, (poolPtr >>> 8) & 255, (poolPtr >>> 16) & 255, (poolPtr >>> 24) & 255)
  encode(apt, b.ins, at, code)
  if (apt.length > at) throw new LabError('select screen: the new script did not fit where it was placed')
  apt.pad(at - apt.length)
  if (apt.append(Uint8Array.from(code), 1) !== at) throw new LabError('select screen: the new script landed off its address')
  apt.addFrameItem(movie, 0, apt.appendU32s([1, at]))
}

/** clashCharSelect.big for the wide grid: 45 slots, 15 columns, SelectFirst by character id */
export function patchCharselectGrid(data: Uint8Array): Uint8Array {
  const [files, tag, , apt] = openMovie(data)
  const movie = apt.aptOff
  const ord = order()
  const done = new Set<string>()
  for (let f = 0; f < apt.u32(movie + 8); f++) for (const block of apt.frameActions(movie, f)) {
    if (apt.d[block] !== 0x88) continue
    const pool = apt.pool(block)
    for (const [at, op] of apt.walk(block)) {
      if (op !== 0x96) continue
      const items = apt.getPush(at); const v = items.map((i) => apt.constValue(i, pool)); const n = v.length
      const isList = typeof last(v) === 'number' && last(v) === n - 2
      if (v[0] === 'aObject' && isList && n - 2 >= 18 && v.slice(1, -1).every((x) => typeof x === 'string' && x.startsWith('thumb'))) {
        apt.setPush(at, [items[0], ...ord.slice().reverse().map((id) => apt.pushStr(block, `thumb${id}`)), apt.constInt(SLOTS)]); done.add('aObject')
      } else if (v[0] === 'aCharObject' && isList) {
        apt.setPush(at, [items[0], ...new Array(SLOTS).fill(items[1]), apt.constInt(SLOTS)]); done.add('aCharObject')
      } else if (v[0] === 'g_aCharacterOrder' && isList && v.slice(1, -1).reverse().every((x, i) => num(x) === i)) {
        apt.setPush(at, [items[0], ...ord.slice().reverse().map((id) => apt.constInt(id)), apt.constInt(SLOTS)]); done.add('order')
      } else if (v[0] === 'g_oMenu' && v[1] === 9 && v[2] === 'IsUnLockCB') {
        apt.setPush(at, [items[0], apt.constInt(COLS), ...items.slice(2)]); done.add('columns')
      }
    }
  }
  const missing = ['aObject', 'aCharObject', 'order', 'columns'].filter((k) => !done.has(k))
  if (missing.length) throw new LabError(`select screen: not found: ${missing.join(', ')}`)
  addSelectFirstById(apt, movie)
  const [a, c] = apt.build()
  return rebuild(files, tag, a, c)
}

// ---- the tiles (clashCharSelect_thumbs.big) ----
const PLACE_SIZE = 64
function setMatrix(apt: Apt, it: number, s: number, x: number, y: number) {
  const b = new Uint8Array(24)
  putF32le(b, 0, s); putF32le(b, 4, 0); putF32le(b, 8, 0); putF32le(b, 12, s); putF32le(b, 16, x); putF32le(b, 20, y)
  for (let k = 0; k < 6; k++) apt.put32(it + 16 + 4 * k, (b[4 * k] | (b[4 * k + 1] << 8) | (b[4 * k + 2] << 16) | (b[4 * k + 3] << 24)) >>> 0)
}
const f = (apt: Apt, o: number) => f32le(apt.d, o)

export function patchThumbsGrid(data: Uint8Array): Uint8Array {
  const [files, tag, , apt] = openMovie(data)
  let holder: number | null = null
  for (let n = 0; n < apt.u32(apt.aptOff + 20); n++) { const c = apt.character(n); if (c && apt.u32(c) === 5 && apt.framePlaces(c, 0).some(([, nm]) => nm === 'thumb17')) holder = c }
  if (holder === null) throw new LabError("the select screen's thumbnail holder was not found")
  const T = (x: number, y: number): [number, number] => [CX + (x - CX) * SCALE, CY + (y - CY) * SCALE]
  // everything in the holder shrinks about the grid's top middle (the two-row backing, the stray borders, the tiles)
  const named = new Map<string, number>()
  for (const [it, nm] of apt.framePlaces(holder, 0)) {
    if (nm) named.set(nm, it)
    const a = f(apt, it + 16), b = f(apt, it + 20), c = f(apt, it + 24), d = f(apt, it + 28)
    const [x, y] = T(f(apt, it + 32), f(apt, it + 36))
    const m = new Uint8Array(24)
    ;[a * SCALE, b * SCALE, c * SCALE, d * SCALE, x, y].forEach((v, k) => putF32le(m, 4 * k, v))
    for (let k = 0; k < 6; k++) apt.put32(it + 16 + 4 * k, (m[4 * k] | (m[4 * k + 1] << 8) | (m[4 * k + 2] << 16) | (m[4 * k + 3] << 24)) >>> 0)
  }
  // every select id gets a tile at its slot; ids with no character are a bare border (a locked slot)
  const template = named.get('thumb17')!
  const depths = apt.framePlaces(holder, 0).map(([it]) => i32le(apt.d, it + 8))
  let depth = Math.max(...depths) + 2
  for (let id = 0; id < SLOTS; id++) {
    const [x, y] = tilePos(id)
    let it = named.get(`thumb${id}`)
    if (it === undefined) {
      const rec = apt.slice(template, template + PLACE_SIZE)
      putU32le(rec, 8, depth >>> 0); depth += 2
      putU32le(rec, 52, apt.appendStr(`thumb${id}`))
      it = apt.append(rec)
      apt.addFrameItem(holder, 0, it)
    }
    setMatrix(apt, it, SCALE, x, y)
  }
  // the holder's "lock every tile" loop runs over all of them
  for (const block of apt.frameActions(holder, 0)) {
    const pool = apt.pool(block)
    for (const [at, op] of apt.walk(block)) {
      if (op !== 0x96) continue
      const v = apt.getPush(at).map((i) => apt.constValue(i, pool))
      if (v.length === 1 && typeof v[0] === 'number' && v[0] >= 18 && v[0] <= SLOTS) apt.setPush(at, [apt.constInt(SLOTS)])
    }
  }
  // the root: the cursors shrink with the tiles; the intro sparkle over the stock 18 tiles (one sprite placed 18+ times) is hidden
  const root = apt.aptOff
  const [n0, items0] = apt.frame(root, 0)
  const counts = new Map<number, number>()
  for (let i = 0; i < n0; i++) { const it = apt.u32(items0 + 4 * i); if (apt.u32(it) === 3) counts.set(apt.i32(it + 12), (counts.get(apt.i32(it + 12)) ?? 0) + 1) }
  const sparkle = [...counts].find(([, k]) => k >= 18)?.[0]
  for (let i = 0; i < n0; i++) {
    const it = apt.u32(items0 + 4 * i)
    if (apt.u32(it) === 3) {
      const nm = apt.s(apt.u32(it + 52))
      if (nm && /^c[01](_outline)?$/.test(nm)) {
        const m = new Uint8Array(8); putF32le(m, 0, f(apt, it + 16) * SCALE); putF32le(m, 4, f(apt, it + 28) * SCALE)
        apt.put32(it + 16, (m[0] | (m[1] << 8) | (m[2] << 16) | (m[3] << 24)) >>> 0); apt.put32(it + 28, (m[4] | (m[5] << 8) | (m[6] << 16) | (m[7] << 24)) >>> 0)
      }
    }
  }
  // the sparkle sprite is emptied (later frames move and re-place it, so its placements stay)
  if (sparkle !== undefined) { const sp = apt.character(sparkle); if (apt.u32(sp) !== 5) throw new LabError('the intro sparkle is not a sprite'); for (let k = 0; k < apt.u32(sp + 8); k++) apt.put32(apt.frame(sp, k)[2], 0) }
  const [a, c] = apt.build()
  return rebuild(files, tag, a, c)
}

/** an empty select portrait (c<id>_p0) for a locked slot, from the stock one of select id 4 */
export function blankPortrait(c4: Uint8Array, id: number, from = 'c4_p0', to0 = `c${id}_p0`): Uint8Array {
  const [files, tag] = parseBig(c4)
  return saveBig(files.map(([n, b]) => {
    const to = to0 + n.slice(from.length)
    if (!n.toLowerCase().endsWith('.xsh')) return [to, b]
    const bank = SX.readBank(b); const pics = new Map<string, RgbaImage>()
    for (const name of bank.names) { const [w, h] = SX.recordSize(bank.recs.get(name)!); pics.set(name, new RgbaImage(w, h)) }
    return [to, SX.replaceImages(b, pics)]
  }), tag)
}
