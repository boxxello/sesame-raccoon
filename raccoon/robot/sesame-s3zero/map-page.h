#pragma once
// The map of the main page: the script that draws it, served as /map.js. It is a file of its own so that joystick and
// STOP, which are in phone-page.h, work even if the map does not. No library: a floor in perspective on a canvas.
const char map_js[] PROGMEM = R"MAP(
// Uses tr() and $() of the main page. showMap(news) is called with every line of news.
let TILE = 40;  // cm, the tiles of the floor: only for the lines on the map, setTile() changes it
const ROUND = 28;  // corners of what is round
const FLAG = [-9.4, 6.6];  // on the edge of the start: in the middle it would go through the robot
const mapView = $('mapView');
const place = { x: 0, y: 0, direction: 0, sure: true, start: '', map: '' };  // the last news
const drawn = { x: 0, y: 0, direction: 0 };  // what is on the screen, it goes gently towards the last news
let obstacles = [], trail = [], mapTurn = -.5, mapFinger = null, mapFingerX = 0;
let mapAsked = '', mapWaiting = false, mapDrawing = false, mapEye = null, mapFrame = null, legsPhase = 0;

// The size of the tiles is of the house, not of the robot: this phone remembers it.
function setTile(value) {
  TILE = [30, 40, 45, 50, 60].includes(+value) ? +value : 40;
  try { localStorage.tile = TILE } catch (e) {}
  markChoice('tile', TILE);
  if (mapFrame) drawSoon();
}

// The part of the canvas that nothing covers: above the pages, and down to the grip while a thumb is on the stick.
function frameMap() {
  const all = mapView.getBoundingClientRect(), free = $('pages').getBoundingClientRect();
  const driving = document.body.classList.contains('driving');
  const low = driving ? document.querySelector('nav').getBoundingClientRect().bottom : free.bottom - 76;
  mapFrame =
    [free.left + free.width / 2 - all.left, (free.top + low) / 2 - all.top, free.width, Math.max(low - free.top, 60)];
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
  const colour = name => css.getPropertyValue(name).trim(), accent = colour('--accent');
  const floor = [1, 3, 5].map(i => parseInt(colour('--floor').slice(i, i + 2), 16));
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
  // Backwards the legs go the other way round.
  const ahead = (place.y - drawn.y) * Math.cos(drawn.direction * Math.PI / 180) -
    (place.x - drawn.x) * Math.sin(drawn.direction * Math.PI / 180);
  if (far) legsPhase += ahead < -.3 ? -.32 : .32;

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
  const ring = (x, y, r, h = 0) => Array.from({ length: ROUND }, (_, i) => {
    const a = i * 2 * Math.PI / ROUND;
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
  // On a long trip start and robot are drawn bigger than they are, or nobody would find them.
  const grow = (at, dots) => Math.max(1, dots / (zoom * 13 / at[2]));
  const start = grow(see(0, 0), 40), flag = FLAG.map(v => v * start);
  shape(ring(0, 0, 11.5 * start), '#3fbf6f55', '#3fbf6f');

  // The things that stand up, the farthest first.
  const things = [{ at: see(...flag)[2], draw: drawFlag }, { at: see(drawn.x, drawn.y)[2], draw: drawRobot }];
  for (const [x, y, r] of obstacles) things.push({ at: see(x, y)[2], draw: () => {
    const base = ring(x, y, r), top = ring(x, y, r, 18);
    g.lineWidth = 1;
    base.map((p, i) => [p, base[(i + 1) % ROUND], top[(i + 1) % ROUND], top[i]])
      .sort((a, b) => b[0][2] - a[0][2]).forEach(side => shape(side, '#6b4a4a'));
    shape(top, '#a06a64', '#c98a82');
  } });
  things.sort((a, b) => b.at - a.at).forEach(thing => thing.draw());

  function drawFlag() {
    g.lineWidth = 2;
    shape([see(...flag), see(...flag, 24 * start)], '', '#3fbf6f');
    const [x, y] = see(...flag, 24 * start), [, y2] = see(...flag, 13 * start);
    shape([[x, y], [x - (y2 - y) * 1.5, (y + y2) / 2], [x, y2]], '#3fbf6f');
  }

  // The robot, as wide, long and high as the real one (cm).
  function drawRobot() {
    const big = grow(see(drawn.x, drawn.y), 66);
    const a = drawn.direction * Math.PI / 180, ca = Math.cos(a), sa = Math.sin(a);
    // side: to its right, front: ahead of it, h: from the floor
    const at = ([side, front, h]) =>
      see(drawn.x + (side * ca - front * sa) * big, drawn.y + (side * sa + front * ca) * big, h * big);
    const towardsUs = points =>  // the corners of a face, counterclockwise for who looks at it from outside
      points.reduce((sum, p, i) => {
        const q = points[(i + 1) % points.length];
        return sum + p[0] * q[1] - q[0] * p[1];
      }, 0) < 0;
    const paint = (points, tone, light = 1) => {
      const rgb = tone.map((v, i) => Math.round(place.sure ? v * light : v * light * .4 + floor[i] * .6));
      g.lineWidth = .7;  // closes the hair line between two faces
      shape([...points, points[0]], `rgb(${rgb})`, `rgb(${rgb})`);
    };
    // A solid without hollows: four corners below, four above, counterclockwise seen from above.
    const solid = (below, above, tone) => {
      for (const face of [...below.map((p, i) => [p, below[(i + 1) % 4], above[(i + 1) % 4], above[i]]), above]) {
        const points = face.map(at);
        if (!towardsUs(points)) continue;
        const [u, v] = [1, 3].map(i => face[i].map((value, k) => value - face[0][k]));
        const n = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]];
        // The light comes from above, from our left.
        const turned = a - mapTurn, side = n[0] * Math.cos(turned) - n[1] * Math.sin(turned);
        const away = n[0] * Math.sin(turned) + n[1] * Math.cos(turned);
        paint(points, tone, .55 + .45 * Math.max(0, (n[2] * .8 - side * .5 - away * .33) / Math.hypot(...n)));
      }
    };
    const level = (left, right, back, front, h) =>
      [[left, back, h], [right, back, h], [right, front, h], [left, front, h]];
    const PLASTIC = [226, 231, 235], DARK = [62, 69, 76];

    const round = Array.from({ length: ROUND }, (_, i) => i * 2 * Math.PI / ROUND);
    g.globalAlpha = .2;
    shape(round.map(i => at([6.4 * Math.cos(i), 6.6 * Math.sin(i), 0])), '#000');
    g.globalAlpha = 1;
    shape([[-1.7, 8.4, 0], [0, 9.2, 0], [1.7, 8.4, 0], [0, 11.2, 0]].map(at), colour('--cap'));  // where it looks

    // A leg: the thigh turns around the hip, the shin around the knee. Two legs step while the other two push.
    const legs = [[-1, -1], [1, -1], [1, 1], [-1, 1]].map(([right, ahead]) => {
      const step = legsPhase + (right == ahead ? 0 : Math.PI);
      const turn = Math.atan2(ahead, right) + .24 * Math.sin(step) * right, lift = .55 * Math.max(0, Math.cos(step));
      const [ex, ey] = [Math.cos(turn), Math.sin(turn)], out = right * ahead;  // out: the side of the shin
      // along the thigh from the hip, across it, from the floor
      const spot = ([along, across, h]) =>
        [right * 2.54 + along * ex - across * out * ey, ahead * 2.42 + along * ey + across * out * ex, h];
      const bent = ([along, across, h]) => {
        const [u, v] = [along - 3.7, h - 4.7], [cl, sl] = [Math.cos(lift), Math.sin(lift)];
        return spot([3.7 + u * cl - v * sl, across, 4.7 + v * cl + u * sl]);
      };
      const piece = (move, below, above, tone) => {  // mirrored legs: the corners the other way round
        const corners = box => out > 0 ? level(...box).map(move) : level(...box).map(move).reverse();
        return () => solid(corners(below), corners(above), tone);
      };
      const far = ([along, across]) => at(spot([along, across, 0]))[2];
      const shin = [
        [far([3.7, .5]), piece(bent, [3.2, 4.3, .15, .9, 2.8], [3.2, 4.3, .15, .9, 5.3], DARK)],
        [far([3.7, 1.1]), piece(bent, [3.35, 4.1, .85, 1.35, 0], [3.1, 4.4, .85, 1.35, 5.3], PLASTIC)],
        [0, piece(bent, [3.1, 4.4, .1, 1.35, 5.3], [3.2, 4.3, .2, 1.25, 5.9], PLASTIC)],  // the knee, on top
      ].sort((p, q) => q[0] - p[0]).map(p => p[1]);
      const knee = piece(spot, [2.3, 3.4, -.75, .05, 4.1], [2.2, 3.1, -.75, .05, 6.4], PLASTIC);
      return {
        far: far([3.7, .7]),
        low: () => (far([2.8, -.4]) > far([3.7, .7]) ? [knee, ...shin] : [...shin, knee]).forEach(draw => draw()),
        thigh: piece(spot, [-.7, 3.1, -.75, .75, 6.3], [-.7, 3.1, -.75, .75, 7.1], PLASTIC),
      };
    }).sort((p, q) => q.far - p.far);

    // From the farthest to the nearest: two legs, frame with the motors, cover, the other two legs.
    legs.slice(0, 2).forEach(leg => leg.low());
    solid(level(-2.7, 2.7, -3.7, 3.6, 3.1), level(-3.4, 3.4, -4, 3.9, 5.5), DARK);
    legs.slice(0, 2).forEach(leg => leg.thigh());
    const waist = level(-1.9, 1.9, -4, 3.9, 8), top = level(-1.5, 1.5, -3.2, 3, 10.4);
    solid(level(-1.9, 1.9, -4, 3.9, 5.5), waist, PLASTIC);
    solid(waist, top, PLASTIC);
    // The screen, on the slope in front: across and up go from 0 to 1.
    const screen = (left, right, low, high) => [[right, low], [left, low], [left, high], [right, high]].map(([u, v]) =>
      at([(2 * u - 1) * (1.9 - .4 * v), 3.92 - .9 * v, 8 + 2.4 * v]));
    if (towardsUs(screen(0, 1, 0, 1))) {
      paint(screen(.1, .9, .08, .88), [16, 19, 22]);
      for (const eye of [.2, .56]) paint(screen(eye, eye + .24, .26, .7), [255, 255, 255]);
    }
    for (const ear of [-1.6, .5])
      solid(level(ear, ear + 1.1, 1.6, 3.2, 9.9), level(ear, ear + 1.1, 1.8, 3, 11.1), PLASTIC);
    legs.slice(2).forEach(leg => leg.thigh());
    legs.slice(2).forEach(leg => leg.low());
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
document.querySelectorAll('[data-tile]').forEach(button => button.onclick = () => setTile(button.dataset.tile));
let tileKept = 40;
try { tileKept = localStorage.tile } catch (e) {}
setTile(tileKept);
mapNews ? showMap(mapNews) : drawSoon();
)MAP";
