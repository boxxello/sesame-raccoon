#pragma once
// Stand-in for the Arduino core and the libraries, just enough to run the real robot program on a PC: a clock that
// moves only when the program waits, eight motors that count what is written to them, and a list of things that happen
// at a given time (messages of a phone, web requests, the cable, the robot that falls).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <map>
#include <string>
#include <vector>
using std::isfinite;
using std::isnan;
using std::max;
using std::min;

// ---- The world around the robot
struct TimeUp {};

enum Where {
  PHONE,
  WEB,
  CABLE,
  WORLD
};  // where the program meets the event: ws.loop(), handleClient(), Serial, anywhere

struct Event {
  unsigned long at;
  Where where;
  int phone;
  std::function<void()> what;
};

struct World {
  unsigned long ms = 1000, end = ~0UL;
  float tilt = 0;      // degrees
  float bump = 0;      // g: a knock
  float rolled = 0;    // the same around a level axis: the vertical one does not feel it
  float carried = 0;   // degrees/s that the gyroscope feels when a hand moves it
  std::function<float()> turning;  // degrees/s when it turns on the floor; empty = it never turns
  // How much the nose and the right side are up now, radians.
  std::function<void(float &nose, float &side)> lean;
  bool mountedAcross = false;
  int front = 0;       // mm to what is ahead, for the distance sensor; 0 = there is no such sensor, -1 = it has gone silent
  bool frontIsL1X = false;  // which of the two models is on the wires
  int frontStatus = 0;      // what the L1X says of its reading: 0 = good, 4 = nothing in sight
  bool sensor = true;  // the MPU-6050 answers
  bool busStuck = false;  // a wire of the sensor or of the screen touches another one: every transfer waits its time out
  bool asleep = false, wakes = true;  // it answers only zeros; writing to it wakes it up
  bool gone[5] = {};   // phones that vanished without closing the connection
  unsigned long goneAt[5] = {};
  int writes = 0;  // writes to the motors
  unsigned long lastWrite = 0;
  float biggestStep = 0;  // largest movement asked in 15 ms, degrees
  float biggestJump = 0;  // the same between two writes, no matter how much time went by
  float wrongPulse = 0;   // largest error of the first pulse to a motor that comes on, degrees
  int wifiTries = 0;
  std::string cable, face;  // characters waiting on the cable, last text on the screen
  const uint8_t *picture = nullptr;  // last drawing on the screen
  std::string printed;      // what the robot wrote on the cable
  int restarts = 0;
  uint32_t dice = 0;        // what the random numbers of the chip give
  std::vector<Event> events;

  void pass(unsigned long time) {
    for (; time; time--) {
      if (++ms >= end) throw TimeUp();
      for (bool found = true; found;) {
        found = false;
        for (size_t i = 0; i < events.size(); i++)
          if (events[i].where == WORLD && events[i].at <= ms) {
            fire(i);
            found = true;
            break;
          }
      }
    }
  }

  void fire(size_t i) {
    auto what = events[i].what;
    events.erase(events.begin() + i);
    what();
  }

  // The first event that is due; at most one, like the real libraries.
  bool next(Where where, int phone = 0) {
    for (size_t i = 0; i < events.size(); i++)
      if (events[i].where == where && events[i].phone == phone && events[i].at <= ms) {
        fire(i);
        return true;
      }
    return false;
  }
};

inline World world;

// ---- Arduino core
#define PROGMEM
#define IRAM_ATTR
#define F(text) text
#define PI 3.1415926535897932384626433832795
#define constrain(v, low, high) ((v) < (low) ? (low) : (v) > (high) ? (high) : (v))
#define HEX 16
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(x)
#define portEXIT_CRITICAL(x)

enum { LOW, HIGH, INPUT, OUTPUT, INPUT_PULLUP, INPUT_PULLDOWN, OUTPUT_OPEN_DRAIN, ADC_6db };

typedef uint8_t byte;
typedef int esp_err_t, portMUX_TYPE, wifi_ps_type_t;

struct String : std::string {
  using std::string::string;

  String() {}

  String(const std::string &s) : std::string(s) {}

  String(const char *s) : std::string(s ? s : "") {}

  explicit String(int v, int base = 10) {
    char b[24];
    snprintf(b, sizeof b, base == 16 ? "%x" : "%d", v);
    assign(b);
  }

  explicit String(unsigned v) : std::string(std::to_string(v)) {}

  explicit String(long v) : std::string(std::to_string(v)) {}

  explicit String(unsigned long v) : std::string(std::to_string(v)) {}

  explicit String(double v, int digits = 2) {
    char b[64];
    snprintf(b, sizeof b, "%.*f", digits, v);
    assign(b);
  }

  template <class T>
  int indexOf(T what, int from = 0) const {
    size_t p = find(what, from);
    return p == npos ? -1 : (int)p;
  }

  String substring(int a, int b = 1 << 30) const { return a >= (int)size() ? String() : String(substr(a, b - a)); }

  bool startsWith(const char *s) const { return !rfind(s, 0); }

  bool endsWith(const char *s) const { return size() >= strlen(s) && !compare(size() - strlen(s), npos, s); }

  bool equalsIgnoreCase(const String &o) const { return !strcasecmp(c_str(), o.c_str()); }

  void toLowerCase() {
    for (char &c : *this) c = tolower(c);
  }

  long toInt() const { return atol(c_str()); }

  void trim() {
    while (size() && isspace(back())) pop_back();
    while (size() && isspace(front())) erase(0, 1);
  }

  void remove(int from) { erase(from); }
};

template <class T>
String operator+(const String &a, const T &b) {
  return (const std::string &)a + (const std::string &)String(b);
}

inline String operator+(const char *a, const String &b) {
  return std::string(a) + (const std::string &)b;
}

inline unsigned long millis() {
  return world.ms;
}

inline unsigned long micros() {
  return world.ms * 1000;
}

inline void delay(unsigned long ms) {
  world.pass(ms);
}

inline void yield() {
  world.pass(1);
}

inline void delayMicroseconds(int) {}

inline void randomSeed(long) {}

struct SHA256Builder {
  std::string text;
  void begin() { text.clear(); }
  void add(const String &t) { text += t; }
  void calculate() {}
  String toString() {  // straight from FIPS 180-4
    static const uint32_t K[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be,
        0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa,
        0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85,
        0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
        0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f,
        0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::string b = text + '\x80';
    while (b.size() % 64 != 56) b += '\0';
    for (int i = 7; i >= 0; i--) b += (char)((uint64_t)text.size() * 8 >> (8 * i));
    auto turn = [](uint32_t x, int n) { return x >> n | x << (32 - n); };
    for (size_t at = 0; at < b.size(); at += 64) {
      uint32_t w[64], v[8];
      for (int i = 0; i < 16; i++) w[i] = (uint8_t)b[at + 4 * i] << 24 | (uint8_t)b[at + 4 * i + 1] << 16 | (uint8_t)b[at + 4 * i + 2] << 8 | (uint8_t)b[at + 4 * i + 3];
      for (int i = 16; i < 64; i++)
        w[i] = w[i - 16] + (turn(w[i - 15], 7) ^ turn(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] + (turn(w[i - 2], 17) ^ turn(w[i - 2], 19) ^ w[i - 2] >> 10);
      memcpy(v, h, sizeof v);
      for (int i = 0; i < 64; i++) {
        uint32_t t = v[7] + (turn(v[4], 6) ^ turn(v[4], 11) ^ turn(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i];
        uint32_t u = (turn(v[0], 2) ^ turn(v[0], 13) ^ turn(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
        for (int j = 7; j; j--) v[j] = v[j - 1];
        v[4] += t, v[0] = t + u;
      }
      for (int i = 0; i < 8; i++) h[i] += v[i];
    }
    char out[65];
    for (int i = 0; i < 8; i++) snprintf(out + 8 * i, 9, "%08x", h[i]);
    return String(out);
  }
};

inline uint32_t esp_random() {
  return world.dice;
}

inline long random(long a, long b) {
  return a + rand() % (b - a);
}

inline void pinMode(int, int) {}

inline void digitalWrite(int, int) {}

inline int digitalRead(int) {
  return 1;
}

inline int analogReadMilliVolts(int) {
  return 0;
}

inline void analogSetAttenuation(int) {}

inline bool setCpuFrequencyMhz(int) {
  return true;
}

inline int getCpuFrequencyMhz() {
  return 240;
}

inline bool psramFound() {
  return false;
}

inline void *ps_malloc(size_t n) {
  return malloc(n);
}

inline int esp_reset_reason() {
  return 1;
}

struct IPAddress {
  std::string s = "0.0.0.0";

  int operator[](int i) const {
    int n[4];
    sscanf(s.c_str(), "%d.%d.%d.%d", n, n + 1, n + 2, n + 3);
    return n[i];
  }

  String toString() const { return s; }

  bool operator==(const IPAddress &o) const { return s == o.s; }
};

struct FakeSerial {
  void begin(int) {}

  void setTimeout(int) {}

  template <class T>
  void print(T text) {
    world.printed += String(text);
  }

  void println(IPAddress address) { println(address.toString()); }

  template <class T>
  void println(T text) {
    world.printed += String(text) + "\n";
  }

  void println() {}

  int available() {
    world.next(CABLE);
    return world.cable.size();
  }

  int peek() { return world.cable.empty() ? -1 : world.cable[0]; }

  int read() {
    int c = peek();
    if (c >= 0) world.cable.erase(0, 1);
    return c;
  }

  // Like the core: after 1 s without characters it returns what has arrived so far.
  String readStringUntil(char end) {
    String line;
    for (unsigned long last = world.ms; world.ms - last < 1000;) {
      if (!available()) {
        delay(1);
        continue;
      }
      last = world.ms;
      char c = read();
      if (c == end) break;
      line += c;
    }
    return line;
  }
};

inline FakeSerial Serial;

struct {
  void restart() { world.restarts++; }

  int getFreeHeap() { return 1; }
} inline ESP;

// ---- Motors, and the PWM of the board (ESP32Servo 3.0.9, core 4.0.0): eight channels, a motor gets the first free
// one. A channel that is given back keeps its last pulse, and a new pulse counts only from the next period.
struct Channel {
  bool used = false;
  int pulse = 0, next = 0;  // microseconds; 0 = none
  unsigned long since = 0;

  int now() { return world.ms / 20 == since / 20 ? pulse : next; }

  void set(int us) {
    pulse = now();
    next = us;
    since = world.ms;
  }
};

inline Channel channels[8];
inline bool wired[49];  // pins that get the pulses

inline void pinMatrixOutDetach(int pin, bool, bool) {
  wired[pin] = false;
}

struct Servo {
  int pin = -1, us = 1500, channel = -1, old = 0;  // old: pulse found in the channel
  unsigned long last = 0;

  void setPeriodHertz(int) {}

  void attach(int p, int, int) {
    if (pin >= 0) return;
    for (channel = 0; channels[channel].used;) channel++;
    pin = p;
    wired[pin] = channels[channel].used = true;
    old = channels[channel].now();
    channels[channel].pulse = channels[channel].next = old;
  }

  void release() {
    if (pin >= 0) channels[channel].set(0);
  }

  void detach() {
    if (pin < 0) return;
    Channel &c = channels[channel];
    c.pulse = c.next = c.now();  // its timer stops: a new value that was still waiting is lost
    wired[pin] = c.used = false;
    pin = -1;
  }

  bool attached() { return pin >= 0; }

  void write(int angle) { writeMicroseconds(500 + angle * 2000 / 180); }

  void writeMicroseconds(int value) {
    if (pin < 0) return;
    unsigned long wait = world.ms - last;
    float time = wait < 15 || wait > 200 ? 1 : wait / 15.0f;  // after a pause the whole step counts
    if (last) world.biggestStep = max(world.biggestStep, abs(value - us) * 0.09f / time);
    if (last) world.biggestJump = max(world.biggestJump, abs(value - us) * 0.09f);
    if (old) world.wrongPulse = max(world.wrongPulse, abs(value - old) * 0.09f);
    old = 0;
    channels[channel].set(value);
    us = value;
    last = world.lastWrite = world.ms;
    world.writes++;
  }
};

struct ESP32PWM {
  static void allocateTimer(int) {}
};

// ---- Balance sensor: gravity, and the hand that carries the robot
struct FakeWire {
  std::vector<uint8_t> bytes;
  size_t at = 0;
  int written = 0, timeOut = 50;

  void begin(int, int, int = 0) {}

  void end() {}

  void setTimeOut(int ms) { timeOut = ms; }

  void setClock(int) {}

  void beginTransmission(int) {}

  void write(int) { written++; }

  int endTransmission(bool = true) {
    if (world.busStuck) {
      written = 0;
      delay(timeOut);
      return 5;
    }
    if (written == 2 && world.wakes) world.asleep = false;
    written = 0;
    return world.sensor ? 0 : 2;
  }

  int requestFrom(int, int n) {
    if (!world.sensor) return 0;
    float r = world.tilt * PI / 180;
    bytes.clear();
    at = 0;
    int turn = world.turning ? world.turning() * 65.5f : 0;
    if (world.lean) {  // x towards the nose, y to the left: the body leans, and the gyroscope feels it
      static float nose, side;
      static unsigned long when;
      float wasNose = nose, wasSide = side, dt = (millis() - when) / 1000.0f;
      world.lean(nose, side);
      when = millis();
      bool jump = dt <= 0 || dt > 0.3f;
      float rollRate = jump ? 0 : (wasSide - side) / dt * 57.3f, pitchRate = jump ? 0 : (wasNose - nose) / dt * 57.3f;
      float ahead = sinf(nose), left = -sinf(side), zero = 2.5f;  // the gyroscope of the real one has an error too
      if (world.mountedAcross) {  // the sensor glued a quarter of a turn to the left: its x is on the left side
        std::swap(ahead, left);
        std::swap(rollRate, pitchRate);
        left = -left;
        pitchRate = -pitchRate;
      }
      for (int v : {(int)(ahead * 8192), (int)(left * 8192), (int)(cosf(nose) * cosf(side) * 8192), 0,
                    (int)((rollRate + zero) * 65.5f), (int)((pitchRate - zero) * 65.5f), 0}) {
        bytes.push_back(v >> 8);
        bytes.push_back(v);
      }
      return n;
    }
    for (int v : {(int)(sinf(r) * 8192 * (1 + world.bump)), 0, (int)(cosf(r) * 8192 * (1 + world.bump)), 0, (int)(world.carried * 65.5f), (int)(world.rolled * 65.5f), turn}) {
      if (world.asleep) v = 0;
      bytes.push_back(v >> 8);
      bytes.push_back(v);
    }
    return n;
  }

  int read() { return at < bytes.size() ? bytes[at++] : 0; }
};

inline FakeWire Wire;

// The distance sensor, one of two models: a reading every 33 ms of world.front.
struct VL53L0X {
  enum { SYSTEM_INTERRUPT_CLEAR = 0x0B, RESULT_INTERRUPT_STATUS = 0x13, RESULT_RANGE_STATUS = 0x14 };
  uint8_t last_status = 0;
  unsigned long taken = 0;
  void setBus(FakeWire *) {}
  void setTimeout(uint16_t) {}
  bool init() { return world.front > 0 && !world.frontIsL1X; }
  void startContinuous(uint32_t) {}
  uint8_t readReg(uint8_t) {
    last_status = world.busStuck ? 5 : 0;
    return world.front > 0 && world.ms - taken >= 33 ? 4 : 0;
  }
  uint16_t readReg16Bit(uint8_t) { return world.front; }
  void writeReg(uint8_t, uint8_t) { taken = world.ms; }
};

struct VL53L1X {
  enum DistanceMode { Short, Medium, Long, Unknown };
  enum RangeStatus : uint8_t {
    RangeValid = 0,
    SigmaFail = 1,
    SignalFail = 2,
    RangeValidMinRangeClipped = 3,
    OutOfBoundsFail = 4,
    RangeValidNoWrapCheckFail = 6,
    MinRangeFail = 13
  };
  struct {
    uint16_t range_mm;
    RangeStatus range_status;
  } ranging_data = {0, RangeValid};
  uint8_t last_status = 0;
  unsigned long taken = 0;
  bool running = false;
  void setBus(FakeWire *) {}
  void setTimeout(uint16_t) {}
  bool init() { return world.front > 0 && world.frontIsL1X; }
  bool setDistanceMode(DistanceMode mode) { return mode == Short; }
  bool setMeasurementTimingBudget(uint32_t us) { return us >= 20000; }
  void startContinuous(uint32_t) { running = true; }
  bool dataReady() {
    last_status = world.busStuck ? 5 : 0;
    return running && world.front > 0 && world.ms - taken >= 33;
  }
  uint16_t read(bool blocking) {
    if (blocking) delay(33);
    taken = world.ms;
    ranging_data = {(uint16_t)world.front, (RangeStatus)world.frontStatus};
    return world.front;
  }
};

// ---- Screen and eyes
enum { SSD1306_BLACK, SSD1306_WHITE, SSD1306_SWITCHCAPVCC, SSD1306_DISPLAYON, SSD1306_DISPLAYOFF, SSD1306_SETCONTRAST };

struct Adafruit_SSD1306 {
  uint8_t dots[1024];

  Adafruit_SSD1306(int, int, FakeWire *, int, int = 400000, int = 100000) {}

  bool begin(int, int, bool = true, bool = true) { return true; }

  void display() { delay(world.busStuck ? 12 * Wire.timeOut : 25); }  // 1024 bytes at 400 kHz, in 12 transfers

  void clearDisplay() { world.face = topLine = ""; }

  void print(const char *text) { world.face = topLine = text; }

  void print(const String &text) { world.face = topLine = text; }

  void print(int n) { world.face = std::to_string(n); }

  template <class T>
  void println(T) {}

  void drawBitmap(int, int, const uint8_t *drawing, int, int, int) { world.picture = drawing; }

  std::string topLine;  // the scrolling line, as long as it is in the memory of the screen

  void fillRect(int, int y, int, int, int) {
    if (!y) topLine = "";
  }

  void fillScreen(int) {}

  void fillCircle(int, int, int, int) {}

  void fillTriangle(int, int, int, int, int, int, int) {}

  void drawFastHLine(int, int, int, int) {}

  void setTextSize(int) {}

  void setTextColor(int) {}

  void setTextWrap(bool) {}

  void setCursor(int, int) {}

  void ssd1306_command(int) {}

  uint8_t *getBuffer() { return dots; }
};

enum { N = 1, E = 3, S = 5, W = 7, DEFAULT = 0, TIRED, ANGRY, HAPPY };

template <class Screen>
struct RoboEyes {
  Screen &screen;
  bool confused = false, laugh = false, confusedToggle = true, laughToggle = true;
  unsigned long last = 0;
  int wait = 50;

  RoboEyes(Screen &s) : screen(s) {}

  void begin(int, int, int) {}

  void setFramerate(int fps) { wait = 1000 / fps; }

  void update() {
    if (millis() - last < (unsigned long)wait) return;
    screen.display();
    last = millis();
  }

  void setWidth(int, int) {}

  void setHeight(int, int) {}

  void setBorderradius(int, int) {}

  void setSpacebetween(int) {}

  void setMood(int) {}

  void setPosition(int) {}

  void setIdleMode(bool, int, int) {}

  void setCuriosity(bool) {}

  void setSweat(bool) {}

  void setAutoblinker(bool, int, int) {}

  void setHFlicker(bool, int = 0) {}

  void setVFlicker(bool, int = 0) {}

  void open() {}

  void anim_laugh() {}

  void anim_confused() {}

  void blink(int, int) {}
};

// ---- Wi-Fi and memory
enum wl_status_t { WL_IDLE, WL_CONNECTED, WL_CONNECT_FAILED, WL_NO_SSID_AVAIL, WL_DISCONNECTED };

enum { WIFI_STA = 1, WIFI_AP, WIFI_AP_STA, WIFI_PS_NONE = 0, WIFI_PS_MIN_MODEM, WIFI_PS_MAX_MODEM, WIFI_AUTH_OPEN = 0 };

enum { WIFI_SCAN_RUNNING = -1 };

enum { WIFI_IF_STA, ESP_OK = 0 };

union wifi_config_t {
  struct {
    uint8_t ssid[32], password[64];  // a name of 32 letters has no zero at the end
  } sta;
};

struct FakeWifi {
  wl_status_t state = WL_DISCONNECTED;
  int sleep = 1, current = WIFI_AP;
  std::string network = "home", password = "secret password";  // the network it is connected to
  std::string ownPassword;
  std::string own = "?";   // name of the robot's own network; "" = on, but open and without a name
  bool routerSeen = true;  // false = the link has just gone

  wl_status_t status() { return state; }

  IPAddress localIP() { return {state == WL_CONNECTED ? "192.168.1.50" : "0.0.0.0"}; }

  IPAddress softAPIP() { return {"192.168.4.1"}; }

  int getMode() { return current; }

  // Turned on this way after softAPdisconnect(), the robot's own network has lost its name and its password.
  void mode(int m) {
    if (m & WIFI_AP && !(current & WIFI_AP)) own = "";
    current = m;
  }

  void setHostname(const char *) {}

  void begin(const char *, const char *) { world.wifiTries++; }

  void disconnect() {}

  wifi_config_t config() {
    wifi_config_t c = {};
    memcpy(c.sta.ssid, network.data(), min(network.size(), (size_t)32));
    memcpy(c.sta.password, password.data(), password.size());
    return c;
  }

  String SSID() { return (char *)config().sta.ssid; }  // like core 4.0.0

  String SSID(int) { return "near"; }

  uint8_t *BSSID() {
    static uint8_t b[6];
    return routerSeen ? b : nullptr;
  }

  int RSSI(int = 0) { return state == WL_CONNECTED ? -50 : 0; }

  int encryptionType(int) { return 1; }

  int channel() { return 1; }

  bool softAP(const char *name, const char *word) {
    ownPassword = word;
    own = name;
    current |= WIFI_AP;
    return true;
  }

  void softAPdisconnect(bool) { current &= ~WIFI_AP; }

  int softAPgetStationNum() { return 0; }

  int scanComplete() { return -2; }

  void scanNetworks(bool) {}

  void scanDelete() {}

  void persistent(bool) {}

  int getSleep() { return sleep; }

  void setSleep(int s) { sleep = s; }
};

inline FakeWifi WiFi;

inline int esp_wifi_get_config(int, wifi_config_t *c) {
  *c = WiFi.config();
  return ESP_OK;
}

struct DNSServer {
  void start(int, const char *, IPAddress) {}

  void stop() {}

  void processNextRequest() {}
};

struct {
  bool begin(const char *) { return true; }

  void end() {}

  void addService(const char *, const char *, int) {}
} inline MDNS;

struct Preferences {
  int writes = 0;
  bool full = false;  // nothing can be stored any more
  std::map<std::string, String> texts;
  std::map<std::string, int> numbers;

  void begin(const char *, bool) {}

  String getString(const char *k, const char *or_) { return texts.count(k) ? texts[k] : String(or_); }

  int getInt(const char *k, int or_) { return numbers.count(k) ? numbers[k] : or_; }

  float getFloat(const char *, float or_) { return or_; }

  int putInt(const char *k, int v) { return numbers[k] = v, ++writes, 4; }

  int putFloat(const char *, float) { return ++writes, 4; }

  int putString(const char *k, const String &s) {
    if (full) return 0;
    texts[k] = s;
    return ++writes, s.length();
  }
};

#define UPDATE_SIZE_UNKNOWN 0

inline int programsKept = 0;

inline int esp_ota_mark_app_valid_cancel_rollback() {
  return ++programsKept, 0;
}

struct {
  bool running = false;
  int chosen = 0;  // times the new program became the one to start

  bool begin(int) { return running ? false : running = true; }

  int write(uint8_t *, size_t n) { return running ? n : 0; }

  void abort() { running = false; }

  bool end(bool) {
    if (!running) return false;
    running = false;
    return ++chosen;
  }

  const char *errorString() { return ""; }
} inline Update;

struct wifi_csi_info_t {
  int8_t *buf;
  int len;
  uint8_t mac[6];

  struct {
    int rssi, channel;
  } rx_ctrl;

  bool first_word_invalid;
};

struct wifi_csi_config_t {
  bool lltf_en, htltf_en, stbc_htltf2_en, ltf_merge_en, channel_filter_en, manu_scale;
};

template <class T>
int esp_wifi_set_csi_config(T) {
  return 0;
}

template <class T>
int esp_wifi_set_csi_rx_cb(T, void *) {
  return 0;
}

inline int csiError = 0;

inline int esp_wifi_set_csi(bool on) {
  return on ? csiError : 0;
}

inline const char *esp_err_to_name(int) {
  return "";
}

// ---- Web server: one request at a time, inside handleClient()
enum { HTTP_GET, HTTP_POST, DIGEST_AUTH, UPLOAD_FILE_START, UPLOAD_FILE_WRITE, UPLOAD_FILE_END, UPLOAD_FILE_ABORTED };

struct HTTPUpload {
  int status;
  uint8_t *buf;
  size_t currentSize, totalSize;
};

struct FakeClient {
  IPAddress local, remote = {"192.168.1.7"};  // the robot's address the client has connected to, its own address
  bool cut = false;

  IPAddress localIP() { return local; }

  IPAddress remoteIP() { return remote; }

  void stop() { cut = true; }
};

typedef FakeClient NetworkClient;

struct WebServer {
  std::map<std::string, std::function<void()>> pages, uploads;
  std::map<std::string, String> values, headers, sent;  // arguments, headers of the request, headers of the answer
  HTTPUpload file;
  int code = 0, verb = HTTP_GET;
  std::string path = "/", text;  // of the request, of the answer
  String host;
  FakeClient browser;
  bool loggedIn = true;
  std::function<void()> whileSending;

  WebServer(int) {}

  void on(const char *path, std::function<void()> f) { pages[path] = f; }

  void on(const char *path, int, std::function<void()> f, std::function<void()> upload) {
    pages[path] = f;
    uploads[path] = upload;
  }

  void onNotFound(std::function<void()> f) { pages["*"] = f; }

  void collectHeaders(const char **, int) {}

  void begin() {}

  void handleClient() { world.next(WEB); }

  // "/cmd?pose=up": the code of the answer.
  int request(const std::string &url) {
    size_t q = url.find('?');
    values.clear();
    sent.clear();
    text = "";
    browser.cut = false;
    for (size_t a = q; a != std::string::npos;) {
      size_t eq = url.find('=', a), next = url.find('&', a + 1);
      values[url.substr(a + 1, eq - a - 1)] = url.substr(eq + 1, next == std::string::npos ? next : next - eq - 1);
      a = next;
    }
    path = url.substr(0, q);
    pages.at(pages.count(path) ? path : "*")();
    return code;
  }

  int args() { return values.size(); }

  bool hasArg(const char *n) { return values.count(n); }

  String arg(const char *n) { return hasArg(n) ? values[n] : String(); }

  String header(const char *n) { return headers.count(n) ? headers[n] : String(); }

  String hostHeader() { return host; }

  FakeClient &client() { return browser; }

  String uri() { return path; }

  int method() { return verb; }

  void sendHeader(const char *n, const String &v) { sent[n] = v; }

  void send(int c, const char *, const String &body) {
    code = c;
    text = body;
  }

  void send_P(int c, const char *, const char *body, size_t n = 0) {
    code = c;
    text = n ? std::string(body, n) : body;
  }

  void setContentLength(size_t) {}

  void sendContent(const char *body, size_t n) {
    text.append(body, n);
    if (whileSending) whileSending();
  }

  bool authenticate(const char *, const char *) { return loggedIn; }

  void requestAuthentication(int, const char *) { code = 401; }

  HTTPUpload &upload() { return file; }
};

// ---- WebSocket: one message per phone at each round; a vanished phone is dropped only if the heartbeat is on
enum WStype_t { WStype_CONNECTED, WStype_DISCONNECTED, WStype_TEXT };

#define WEBSOCKETS_SERVER_CLIENT_MAX 5

struct WebSocketsServer {
  FakeClient connections[WEBSOCKETS_SERVER_CLIENT_MAX];

  struct {
    uint8_t pongTimeoutCount;
    FakeClient *tcp;
  } _clients[WEBSOCKETS_SERVER_CLIENT_MAX];

  void (*handler)(uint8_t, WStype_t, uint8_t *, size_t) = nullptr;
  std::function<bool(String, String)> headerIsGood;
  std::string reply;  // last answer to one phone
  unsigned long dropAfter = 0;
  std::string news;  // last line sent to all the phones

  WebSocketsServer(int) {
    for (int i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++) _clients[i] = {0, &connections[i]};
  }

  void begin() {}

  void enableHeartbeat(unsigned long ping, unsigned long pong, int count) { dropAfter = ping + pong * count; }

  void onEvent(void (*f)(uint8_t, WStype_t, uint8_t *, size_t)) { handler = f; }

  void onValidateHttpHeader(std::function<bool(String, String)> f, const char **, size_t) { headerIsGood = f; }

  void loop() {
    for (int i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++) {
      if (world.gone[i] && dropAfter && millis() - world.goneAt[i] >= dropAfter) {
        world.gone[i] = false;
        handler(i, WStype_DISCONNECTED, nullptr, 0);
      }
      world.next(PHONE, i);
    }
  }

  int connectedClients() { return 1; }

  void sendTXT(uint8_t, const char *s) { reply = s; }

  void broadcastTXT(const String &s) { news = s; }
};
