import { openSync, readSync, statSync } from 'node:fs'
import { XboxDisc } from '@nemesismods/imperfectlab-core/xbox/disc'
import { describe, expect, it } from 'vitest'
import * as CEL from '../installer/shaders/cel'
import { vertexProgram } from '../installer/shaders/nv2a'

const XBOX = process.env.IMPERFECTLAB_XBOX
type V = [number, number, number, number]

// runs a vertex program: v inputs and c constants in, o registers out (0 position, 3 color, 5 fog, 9-11 texture coordinates)
function run(program: Uint8Array, v: Record<number, V>, c: V[]): V[] {
  const d = new DataView(program.buffer, program.byteOffset, program.byteLength)
  const r = Array.from({ length: 13 }, (): V => [0, 0, 0, 0]), o = Array.from({ length: 13 }, (): V => [0, 0, 0, 0])
  let a0 = 0
  for (let i = 0; i < d.getUint16(2, true); i++) {
    const get = (w: number, shift: number, bits: number) => (d.getUint32(4 + 16 * i + 4 * w, true) >>> shift) & ((1 << bits) - 1)
    const input = (kind: number, reg: number, neg: number, w: number, shift: number) => {
      const from = kind === 1 ? (reg === 12 ? o[0] : r[reg]) : kind === 2 ? (v[get(1, 9, 4)] ?? [0, 0, 0, 1]) : c[get(1, 13, 8) + (get(3, 1, 1) ? a0 : 0)]
      return [6, 4, 2, 0].map((k) => (neg ? -1 : 1) * from[get(w, shift + k, 2)]) as V
    }
    const A = input(get(2, 26, 2), get(2, 28, 4), get(1, 8, 1), 1, 0), B = input(get(2, 11, 2), get(2, 13, 4), get(2, 25, 1), 2, 17)
    const C = input(get(3, 28, 2), get(2, 0, 2) << 2 | get(3, 30, 2), get(2, 10, 1), 2, 2)
    const each = (f: (k: number) => number): V => [f(0), f(1), f(2), f(3)], dot = (n: number) => { let s = 0; for (let k = 0; k < n; k++) s += A[k] * B[k]; return s }
    const all = (x: number) => each(() => x)
    const mac = [null, () => A, () => each((k) => A[k] * B[k]), () => each((k) => A[k] + C[k]), () => each((k) => A[k] * B[k] + C[k]), () => all(dot(3)), () => all(dot(3) + B[3]), () => all(dot(4)),
      () => [1, A[1] * B[1], A[2], B[3]] as V, () => each((k) => Math.min(A[k], B[k])), () => each((k) => Math.max(A[k], B[k])), null, null, () => A][get(1, 21, 4)]?.()
    const ilu = [null, () => C, () => all(1 / C[0]), () => all(1 / C[0]), () => all(1 / Math.sqrt(Math.abs(C[0])))][get(1, 25, 3)]?.()
    if (get(1, 21, 4) === 13) a0 = Math.floor(A[0])
    const write = (to: V, mask: number, x: V) => { for (let k = 0; k < 4; k++) if (mask & (8 >> k)) to[k] = x[k] }
    if (mac && get(1, 21, 4) !== 13) write(r[get(3, 20, 4)], get(3, 24, 4), mac)
    if (ilu) write(r[mac ? 1 : get(3, 20, 4)], get(3, 16, 4), ilu)
    const out = get(3, 2, 1) ? ilu : mac
    if (out && get(3, 12, 4) && get(3, 11, 1)) write(o[get(3, 3, 8)], get(3, 12, 4), out)
  }
  return o
}

const turn = (deg: number, at: [number, number, number]): V[] => {
  const s = Math.sin(deg * Math.PI / 180), k = Math.cos(deg * Math.PI / 180)
  return [[k, -s, 0, at[0]], [s, k, 0, at[1]], [0, 0, 1, at[2]]]
}

// a camera at (0, -5, 1) looking along +y, three bones, and the game's other constants
function constants(): V[] {
  const c = Array.from({ length: 192 }, (_, i): V => [((i * 7) % 5) / 5, ((i * 3) % 7) / 7, 0.4, 1])
  c[96] = [1.2, 0, 0, 0]; c[97] = [0, 0, 1.6, -1.6]; c[98] = [0, 1.01, 0, 4]; c[99] = [0, 1, 0, 5]
  c[58] = [320, -240, 1, 1]; c[59] = [320, 240, 0, 0]
  c[100] = [0, 1, 0.5, 3]; c[101] = [0, 255.01, 0, 0]
  c[102] = [-0.2736, 0.3041, 0.2882, 0.5]; c[125] = [0.43922, 0.5, 0.484, 1]
  c[103] = [0, 0.1, 0, 0.5]; c[113] = [0.2, 0.1, 0, 1]
  ;[turn(0, [0, 0, 0]), turn(30, [0.5, 0, 0.2]), turn(-50, [0, 0.3, 1])].forEach((m, b) => m.forEach((row, k) => { c[132 + 3 * b + k] = row }))
  return c
}
const vertex = (normal: V, bones: number[], weights: number[]): Record<number, V> => ({
  0: [0.3, -0.2, 1.4, 1], 1: normal, 3: [0.25, 0.75, 0, 1], 5: [bones[0] / 255, bones[1] / 255, bones[2] / 255, 1], 6: [weights[0], weights[1], weights[2], 1],
})
const near = (a: number[], b: number[]) => a.forEach((x, i) => expect(x).toBeCloseTo(b[i], 4))

describe('cel shading programs', () => {
  const strip = (normal: V) => { const o = run(CEL.PROGRAMS.celRigid, vertex(normal, [0, 0, 0], [1, 0, 0]), constants()); return { top: o[10].slice(0, 2), bottom: o[11].slice(0, 2), light: o[3] } }

  it('reads the strip by the light across and the view down', () => {
    const facing = strip([0, -1, 0, 1])
    near(facing.top, [0.5 + 0.2882, 0.484])
    near(facing.bottom, [0.5 + 0.2882, 0.516])
    near(facing.light, [0.53922, 0.48922, 0.43922, 0.93922])
    near(strip([-1, 0, 0, 1]).top, [0.5 + 0.2736, 0])
    near(strip([0, 0, -1, 1]).top, [0.5 - 0.3041, 0])
  })

  it('gives the same result for a bone however the model is skinned', () => {
    const c = constants(), n: V = [0.6, -0.8, 0, 1]
    const rigid = run(CEL.PROGRAMS.celRigid, vertex(n, [0, 0, 0], [1, 0, 0]), c)
    for (const kind of ['celSkinned', 'celSkinnedSoft']) run(CEL.PROGRAMS[kind], vertex(n, [0, 0, 0], [1, 0, 0]), c).forEach((o, i) => near(o, rigid[i]))
    const second = run(CEL.PROGRAMS.celSkinned, vertex(n, [0, 0, 1], [1, 0, 0]), c)
    run(CEL.PROGRAMS.celSkinnedSoft, vertex(n, [2, 0, 1], [1, 0, 0]), c).forEach((o, i) => near(o, second[i]))
    expect(Math.abs(second[0][0] - rigid[0][0])).toBeGreaterThan(1)
  })

  it('packs the pixel program and one file for each name the game asks for', () => {
    const files = CEL.files()
    expect(files.map(([p]) => p)).toEqual(['Shaders/cel.xpu', ...['Rigid', 'Skinned', 'SkinnedSoft'].flatMap((k) => [0, 1, 2, 3].map((n) => `Shaders/cel${k}${n}.xvu`))])
    expect(CEL.PIXELS.length).toBe(244)
    for (const [, d] of files.slice(1)) expect(d.length).toBe(4 + 16 * new DataView(d.buffer).getUint16(2, true))
  })

  it('refuses what the hardware cannot do', () => {
    expect(() => vertexProgram('add r0, c[1], c[2]')).toThrow(/two c registers/)
    expect(() => vertexProgram('div r0, r1, r2')).toThrow(/not an instruction/)
    expect(() => vertexProgram('mov q0, r1')).toThrow(/not a destination/)
    expect(() => vertexProgram(Array(137).fill('mov r0, r1').join('\n'))).toThrow(/limit/)
  })
})

describe.skipIf(!XBOX)("beside the game's own programs", () => {
  it('puts every vertex, its texture and its fog where charlight does', () => {
    const fd = openSync(XBOX!, 'r')
    const disc = new XboxDisc({ size: statSync(XBOX!).size, read(o, n) { const b = new Uint8Array(n); readSync(fd, b, 0, n, o); return b } })
    for (const kind of ['Rigid', 'Skinned', 'SkinnedSoft']) for (const i of [0, 1, 2, 3]) {
      const stock = disc.entry(`Shaders/charLight${kind}${i}.xvu`)
      for (const [bones, weights] of [[[0, 0, 0], [1, 0, 0]], [[2, 0, 1], [0.7, 0.3, 0]], [[0, 1, 2], [0.5, 0.3, 0.2]]]) {
        const v = vertex([0.6, -0.8, 0, 1], bones, weights), a = run(stock, v, constants()), b = run(CEL.PROGRAMS[`cel${kind}`], v, constants())
        near(b[0], a[0])
        near(b[9].slice(0, 2), a[9].slice(0, 2))
        near([b[5][0]], [a[5][0]])
      }
    }
  })
})
