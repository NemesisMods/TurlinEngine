// The menus' sound bank (Sounds/SFX_FE.abk) with room for a selection sound per added character, engine v201.
// Module 0x406 plays the select screen's voices: the number is the index in its pool, and a table says which ones it plays
// (30-47). The bank's other modules are silent above 20. The template also plays 48-74 (slot + 48), whose pool entries stay
// empty and whose sample headers hold placeholders until the engine adds the characters' sounds at every start.
import { read } from '@nemesismods/imperfectlab-core/xbox/abk'

export const SLOTS = 27, FIRST = 48, STOCK_SAMPLES = 59
const MODULE = 0x406, STOCK_POOL = 48, POOL = FIRST + SLOTS
// the new pool goes right before the sample bank, in a block of this size
export const POOL_ROOM = 0x400
const PLAYS = 0x8c, PLAYS_ROOM = 51
export const HEADER = 40

const align = (v: number, a: number) => Math.ceil(v / a) * a

// one size for every sound, so the engine can fill in the sample count (+16), rate (+25) and data offset (+35), big-endian
function placeholder(data: number): Uint8Array {
  const u32 = (v: number) => [v >>> 24, (v >>> 16) & 255, (v >>> 8) & 255, v & 255]
  return Uint8Array.from([0x50, 0x54, 7, 0, 6, 1, 0x5a, 0x13, 1, 0x7f, 0xfd, 0x80, 1, 3, 0x85, 4, ...u32(64), 0xa0, 1, 0x14, 0x84, 4, ...u32(24000),
    0x8c, 2, 4, 0, 0x88, 4, ...u32(data), 0xff])
}

export function voicesTemplate(abk: Uint8Array): Uint8Array {
  const not = () => new Error("SFX_FE.abk is not the game's own")
  const v = new DataView(abk.buffer, abk.byteOffset, abk.byteLength), u32 = (o: number) => v.getUint32(o, true)
  const { bnk, samples } = read(abk)
  let m = u32(0x1c)
  for (let i = v.getUint16(0xa, true); i && u32(m) !== MODULE; i--) m += 0x3c + 4 * (abk[m + 0x24] === 0xff ? 0 : abk[m + 0x24])
  if (samples.length !== STOCK_SAMPLES || u32(m) !== MODULE || abk[m + 0x24] !== 2) throw not()
  const data = u32(m + 0x2c), players = [data + u32(m + 0x3c) + 4, data + u32(m + 0x40) + 4]
  const pool = u32(players[0]), plays = u32(data + PLAYS)
  if (u32(players[1]) !== pool || u32(pool) !== STOCK_POOL || u32(plays) !== 0x00330001 || u32(plays + 4) !== 28 || u32(plays + 8) !== 50) throw not()

  const oldHead = u32(bnk + 8), dataSize = u32(bnk + 12), oldSize = u32(0x24), count = STOCK_SAMPLES + SLOTS
  const headers: Uint8Array[] = samples.map((s) => s.raw.slice())
  const head = align(0x18 + 4 * count + headers.reduce((n, h) => n + h.length, 0) + SLOTS * HEADER, 0x40), moved = head - oldHead
  if (moved < 0) throw not()
  for (const h of headers) {
    const hv = new DataView(h.buffer, h.byteOffset, h.byteLength)
    for (let p = 4; h[p] !== 0xff;) {
      if (h[p] >= 0xfc) { p++; continue }
      if (h[p] === 0x88 || h[p] === 0x89) {
        if (h[p + 1] !== 4) throw not()
        hv.setUint32(p + 2, hv.getUint32(p + 2) + moved)
      }
      p += 2 + h[p + 1]
    }
  }
  for (let i = 0; i < SLOTS; i++) headers.push(placeholder(head))

  const at = bnk + POOL_ROOM, size = align(head + dataSize, 0x80), tail = at + size, shift = tail - (bnk + oldSize)
  const out = new Uint8Array(abk.length + shift), o = new DataView(out.buffer)
  const put = (p: number, n: number) => o.setUint32(p, n, true)
  out.set(abk.subarray(0, bnk))
  out.set(abk.subarray(bnk, bnk + 0x18), at)
  out.set(abk.subarray(bnk + oldHead, bnk + oldHead + dataSize), at + head)
  out.set(abk.subarray(bnk + oldSize), tail)
  o.setUint16(at + 6, count + 1, true)
  put(at + 8, head)
  let h = 0x18 + 4 * count
  headers.forEach((b, i) => { put(at + 0x18 + 4 * i, h - (0x18 + 4 * i)); out.set(b, at + h); h += b.length })

  put(bnk, POOL)
  for (let i = 0; i < POOL; i++) {
    put(bnk + 4 + 12 * i, 0xff00)
    if (i < STOCK_POOL) put(bnk + 8 + 12 * i, u32(pool + 8 + 12 * i))
  }
  for (const p of players) put(p, bnk)
  // plays[n - 29] for 29 to 75: the number before the game's first and the one after the last are silent, as in the game's
  const first = 29, last = POOL, n = last - first + 1
  o.setUint16(plays + 2, n, true)
  put(plays + 4, first); put(plays + 8, last); o.setFloat32(plays + 12, 1, true)
  for (let i = 0; i < PLAYS_ROOM; i++) out[plays + 16 + i] = i > 0 && i < n - 1 ? 1 : 0

  put(0x14, u32(0x14) + shift); put(0x18, at); put(0x20, at); put(0x24, size)
  for (const p of [0x30, 0x34, 0x38]) if (u32(p)) put(p, u32(p) + shift)
  const names = u32(0x38)
  for (let i = 0; i < u32(names); i++) put(names + shift + 8 + 12 * i, u32(names + 8 + 12 * i) + shift)
  return out
}
