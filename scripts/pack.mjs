import { readdirSync, readFileSync, writeFileSync } from 'node:fs'
import { zipSync } from 'fflate'

const { version } = JSON.parse(readFileSync('package.json', 'utf8'))
const name = `V${version.replace(/\.0$/, '')}`
const files = {}
for (const f of readdirSync('release')) files[f] = readFileSync(`release/${f}`)
for (const f of ['run.cmd', 'turlin_install.js']) files[`turlin_engine/${f}`] = readFileSync(`installer/${f}`)
files['turlin_engine/menus.cjs'] = readFileSync('dist/turlin_engine/menus.cjs')
for (const f of readdirSync('engine')) files[`turlin_engine/src/${f}`] = readFileSync(`engine/${f}`)
writeFileSync(`dist/TurlinEngine_${name}.zip`, zipSync(files, { level: 9 }))
console.log(`dist/TurlinEngine_${name}.zip: ${Object.keys(files).length} files`)