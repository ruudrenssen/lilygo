// Renders the weather SVGs in svg/ to grayscale PNGs (one per icon) with a
// headless browser. Usage: node tools/icons/render.js <out-dir> [size] [stroke]
// Needs Node with Playwright and Chromium installed.
const { chromium } = require('playwright');
const fs = require('fs');
const path = require('path');

(async () => {
  const out = process.argv[2] || 'icons-out';
  const size = parseInt(process.argv[3] || '180', 10);
  const stroke = process.argv[4] || '1.6';
  fs.mkdirSync(out, { recursive: true });
  const dir = path.join(__dirname, 'svg');
  const browser = await chromium.launch();
  const page = await browser.newPage({ viewport: { width: size, height: size }, deviceScaleFactor: 1 });
  for (const f of fs.readdirSync(dir).filter((f) => f.endsWith('.svg'))) {
    let svg = fs.readFileSync(path.join(dir, f), 'utf8')
      .replace(/width="24"/, `width="${size}"`).replace(/height="24"/, `height="${size}"`)
      .replace(/stroke-width="2"/, `stroke-width="${stroke}"`).replace(/currentColor/g, '#000');
    await page.setContent(`<html><body style="margin:0;background:#fff">${svg}</body></html>`);
    await page.screenshot({ path: path.join(out, f.replace('.svg', '.png')), clip: { x: 0, y: 0, width: size, height: size } });
  }
  await browser.close();
})();
