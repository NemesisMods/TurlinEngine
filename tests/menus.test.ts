import { openSync, readSync, statSync } from 'node:fs'
import { parseBig } from '@nemesismods/imperfectlab-core/xbox/big'
import { XboxDisc } from '@nemesismods/imperfectlab-core/xbox/disc'
import { describe, expect, it } from 'vitest'
import * as GRID from '../installer/menus/grid'
import * as SEL from '../installer/menus/select'
import * as VEN from '../installer/menus/venue.js'

const XBOX = process.env.IMPERFECTLAB_XBOX
const P = 'Apt/clash/'

describe('select grid', () => {
  it('puts every select id in its own slot of the 15 x 3 grid', () => {
    const cells = new Set(Array.from({ length: GRID.SLOTS }, (_, id) => GRID.cell(id).join()))
    expect(cells.size).toBe(45)
    expect(GRID.cell(0)).toEqual([0, 3])
    expect(GRID.cell(18)).toEqual([2, 3])
    expect(GRID.cell(27)).toEqual([0, 0])
    expect(GRID.cell(30)).toEqual([0, 12])
  })
})

describe.skipIf(!XBOX)('menus from the Xbox disc', () => {
  it('builds the select and venue screens the installer writes', () => {
    const fd = openSync(XBOX!, 'r')
    const disc = new XboxDisc({ size: statSync(XBOX!).size, read(o, n) { const b = new Uint8Array(n); readSync(fd, b, 0, n, o); return b } })
    const main = SEL.resolveMain(SEL.mainTemplate(disc.entry(P + 'main.big')), [])
    expect(parseBig(main)[0].length).toBeGreaterThan(0)
    const th = SEL.thumbsTemplate(disc.entry(P + 'screens/clashCharSelect_thumbs.big'))
    expect(Object.keys(th.tiles)).toHaveLength(GRID.SLOTS - SEL.NEW_ID)
    const vt = VEN.patchVenueThumbs(disc.entry(P + 'screens/clashVenue_thumbs.big'), { from: 7, generic: VEN.decodePicture(disc.entry(P + 'venues/l7.big')) })
    expect(Object.keys(vt.tiles).length).toBe(VEN.SLOTS - 7)
  })
})