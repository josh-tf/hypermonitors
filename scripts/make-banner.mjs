// The README / ficsit.app banner, the 1024px logo and the labelled line-ups (docs/media), in the sister mods' style, from
// scripts/make-models.py's renders. Run: node scripts/make-banner.mjs   (needs Playwright's Chromium; OpenSans Bold from FONT)
import {readFile} from 'node:fs/promises';
const env = process.env;
const {chromium} = await import(env.PLAYWRIGHT ?? 'playwright');
const FONT = env.FONT ?? new URL('../../teleportlogistics/assets/vendor/OpenSans/OpenSans-Bold.ttf', import.meta.url).pathname;
const media = new URL('../docs/media/', import.meta.url).pathname;
const b64 = async p => (await readFile(p)).toString('base64');
const art = Object.fromEntries(await Promise.all(['monitor', 'sensor', 'screen', 'screenlarge', 'pipe', 'wall', 'stand', 'screen-wall', 'sensors']
  .map(async n => [n, `data:image/png;base64,${await b64(media + `render-${n}.png`)}`])));
const css = `@font-face{font-family:Plate;src:url(data:font/ttf;base64,${await b64(FONT)});font-weight:700}
*{box-sizing:border-box}body{margin:0;overflow:hidden;font-family:Arial,sans-serif;
background:#1a2733;background-image:linear-gradient(rgba(255,255,255,.06) 1px,transparent 1px),linear-gradient(90deg,rgba(255,255,255,.06) 1px,transparent 1px),linear-gradient(rgba(255,255,255,.025) 1px,transparent 1px),linear-gradient(90deg,rgba(255,255,255,.025) 1px,transparent 1px);background-size:100px 100px,100px 100px,20px 20px,20px 20px}
img{filter:drop-shadow(0 14px 18px rgba(0,0,0,.45))}.t{font:700 62px/1 Plate;color:#f2f4f6;text-shadow:0 4px 10px #0009}
.row{display:flex;height:100%;padding:0 24px}.one{flex:1;text-align:center}.one div{height:300px;display:flex;align-items:center;justify-content:center}
.one b{display:block;font:700 26px Plate;color:#ff9a2e}.one i{display:block;font:700 17px Plate;color:#a9bac8;margin-top:6px}`;
const lineup = parts => `<div class=row>${parts.map(([picture, width, name, note]) =>
  `<div class=one><div><img src="${art[picture]}" style="width:${width}px"></div><b>${name}</b><i>${note}</i></div>`).join('')}</div>`;
// The four lights, in LIGHTS' order in make-models.py.
const lights = [['#78e86a', 'Running'], ['#ffb03a', 'Stopped'], ['#ff5a48', 'Alarm or no power'], ['#9fb0be', 'Nothing attached']];
const pages = {
  'banner.png': [1600, 400, `<div style="display:flex;align-items:center;justify-content:space-between;height:100%;padding:0 40px 0 90px">
    <div><div style="font:700 14px Plate;letter-spacing:.3em;color:#7f97aa;margin-bottom:18px">SCHEMATIC // LOGISTICS</div>
      <div style="font:700 78px/1 Plate;letter-spacing:.045em;color:#f2f4f6">HYPERMONITORS</div>
      <div style="white-space:nowrap;font-size:26px;color:#c9d6e0;margin-top:20px">See what every belt, pipe and machine is doing.</div>
      <div style="height:6px;width:340px;margin-top:22px;border-radius:3px;background:linear-gradient(90deg,#46ff5a,#ffaa1e,#ff3c2d)"></div></div>
    <div style="position:relative;width:700px;height:400px"><img src="${art.screen}" style="position:absolute;right:0;top:12px;width:376px">
      <img src="${art.monitor}" style="position:absolute;left:0;top:44px;width:330px"></div></div>`],
  'logo.png': [512, 512, `<div style="position:relative;height:100%;text-align:center">
    <div class=t style="position:absolute;top:26px;width:100%;font-size:53px">HYPERMONITORS</div>
    <img src="${art.screen}" style="position:absolute;right:8px;top:84px;width:336px"><img src="${art.monitor}" style="position:absolute;left:6px;top:254px;width:190px">
    <div class=t style="position:absolute;bottom:24px;width:100%;font-size:34px;white-space:nowrap">SEE YOUR WHOLE FACTORY</div></div>`],
  'lineup.png': [1600, 420, lineup([['monitor', 270, 'Inline Monitor', 'reads what it is on, and shows it'], ['sensor', 220, 'Sensor', 'the same, in a small puck'],
    ['screen', 270, 'Monitor Screen', '4 x 3 m, 9 lines a page'], ['screenlarge', 390, 'Large Monitor Screen', '8 x 4 m, 24 lines a page']])],
  'lineup-mounts.png': [1600, 420, lineup([['monitor', 270, 'On a belt', 'an arch the items pass under'], ['pipe', 270, 'On a pipe', 'a clamp round it'],
    ['wall', 270, 'On a machine', 'flat on its side'], ['stand', 270, 'On its own feet', 'on top of a machine or tank']])],
  'lineup-screens.png': [1600, 420, lineup([['screen', 290, 'Standing', 'on legs, on a floor or the ground'], ['screen-wall', 290, 'On a wall', 'flat, without legs']])],
  'lineup-lights.png': [1600, 420, `<div style="text-align:center;height:340px;overflow:hidden"><img src="${art.sensors}" style="width:1080px;margin-top:-355px"></div>
    <div style="display:flex;width:1160px;margin:0 auto">${lights.map(([colour, name]) => `<span style="flex:1;text-align:center;font:700 26px Plate;color:${colour}">${name}</span>`).join('')}</div>`],
};
const browser = await chromium.launch(env.CHROME ? {executablePath: env.CHROME} : {});
for (const [name, [width, height, body]] of Object.entries(pages)) {
  const page = await browser.newPage({viewport: {width, height}, deviceScaleFactor: 2});
  await page.setContent(`<style>${css}body{width:${width}px;height:${height}px}</style>${body}`);
  await page.evaluate(() => document.fonts.ready);
  await page.screenshot({path: media + name});
  await page.close();
}
await browser.close();
console.log(Object.keys(pages).join(', '), 'written');
