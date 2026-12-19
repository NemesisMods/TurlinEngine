// The select screen's background tint for added characters (Apt/clash/gamelib/bg_main.big), engine v181.
// ChangeTint does gotoAndStop(charId + 2) on sprites 11 and 16, which only have frames for ids 0-18 (then LOCKED, ALTERNATE).
// The template adds frames up to id 45; each added id's colors are placeholders (0x7E61/62/63 << 16 | id) the engine fills
// from the character's .character TINT line at every start.
import { Apt } from '@nemesismods/imperfectlab-core/xbox/aptle'
import { parseBig, saveBig } from '@nemesismods/imperfectlab-core/xbox/big'

const SPRITES = [11, 16], STOCK_FRAMES = 23, TOTAL = 47

export function bgTintTemplate(big: Uint8Array): Uint8Array {
  const [files, tag] = parseBig(big)
  const ai = files.findIndex(([n]) => /\.apt$/i.test(n)), ci = files.findIndex(([n]) => /\.const$/i.test(n))
  if (ai < 0 || ci < 0) throw new Error('bg_main.big has no movie')
  const a = new Apt(files[ai][1], files[ci][1])
  for (const c of SPRITES) {
    const ch = a.character(c), oldN = a.u32(ch + 8), oldP = a.u32(ch + 12)
    if (oldN !== STOCK_FRAMES) throw new Error(`bg_main.big sprite ${c} has ${oldN} frames (${STOCK_FRAMES} expected)`)
    const [, items] = a.frame(ch, 21)
    const t = a.u32(items + 4), place = a.slice(t, t + 64)
    const recs: number[] = []
    for (let f = 0; f < oldN; f++) recs.push(a.u32(oldP + 8 * f), a.u32(oldP + 8 * f + 4))
    const make = (depth: number, mul: number, add: number) => {
      const b = place.slice(), v = new DataView(b.buffer, b.byteOffset, b.byteLength)
      v.setUint32(8, depth, true); v.setUint32(40, mul >>> 0, true); v.setUint32(44, add >>> 0, true)
      return a.append(b)
    }
    for (let f = oldN; f < TOTAL; f++) {
      const id = f - 1
      recs.push(2, a.appendU32s([make(1, 0xff000000, 0x7e610000 | id), make(3, 0x7e620000 | id, 0x7e630000 | id)]))
    }
    a.put32(ch + 12, a.appendU32s(recs)); a.put32(ch + 8, TOTAL)
  }
  const [apt, cst] = a.build()
  files[ai] = [files[ai][0], apt]; files[ci] = [files[ci][0], cst]
  return saveBig(files, tag)
}
