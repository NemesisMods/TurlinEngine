// The select screens as templates Turlin Engine fills in at every start (roster extension v46): every added slot (ids 18-44)
// has its own tile, name and colour entries and ready-voice entry, holding placeholders the engine finds by value.
import { LabError } from '@nemesismods/imperfectlab-core/errors'
import { RgbaImage } from '@nemesismods/imperfectlab-core/image/rgba'
import * as SX from '@nemesismods/imperfectlab-core/xbox/shpx'
import { openTiles as open, saveTiles as save, tileImages, tileRecord as record } from '@nemesismods/imperfectlab-core/xbox/tiles'
import * as GRID from './grid'
import * as XU from './selectEdits'

export const NEW_ID = 18, SLOTS = GRID.SLOTS
export const VOICE = 0x7e5a0000, COLOR = 0x7e5c0000, MAX = 0x7e5e0000, NAME_LEN = 31
export const namePlaceholder = (id: number) => (`TURLIN_NAME_${id}` + '_'.repeat(NAME_LEN)).slice(0, NAME_LEN)
export interface SelectChar { name: string; color?: number | null; voice?: number | null }

/** main.big / mainBE.big with a name and a colour entry for every added slot, and the character count as a placeholder */
export function mainTemplate(data: Uint8Array): Uint8Array {
  for (let id = NEW_ID; id < SLOTS; id++) data = XU.patchMain(data, namePlaceholder(id), COLOR | id, id)
  const m = open(data), apt = m.apt, movie = apt.aptOff; let done = 0
  for (let f = 0; f < apt.u32(movie + 8); f++) for (const block of apt.frameActions(movie, f)) {
    if (apt.d[block] !== 0x88) continue
    const pool = apt.pool(block)
    for (const [at, op] of apt.walk(block)) {
      if (op !== 0x96) continue
      const items = apt.getPush(at), v = items.map((i) => apt.constValue(i, pool)), n = v.length
      if (n >= 2 && v[n - 2] === 'kGlobal_Max_NumChar' && v[n - 1] === SLOTS) { apt.setPush(at, [...items.slice(0, -1), apt.constInt(MAX)]); done++ }
    }
  }
  if (done !== 1) throw new LabError(`main movie: the character count was found ${done} times`)
  return save(m)
}

/** clashCharSelect.big: the 45-slot grid, a ready-voice entry for every added slot */
export function charselectTemplate(data: Uint8Array): Uint8Array {
  for (let id = NEW_ID; id < SLOTS; id++) data = XU.patchCharselect(data, VOICE | id, id)
  return GRID.patchCharselectGrid(data)
}

export interface ThumbsTemplate { data: Uint8Array; tiles: Record<number, [number, number]>; recordLength: number; placeholder: Uint8Array }
/** clashCharSelect_thumbs.big: a tile of its own for every added slot (see-through pictures), then the wide grid */
export function thumbsTemplate(stock: Uint8Array): ThumbsTemplate {
  const t4 = tileImages(stock, 4).map((i) => record(stock, i))
  const [w, h] = SX.recordSize(t4[0])
  const blank: [RgbaImage, RgbaImage] = [new RgbaImage(w, h), new RgbaImage(w, h)]
  let data = stock
  for (let id = NEW_ID; id < SLOTS; id++) data = XU.patchThumbsTile(data, id, blank)
  data = GRID.patchThumbsGrid(data)
  const tiles: Record<number, [number, number]> = {}
  for (let id = NEW_ID; id < SLOTS; id++) tiles[id] = tileImages(data, id)
  return { data, tiles, recordLength: t4[0].length, placeholder: ctile(blank.map((im, k) => SX.encodeRecord(t4[k], im))) }
}
/** a tile picture file: 'CTL1', u32 record length, the unselected and the selected picture record */
export function ctile(recs: Uint8Array[]): Uint8Array {
  if (recs.length !== 2 || recs[0].length !== recs[1].length) throw new LabError('a tile needs two picture records of one size')
  const n = recs[0].length, out = new Uint8Array(8 + 2 * n)
  out.set([0x43, 0x54, 0x4c, 0x31, n & 255, (n >> 8) & 255, (n >> 16) & 255, (n >>> 24) & 255]); out.set(recs[0], 8); out.set(recs[1], 8 + n)
  return out
}
// ---- the fill-in (what the roster extension does at every start) ----
const u32 = (b: Uint8Array, o: number) => (b[o] | (b[o + 1] << 8) | (b[o + 2] << 16) | (b[o + 3] << 24)) >>> 0
const put32 = (b: Uint8Array, o: number, v: number) => { b[o] = v & 255; b[o + 1] = (v >>> 8) & 255; b[o + 2] = (v >>> 16) & 255; b[o + 3] = (v >>> 24) & 255 }
/** every integer constant (type 7) of this value in the file becomes `to`; returns how many */
export function setConst(b: Uint8Array, value: number, to: number): number {
  let n = 0
  for (let o = 4; o + 4 <= b.length; o += 4) if (u32(b, o) === (value >>> 0) && u32(b, o - 4) === 7) { put32(b, o, to >>> 0); n++ }
  return n
}
function setName(b: Uint8Array, id: number, name: string): number {
  const ph = namePlaceholder(id); let n = 0
  for (let at = 0; at + NAME_LEN < b.length; at++) {
    if (b[at] !== 0x54 || b[at + 1] !== 0x55) continue
    let k = 0; while (k < NAME_LEN && b[at + k] === ph.charCodeAt(k)) k++
    if (k < NAME_LEN) continue
    for (k = 0; k < NAME_LEN + 1; k++) b[at + k] = k < name.length && k < NAME_LEN ? name.charCodeAt(k) & 255 : 0
    n++
  }
  return n
}
/** chars in roster order (select id 18 first) */
export function resolveMain(template: Uint8Array, chars: SelectChar[]): Uint8Array {
  const b = Uint8Array.from(template)
  for (let id = NEW_ID; id < SLOTS; id++) {
    const c = chars[id - NEW_ID]
    if (setName(b, id, c ? c.name : '') < 1) throw new LabError(`main movie template: no name place for slot ${id}`)
    if (setConst(b, COLOR | id, c?.color != null ? c.color : 0xffffff) < 1) throw new LabError(`main movie template: no colour place for slot ${id}`)
  }
  if (setConst(b, MAX, NEW_ID + chars.length) !== 1) throw new LabError('main movie template: no character count place')
  return b
}
export function resolveCharselect(template: Uint8Array, chars: SelectChar[]): Uint8Array {
  const b = Uint8Array.from(template)
  for (let id = NEW_ID; id < SLOTS; id++) {
    const c = chars[id - NEW_ID]
    if (setConst(b, VOICE | id, c?.voice ? c.voice : 0) < 1) throw new LabError(`select screen template: no voice place for slot ${id}`)
  }
  return b
}
/** where a named record of the image bank (.xsh) inside a movie sits: its offset in the movie file, -1 = none */
export function recordAt(big: Uint8Array, imageId: number): number {
  const be = (o: number) => ((big[o] << 24) | (big[o + 1] << 16) | (big[o + 2] << 8) | big[o + 3]) >>> 0
  const name = (p: number) => { let e = p; while (big[e]) e++; return [String.fromCharCode(...big.subarray(p, e)), e + 1] as const }
  const cnt = be(8); let p = 16, xo = -1
  for (let i = 0; i < cnt; i++) { const off = be(p); const [nm, next] = name(p + 8); if (nm.toLowerCase().endsWith('.xsh')) xo = off; p = next }
  if (xo < 0) return -1
  const c2 = be(xo + 8); let q = xo + 16
  for (let i = 0; i < c2; i++) { const off = be(q); const [nm, next] = name(q + 8); if (nm === String(imageId)) return xo + off; q = next }
  return -1
}
/** files: per roster place a .ctile (or null / missing: the see-through placeholder) */
export function resolveThumbs(t: ThumbsTemplate, files: (Uint8Array | null | undefined)[]): Uint8Array {
  const b = Uint8Array.from(t.data)
  for (let id = NEW_ID; id < SLOTS; id++) {
    const f = files[id - NEW_ID] ?? t.placeholder, n = u32(f, 4)
    for (let side = 0; side < 2; side++) {
      const at = recordAt(b, t.tiles[id][side])
      if (at < 0) throw new LabError(`tile template: no picture record ${t.tiles[id][side]}`)
      b.set(f.subarray(8 + side * n, 8 + (side + 1) * n), at)
    }
  }
  return b
}
