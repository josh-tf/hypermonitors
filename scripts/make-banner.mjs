// The README / ficsit.app banner, the 1024px logo and the labelled line-ups (docs/media), from scripts/make-models.py's and make-handheld.sh's renders.
// Run: node scripts/make-banner.mjs   (see brand.mjs for what it needs, and OpenSans Bold, the game's own font, for the displays: FONT)
import {readFileSync} from 'node:fs';
import {banner, card, cellWidth, draw, group, lineup, load, logo, page, row} from './brand.mjs';
const FONT = process.env.FONT ?? new URL('../../teleportlogistics/assets/vendor/OpenSans/OpenSans-Bold.ttf', import.meta.url).pathname;
const render = n => `docs/media/render-${n}.png`;
const ink = '#2B3945';
// [render, name, what it is, kind of shadow]
const models = (list, picture, cell, columns = list.length) => lineup(ink, list.map(([m, name, what, kind]) => [render(m), name, what, {kind, cell}]), {columns, picture});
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
const faces = list => page(row(list.map(([display, name, what]) => card(ink, cellWidth(3), face(display, cellWidth(3) / 560), name, what))));
const power = {name: 'Fuel Generator 1', value: '232', unit: 'MW'}, port = {name: 'Iron Hub port', value: '742', unit: 'items/min'};
const powerGraph = {...power, label: 'Power output', points: wave(196, 250, 1)}, portGraph = {...port, label: 'Items a minute', points: wave(610, 840, 3)};
const fuel = {...power, value: '41.6', unit: 'm³', bar: .83, note: 'Fuel left · 232 MW · Running'}, away = {...port, value: '640', unit: 'm', note: 'Drone distance'};
const LIGHTS = Math.min(804, 150 / load(render('sensors')).shape) * 1.088;
await draw({
  'banner.png': banner({name: 'Hypermonitors', tagline: 'Live monitoring for belts, pipes, machines and power', floor: '#C3CED6', ink,
    models: [[render('screenlarge'), 62, 19, 130], [render('monitor'), 0, 0, 84], [render('stand'), 188, 0, 62], [render('handheld'), 112, -4, 38]]}),
  'logo.png': logo([[render('screenlarge'), 18, 19, 104], [render('monitor'), 0, 0, 70], [render('handheld'), 92, 0, 32]]),
  'lineup.png': models([['monitor', 'Inline Monitor', 'reads what it is on, and shows it', 'flat'], ['sensor', 'Sensor', 'the same, in a small puck'],
    ['handheld', 'Handheld Monitor', 'all of them, in your hand', 'air'], ['screen', 'Monitor Screen', '4 x 3 m, 9 lines a page'], ['screenlarge', 'Large Monitor Screen', '8 x 4 m, 24 lines a page']], 170, undefined, 3),
  'lineup-handheld.png': models([['handheld-scan', 'Scan', 'point it at a machine, belt or container', 'air'], ['handheld', 'Dashboard', 'what you pinned, laid out your way', 'air'], ['handheld-alarm', 'In alarm', 'first in the list, and a red light', 'air']], 290),
  'lineup-mounts.png': models([['monitor', 'On a belt', 'an arch the items pass under', 'flat'], ['pipe', 'On a pipe', 'a clamp round it', 'air'],
    ['wall', 'On a machine', 'flat on its side', 'air'], ['stand', 'On its own feet', 'on top of a machine or tank']], 160),
  'lineup-screens.png': models([['screen', 'Standing', 'on legs, on a floor or the ground'], ['screen-wall', 'On a wall', 'flat, without legs', 'air']], 190, 300),
  'lineup-looks.png': faces([[{...power, bar: .93, note: 'Fuel · Running'}, 'Reading', 'the usual display'], [powerGraph, 'Graph', 'the last 10 minutes'], [power, 'Big number', 'to read from far away']]),
  'lineup-drones.png': faces([[{...port, note: 'Flying · 640 m left · to Steel Works'}, 'Items a minute', 'and where its drone is'], [portGraph, 'As a graph', 'the last 10 minutes'], [away, 'Drone distance', 'how far it has left to fly']]),
  'lineup-tiles.png': page(`<div style="zoom:${804 / 1500};width:1500px;height:744px;background:#0f1012;border:12px solid #55585c;display:flex;flex-direction:column">
    <div style="background:#2b2e33;border-bottom:4px solid #e8963c;padding:6px 18px">${line(34, '#e8e8e8', 'Power and drones', '<span style="font-size:24px;color:#adadad">Main</span>')}</div>
    <div style="flex:1;display:grid;grid-template-columns:repeat(3,auto);place-content:space-evenly">${[powerGraph, portGraph, power, away, fuel,
      {name: 'Plate storage', value: '3,120', unit: 'items', bar: .65, note: 'Iron Plate · full in 20 min'}, {name: 'Main bus plates', value: '1,140', unit: 'items/min', bar: .95, note: 'Iron Plate'},
      {name: 'North grid', value: '3,410', unit: 'MW', bar: .78, grid: true, note: '3,410 MW produced'}, {name: 'Fuel tank', value: '64', unit: '%', note: 'How full'}].map(each => face(each, .74)).join('')}</div></div>`),
  // The four lights, in LIGHTS' order in make-models.py. The render holds all four, .272 of its width apart.
  'lineup-lights.png': page(`<div style="position:relative;height:150px">${group([[render('sensors'), 0, 0, 1, 'flat']], {left: 0, bottom: 0, width: 804, height: 150, floor: 150, spill: 30})}</div>
    <div style="display:flex;width:${LIGHTS}px;margin:-10px auto 0">${['Running', 'Stopped', 'Alarm or no power', 'Nothing attached'].map(name => `<div style="flex:1;text-align:center;font:850 20px/1.15 Brand;color:${ink}">${name}</div>`).join('')}</div>`),
}, `@font-face{font-family:Plate;src:url(data:font/ttf;base64,${readFileSync(FONT, 'base64')});font-weight:700}`);
