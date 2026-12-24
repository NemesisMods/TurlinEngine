// The programs that draw ImperfectLab's cel shading (model.cel), the Xbox twin of its cel.s. The engine picks them for charlight
// materials whose texture2 is named cel_* and sets c[102] and c[125], which no program of the game's uses.
// The strip runs dark to lit across; its top half multiplies the texture, its bottom half is added.
import { pixelProgram, vertexProgram } from './nv2a'

// v0 position, v1 normal, v3 texture coordinates, v5 bone numbers, v6 weights; bone matrices are three rows each from c[132]
const move = (bone: string) => `
dp4 r0.x, v0, c[${bone}132]
dp4 r0.y, v0, c[${bone}133]
dp4 r0.z, v0, c[${bone}134]
dp3 r2.x, v1, c[${bone}132]
dp3 r2.y, v1, c[${bone}133]
dp3 r2.z, v1, c[${bone}134]`
const BONES = `
mul r5.xyz, v5, c[101].y
mul r5.xyz, r5, c[100].w`
const ONE = '\nmov r0.w, c[100].y'
const blend = (weight: string, first: boolean) => (first
  ? `\nmul r6, r0, v6.${weight}\nmul r7.xyz, r2, v6.${weight}`
  : `\nmad r6, r0, v6.${weight}, r6\nmad r7.xyz, r2, v6.${weight}, r7`)

// world position into r6, normal into r7
const SKIN: Record<string, string> = {
  Rigid: `${ONE}${move('')}\nmov r6, r0\nmov r7.xyz, r2`,
  Skinned: `${ONE}${BONES}\narl a0, r5.z${move('a0+')}\nmov r6, r0\nmov r7.xyz, r2`,
  SkinnedSoft: `${ONE}${BONES}${[['z', 'x'], ['y', 'y'], ['x', 'z']].map(([bone, weight], i) => `\narl a0, r5.${bone}${move('a0+')}${blend(weight, i === 0)}`).join('')}`,
}

const unit = (r: string) => `
dp3 r1.w, ${r}, ${r}
rsq r1.w, r1.w
mul ${r}.xyz, ${r}, r1.w`

const DRAW = `
mov oT0.xy, v3
${unit('r7')}
mov r2.xyz, c[96]                # the camera's right, up and forward in the world
mov r3.xyz, c[97]
mov r8.xyz, c[99]
${unit('r2')}${unit('r3')}${unit('r8')}
dp3 r5.x, r7, r2                 # the normal as the camera sees it
dp3 r5.y, r7, r3
dp3 r5.z, r7, -r8
dph r9.x, r5, c[102]             # across the strip: toward the key light
mul r9.y, r5.z, c[125].z         # down it: edge-on to facing
mov oT1.xy, r9
mov oT2.x, r9.x
add oT2.y, c[125].w, -r9.y
mov r4, c[113]                   # half the arena's ambient light over a floor
mad oD0, r4, c[125].y, c[125].x
dp4 oPos.x, r6, c[96]
dp4 oPos.y, r6, c[97]
dp4 oPos.z, r6, c[98]
dp4 oPos.w, r6, c[99]
dp4 oFog.x, r6, c[103]
rcc r1.x, r12.w                  # to screen coordinates
mul oPos.xyz, r12, c[58]
mad oPos.xyz, r12, r1.x, c[59]`

// combiner inputs: a texture, r0 or the vertex light as it is (0xc0), .a the same register's alpha, ONE is 1 - zero
const T0 = 0xc8, STRIP = 0xc9, ADDED = 0xca, LIGHT = 0xc4, R0 = 0xcc, ONES = 0x20, ALPHA = 0x10
const AB_TO_R0 = 0xc0, SUM_TO_R0 = 0xc00, DOUBLED = 0x10000
const keep = (from: number) => ({ alphaIn: ((from | ALPHA) << 24 | (ONES | ALPHA) << 16) >>> 0, alphaOut: AB_TO_R0 })

export const PROGRAMS = Object.fromEntries(Object.entries(SKIN).map(([kind, skin]) => [`cel${kind}`, vertexProgram(skin + DRAW)]))
// texture x light, x the strip's top half x 2, + its bottom half
export const PIXELS = pixelProgram([
  { rgbIn: (T0 << 24 | LIGHT << 16) >>> 0, rgbOut: AB_TO_R0, ...keep(T0) },
  { rgbIn: (R0 << 24 | STRIP << 16) >>> 0, rgbOut: AB_TO_R0 | DOUBLED, ...keep(R0) },
  { rgbIn: (R0 << 24 | ONES << 16 | ADDED << 8 | ONES) >>> 0, rgbOut: SUM_TO_R0, ...keep(R0) },
], 3)

// paths in mods; the game asks for vertex programs 0-3 by the kind of model, all the same here
export const files = (): [string, Uint8Array][] => [
  ['Shaders/cel.xpu', PIXELS],
  ...Object.entries(PROGRAMS).flatMap(([name, d]) => [0, 1, 2, 3].map((n): [string, Uint8Array] => [`Shaders/${name}${n}.xvu`, d])),
]
