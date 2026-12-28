#pragma once
// The map of the main page: the script that draws it, served as /map.js. It is a file of its own so that joystick and
// STOP, which are in phone-page.h, work even if the map does not. No library: a floor in perspective on a canvas.
const char map_js[] PROGMEM = R"MAP(
// Uses tr() and $() of the main page. showMap(news) is called with every line of news.
const TILE = 40;  // cm, the tiles of the floor
const mapView = $('mapView');
const place = { x: 0, y: 0, direction: 0, sure: true, start: '', map: '' };  // the last news
const drawn = { x: 0, y: 0, direction: 0 };  // what is on the screen, it goes gently towards the last news
let obstacles = [], trail = [], mapTurn = -.5, mapFinger = null, mapFingerX = 0;
let mapAsked = '', mapWaiting = false, mapDrawing = false, mapEye = null, mapFrame = null, legsPhase = 0;

// The part of the canvas that nothing covers: above the pages, and down to the grip while a thumb is on the stick.
function frameMap() {
  const all = mapView.getBoundingClientRect(), free = $('pages').getBoundingClientRect();
  const driving = document.body.classList.contains('driving');
  const low = driving ? document.querySelector('nav').getBoundingClientRect().bottom : free.bottom - 76;
  mapFrame = [free.left + free.width / 2 - all.left, (free.top + low) / 2 - all.top, free.width, Math.max(low - free.top, 60)];
  drawSoon();
}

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
    tr('Non so più dove sono: mettimi alla partenza e premi «La partenza è qui»',
       'I lost my place: put me at the start and press “The start is here”') :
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
  if (!mapFrame) frameMap();
  const g = mapView.getContext('2d'), css = getComputedStyle(document.documentElement);
  const colour = name => css.getPropertyValue(name).trim(), accent = colour('--accent'), dark = colour('--mask');
  const driving = document.body.classList.contains('driving');
  g.setTransform(sharp, 0, 0, sharp, 0, 0);
  g.clearRect(0, 0, width, height);

  // The robot goes a part of the way at every frame.
  const turn = ((place.direction - drawn.direction) % 360 + 540) % 360 - 180;
  const far = Math.hypot(place.x - drawn.x, place.y - drawn.y) + Math.abs(turn) / 5 > .4;
  const step = far ? .18 : 1;
  drawn.x += (place.x - drawn.x) * step;
  drawn.y += (place.y - drawn.y) * step;
  drawn.direction += turn * step;
  if (far) legsPhase += .32;

  // All that matters inside the picture: start, robot, trail, obstacles. While a thumb drives: the robot, from near.
  const all = [[0, 0, 25], [drawn.x, drawn.y, 25], ...trail.map(p => [...p, 5]), ...obstacles];
  const low = i => Math.min(...all.map(p => p[i] - p[2])), high = i => Math.max(...all.map(p => p[i] + p[2]));
  const middle = [(low(0) + high(0)) / 2, (low(1) + high(1)) / 2];
  const radius = Math.max(70, Math.hypot(high(0) - low(0), high(1) - low(1)) / 2);
  const wanted = driving ? [drawn.x, drawn.y, 62, ...mapFrame] : [...middle, radius, ...mapFrame];
  if (!mapEye) mapEye = wanted;
  const settling = wanted.some((v, i) => Math.abs(v - mapEye[i]) > 1);
  mapEye = mapEye.map((v, i) => settling ? v + (wanted[i] - v) * .15 : wanted[i]);
  const [cx, cy, size, midX, midY, wide, high_] = mapEye;

  const c = Math.cos(mapTurn), s = Math.sin(mapTurn), up = .72, down = Math.sqrt(1 - up * up);  // seen from 46 degrees
  const distance = size * 3.2, zoom = Math.min(high_ * 1.05, wide * .74) * distance / (size * 2);
  const see = (x, y, h = 0) => {
    const a = (x - cx) * c + (y - cy) * s, b = (y - cy) * c - (x - cx) * s;
    const depth = Math.max(distance + b * down - h * up, 1);
    return [midX + zoom * a / depth, midY - zoom * (b * up + h * down) / depth, depth];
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

  // Floor: the joints of the tiles, all over the picture. On a long trip one joint out of two, or more.
  g.lineWidth = 2;
  const tile = TILE * Math.ceil(size / 260), reach = 9, tx = Math.round(cx / tile), ty = Math.round(cy / tile);
  for (let i = -reach; i <= reach; i++) {
    g.globalAlpha = 1 - Math.abs(i) / (reach + 1);
    const x = (tx + i) * tile, y = (ty + i) * tile;
    shape([see(x, (ty - reach) * tile), see(x, (ty + reach) * tile)], '', colour('--line'));
    shape([see((tx - reach) * tile, y), see((tx + reach) * tile, y)], '', colour('--line'));
  }

  // Where it has been: its paw marks, left and right in turn. Then the start.
  g.fillStyle = accent;
  g.globalAlpha = .8;
  trail.forEach(([x, y], i) => {
    const [nx, ny] = trail[i + 1] || [drawn.x, drawn.y], long = Math.hypot(nx - x, ny - y) || 1, side = i % 2 ? 3 : -3;
    const [px, py, depth] = see(x - (ny - y) / long * side, y + (nx - x) / long * side);
    g.beginPath();
    g.ellipse(px, py, Math.max(1.6, zoom * 1.5 / depth), Math.max(1.2, zoom * 1.1 / depth), 0, 0, 7);
    g.fill();
  });
  g.globalAlpha = 1;
  g.lineJoin = g.lineCap = 'round';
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

  // The robot, never smaller than 58 dots. Legs, body, cover that gets narrower, screen in front.
  function drawRobot() {
    const here = see(drawn.x, drawn.y), big = Math.max(1, 58 / (zoom * 22 / here[2]));
    const a = drawn.direction * Math.PI / 180;
    // side: to its right, front: ahead of it
    const at = (side, front, h) => see(drawn.x + (side * Math.cos(a) - front * Math.sin(a)) * big,
                                       drawn.y + (side * Math.sin(a) + front * Math.cos(a)) * big, h * big);
    g.globalAlpha = .22;
    shape(Array.from({ length: 16 }, (_, i) => at(9 * Math.cos(i * Math.PI / 8), 9.5 * Math.sin(i * Math.PI / 8), 0)), '#000');
    g.globalAlpha = place.sure ? 1 : .45;
    shape([at(-4, 12, 0), at(0, 17, 0), at(4, 12, 0), at(0, 13.5, 0)], accent);  // where it goes, on the floor
    const legs = [[-1, -1], [1, -1], [-1, 1], [1, 1]].map(([side, front]) => {
      const step = legsPhase + (side == front ? 0 : Math.PI), swing = 2.2 * Math.sin(step), up = Math.max(0, 2.4 * Math.cos(step));
      return { back: at(side * 8, front * 6, 0)[2] > here[2], points: [at(side * 3, front * 4, 5), at(side * 8, front * 5.5 + swing / 2, 7.5 + up / 2),
                                                                        at(side * 10, front * 7 + swing, up)] };
    });
    const drawLegs = back => {
      g.lineWidth = Math.max(3, zoom * 2.3 * big / here[2]);
      for (const leg of legs) if (leg.back == back) shape(leg.points, '', dark);
    };
    drawLegs(true);
    // Only the faces turned towards us: the body has no hollows.
    const level = (wide, front, back, h) => [at(-wide, front, h), at(wide, front, h), at(wide, back, h), at(-wide, back, h)];
    const rings = [level(3.6, 6.4, -6.4, 3.4), level(3.6, 6.4, -6.4, 9.6), level(2.5, 4.4, -5.2, 13)];
    const seen = p => p.reduce((sum, q, i) => sum + q[0] * p[(i + 1) % 4][1] - p[(i + 1) % 4][0] * q[1], 0) < 0;
    for (const [low, tones] of [[0, ['#c3cad2', '#a7b0ba', '#8b95a0', '#b5bdc6']], [1, ['#cfd6dd', '#b3bcc5', '#99a3ad', '#c1c8d0']]])
      for (let i = 0; i < 4; i++) {
        const j = (i + 1) % 4, side = [rings[low][i], rings[low][j], rings[low + 1][j], rings[low + 1][i]];
        if (seen(side)) shape(side, tones[i]);
        if (seen(side) && !i && !low) {
          shape([at(-3, 6.5, 4.6), at(3, 6.5, 4.6), at(3, 6.5, 9.2), at(-3, 6.5, 9.2)], '#000');
          for (const eye of [-1.5, 1.5])
            shape([at(eye - .8, 6.6, 5.8), at(eye + .8, 6.6, 5.8), at(eye + .8, 6.6, 8.2), at(eye - .8, 6.6, 8.2)], '#fff');
        }
      }
    shape(rings[2], '#d5dce3');
    drawLegs(false);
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
window.addEventListener('resize', frameMap);
mapNews ? showMap(mapNews) : drawSoon();
)MAP";
