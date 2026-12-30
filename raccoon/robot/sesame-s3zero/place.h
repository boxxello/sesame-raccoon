#pragma once
// Where the robot thinks it is: an ESTIMATE. Nothing on board measures distances: the steps give the road, the
// gyroscope the direction, and the error grows with every metre. The PC can correct it with the webcam (message x) and
// put obstacles on the map (message q). The map of the main page (map-page.h) draws all this.
//
// Centimetres from the start: x to the right and y ahead of how the robot was when it was switched on, or when somebody
// pressed "The start is here" (message h). Its direction is in degrees, 0 at the start, left is positive.
float placeX = 0, placeY = 0;
float startHeading = 0;    // the gyroscope at the start
bool placeSure = true;     // false after a fall, when somebody lifts it on its side, or if it has walked without sensor
// They begin from a random number, see startDrive(): after a restart the page must not go on with the old trail.
unsigned startNumber = 1;  // changes with every new start: what the PC has worked out for the old one does not count
unsigned mapNumber = 1;    // changes with the obstacles and with the start: the page asks for /map again

struct Obstacle {
  float x, y, radius;  // radius 0 = free place
};

const int OBSTACLES = 24, TRAIL = 160;
Obstacle obstacles[OBSTACLES] = {};
int16_t trail[TRAIL][2];  // where it has been, a point every 6 cm: the last 9 m
int trailFirst = 0, trailLength = 0;

// ROAD is in drive.h, next to the speed of the steps.
float roadSpeed(float rate, bool backwards) {
  const int LAST = sizeof ROAD / sizeof *ROAD - 1, WAY = backwards ? 2 : 1;
  for (int i = 1; i <= LAST; i++)
    if (rate <= ROAD[i][0])
      return ROAD[i - 1][WAY] +
             (ROAD[i][WAY] - ROAD[i - 1][WAY]) * (rate - ROAD[i - 1][0]) / (ROAD[i][0] - ROAD[i - 1][0]);
  return ROAD[LAST][WAY];
}

float wrapDegrees(float a) {
  a = fmodf(a, 360);
  return a > 180 ? a - 360 : a <= -180 ? a + 360 : a;
}

float placeDirection() {
  return wrapDegrees(heading - startHeading);
}

void addToTrail() {
  if (trailLength) {
    int16_t *last = trail[(trailFirst + trailLength - 1) % TRAIL];
    if (hypotf(placeX - last[0], placeY - last[1]) < 6) return;
  }
  int16_t *next = trail[(trailFirst + trailLength) % TRAIL];
  next[0] = (int16_t)constrain(placeX, -30000.0f, 30000.0f);
  next[1] = (int16_t)constrain(placeY, -30000.0f, 30000.0f);
  if (trailLength < TRAIL)
    trailLength++;
  else
    trailFirst = (trailFirst + 1) % TRAIL;
}

// At every step of a walk. left and right: stride of the two sides, across: sideways, all from -1 to 1.
void trackWalk(float dt, float left, float right, float rate, float strideLength, float across) {
  float way = strideLength * (left + right) / 2, a = placeDirection() * PI / 180, legs = longLegs ? ROAD_LONG_LEGS : 1;
  float road = roadSpeed(rate, way < 0) * way * legs * dt;
  float aside = roadSpeed(rate, false) * ROAD_ACROSS * strideLength * across * legs * dt;
  if (!bodyOk) placeSure = false;
  addToTrail();
  placeX += cosf(a) * aside - sinf(a) * road;
  placeY += sinf(a) * aside + cosf(a) * road;
}

// On its side: it has fallen, or somebody is carrying it. Carried flat it does not notice.
void checkPlace() {
  // Until the first order it is at the start, however it is turned: it may have been switched on in the hand.
  if (!uprightKnown && !placeX && !placeY) startHeading = heading;
  // Once it is upright again "The start is here" counts, also before the first order after a fall.
  if (bodyOk ? (fallLock || uprightKnown) && tilt > 40 : fallLock) placeSure = false;
}

// "The start is here". It is pressed after carrying the robot, so nobody knows any more where the obstacles are: the PC
// sends them again.
void startHere() {
  for (Obstacle &o : obstacles) o.radius = 0;
  placeX = placeY = 0;
  startHeading = heading;
  placeSure = true;
  trailFirst = trailLength = 0;
  startNumber++;
  mapNumber++;
}

bool allFinite(const float *v, int n) {
  for (int i = 0; i < n; i++)
    if (!isfinite(v[i]) || fabsf(v[i]) > 5000) return false;
  return true;
}

// From the PC, in centimetres and degrees; the last number is the start it refers to, see startNumber.
//   x X Y TURN START          the robot is really here, and turned by TURN more than it believes: not its direction,
//                             which is already another one when the message arrives
//   q N X Y RADIUS START      obstacle number N; radius 0 takes it away
// They move nothing and do not keep the robot awake. True if the message was one of these.
bool onMapMessage(const char *m) {
  float v[3];
  unsigned start;
  int n;
  if (m[0] == 'x') {
    if (sscanf(m + 1, "%f %f %f %u", &v[0], &v[1], &v[2], &start) == 4 && allFinite(v, 3) && start == startNumber) {
      placeX = v[0];
      placeY = v[1];
      startHeading -= v[2];
      placeSure = true;
    }
    return true;
  }
  if (m[0] == 'q') {
    if (sscanf(m + 1, "%d %f %f %f %u", &n, &v[0], &v[1], &v[2], &start) == 5 && n >= 0 && n < OBSTACLES &&
        allFinite(v, 3) && start == startNumber) {
      obstacles[n] = {v[0], v[1], constrain(v[2], 0.0f, 300.0f)};
      mapNumber++;
    }
    return true;
  }
  return false;
}

// How near the middle of the robot may pass to the middle of an obstacle. Less if the start, or the robot, is already
// nearer than that: it must be able to arrive and to leave, but not to walk over the thing.
float roomOf(const Obstacle &o) {
  const float HALF_ROBOT = 16;  // cm, legs included
  return min(o.radius + HALF_ROBOT, min(hypotf(o.x, o.y), hypotf(o.x - placeX, o.y - placeY)) - 1);
}

// Where to walk to for going back to the start: the first corner of the shortest way that keeps clear of all the
// obstacles. The corners are the robot, the start and 8 points around each obstacle. False if there is no way.
bool nextPoint(float &x, float &y) {
  const int AROUND = 8, MOST = 2 + OBSTACLES * AROUND;
  static float px[MOST], py[MOST], road[MOST], room[OBSTACLES];
  static int16_t before[MOST];
  static bool done[MOST];
  auto isFree = [&](float ax, float ay, float bx, float by) {
    float dx = bx - ax, dy = by - ay, length = max(dx * dx + dy * dy, 0.01f);
    for (int i = 0; i < OBSTACLES; i++) {
      if (!obstacles[i].radius) continue;
      float ox = obstacles[i].x - ax, oy = obstacles[i].y - ay;
      float along = constrain((ox * dx + oy * dy) / length, 0.0f, 1.0f);
      ox -= dx * along;
      oy -= dy * along;
      if (ox * ox + oy * oy < room[i] * room[i]) return false;
    }
    return true;
  };
  for (int i = 0; i < OBSTACLES; i++) room[i] = max(1.0f, roomOf(obstacles[i]));
  x = y = 0;
  if (isFree(placeX, placeY, 0, 0)) return true;

  int corners = 2;
  px[0] = placeX;
  py[0] = placeY;
  px[1] = py[1] = 0;
  for (int i = 0; i < OBSTACLES; i++) {
    if (!obstacles[i].radius) continue;
    float far = max(room[i] + 6, room[i] * 1.09f);  // so that also between two points it stays out of the room
    for (int k = 0; k < AROUND; k++) {
      float a = k * 2 * PI / AROUND;
      px[corners] = obstacles[i].x + far * cosf(a);
      py[corners] = obstacles[i].y + far * sinf(a);
      if (isFree(px[corners], py[corners], px[corners], py[corners])) corners++;
    }
  }
  for (int i = 0; i < corners; i++) {
    road[i] = i ? INFINITY : 0;
    done[i] = false;
  }
  for (;;) {  // Dijkstra: always goes on from the nearest corner not looked at yet
    int here = -1;
    for (int i = 0; i < corners; i++)
      if (!done[i] && isfinite(road[i]) && (here < 0 || road[i] < road[here])) here = i;
    if (here < 0) return false;
    if (here == 1) break;
    done[here] = true;
    for (int i = 1; i < corners; i++) {
      float there = road[here] + hypotf(px[i] - px[here], py[i] - py[here]);
      if (done[i] || there >= road[i] || !isFree(px[here], py[here], px[i], py[i])) continue;
      road[i] = there;
      before[i] = here;
    }
  }
  int first = 1;
  while (before[first]) first = before[first];
  x = px[first];
  y = py[first];
  return true;
}

// GET /map: what changes seldom. The place comes with the news too, several times a second while it walks.
String mapJson() {
  char b[120];
  snprintf(b, sizeof b, "{\"x\":%.1f,\"y\":%.1f,\"direction\":%.0f,\"sure\":%s,\"start\":%u,\"map\":%u,\"obstacles\":[",
           placeX, placeY, placeDirection(), placeSure ? "true" : "false", startNumber, mapNumber);
  String s = b;
  s.reserve(2600);
  bool first = true;
  for (const Obstacle &o : obstacles) {
    if (!o.radius) continue;
    snprintf(b, sizeof b, "%s[%.0f,%.0f,%.0f]", first ? "" : ",", o.x, o.y, o.radius);
    s += b;
    first = false;
  }
  s += "],\"trail\":[";
  for (int i = 0; i < trailLength; i++) {
    int16_t *p = trail[(trailFirst + i) % TRAIL];
    snprintf(b, sizeof b, "%s[%d,%d]", i ? "," : "", p[0], p[1]);
    s += b;
  }
  s += "]}";
  return s;
}

// The end of the news for the phones: x | y | direction | sure | number of the start | number of the map.
String placeNews() {
  char b[80];
  snprintf(b, sizeof b, "|%.0f|%.0f|%.0f|%d|%u|%u", placeX, placeY, placeDirection(), placeSure, startNumber,
           mapNumber);
  return b;
}

// True if the page should know at once: the robot has moved on the map, or the map has changed.
bool placeChanged() {
  static float x = 0, y = 0, direction = 0;
  static unsigned number = 1;
  static bool sure = true;
  if (hypotf(placeX - x, placeY - y) < 1 && fabsf(wrapDegrees(placeDirection() - direction)) < 4 &&
      number == mapNumber && sure == placeSure)
    return false;
  x = placeX;
  y = placeY;
  direction = placeDirection();
  number = mapNumber;
  sure = placeSure;
  return true;
}
