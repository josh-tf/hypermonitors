// The README / ficsit.app banner, the 1024px logo and the labelled line-ups (docs/media), in the sister mods' style, from
// scripts/make-models.py's and make-handheld.sh's renders. Run: node scripts/make-banner.mjs   (needs Playwright's Chromium; OpenSans Bold from FONT)
import {readFile} from 'node:fs/promises';
const env = process.env;
const {chromium} = await import(env.PLAYWRIGHT ?? 'playwright');
const FONT = env.FONT ?? new URL('../../teleportlogistics/assets/vendor/OpenSans/OpenSans-Bold.ttf', import.meta.url).pathname;
const media = new URL('../docs/media/', import.meta.url).pathname;
const b64 = async p => (await readFile(p)).toString('base64');
const art = Object.fromEntries(await Promise.all(['monitor', 'sensor', 'screen', 'screenlarge', 'pipe', 'wall', 'stand', 'screen-wall', 'sensors', 'handheld', 'handheld-scan', 'handheld-alarm']
  .map(async n => [n, `data:image/png;base64,${await b64(media + `render-${n}.png`)}`])));
const css = `@font-face{font-family:Plate;src:url(data:font/ttf;base64,${await b64(FONT)});font-weight:700}
*{box-sizing:border-box}body{margin:0;overflow:hidden;font-family:Arial,sans-serif;
background:#1a2733;background-image:linear-gradient(rgba(255,255,255,.06) 1px,transparent 1px),linear-gradient(90deg,rgba(255,255,255,.06) 1px,transparent 1px),linear-gradient(rgba(255,255,255,.025) 1px,transparent 1px),linear-gradient(90deg,rgba(255,255,255,.025) 1px,transparent 1px);background-size:100px 100px,100px 100px,20px 20px,20px 20px}
img{filter:drop-shadow(0 14px 18px rgba(0,0,0,.45))}.t{font:700 62px/1 Plate;color:#f2f4f6;text-shadow:0 4px 10px #0009}
.row{display:flex;height:100%;padding:0 24px}.one{flex:1;text-align:center}.one>div{height:300px;display:flex;align-items:center;justify-content:center}
.one b{display:block;font:700 26px Plate;color:#ff9a2e}.one i{display:block;font:700 17px Plate;color:#a9bac8;margin-top:6px}`;
const lineup = parts => `<div class=row>${parts.map(([picture, width, name, note]) =>
  `<div class=one><div><img src="${art[picture]}" style="width:${width}px"></div><b>${name}</b><i>${note}</i></div>`).join('')}</div>`;
// Displays as HypermonitorsDisplay.cpp lays them out, without the item's icon (that is the game's). Sizes are its font sizes x 1.2.
const wave = (low, high, k) => Array.from({length: 60}, (_, i) => low + (high - low) * (Math.sin(i * 1.7 + k) * .4 + Math.sin(i * .31 + k * 2) * .6 + 1) / 2);
const graph = values => { const low = Math.min(...values), high = Math.max(...values);
  return `<svg viewBox="0 0 500 100" preserveAspectRatio=none style="display:block;width:100%;height:100%"><polyline fill=none stroke="#E8963C" stroke-width=5 points="${values.map((v, i) => `${i * 500 / 59},${3 + (high - v) / (high - low) * 94}`).join(' ')}"/></svg>`; };
const line = (size, colour, left, right = '') => `<div style="display:flex;justify-content:space-between;align-items:center;font:700 ${size}px/1.36 Plate;color:${colour}"><span>${left}</span><span>${right}</span></div>`;
const face = ({name, value, unit, bar, note = '', points, label, grid}, scale) => `<div style="width:${560 * scale}px;height:${280 * scale}px;text-align:left"><div style="width:560px;height:280px;transform:scale(${scale});transform-origin:0 0;background:#0f1012;border:6px solid #3a3d42;padding:8px 18px;display:flex;flex-direction:column">
  ${line(32, '#e8e8e8', name)}${points
    ? `${line(26, '#adadad', label, `<span style="font-size:43px;line-height:1.2;color:#fff">${value} ${unit}</span>`)}<div style="flex:1;min-height:0;background:#141414;padding:6px;margin:6px 0">${graph(points)}</div>${line(24, '#adadad', `Lowest: ${Math.round(Math.min(...points))}`, `Highest: ${Math.round(Math.max(...points))}`)}`
    : `<div style="flex:1;display:flex;align-items:center;font:700 ${bar == null ? 130 : 100}px/1 Plate;color:#fff">${value}<span style="font-size:${bar == null ? 54 : 41}px;color:#adadad;margin:${bar == null ? 48 : 36}px 0 0 14px">${unit}</span></div>
      ${bar == null ? '' : `<div style="display:flex;align-items:center;font:700 32px/1.36 Plate;color:#e8e8e8"><div style="flex:1;height:22px;margin-right:14px;background:#3a3d42"><div style="width:${bar * 100}%;height:100%;background:${bar >= .9 || grid ? '#5fbf6a' : '#e8963c'}"></div></div>${Math.round(bar * 100)}%</div>`}${line(27, '#adadad', note)}`}
  </div></div>`;
const faces = parts => `<div class=row>${parts.map(([display, name, note]) => `<div class=one><div>${face(display, .82)}</div><b>${name}</b><i>${note}</i></div>`).join('')}</div>`;
const power = {name: 'Fuel Generator 1', value: '232', unit: 'MW'}, port = {name: 'Iron Hub port', value: '742', unit: 'items/min'};
const powerGraph = {...power, label: 'Power output', points: wave(196, 250, 1)}, portGraph = {...port, label: 'Items a minute', points: wave(610, 840, 3)};
const fuel = {...power, value: '41.6', unit: 'm³', bar: .83, note: 'Fuel left · 232 MW · Running'}, away = {...port, value: '640', unit: 'm', note: 'Drone distance'};
// The four lights, in LIGHTS' order in make-models.py.
const lights = [['#78e86a', 'Running'], ['#ffb03a', 'Stopped'], ['#ff5a48', 'Alarm or no power'], ['#9fb0be', 'Nothing attached']];
const pages = {
  'banner.png': [1600, 400, `<div style="display:flex;align-items:center;justify-content:space-between;height:100%;padding:0 40px 0 90px">
    <div><div style="font:700 14px Plate;letter-spacing:.3em;color:#7f97aa;margin-bottom:18px">SCHEMATIC // LOGISTICS</div>
      <div style="font:700 78px/1 Plate;letter-spacing:.045em;color:#f2f4f6">HYPERMONITORS</div>
      <div style="white-space:nowrap;font-size:26px;color:#c9d6e0;margin-top:20px">See what every belt, pipe and machine is doing.</div>
      <div style="height:6px;width:340px;margin-top:22px;border-radius:3px;background:linear-gradient(90deg,#46ff5a,#ffaa1e,#ff3c2d)"></div></div>
    <div style="position:relative;width:700px;height:400px"><img src="${art.screen}" style="position:absolute;right:0;top:12px;width:376px">
      <img src="${art.monitor}" style="position:absolute;left:-15px;top:24px;width:262px">
      <img src="${art.handheld}" style="position:absolute;left:122px;top:136px;width:262px"></div></div>`],
  'logo.png': [512, 512, `<div style="position:relative;height:100%;text-align:center">
    <div class=t style="position:absolute;top:26px;width:100%;font-size:53px">HYPERMONITORS</div>
    <img src="${art.screen}" style="position:absolute;right:8px;top:84px;width:336px"><img src="${art.monitor}" style="position:absolute;left:6px;top:254px;width:190px">
    <div class=t style="position:absolute;bottom:24px;width:100%;font-size:34px;white-space:nowrap">SEE YOUR WHOLE FACTORY</div></div>`],
  'lineup.png': [1600, 420, lineup([['monitor', 270, 'Inline Monitor', 'reads what it is on, and shows it'], ['sensor', 220, 'Sensor', 'the same, in a small puck'],
    ['handheld', 280, 'Handheld Monitor', 'all of them, in your hand'], ['screen', 270, 'Monitor Screen', '4 x 3 m, 9 lines a page'], ['screenlarge', 330, 'Large Monitor Screen', '8 x 4 m, 24 lines a page']])],
  'lineup-handheld.png': [1600, 640, '<style>.one>div{height:530px}</style>' + lineup([['handheld-scan', 520, 'Scan', 'point it at a machine, belt or container'], ['handheld', 520, 'Dashboard', 'what you pinned, laid out your way'], ['handheld-alarm', 520, 'In alarm', 'first in the list, and a red light']])],
  'lineup-mounts.png': [1600, 420, lineup([['monitor', 270, 'On a belt', 'an arch the items pass under'], ['pipe', 270, 'On a pipe', 'a clamp round it'],
    ['wall', 270, 'On a machine', 'flat on its side'], ['stand', 270, 'On its own feet', 'on top of a machine or tank']])],
  'lineup-screens.png': [1600, 420, lineup([['screen', 290, 'Standing', 'on legs, on a floor or the ground'], ['screen-wall', 290, 'On a wall', 'flat, without legs']])],
  'lineup-looks.png': [1600, 420, faces([[{...power, bar: .93, note: 'Fuel · Running'}, 'Reading', 'the usual display'], [powerGraph, 'Graph', 'the last 10 minutes'], [power, 'Big number', 'to read from far away']])],
  'lineup-drones.png': [1600, 420, faces([[{...port, note: 'Flying · 640 m left · to Steel Works'}, 'Items a minute', 'and where its drone is'], [portGraph, 'As a graph', 'the last 10 minutes'], [away, 'Drone distance', 'how far it has left to fly']])],
  'lineup-tiles.png': [1600, 800, `<div style="width:1500px;margin:28px auto;height:744px;background:#0f1012;border:12px solid #55585c;display:flex;flex-direction:column">
    <div style="background:#2b2e33;border-bottom:4px solid #e8963c;padding:6px 18px">${line(34, '#e8e8e8', 'Power and drones', '<span style="font-size:24px;color:#adadad">Main</span>')}</div>
    <div style="flex:1;display:grid;grid-template-columns:repeat(3,auto);place-content:space-evenly">${[powerGraph, portGraph, power, away, fuel,
      {name: 'Plate storage', value: '3,120', unit: 'items', bar: .65, note: 'Iron Plate · full in 20 min'}, {name: 'Main bus plates', value: '1,140', unit: 'items/min', bar: .95, note: 'Iron Plate'},
      {name: 'North grid', value: '3,410', unit: 'MW', bar: .78, grid: true, note: '3,410 MW produced'}, {name: 'Fuel tank', value: '64', unit: '%', note: 'How full'}].map(each => face(each, .74)).join('')}</div></div>`],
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
