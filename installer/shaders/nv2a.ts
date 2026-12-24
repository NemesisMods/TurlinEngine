// Assembles vertex programs (.xvu) and packs register combiner setups (.xpu) in the forms the Xbox game loads.
// One instruction a line: `op dst, src, ...`, with r0-r12 (r12 reads oPos), v0-v15, c[n], c[a0+n] and .xyzw masks and swizzles.

const MAC = ['nop', 'mov', 'mul', 'add', 'mad', 'dp3', 'dph', 'dp4', 'dst', 'min', 'max', 'slt', 'sge', 'arl']
const ILU = ['nop', 'mov', 'rcp', 'rcc', 'rsq', 'exp', 'log', 'lit']
const OUT: Record<string, number> = { oPos: 0, oD0: 3, oD1: 4, oFog: 5, oPts: 6, oB0: 7, oB1: 8, oT0: 9, oT1: 10, oT2: 11, oT3: 12 }
// [word, shift, bits] of each instruction field
const INPUTS = {
  a: { neg: [1, 8, 1], swizzle: [1, 0], reg: [2, 28, 4], kind: [2, 26, 2] },
  b: { neg: [2, 25, 1], swizzle: [2, 17], reg: [2, 13, 4], kind: [2, 11, 2] },
  c: { neg: [2, 10, 1], swizzle: [2, 2], reg: null, kind: [3, 28, 2] },
} as const
const KIND: Record<string, number> = { r: 1, v: 2, c: 3 }

type Words = [number, number, number, number]
const put = (w: Words, [i, shift, bits]: readonly number[], v: number) => { w[i] = (w[i] & ~(((1 << bits) - 1) << shift) | (v << shift)) >>> 0 }
const maskBits = (m: string | undefined) => [...(m ?? 'xyzw')].reduce((n, c) => n | (8 >> 'xyzw'.indexOf(c)), 0)

function input(w: Words, slot: keyof typeof INPUTS, text: string) {
  const m = /^(-?)([rvc])\[?(a0\+)?(\d+)\]?(?:\.([xyzw]{1,4}))?$/.exec(text)
  if (!m) throw new Error(`not a source: ${text}`)
  const f = INPUTS[slot], n = Number(m[4]), swizzle = (m[5] ?? 'xyzw').padEnd(4, (m[5] ?? 'w').slice(-1))
  put(w, f.kind, KIND[m[2]])
  put(w, f.neg, m[1] ? 1 : 0)
  for (let k = 0; k < 4; k++) put(w, [f.swizzle[0], f.swizzle[1] + 6 - 2 * k, 2], 'xyzw'.indexOf(swizzle[k]))
  if (m[2] === 'v') put(w, [1, 9, 4], n)
  else if (m[2] === 'c') { put(w, [1, 13, 8], n); if (m[3]) put(w, [3, 1, 1], 1) }
  else if (f.reg) put(w, f.reg, n)
  else { put(w, [2, 0, 2], n >> 2); put(w, [3, 30, 2], n & 3) }
}

function instruction(line: string, last: boolean): Words {
  const [, op, rest] = /^(\w+)\s+(.+)$/.exec(line) ?? []
  const [dst, ...src] = (rest ?? '').split(',').map((s) => s.trim())
  const mac = MAC.indexOf(op), ilu = mac < 0 ? ILU.indexOf(op) : 0
  if (mac < 0 && ilu < 0) throw new Error(`not an instruction: ${line}`)
  for (const kind of ['v', 'c']) if (new Set(src.flatMap((s) => new RegExp(`^-?${kind}\\[?(?:a0\\+)?(\\d+)`).exec(s)?.[1] ?? [])).size > 1) throw new Error(`two ${kind} registers: ${line}`)
  const w: Words = [0, 0, 0, 0]
  for (const slot of ['a', 'b', 'c'] as const) input(w, slot, 'r0')
  put(w, mac >= 0 ? [1, 21, 4] : [1, 25, 3], mac >= 0 ? mac : ilu)
  const slots = ilu ? ['c'] : op === 'add' ? ['a', 'c'] : ['a', 'b', 'c']
  src.forEach((s, i) => input(w, slots[i] as 'a' | 'b' | 'c', s))
  const [name, mask] = dst.split('.')
  put(w, [3, 11, 1], 1)
  put(w, [3, 3, 8], OUT[name] ?? 0xff)
  if (name in OUT) { put(w, [3, 12, 4], maskBits(mask)); put(w, [3, 2, 1], ilu ? 1 : 0) }
  else if (/^r\d+$/.test(name)) { put(w, [3, 20, 4], Number(name.slice(1))); put(w, ilu ? [3, 16, 4] : [3, 24, 4], maskBits(mask)) }
  else if (name !== 'a0') throw new Error(`not a destination: ${line}`)
  if (last) put(w, [3, 0, 1], 1)
  return w
}

export function vertexProgram(source: string): Uint8Array {
  const lines = source.split('\n').map((l) => l.replace(/#.*/, '').trim()).filter(Boolean)
  if (lines.length > 136) throw new Error(`${lines.length} instructions, over the limit of 136`)
  const out = new DataView(new ArrayBuffer(4 + 16 * lines.length))
  out.setUint16(0, 0x2078, true)
  out.setUint16(2, lines.length, true)
  lines.forEach((l, i) => instruction(l, i === lines.length - 1).forEach((v, k) => out.setUint32(4 + 16 * i + 4 * k, v, true)))
  return new Uint8Array(out.buffer)
}

// one combiner stage's words: inputs A-D a byte each from the top, outputs CD, AB and SUM four bits each from the bottom
export interface Stage { rgbIn: number; rgbOut: number; alphaIn: number; alphaOut: number }

// 'PSB0' and a D3DPIXELSHADERDEF, with no final combiner: the last stage leaves the pixel in r0
export function pixelProgram(stages: Stage[], textures: number): Uint8Array {
  const out = new DataView(new ArrayBuffer(4 + 4 * 60)), set = (i: number, v: number) => out.setUint32(4 + 4 * i, v, true)
  out.setUint32(0, 0x30425350, true)
  stages.forEach((s, i) => { set(i, s.alphaIn); set(26 + i, s.alphaOut); set(34 + i, s.rgbIn); set(45 + i, s.rgbOut) })
  set(53, 0x11100 | stages.length)
  set(54, Array.from({ length: textures }, (_, i) => 1 << (5 * i)).reduce((a, b) => a | b, 0))   // each a plain 2D texture
  set(57, 0xffffffff)
  set(58, 0xffffffff)
  set(59, 0x1ff)
  return new Uint8Array(out.buffer)
}
