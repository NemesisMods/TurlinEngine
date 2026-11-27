// ImperfectLab's build/ui.ts select-screen edits, for the Xbox's little-endian Apt data and uncompressed archives.
import { f32le, i32le, putF32le, putU32le } from '@nemesismods/imperfectlab-core/bytes'
import { LabError } from '@nemesismods/imperfectlab-core/errors'
import type { RgbaImage } from '@nemesismods/imperfectlab-core/image/rgba'
import * as gshtool from '@nemesismods/imperfectlab-core/mnroi/gshtool'
import { Apt, type ConstValue } from '@nemesismods/imperfectlab-core/xbox/aptle'
import { saveBig } from '@nemesismods/imperfectlab-core/xbox/big'
import { openMovie, rebuildMovie as rebuild } from '@nemesismods/imperfectlab-core/xbox/movie'
import * as SX from '@nemesismods/imperfectlab-core/xbox/shpx'

const last = (v: ConstValue[]) => v[v.length - 1]
const same = (a: ConstValue[], b: ConstValue[]) => a.length === b.length && a.every((x, i) => x === b[i])

export function patchCharselect(data: Uint8Array, voice: number | null, id: number): Uint8Array {
  const [files, tag, , apt] = openMovie(data)
  const block = apt.frameActions(apt.aptOff, 0)[0]
  let at = apt.findPush(block, (v) => v[0] === 'aObject' && last(v) === id && v.includes(`thumb${id - 1}`))
  let items = apt.getPush(at)
  const thumb = apt.pushStr(block, `thumb${id}`)
  apt.setPush(at, [items[0], thumb, ...items.slice(1, -1), apt.constInt(id + 1)])
  at = apt.findPush(block, (v) => v[0] === 'aCharObject' && (last(v) === 18 || last(v) === 27))
  items = apt.getPush(at)
  apt.setPush(at, [items[0], ...new Array(27).fill(items[1]), apt.constInt(27)])
  at = apt.findPush(block, (v) => v[0] === 'g_aCharacterOrder' && last(v) === id && v[1] === id - 1)
  items = apt.getPush(at)
  apt.setPush(at, [items[0], apt.constInt(id), ...items.slice(1, -1), apt.constInt(id + 1)])
  if (voice !== null) addVoice(apt, block, voice, id)
  const [a, c] = apt.build()
  return rebuild(files, tag, a, c)
}
function addVoice(apt: Apt, block: number, voice: number, id: number) {
  const pool = apt.pool(block); const ops = apt.walk(block)
  const vals = (at: number) => apt.getPush(at).map((i) => apt.constValue(i, pool))
  const start = ops.findIndex(([at, op]) => { if (op !== 0x96) return false; const v = vals(at); return v[0] === 'g_aCharacterAudio' && last(v) === '_global' && v.slice(1, -1).every((x) => typeof x === 'number') })
  if (start < 0) throw new LabError("the select screen's voice list was not found")
  let count = -1
  for (let k = start; k < Math.min(ops.length - 1, start + 120); k++) if (ops[k][1] === 0x96 && ops[k + 1][1] === 0x42 && same(vals(ops[k][0]), [id])) { count = k; break }
  if (count < 0) throw new LabError(`the select screen's voice list does not reach id ${id - 1}`)
  const items = apt.getPush(ops[start][0])
  apt.setPush(ops[start][0], [items[0], apt.constInt(voice), ...items.slice(1)])
  apt.setPush(ops[count][0], [apt.constInt(id + 1)])
}
// tile: the base character's tile (alias)
export function patchThumbs(data: Uint8Array, aliasId: number, id: number): Uint8Array {
  const [files, tag, , apt] = openMovie(data)
  const exports = new Map(apt.exports())
  let holder: number | null = null
  for (let n = 0; n < apt.u32(apt.aptOff + 20); n++) { const c = apt.character(n); if (c && apt.u32(c) === 5 && apt.framePlaces(c, 0).some(([, nm]) => nm === 'thumb17')) holder = c }
  if (holder === null) throw new LabError("the select screen's thumbnail holder was not found")
  const places = new Map<string, number>()
  for (const [it, nm] of apt.framePlaces(holder, 0)) if (nm) places.set(nm, it)
  const src0 = places.get('thumb0')!, src9 = places.get('thumb9')!, above = places.get(`thumb${id - 9}`)!
  const y0 = f32le(apt.d, src0 + 36), y9 = f32le(apt.d, src9 + 36)
  const rec = apt.slice(above, above + 64)
  if (id - 9 >= 9) putF32le(rec, 36, y9 + (y9 - y0)); // third row; (id 18..26 sit under 9..17)
  const depths = apt.framePlaces(holder, 0).map(([it]) => i32le(apt.d, it + 8))
  putU32le(rec, 8, (Math.max(...depths) + 2) >>> 0)
  putU32le(rec, 52, apt.appendStr(`thumb${id}`))
  apt.addFrameItem(holder, 0, apt.append(rec))
  for (const block of apt.frameActions(holder, 0)) {
    const pool = apt.pool(block)
    for (const [at, op] of apt.walk(block)) if (op === 0x96 && same(apt.getPush(at).map((i) => apt.constValue(i, pool)), [id])) apt.setPush(at, [apt.constInt(id + 1)])
  }
  const alias = exports.get(`char${aliasId}`)
  if (alias === undefined) throw new LabError(`the select screen has no tile char${aliasId}`)
  apt.addExport(`char${id}`, alias)
  const [a, c] = apt.build()
  return rebuild(files, tag, a, c)
}
export function patchMain(data: Uint8Array, name: string, color: number, id: number): Uint8Array {
  const [files, tag, , apt] = openMovie(data); const movie = apt.aptOff; const done = new Set<string>()
  for (let f = 0; f < apt.u32(movie + 8); f++) for (const block of apt.frameActions(movie, f)) {
    if (apt.d[block] !== 0x88) continue
    const pool = apt.pool(block)
    for (const [at, op] of apt.walk(block)) {
      if (op !== 0x96) continue
      const items = apt.getPush(at); const vals = items.map((i) => apt.constValue(i, pool)); const n = vals.length; const below = n - 1 - id
      if (n >= id + 1 && vals[n - 1] === id && vals[n - 2] === '~kT_THING' && vals[n - 19] === '~kT_VANROEKEL') { apt.setPush(at, [...items.slice(0, below), apt.pushStr(block, name), ...items.slice(below, -1), apt.constInt(id + 1)]); done.add('names') }
      else if (n >= id + 1 && vals[n - 1] === id && vals[n - 2] === 11897431 && vals[n - 19] === 9484461) { apt.setPush(at, [...items.slice(0, below), apt.constInt(color), ...items.slice(below, -1), apt.constInt(id + 1)]); done.add('colors') }
      else if (n >= 2 && vals[n - 2] === 'kGlobal_Max_NumChar' && vals[n - 1] === id) { apt.setPush(at, [...items.slice(0, -1), apt.constInt(id + 1)]); done.add('max') }
    }
  }
  const missing = ['colors', 'max', 'names'].filter((k) => !done.has(k))
  if (missing.length) throw new LabError(`main movie: lists not found: ${missing.join(', ')}`)
  const [a, c] = apt.build()
  return rebuild(files, tag, a, c)
}

// ---- the select tile with the character's own pictures (port of build/ui.ts addTile) ----
function geoTexture(records: gshtool.GeoRecord[], rid: number): number {
  for (const [r, shapes] of records) if (r === rid) { const tex = shapes.flat().filter((it) => it.kind === 'texture'); if (shapes.length !== 1 || tex.length !== 1) throw new LabError(`.geo record ${rid} is not one textured piece`); return (tex[0] as { tex: number }).tex }
  throw new LabError(`no .geo record ${rid}`)
}
function copyAction(apt: Apt, block: number): number {
  let end = block
  for (const [at, op] of apt.walk(block)) { if (op === 0x8e || op === 0x9b) throw new LabError('action block defines a function: not copied'); end = at + 1 }
  apt.pad((((block - apt.length) % 4) + 4) % 4)
  const next = apt.append(apt.slice(block, end), 1)
  for (const [at, op] of apt.walk(next)) if (op === 0x88 || op === 0x96) { const o = (at + 4) & ~3; const n = apt.u32(o), arr = apt.u32(o + 4); apt.put32(o + 4, apt.appendU32s(Array.from({ length: n }, (_, k) => apt.u32(arr + 4 * k)))) }
  return next
}
export function patchThumbsTile(data: Uint8Array, id: number, pics: [RgbaImage, RgbaImage], templateChar = 4): Uint8Array {
  const [files, tag, d, apt] = openMovie(data)
  const exports = new Map(apt.exports())
  let holder: number | null = null
  for (let n = 0; n < apt.u32(apt.aptOff + 20); n++) { const c = apt.character(n); if (c && apt.u32(c) === 5 && apt.framePlaces(c, 0).some(([, nm]) => nm === 'thumb17')) holder = c }
  if (holder === null) throw new LabError("the select screen's thumbnail holder was not found")
  const places = new Map<string, number>(); for (const [it, nm] of apt.framePlaces(holder, 0)) if (nm) places.set(nm, it)
  const src0 = places.get('thumb0')!, src9 = places.get('thumb9')!, above = places.get(`thumb${id - 9}`)!
  const y0 = f32le(apt.d, src0 + 36), y9 = f32le(apt.d, src9 + 36)
  const rec = apt.slice(above, above + 64); putF32le(rec, 36, y9 + (y9 - y0))
  const depths = apt.framePlaces(holder, 0).map(([it]) => i32le(apt.d, it + 8))
  putU32le(rec, 8, (Math.max(...depths) + 2) >>> 0); putU32le(rec, 52, apt.appendStr(`thumb${id}`))
  apt.addFrameItem(holder, 0, apt.append(rec))
  for (const block of apt.frameActions(holder, 0)) { const pool = apt.pool(block); for (const [at, op] of apt.walk(block)) if (op === 0x96 && same(apt.getPush(at).map((i) => apt.constValue(i, pool)), [id])) apt.setPush(at, [apt.constInt(id + 1)]) }
  // copy the template tile sprite with new shapes/images
  const movie = apt.aptOff; const nchars = apt.u32(movie + 20), chars = apt.u32(movie + 24)
  const src = apt.character(exports.get(`char${templateChar}`)!); const nframes = apt.u32(src + 8)
  const table = Array.from({ length: nchars }, (_, i) => apt.u32(chars + 4 * i))
  const geoFile = d.get('geo')!, xshFile = d.get('xsh')!
  const records = gshtool.readGeo(geoFile[1]); const bank = SX.readBank(xshFile[1])
  const shapeMap = new Map<number, number>(), geoNew = new Map<number, [number, Map<number, number>]>(); let made = 0
  for (let f = 0; f < nframes; f++) for (const [it] of apt.framePlaces(src, f)) {
    const sh = apt.u32(it + 12); if (shapeMap.has(sh)) continue
    const shp = apt.character(sh); if (apt.u32(shp) !== 1) throw new LabError('the tile sprite places a non-shape')
    const geoId = apt.u32(shp + 24); const newShape = table.length
    table.push(apt.append(apt.slice(shp, shp + 28))); apt.put32(table[table.length - 1] + 24, newShape); shapeMap.set(sh, newShape)
    const oldTex = geoTexture(records, geoId); const img = apt.character(oldTex); const newImg = table.length
    table.push(apt.append(apt.slice(img, img + 12))); apt.put32(table[table.length - 1] + 8, newImg)
    geoNew.set(newShape, [geoId, new Map([[oldTex, newImg]])])
    if (bank.recs.has(String(newImg))) throw new LabError(`image ${newImg} exists`)
    if (made > 1) throw new LabError('the tile template has more than two pictures')
    bank.recs.set(String(newImg), SX.encodeRecord(bank.recs.get(String(oldTex))!, pics[made++])); bank.names.push(String(newImg))
  }
  if (made !== 2) throw new LabError(`expected two tile pictures, found ${made}`)
  const sizes: Record<number, number> = { 1: 8, 2: 16, 3: 64, 4: 8 }; const newFrames: number[] = []
  for (let f = 0; f < nframes; f++) {
    const [n, items] = apt.frame(src, f); const ptrs: number[] = []
    for (let i = 0; i < n; i++) {
      const it = apt.u32(items + 4 * i); const kind = apt.u32(it)
      if (!(kind in sizes)) throw new LabError(`tile sprite frame item type ${kind} is not copied`)
      const r = apt.slice(it, it + sizes[kind])
      if (kind === 1) putU32le(r, 4, copyAction(apt, apt.u32(it + 4)))
      else if (kind === 3) { if (apt.u32(it + 52) || apt.u32(it + 60)) throw new LabError('tile PlaceObject with a name or clip actions is not copied'); putU32le(r, 12, shapeMap.get(apt.u32(it + 12))!) }
      ptrs.push(apt.append(r))
    }
    newFrames.push(n, apt.appendU32s(ptrs))
  }
  const fb = new Uint8Array(4 * newFrames.length); newFrames.forEach((v, i) => putU32le(fb, 4 * i, v))
  const spr = apt.slice(src, src + 20); putU32le(spr, 12, apt.append(fb))
  const newSprite = table.length; table.push(apt.append(spr))
  apt.put32(movie + 24, apt.appendU32s(table)); apt.put32(movie + 20, table.length)
  apt.addExport(`char${id}`, newSprite)
  const [a, c] = apt.build()
  const geo = gshtool.buildGeo(gshtool.addShapes(records, geoNew)); const xsh = SX.buildBank(bank)
  const big = saveBig(files.map(([n, b]) => { const e = n.split('.').pop()!.toLowerCase(); return [n, e === 'apt' ? a : e === 'const' ? c : e === 'geo' ? geo : e === 'xsh' ? xsh : b] }), tag)
  return big
}
