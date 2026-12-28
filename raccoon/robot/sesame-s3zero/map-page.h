#pragma once
// The map of the main page: the script that draws it, served as /map.js. It is a file of its own so that joystick and
// STOP, which are in drive.h, work even if the map does not. No library: a floor in perspective on a canvas.
const char map_js[] PROGMEM = R"MAP(
// Uses tr() and $() of the main page. showMap(news) is called with every line of news.
const TILE = 40;  // cm, the tiles of the floor
const mapView = $('mapView');
const place = { x: 0, y: 0, direction: 0, sure: true, start: '', map: '' };  // the last news
const drawn = { x: 0, y: 0, direction: 0 };  // what is on the screen, it goes gently towards the last news
let obstacles = [], trail = [], mapTurn = -.5, mapFinger = null, mapFingerX = 0;
let mapAsked = '', mapWaiting = false, mapDrawing = false, mapEye = null;

function showMap(news) {
  const [x, y, direction, sure, start, map] = news.slice(11);
  if (map === undefined) return;  // robot program without the map
  const moved = place.start !== start;
  Object.assign(place, { x: +x, y: +y, direction: +direction, sure: sure == '1', start, map });
  if (moved) Object.assign(drawn, { x: place.x, y: place.y, direction: place.direction });
  const last = trail[trail.length - 1];
  if (!last || Math.hypot(last[0] - place.x, last[1] - place.y) > 5) trail.push([place.x, place.y]);
  if (trail.length > 400) trail.shift();
  if (map != mapAsked) askMap(map);
  const metres = (Math.hypot(place.x, place.y) / 100).toFixed(1);
  $('mapText').textContent = !place.sure ?
    tr('Non so più dove sono: mettimi alla partenza e premi «Parti da qui»',
       'I lost my place: put me at the start and press “Start from here”') :
    tr(`${metres.replace('.', ',')} m dalla partenza, a stima`, `${metres} m from the start, estimated`);
  $('mapText').className = place.sure ? '' : 'lost';
  $('goHome').disabled = !place.sure;
  drawSoon();
}

async function askMap(map) {
  if (mapWaiting) return;
  mapWaiting = true;
  try {
    const answer = await (await fetch('/map', { cache: 'no-store' })).json();
    obstacles = answer.obstacles;
    trail = answer.trail;
    mapAsked = map;
    drawSoon();
  } catch (e) {}  // asked again with the next news
  mapWaiting = false;
}

function drawSoon() {
  if (mapDrawing) return;
  mapDrawing = true;
  requestAnimationFrame(drawMap);
}

function drawMap() {
  mapDrawing = false;
  const width = mapView.clientWidth, height = mapView.clientHeight, sharp = Math.min(devicePixelRatio || 1, 2);
  if (!width) return;
  if (mapView.width != Math.round(width * sharp) || mapView.height != Math.round(height * sharp)) {
    mapView.width = Math.round(width * sharp);
    mapView.height = Math.round(height * sharp);
  }
  const g = mapView.getContext('2d'), css = getComputedStyle(document.documentElement);
  const accent = css.getPropertyValue('--accent').trim();
  g.setTransform(sharp, 0, 0, sharp, 0, 0);
  g.clearRect(0, 0, width, height);

  // The robot goes a part of the way at every frame.
  const turn = ((place.direction - drawn.direction) % 360 + 540) % 360 - 180;
  const far = Math.hypot(place.x - drawn.x, place.y - drawn.y) + Math.abs(turn) / 5 > .4;
  const step = far ? .18 : 1;
  drawn.x += (place.x - drawn.x) * step;
  drawn.y += (place.y - drawn.y) * step;
  drawn.direction += turn * step;

  // All that matters inside the picture: start, robot, trail, obstacles.
  const all = [[0, 0, 25], [drawn.x, drawn.y, 25], ...trail.map(p => [...p, 5]), ...obstacles];
  const low = i => Math.min(...all.map(p => p[i] - p[2])), high = i => Math.max(...all.map(p => p[i] + p[2]));
  const middle = [(low(0) + high(0)) / 2, (low(1) + high(1)) / 2];
  const radius = Math.max(70, Math.hypot(high(0) - low(0), high(1) - low(1)) / 2);
  const wanted = [middle[0], middle[1], radius];
  if (!mapEye) mapEye = wanted;
  const settling = wanted.some((v, i) => Math.abs(v - mapEye[i]) > 1);
  mapEye = mapEye.map((v, i) => settling ? v + (wanted[i] - v) * .15 : wanted[i]);
  const [cx, cy, size] = mapEye;

  const c = Math.cos(mapTurn), s = Math.sin(mapTurn), up = .72, down = Math.sqrt(1 - up * up);  // seen from 46 degrees
  const distance = size * 3.2, zoom = Math.min(height * 1.02, width * .72) * distance / (size * 2);
  const see = (x, y, h = 0) => {
    const a = (x - cx) * c + (y - cy) * s, b = (y - cy) * c - (x - cx) * s;
    const depth = Math.max(distance + b * down - h * up, 1);
    return [width / 2 + zoom * a / depth, height * .53 - zoom * (b * up + h * down) / depth, depth];
  };
  const shape = (points, colour, line) => {
    g.beginPath();
    points.forEach((p, i) => i ? g.lineTo(p[0], p[1]) : g.moveTo(p[0], p[1]));
    if (colour) {
      g.closePath();
      g.fillStyle = colour;
      g.fill();
    }
    if (line) {
      g.strokeStyle = line;
      g.stroke();
    }
  };
  const ring = (x, y, r, h = 0) => Array.from({ length: 16 }, (_, i) => {
    const a = i * Math.PI / 8;
    return see(x + r * Math.cos(a), y + r * Math.sin(a), h);
  });

  // Floor: the lines of the tiles, lighter near the edge.
  g.lineWidth = 1;
  const reach = Math.ceil(size * 1.5 / TILE), tx = Math.round(cx / TILE), ty = Math.round(cy / TILE);
  for (let i = -reach; i <= reach; i++) {
    g.globalAlpha = .75 * (1 - Math.abs(i) / (reach + 1));
    const x = (tx + i) * TILE, y = (ty + i) * TILE;
    shape([see(x, (ty - reach) * TILE), see(x, (ty + reach) * TILE)], '', '#56636f');
    shape([see((tx - reach) * TILE, y), see((tx + reach) * TILE, y)], '', '#56636f');
  }
  g.globalAlpha = 1;

  // Trail and start.
  g.lineWidth = 3;
  g.lineJoin = g.lineCap = 'round';
  g.globalAlpha = .75;
  if (trail.length) shape([...trail.map(p => see(...p)), see(drawn.x, drawn.y)], '', accent);
  g.globalAlpha = 1;
  g.lineWidth = 2;
  shape(ring(0, 0, 9), '#3fbf6f55', '#3fbf6f');

  // The things that stand up, the farthest first.
  const things = [{ at: see(0, 0)[2], draw: drawFlag }, { at: see(drawn.x, drawn.y)[2], draw: drawRobot }];
  for (const [x, y, r] of obstacles) things.push({ at: see(x, y)[2], draw: () => {
    const base = ring(x, y, r), top = ring(x, y, r, 18);
    g.lineWidth = 1;
    base.map((p, i) => [p, base[(i + 1) % 16], top[(i + 1) % 16], top[i]])
      .sort((a, b) => b[0][2] - a[0][2]).forEach(side => shape(side, '#6b4a4a'));
    shape(top, '#a06a64', '#c98a82');
  } });
  things.sort((a, b) => b.at - a.at).forEach(thing => thing.draw());

  function drawFlag() {
    g.lineWidth = 2;
    shape([see(0, 0), see(0, 0, 26)], '', '#3fbf6f');
    const [x, y] = see(0, 0, 26), [, y2] = see(0, 0, 16);
    shape([[x, y], [x + (y2 - y) * 1.5, (y + y2) / 2], [x, y2]], '#3fbf6f');
  }

  // Not smaller than 34 dots, or on a long trip it would disappear.
  function drawRobot() {
    const here = see(drawn.x, drawn.y), big = Math.max(1, 34 / (zoom * 22 / here[2]));
    const a = drawn.direction * Math.PI / 180;
    // side: to its right, front: ahead of it
    const at = (side, front, h) => see(drawn.x + (side * Math.cos(a) - front * Math.sin(a)) * big,
                                       drawn.y + (side * Math.sin(a) + front * Math.cos(a)) * big, h * big);
    g.globalAlpha = place.sure ? 1 : .45;
    shape([at(-3.5, 9, 0), at(0, 16, 0), at(3.5, 9, 0)], accent);  // where it looks, on the floor
    g.lineWidth = Math.max(2, zoom * 1.8 * big / here[2]);
    for (const side of [-1, 1]) for (const front of [-1, 1])
      shape([at(side * 3, front * 4, 5), at(side * 8, front * 5, 7), at(side * 10, front * 6, 0)], '', '#8b98a5');
    const corner = (i, h) => at([-3.4, 3.4, 3.4, -3.4][i], [6, 6, -6, -6][i], h);
    const faces = [0, 1, 2, 3].map(i => ({
      points: [corner(i, 4), corner((i + 1) % 4, 4), corner((i + 1) % 4, 12), corner(i, 12)],
      colour: ['#1b2027', '#aab4be', '#8995a1', '#aab4be'][i],  // the first one is the screen
    }));
    const depth = f => f.points.reduce((sum, p) => sum + p[2], 0);
    faces.sort((p, q) => depth(q) - depth(p)).forEach(f => shape(f.points, f.colour));
    shape([0, 1, 2, 3].map(i => corner(i, 12)), '#d5dce3');
    if (corner(0, 8)[2] + corner(1, 8)[2] < corner(2, 8)[2] + corner(3, 8)[2])  // the screen is towards us: eyes
      for (const side of [-1.5, 1.5]) shape([at(side - .8, 6.1, 7), at(side + .8, 6.1, 7), at(side + .8, 6.1, 10),
                                             at(side - .8, 6.1, 10)], accent);
    g.globalAlpha = 1;
  }

  if (far || settling) drawSoon();
}

// One finger on the map turns it sideways; up and down the page scrolls as everywhere else.
mapView.onpointerdown = event => {
  if (mapFinger !== null || event.button) return;
  mapFinger = event.pointerId;
  mapFingerX = event.clientX;
  mapView.setPointerCapture(mapFinger);
};
mapView.onpointermove = event => {
  if (event.pointerId !== mapFinger) return;
  mapTurn += (event.clientX - mapFingerX) * .012;
  mapFingerX = event.clientX;
  drawSoon();
};
mapView.onpointerup = mapView.onpointercancel = mapView.onlostpointercapture = event => {
  if (event.pointerId === mapFinger) mapFinger = null;
};
window.addEventListener('resize', drawSoon);
mapNews ? showMap(mapNews) : drawSoon();
)MAP";
