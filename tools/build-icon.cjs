// Regenerate the app icon from the checked-in vector. Run with Node and @napi-rs/canvas 1.2.1.
const fs = require('node:fs')
const path = require('node:path')
const { loadImage, createCanvas } = require('@napi-rs/canvas')
const root = path.resolve(__dirname, '..')
const design = path.join(root, 'design', 'fdSnap')
const assets = path.join(root, 'assets')
const sizes = [16, 20, 24, 32, 40, 48, 64, 96, 128, 256]

async function build() {
  const svg = fs.readFileSync(path.join(design, 'fdSnap.svg'), 'utf8')
  // Keep the capture window open at tray sizes. Replace fine reflections
  // with a single slab of colour so the gaps stay distinct at 16 px.
  const small = svg.replace('stroke-width="7.2"', 'stroke-width="8.4"')
    .replace(/<g id="picture">[\s\S]*?<\/g>/,
      '<rect x="31" y="34" width="34" height="28" rx="7" fill="url(#tide)"/>')
  if (!small.includes('stroke-width="8.4"') || small.includes('id="picture"')) {
    throw Error('Review small icon geometry')
  }
  const normalIcon = await loadImage(Buffer.from(svg))
  const smallIcon = await loadImage(Buffer.from(small))
  const pngs = []
  const header = Buffer.alloc(6 + 16 * sizes.length)
  header.writeUInt16LE(1, 2)
  header.writeUInt16LE(sizes.length, 4)
  let offset = header.length
  const sheet = createCanvas(720, 328)
  const ctx = sheet.getContext('2d')
  ctx.fillStyle = '#eeeef0'
  ctx.fillRect(0, 0, 720, 164)
  ctx.fillStyle = '#24252a'
  ctx.fillRect(0, 164, 720, 164)
  let x = 14
  for (const [i, n] of sizes.entries()) {
    const c = createCanvas(n, n)
    const g = c.getContext('2d')
    g.imageSmoothingQuality = 'high'
    g.drawImage(n <= 24 ? smallIcon : normalIcon, 0, 0, n, n)
    const raw = c.toBuffer('image/png')
    const entry = 6 + i * 16
    header[entry] = header[entry + 1] = n % 256
    header.writeUInt16LE(1, entry + 4)
    header.writeUInt16LE(32, entry + 6)
    header.writeUInt32LE(raw.length, entry + 8)
    header.writeUInt32LE(offset, entry + 12)
    offset += raw.length
    pngs.push(raw)
    if (n === 96) fs.writeFileSync(path.join(assets, 'fdSnap.png'), raw)
    if (n === 256) {
      fs.writeFileSync(path.join(design, 'fdSnap-finalist.png'), raw)
    } else {
      for (const y of [82, 246]) ctx.drawImage(c, x, y - n / 2)
      x += n + 28
    }
  }
  fs.writeFileSync(path.join(assets, 'fdSnap.ico'), Buffer.concat([header, ...pngs]))
  fs.writeFileSync(path.join(design, 'scissors-sizes.png'), sheet.toBuffer('image/png'))
}

build().catch(error => {
  console.error(error)
  process.exitCode = 1
})
