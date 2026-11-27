import { build } from 'esbuild'

await build({
  entryPoints: ['installer/menus/index.ts'],
  outfile: 'dist/turlin_engine/menus.cjs',
  bundle: true,
  platform: 'node',
  format: 'cjs',
  target: 'node18',
  legalComments: 'none',
})