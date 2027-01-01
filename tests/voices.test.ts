import { openSync, readSync, statSync } from 'node:fs'
import { read } from '@nemesismods/imperfectlab-core/xbox/abk'
import { XboxDisc } from '@nemesismods/imperfectlab-core/xbox/disc'
import { describe, expect, it } from 'vitest'
import * as VOX from '../installer/menus/voices'

const XBOX = process.env.IMPERFECTLAB_XBOX

const view = (d: Uint8Array) => new DataView(d.buffer, d.byteOffset, d.byteLength)

// Which sample number each module's tables pick, as the game does: a number past a table's or pool's end takes that end's entry
function picks(abk: Uint8Array, n: number): Record<number, number> {
  const v = view(abk), u32 = (o: number) => v.getUint32(o, true), out: Record<number, number> = {}
  const fixes = u32(0x34), pointers = Array.from({ length: u32(fixes) }, (_, i) => u32(fixes + 4 + 4 * i))
  let m = u32(0x1c)
  for (let i = v.getUint16(0xa, true); i; i--) {
    const k = abk[m + 0x24], data = u32(m + 0x2c), end = data + u32(m + 0x30)
    const player = data + u32(m + 0x3c) + 4
    const table = pointers.filter((p) => p >= data && p < end).map(u32).find((p) => abk[p] === 1 && abk[p + 1] === 0 && v.getUint16(p + 2, true) < 100)
    if (table !== undefined) {
      const first = u32(table + 4), last = u32(table + 8)
      const e = Math.trunc((Math.max(first, Math.min(last, n)) - first) * v.getFloat32(table + 12, true))
      const pool = u32(player), at = Math.min(n, u32(pool) - 1)
      out[u32(m)] = abk[table + 16 + e] ? u32(pool + 8 + 12 * at) : 0
    }
    m += 0x3c + 4 * k
  }
  return out
}

describe.skipIf(!XBOX)('the menus\' sound bank from the Xbox disc', () => {
  const stock = () => {
    const fd = openSync(XBOX!, 'r')
    return new XboxDisc({ size: statSync(XBOX!).size, read(o, n) { const b = new Uint8Array(n); readSync(fd, b, 0, n, o); return b } }).entry('Sounds/SFX_FE.abk')
  }

  it("keeps the game's sounds and adds a silent number per slot", () => {
    const abk = stock(), out = VOX.voicesTemplate(abk)
    const a = read(abk), b = read(out)
    expect(b.samples).toHaveLength(VOX.STOCK_SAMPLES + VOX.SLOTS)
    a.samples.forEach((s, i) => expect(Buffer.compare(s.data, b.samples[i].data), `sample ${i + 1}`).toBe(0))
    expect(picks(abk, 30)[0x406]).toBe(37)
    expect(picks(abk, 47)[0x406]).toBe(54)
    expect(Object.keys(picks(abk, 1)).length).toBeGreaterThanOrEqual(7)
    for (let n = 0; n < VOX.FIRST; n++) expect(picks(out, n), `number ${n}`).toEqual(picks(abk, n))
    for (let n = VOX.FIRST; n < VOX.FIRST + VOX.SLOTS; n++) expect(Object.values(picks(out, n)).every((s) => !s), `number ${n}`).toBe(true)
  })

  it('plays only the sound the engine puts in a slot', () => {
    const out = VOX.voicesTemplate(stock()), v = view(out)
    const pool = v.getUint32(0x20, true) - VOX.POOL_ROOM
    expect(v.getUint32(pool, true)).toBe(75)
    for (let i = 0; i < VOX.SLOTS; i++) v.setUint32(pool + 8 + 12 * (VOX.FIRST + i), 60 + i, true)
    for (let i = 0; i < VOX.SLOTS; i++) expect(Object.entries(picks(out, VOX.FIRST + i)).filter(([, s]) => s)).toEqual([[String(0x406), 60 + i]])
  })

  it('keeps every offset inside the file and its names', () => {
    const abk = stock(), out = VOX.voicesTemplate(abk), a = view(abk), b = view(out)
    expect(b.getUint32(0x20, true) + b.getUint32(0x24, true)).toBeLessThan(out.length)
    expect(out.length - b.getUint32(0x14, true)).toBe(abk.length - a.getUint32(0x14, true))
    const name = (d: Uint8Array, v: DataView, k: number) => { const p = v.getUint32(v.getUint32(0x38, true) + 8 + 12 * k, true); return [...d.subarray(p, p + 12)] }
    for (let k = 0; k < a.getUint32(a.getUint32(0x38, true), true); k++) expect(name(out, b, k)).toEqual(name(abk, a, k))
  })

  it('has a header the engine can fill in for each slot', () => {
    const out = VOX.voicesTemplate(stock()), v = view(out), bnk = v.getUint32(0x20, true)
    for (let i = 0; i < VOX.SLOTS; i++) {
      const slot = bnk + 0x18 + 4 * (VOX.STOCK_SAMPLES + i), h = slot + v.getUint32(slot, true)
      v.setUint32(h + 16, 128); v.setUint32(h + 25, 36000); v.setUint32(h + 35, v.getUint32(h + 35) + 36)
    }
    for (const s of read(out).samples.slice(VOX.STOCK_SAMPLES)) {
      expect([...s.tags.get(0x85)!]).toEqual([0, 0, 0, 128])
      expect([...s.tags.get(0x84)!]).toEqual([0, 0, 0x8c, 0xa0])
      expect(s.data).toHaveLength(72)
      expect(s.raw).toHaveLength(VOX.HEADER)
    }
  })

  it("refuses a bank that is not the game's own", () => {
    expect(() => VOX.voicesTemplate(VOX.voicesTemplate(stock()))).toThrow("not the game's own")
  })
})
