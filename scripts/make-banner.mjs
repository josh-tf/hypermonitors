// The README / ficsit.app banner, the 1024px logo and the labelled line-ups (docs/media), from scripts/make-models.py's and make-handheld.sh's renders.
// Run: node scripts/make-banner.mjs   (see brand.mjs for what it needs, and OpenSans Bold, the game's own font, for the displays: FONT)
import {readFileSync} from 'node:fs';
import {banner, draw, group, lineup, logo, plain, text} from './brand.mjs';
const FONT = process.env.FONT ?? new URL('../../teleportlogistics/assets/vendor/OpenSans/OpenSans-Bold.ttf', import.meta.url).pathname;
const render = n => `docs/media/render-${n}.png`;
const ink = '#2B3945';
// [render, width, name, what it is, kind of shadow]
const models = (list, picture = 290, name = 40, note = 27) => lineup(ink, list.map(([m, width, name, what, kind]) => [render(m), name, what, {width, kind}]), {cell: Math.floor(1580 / list.length) - 14, picture, name, note});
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
const faces = list => plain(`<div style="display:flex;height:100%;align-items:center;padding:0 24px">${list.map(([display, name, what]) =>
  `<div style="flex:1;text-align:center;color:${ink}"><div style="display:flex;justify-content:center;margin-bottom:18px">${face(display, .88)}</div><div style="font:850 40px/1.15 Brand">${name}</div><div style="font:650 27px/1.3 Brand">${what}</div></div>`).join('')}</div>`);
const power = {name: 'Fuel Generator 1', value: '232', unit: 'MW'}, port = {name: 'Iron Hub port', value: '742', unit: 'items/min'};
const powerGraph = {...power, label: 'Power output', points: wave(196, 250, 1)}, portGraph = {...port, label: 'Items a minute', points: wave(610, 840, 3)};
const fuel = {...power, value: '41.6', unit: 'm³', bar: .83, note: 'Fuel left · 232 MW · Running'}, away = {...port, value: '640', unit: 'm', note: 'Drone distance'};
await draw({
  'banner.png': banner({name: 'Hypermonitors', tagline: 'Live monitoring for belts, pipes, machines and power', floor: '#C3CED6', ink,
    models: [[render('screenlarge'), 62, 19, 130], [render('monitor'), 0, 0, 84], [render('stand'), 188, 0, 62], [render('handheld'), 112, -4, 38]]}),
  'logo.png': logo([[render('screenlarge'), 18, 19, 104], [render('monitor'), 0, 0, 70], [render('handheld'), 92, 0, 32]]),
  'lineup.png': [1600, 430, models([['monitor', 250, 'Inline Monitor', 'reads what it is on, and shows it', 'flat'], ['sensor', 190, 'Sensor', 'the same, in a small puck'],
    ['handheld', 200, 'Handheld Monitor', 'all of them, in your hand', 'air'], ['screen', 270, 'Monitor Screen', '4 x 3 m, 9 lines a page'], ['screenlarge', 275, 'Large Monitor Screen', '8 x 4 m, 24 lines a page']], 290, 33, 22)],
  'lineup-handheld.png': [1600, 640, models([['handheld-scan', 480, 'Scan', 'point it at a machine, belt or container', 'air'], ['handheld', 480, 'Dashboard', 'what you pinned, laid out your way', 'air'], ['handheld-alarm', 480, 'In alarm', 'first in the list, and a red light', 'air']], 500)],
  'lineup-mounts.png': [1600, 430, models([['monitor', 270, 'On a belt', 'an arch the items pass under', 'flat'], ['pipe', 270, 'On a pipe', 'a clamp round it', 'air'],
    ['wall', 270, 'On a machine', 'flat on its side', 'air'], ['stand', 270, 'On its own feet', 'on top of a machine or tank']])],
  'lineup-screens.png': [1600, 430, models([['screen', 290, 'Standing', 'on legs, on a floor or the ground'], ['screen-wall', 290, 'On a wall', 'flat, without legs', 'air']])],
  'lineup-looks.png': [1600, 420, faces([[{...power, bar: .93, note: 'Fuel · Running'}, 'Reading', 'the usual display'], [powerGraph, 'Graph', 'the last 10 minutes'], [power, 'Big number', 'to read from far away']])],
  'lineup-drones.png': [1600, 420, faces([[{...port, note: 'Flying · 640 m left · to Steel Works'}, 'Items a minute', 'and where its drone is'], [portGraph, 'As a graph', 'the last 10 minutes'], [away, 'Drone distance', 'how far it has left to fly']])],
  'lineup-tiles.png': [1600, 800, plain(`<div style="width:1500px;position:relative;top:28px;margin:0 auto;height:744px;background:#0f1012;border:12px solid #55585c;display:flex;flex-direction:column">
    <div style="background:#2b2e33;border-bottom:4px solid #e8963c;padding:6px 18px">${line(34, '#e8e8e8', 'Power and drones', '<span style="font-size:24px;color:#adadad">Main</span>')}</div>
    <div style="flex:1;display:grid;grid-template-columns:repeat(3,auto);place-content:space-evenly">${[powerGraph, portGraph, power, away, fuel,
      {name: 'Plate storage', value: '3,120', unit: 'items', bar: .65, note: 'Iron Plate · full in 20 min'}, {name: 'Main bus plates', value: '1,140', unit: 'items/min', bar: .95, note: 'Iron Plate'},
      {name: 'North grid', value: '3,410', unit: 'MW', bar: .78, grid: true, note: '3,410 MW produced'}, {name: 'Fuel tank', value: '64', unit: '%', note: 'How full'}].map(each => face(each, .74)).join('')}</div></div>`)],
  // The four lights, in LIGHTS' order in make-models.py. The render holds all four, .272 of its width apart.
  'lineup-lights.png': [1600, 400, plain(group([[render('sensors'), 0, 0, 1, 'flat']], {left: 270, bottom: 100, width: 1060, height: 280, floor: 400})
    + ['Running', 'Stopped', 'Alarm or no power', 'Nothing attached'].map((name, i) => text(`left:${270 + 1060 * (.092 + .272 * i) - 150}px;width:300px;bottom:32px;text-align:center;font:850 33px/1.15 Brand;color:${ink}`, name)).join(''))],
}, `@font-face{font-family:Plate;src:url(data:font/ttf;base64,${readFileSync(FONT, 'base64')});font-weight:700}`);
