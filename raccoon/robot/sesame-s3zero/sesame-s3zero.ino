// Based on firmware/sesame-firmware-main.ino of https://github.com/dorianborian/sesame-robot (version fe4a1aa).
// Original author: Dorian Todd, with the contributors of the project.
// Licence: Apache-2.0. The compiled program contains the RoboEyes library, so as a whole it is GPL-3.0-or-later.
// Changed in 2026 by boxxello: pins of the ESP32-S3-Zero, phone page with a joystick, smooth walk, balance sensor,
// raccoon faces, STOP that switches the motors off, saved home Wi-Fi, PIN, update without a cable.

#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Update.h>
#include <Preferences.h>
#include <SHA2Builder.h>
#include <esp_ota_ops.h>
#include <Wire.h>
#include <VL53L0X.h>
#include <VL53L1X.h>
#include <ESP32Servo.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "face-bitmaps.h"
#include "movement-sequences.h"
#include "captive-portal.h"
#include "wifi_waves.h"  // listening to Wi-Fi waves (experiment)
#include "raccoon.h"     // resting face, made by ../../faces/generator/make_raccoon.py

// --- Access Point Configuration ---
// This is the network the Robot will create
#define AP_SSID  "Sesame-Controller"
#define AP_PASS  "12345678" // Must be at least 8 characters

// --- Station Mode Configuration (Optional) ---
// Set these to connect to your home/office WiFi network
// Leave NETWORK_SSID empty to disable station mode
#define NETWORK_SSID ""  // Your WiFi network name
#define NETWORK_PASS ""  // Your WiFi password
#define ENABLE_NETWORK_MODE false  // Set to true to enable network connection attempts

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define OLED_I2C_ADDR 0x3C

// I2C Pins for Distro Board V3.2 (Current)
// (Also used on old revs: V3.1/V3.0 non-functional/experimental & V2 deprecated)
#define I2C_SDA 8
#define I2C_SCL 9

// I2C Pins for Distro Board V1 (Deprecated - Old Revision)
//#define I2C_SDA 21
//#define I2C_SCL 22

// I2C Pins for S2 Mini Board
//#define I2C_SDA 33
//#define I2C_SCL 35


// DNS Server for Captive Portal
DNSServer dnsServer;
const byte DNS_PORT = 53;

// 400 kHz during and after each picture, like the sensor: the speed of the bus never changes.
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET, 400000, 400000);
int language = 0;  // 0 Italian, 1 English: chosen on the page and saved
const char *tr(const char *it, const char *en) { return language ? en : it; }
WebServer server(80);

// Global state for animations
String currentCommand = "";
String currentFaceName = "default";
const unsigned char* const* currentFaceFrames = nullptr;
uint8_t currentFaceFrameCount = 0;
uint8_t currentFaceFrameIndex = 0;
unsigned long lastFaceFrameMs = 0;
int faceFps = 8;
FaceAnimMode currentFaceMode = FACE_ANIM_LOOP;
int8_t faceFrameDirection = 1;
bool faceAnimFinished = false;
int currentFaceFps = 0;
bool idleActive = false;
bool idleBlinkActive = false;
unsigned long nextIdleBlinkMs = 0;
uint8_t idleBlinkRepeatsLeft = 0;

// WiFi Info Scrolling
unsigned long lastInputTime = 0;
unsigned long lastOrderMs = 0;  // only orders: lastInputTime is also moved to show the network on the screen
bool firstInputReceived = false;
bool showingWifiInfo = false;
int wifiScrollPos = 0;
unsigned long lastWifiScrollMs = 0;
String wifiInfoText = "";

// Network Mode
bool networkConnected = false;
IPAddress networkIP;
String deviceHostname = "sesame-robot";
bool mdnsOk = false;

// --- Home Wi-Fi (our addition): the network and the update password live in the board's memory (NVS "sesame"),
// never here. They are written once over the cable with ../tools/setup_wifi.py. Without the cable, update with ../tools/update.py.
Preferences prefs;
String homeSsid = "", homePass = "";
unsigned long homeTryMs = 0;
String otaKey = "";
bool uploadOk = false;       // the file of this request arrived whole
bool uploadStarted = false;  // this request has already sent a file
// Raccoon: runs while the robot is still (faces rest, idle, default); movements keep the original faces.
bool raccoonOn = false;
float lastAngle[8] = {90, 90, 90, 90, 90, 90, 90, 90};
void attachServo(uint8_t ch);
uint8_t eyeMode = 0;   // active animated eyes (eyes.h); 0 = drawn faces
int raccoonStep = 0;
unsigned long raccoonMs = 0;
int scrollLoops = 0;

// Runtime WiFi provisioning (web UI) — the connect attempt runs as a state
// machine driven from loop() so HTTP handlers never block the captive portal.
enum WifiSetupState { WIFI_SETUP_IDLE, WIFI_SETUP_QUEUED, WIFI_SETUP_CONNECTING };
WifiSetupState wifiSetupState = WIFI_SETUP_IDLE;
String wifiSetupSsid = "";
String wifiSetupPass = "";
String wifiSetupError = "";          // result of the last finished attempt ("" = none/success)
unsigned long wifiSetupQueuedMs = 0;
unsigned long wifiSetupStartMs = 0;
bool wifiRestoreApOnly = false;      // drop the station iface again after an AP-only scan
const uint32_t WIFI_CONNECT_TIMEOUT_MS = 15000;
const uint32_t WIFI_SETUP_START_DELAY_MS = 300;  // let the HTTP response flush before the AP channel may hop

// Servo Pins for Distro Board
// ======================================================================
// Pin numbers are coorisponding to the ESP32 GPIO pins and may differ based on which board you use.
// If you are using a different board, please adjust the servoPins array accordingly.
// ======================================================================
Servo servos[8];
// Sesame Distro Board V3.2 Pinout (Current)
// (Also applies to old revs V3.1/V3.0 [non-functional/experimental] if you already own one)
// Order: R1, R2, L1, L2, R4, R3, L3, L4, like the original V3.2. Checked one by one on the real robot: all correct.
const int servoPins[8] = {4, 5, 6, 7, 10, 11, 12, 13};

// Sesame Distro Board V2 Pinout (Deprecated - Old Revision)
//const int servoPins[8] = {4, 5, 6, 7, 15, 16, 17, 18};

// Sesame Distro Board V1 Pinout (Deprecated - Old Revision)
//const int servoPins[8] = {15, 2, 23, 19, 4, 16, 17, 18};

// Lolin S2 Mini Pinout
//const int servoPins[8] = {1, 2, 4, 6, 8, 10, 13, 14};

// Subtrim values for each servo (offset in degrees)
int8_t servoSubtrim[8] = {0, 0, 0, 0, 0, 0, 0, 0};


// Animation constants
int frameDelay = 100;
int walkCycles = 10;
int motorCurrentDelay = 20; // ms delay between motor movements to prevent over-current

struct FaceEntry {
  const char* name;
  const unsigned char* const* frames;
  uint8_t maxFrames;
};

static const uint8_t MAX_FACE_FRAMES = 6;

#define MAKE_FACE_FRAMES(name) \
  const unsigned char* const face_##name##_frames[] = { \
    epd_bitmap_##name, epd_bitmap_##name##_1, epd_bitmap_##name##_2, \
    epd_bitmap_##name##_3, epd_bitmap_##name##_4, epd_bitmap_##name##_5 \
  };

#define X(name) MAKE_FACE_FRAMES(name)
FACE_LIST
#undef X
#undef MAKE_FACE_FRAMES

const FaceEntry faceEntries[] = {
#define X(name) { #name, face_##name##_frames, MAX_FACE_FRAMES },
  FACE_LIST
#undef X
  { "default", face_defualt_frames, MAX_FACE_FRAMES }
};

struct FaceFpsEntry {
  const char* name;
  uint8_t fps;
};

const FaceFpsEntry faceFpsEntries[] = {
  { "walk", 1 },
  { "rest", 1 },
  { "swim", 1 },
  { "dance", 1 },
  { "wave", 1 },
  { "point", 5 },
  { "stand", 1 },
  { "cute", 1 },
  { "pushup", 1 },
  { "freaky", 1 },
  { "bow", 1 },
  { "worm", 1 },
  { "shake", 1 },
  { "shrug", 1 },
  { "dead", 2 },
  { "crab", 1 },
  { "idle", 1 },
  { "idle_blink", 7 },
  { "default", 1 },
  // Conversational faces (manually controlled by Python - no auto-animation)
  { "happy", 1 },
  { "talk_happy", 1 },
  { "sad", 1 },
  { "talk_sad", 1 },
  { "angry", 1 },
  { "talk_angry", 1 },
  { "surprised", 1 },
  { "talk_surprised", 1 },
  { "sleepy", 1 },
  { "talk_sleepy", 1 },
  { "love", 1 },
  { "talk_love", 1 },
  { "excited", 1 },
  { "talk_excited", 1 },
  { "confused", 1 },
  { "talk_confused", 1 },
  { "thinking", 1 },
  { "talk_thinking", 1 },
};


// Prototypes
void setServoAngle(uint8_t channel, int angle);
void updateFaceBitmap(const unsigned char* bitmap);
void setFace(const String& faceName);
void setFaceMode(FaceAnimMode mode);
void setFaceWithMode(const String& faceName, FaceAnimMode mode);
void updateAnimatedFace();
void delayWithFace(unsigned long ms);
void glideTo(uint8_t ch, float angle);
void forgetGlides();
bool glide();
void enterIdle();
void exitIdle();
void updateIdleBlink();
int getFaceFpsForName(const String& faceName);
bool pressingCheck(String cmd, int ms);
void handleGetSettings();
void handleSetSettings();
void handleGetStatus();
void handleApiCommand();
void updateWifiInfoScroll();
void hideWifiInfo();
void recordInput();
void writeAngle(uint8_t ch, float ang);
float readAngle(uint8_t ch);
void startDrive();
void updateDrive();
bool runDriveCommand(const String &c);
extern unsigned stops;
extern String stopSent;
extern unsigned long lastDriveMs;
extern float driveX, driveY;
void walkFor(const char *cmd, unsigned long duration, float fx, float fy, int fixedMode);
void updateEyes();
bool themeRestFace(const String &n);
bool drawBoxerBackground();
void showHelp();
void endMove();
bool motorsOn();
void setScreenLight(int l, bool save);
void wakeUp();
extern int light;
extern float stepRate[];
bool isValidCommand(const String &c);
bool screenVisible();
// Original moves: when another order arrives the writes to the motors are blocked, then it goes back to standing slowly.
String activeMove = "";
bool moveInterrupted = false;
// STOP, falls and who is driving: the functions are in drive.h.
extern bool fallLock, gettingUp;
extern const int TAIL_PIN, PAN_PIN, GRIP_PIN;
bool isStanding(float margin = 50);
bool stopping = false;         // STOP or a fall: no more writes to the motors until the running move is back in loop()
bool moveRunning = false;      // loop() is inside a move
bool fromCable = false;        // it is only trying all the motors: they go straight there, one after the other
unsigned long lastPollMs = 0;  // last time the accepted move looked at the network, the cable and the sensor
unsigned long motionMs = 0;    // last order that moves the legs; 0 = none since power-on
void stopRobot();
void releaseRobot();
bool startMotion(int who);
bool startCommand(const String &c, int who);
void readSerial();

bool refuseIfBusy() {
  if (!moveRunning && currentCommand == "" && !motorsOn()) return false;
  server.send(409, "text/plain", "busy: make it sit down first");
  return true;
}
bool connectToWifi(const String& ssid, const String& pass, uint32_t timeoutMs = 10000);
void handleWifiScan();
void handleWifiConnect();
void handleWifiStatus();
void handleNotFound();
String jsonEscape(const String& s);
bool startMdns();
void announceNetwork(const String& ssid);
void setApOnlyInfoText();
void showWifiInfoNow();
void updateWifiSetup();
void finishWifiSetup(const String& err);
void joinHomeWifi();
void startOta();
void readHomeFromUsb();
void drawRaccoon();

void joinHomeWifi() {
  homeTryMs = millis();
  wifiSetupSsid = homeSsid;
  wifiSetupPass = homePass;
  wifiSetupError = "";
  wifiSetupQueuedMs = millis();
  wifiSetupState = WIFI_SETUP_QUEUED;
  wifiRestoreApOnly = false;
}

// Update without the cable: POST /update (one .bin file), user "sesame", digest authentication. Sent by
// ../tools/update.py; the PC does not need to open any port.
// The new program is chosen only when the whole request has arrived: any interruption leaves the old one.
// A program that arrives without the cable is on trial: the board goes back to the one before if it restarts, or is
// switched off, before keepProgram() has said that this one works.
extern "C" bool verifyRollbackLater() { return true; }
bool programKept = false;

// It works = a minute without a restart, and somebody can reach it to send another one.
void keepProgram() {
  if (programKept || millis() < 60000 || moveRunning || currentCommand != "") return;
  if (WiFi.status() != WL_CONNECTED && !WiFi.softAPgetStationNum()) return;
  programKept = true;
  esp_ota_mark_app_valid_cancel_rollback();
}

void startOta() {
  otaKey = prefs.getString("ota", "");
  if (otaKey.length() < 12) {
    Serial.println("wireless update off: no password saved");
    return;
  }
  server.on(
      "/update", HTTP_POST,
      []() {
        bool ok = uploadOk;
        uploadOk = false;
        uploadStarted = false;
        if (!server.authenticate("sesame", otaKey.c_str())) {
          if (ok) Update.abort();
          server.requestAuthentication(DIGEST_AUTH, "sesame");
          return;
        }
        ok = ok && Update.end(true);
        server.send(ok ? 200 : 500, "text/plain",
                    ok ? "updated, restarting"
                       : String("NOT updated (motors on or invalid file): ") + Update.errorString());
        if (ok) {
          delay(400);
          ESP.restart();
        }
      },
      []() {
        HTTPUpload &u = server.upload();
        static bool allowed = false;
        if (u.status == UPLOAD_FILE_START) {
          uploadOk = false;
          Update.abort();  // with two files, neither
          allowed = !uploadStarted && !moveRunning && currentCommand == "" && !motorsOn() &&
                    server.authenticate("sesame", otaKey.c_str());
          uploadStarted = true;
          if (!allowed) return;
          display.clearDisplay();
          display.setTextSize(1);
          display.setTextColor(SSD1306_WHITE);
          display.setCursor(18, 28);
          display.print(tr("Aggiornamento...", "Updating..."));
          display.display();
          allowed = Update.begin(UPDATE_SIZE_UNKNOWN);
        } else if (u.status == UPLOAD_FILE_ABORTED) {
          Update.abort();
          uploadOk = allowed = false;
          uploadStarted = false;
        } else if (!allowed)
          return;
        else if (u.status == UPLOAD_FILE_WRITE) {
          if (Update.write(u.buf, u.currentSize) != u.currentSize) {
            Update.abort();
            allowed = false;
          }
        } else if (u.status == UPLOAD_FILE_END) {
          uploadOk = u.totalSize > 4096;  // the Update library makes mistakes with a file of a few bytes
          if (!uploadOk) Update.abort();
        }
      });
  Serial.println("wireless update ready");
}

// putString() answers 0 both for an error and for an empty text: reading it again is the only sure way.
// The password of the robot's own network. The factory one is public: from the phone page the robot can be asked to make
// one of its own. It never travels, the robot writes it on its screen: whoever has the robot in front of them can read it.
String ownWifiPassword() {
  String own = prefs.getString("ap", "");
  return own.length() >= 8 ? own : String(AP_PASS);
}

String makePassword() {
  static const char LETTERS[] = "abcdefghjkmnpqrstuvwxyz23456789";  // without those that look the same: i l o 0 1
  String p;
  for (int i = 0; i < 10; i++) p += LETTERS[esp_random() % (sizeof LETTERS - 1)];
  return p;
}

bool saveText(const char *key, const String &text) {
  prefs.putString(key, text);
  return prefs.getString(key, "?") == text;
}

// Line from the cable: @home<TAB>network<TAB>password<TAB>update password. The values are never printed back.
// An empty Wi-Fi password is an open network. If the end of the line does not arrive nothing is saved.
void readHomeFromUsb() {
  String line;
  int c = 0;
  for (unsigned long t0 = millis(); c != '\n' && millis() - t0 < 2000;) {
    c = Serial.read();
    if (c < 0)
      delay(1);
    else if (c != '\n' && c != '\r' && line.length() < 200)  // the longest good line has 168 characters
      line += (char)c;
  }
  int t1 = line.indexOf('\t'), t2 = line.indexOf('\t', t1 + 1), t3 = line.indexOf('\t', t2 + 1);
  String network, password, key;
  if (c == '\n' && line.startsWith("@home\t") && t2 > 0 && t3 > 0) {
    network = line.substring(t1 + 1, t2);
    password = line.substring(t2 + 1, t3);
    key = line.substring(t3 + 1);
  }
  if (network.length() < 1 || network.length() > 32 || (password.length() && password.length() < 8) ||
      password.length() > 64 || key.length() < 12 || key.length() > 64 || key.indexOf('\t') >= 0) {
    Serial.println("invalid @home line");
    return;
  }
  bool ok = saveText("ssid", network) && saveText("pass", password) && saveText("ota", key);
  Serial.println(ok ? "home saved, restarting" : "home NOT saved");
  delay(200);
  if (ok) ESP.restart();
}

void drawRaccoon() {
  const FaceStep &q = RACCOON_SCENE[raccoonStep];
  display.clearDisplay();
  display.drawBitmap(q.x, q.y, RACCOON_FRAMES[q.f], 128, 64, SSD1306_WHITE);
  display.display();
}

extern const char drive_html[];

// Whether this is the robot: its address or its name, with the port if there is one. 81 is the WebSocket: Python
// programs write it in the Origin.
bool isOurHost(String host) {
  host.toLowerCase();
  if (host.endsWith(":80") || host.endsWith(":81")) host.remove(host.length() - 3);
  if (host == "0.0.0.0") return false;  // the address of a network that is off
  String name = deviceHostname;
  name.toLowerCase();
  return host == WiFi.localIP().toString() || host == WiFi.softAPIP().toString() || host == name ||
         host == name + ".local" || host == name + ".lan";
}

// The robot obeys only its own pages: a random website open on the phone must not be able to move it. from = Origin or
// Referer of the request.
bool isOurPage(const String &from) {
  if (!from.startsWith("http://")) return false;
  int end = from.indexOf('/', 7);
  return isOurHost(end < 0 ? from.substring(7) : from.substring(7, end));
}

// Without Origin and Referer only programs (Python, curl) get through, not browsers.
bool isOurRequest() {
  if (server.header("Origin").length()) return isOurPage(server.header("Origin"));
  if (server.header("Referer").length()) return isOurPage(server.header("Referer"));
  return !server.header("User-Agent").startsWith("Mozilla");
}

// The Wi-Fi the robot has joined. WiFi.SSID() of core 4.0.0 goes on into the password when the name has 32 letters.
String joinedNetwork() {
  wifi_config_t c;
  if (esp_wifi_get_config(WIFI_IF_STA, &c) != ESP_OK) return "";
  const char *name = (const char *)c.sta.ssid;
  return String(name, strnlen(name, sizeof c.sta.ssid));
}

// 4-digit PIN: not asked to whoever arrives through the saved home Wi-Fi, asked to everybody else, so also on the
// robot's own network while the robot is at home. The robot answers under both its addresses on both networks, so the
// address of the client counts too. The update password always works.
String pin, lastWrongKey;
uint8_t pinErrors = 0;
unsigned long lastErrorMs = 0;

bool pinNeeded(NetworkClient &client) {
  if (pin.length() != 4) return false;
  IPAddress from = client.remoteIP(), own = WiFi.softAPIP();
  if (from[0] == own[0] && from[1] == own[1] && from[2] == own[2]) return true;
  bool home = homeSsid.length() && WiFi.status() == WL_CONNECTED && client.localIP() == WiFi.localIP() &&
              joinedNetwork() == homeSsid;
  return !home;
}

// 5 errors: one minute of waiting for whoever gives a PIN.
bool tooManyErrors() {
  if (pinErrors && millis() - lastErrorMs > 60000) pinErrors = 0;
  return pinErrors >= 5;
}

// The main password never travels: the robot sends a number that it uses once, and the phone answers with the
// SHA-256 of "number:password".
bool provesMainPassword(const String &proof, const String &number) {
  if (otaKey.length() < 12 || !number.length()) return false;
  SHA256Builder sha;
  sha.begin();
  sha.add(number + ":" + otaKey);
  sha.calculate();
  return proof == sha.toString();
}

bool checkKey(const String &k) {
  if (tooManyErrors()) return false;
  if (k == pin) return true;
  // The same wrong key again is a phone that remembers an old PIN and sends it with every request: it is one error.
  if (k.length() && k != lastWrongKey) {
    lastWrongKey = k;
    pinErrors++;
    lastErrorMs = millis();
  }
  return false;
}

String pinFromCookie() {
  String c = "; " + server.header("Cookie") + ";";
  int a = c.indexOf("; pin=");
  return a < 0 ? String() : c.substring(a + 6, c.indexOf(';', a + 6));
}

// A route that changes something or moves the motors.
void onProtected(const char *path, void (*action)()) {
  server.on(path, [action]() {
    // STOP always works, from any page and without the PIN, if the request asks for nothing else.
    if (server.uri() == "/cmd" && server.hasArg("stop") && server.args() == 1)
      action();
    else if (!isOurRequest())
      server.send(403, "text/plain", "request from another page");
    else if (pinNeeded(server.client()) && !checkKey(pinFromCookie()))
      server.send(401, "text/plain", "PIN needed: enter it, or set a new one, on the main page");
    else
      action();
  });
}

const char NOT_NOW[] = "not now: it is stopping, or it has fallen and must be put upright";

// On the robot's own network every name leads here, and at home the router can add its own: under a name that is not
// the robot's the page would open but its commands would be refused. So it goes on to the address.
void sendPage(const char *html) {
  String host = server.hostHeader();
  if (host.length() && !isOurHost(host)) {
    String path = server.uri() == "/advanced" ? "/advanced" : "/";
    server.sendHeader("Location", "http://" + server.client().localIP().toString() + path);
    server.send(302, "text/plain", "");
  } else {
    server.sendHeader("Cache-Control", "no-store");  // or after an update the back key shows the old page
    server.send_P(200, "text/html; charset=utf-8", html);
  }
}

void handleRoot() {
  sendPage(drive_html);
}

void handleCommandWeb() {
  if (server.hasArg("stop")) {
    if (stopSent.length() && server.arg("stop") == stopSent) stopSent = "";  // already obeyed, see drive.h
    else stopRobot();
    recordInput();
    server.send(200, "text/plain", "OK");
    return;
  }
  if (server.hasArg("release")) {  // finger lifted from an arrow of the advanced page
    releaseRobot();
    recordInput();
    server.send(200, "text/plain", "OK");
    return;
  }
  // Arrow of an advanced page left open since before the update: if the lift is lost it would walk alone for 14 s.
  if (server.hasArg("go") && server.header("User-Agent").startsWith("Mozilla")) {
    server.send(409, "text/plain", "this page is old: close it and open it again");
    return;
  }
  // The page adds the number of STOPs that it knew, see drive.h.
  if (server.hasArg("stops") && server.arg("stops") != String(stops)) {
    server.send(409, "text/plain", "ordered before the last STOP: press it again");
    return;
  }
  // We send 200 OK immediately so the web browser doesn't hang waiting for animation to finish
  if ((server.hasArg("pose") && !isValidCommand(server.arg("pose"))) ||
      (server.hasArg("go") && !isValidCommand(server.arg("go")))) {
    server.send(400, "text/plain", "unknown command");
    return;
  }
  if (server.hasArg("pose") || server.hasArg("go")) {
    if (startCommand(server.arg(server.hasArg("pose") ? "pose" : "go"), -1)) server.send(200, "text/plain", "OK");
    else server.send(409, "text/plain", NOT_NOW);
  }
  else if (server.hasArg("motor") && server.hasArg("value")) {
    if (moveRunning || currentCommand != "") {
      server.send(409, "text/plain", "busy");
      return;
    }
    String value = server.arg("value");
    if (value.length() < 1 || value.length() > 3 || strspn(value.c_str(), "0123456789") != value.length()) {
      server.send(400, "text/plain", "Invalid motor or angle");
      return;
    }
    int motorNum = server.arg("motor").length() == 1 ? server.arg("motor").toInt() : 0;  // "1X" is not motor 1
    int servoIdx = servoNameToIndex(server.arg("motor"));
    int angle = value.toInt();
    if (motorNum >= 1 && motorNum <= 8) servoIdx = motorNum - 1; // Convert 1-based to 0-based index
    if (servoIdx == -1 || angle > 180) server.send(400, "text/plain", "Invalid motor or angle");
    // The sliders start in the middle: on a standing robot the first touch would send a leg there in one jump.
    else if (isStanding()) server.send(409, "text/plain", "make it sit down first");
    else if (!startMotion(-1)) server.send(409, "text/plain", NOT_NOW);
    else {
      writeAngle(servoIdx, angle);
      server.send(200, "text/plain", "OK");
    }
  }
  else {
    server.send(400, "text/plain", "Bad Args");
  }
}

void handleGetSettings() {
  String json = "{";
  json += "\"frameDelay\":" + String(frameDelay) + ",";
  json += "\"walkCycles\":" + String(walkCycles) + ",";
  json += "\"motorCurrentDelay\":" + String(motorCurrentDelay) + ",";
  json += "\"faceFps\":" + String(faceFps);
  json += "}";
  server.send(200, "application/json", json);
}

void handleSetSettings() {
  if (server.hasArg("frameDelay")) frameDelay = constrain(server.arg("frameDelay").toInt(), 10L, 1000L);
  if (server.hasArg("walkCycles")) walkCycles = constrain(server.arg("walkCycles").toInt(), 1L, 50L);
  if (server.hasArg("motorCurrentDelay"))
    motorCurrentDelay = constrain(server.arg("motorCurrentDelay").toInt(), 0L, 200L);
  stepRate[3] = constrain(140.0f / frameDelay, 0.3f, 3.2f);  // walks of the advanced page: 1.4 steps/s at 100 ms
  if (server.hasArg("faceFps")) faceFps = (int)constrain(server.arg("faceFps").toInt(), 1L, 30L);
  server.send(200, "text/plain", "OK");
}

// API endpoint for network clients to get robot status
void handleGetStatus() {
  String json = "{";
  json += "\"currentCommand\":\"" + currentCommand + "\",";
  json += "\"currentFace\":\"" + currentFaceName + "\",";
  json += "\"uptime_s\":" + String(millis() / 1000) + ",\"last_reset\":" + String((int)esp_reset_reason()) +
          ",\"free_memory\":" + String(ESP.getFreeHeap()) + ",";
  json += "\"networkConnected\":" + String(networkConnected ? "true" : "false") + ",";
  json += "\"own_network\":" + String((WiFi.getMode() & WIFI_AP) ? "true" : "false") + ",";
  json += "\"apIP\":\"" + WiFi.softAPIP().toString() + "\"";
  if (networkConnected) {
    json += ",\"networkIP\":\"" + networkIP.toString() + "\"";
  }
  json += "}";
  server.send(200, "application/json", json);
}

// GET /i2c: tests the wires of the screen (0x3C) and the balance sensor (0x68), does not move the motors. ?screen=1
// restarts the screen and lights it all up for 3 s.
String scanI2c(int sda, int scl) {
  String r = "";
  Wire.end();
  Wire.begin(sda, scl, 100000);
  Wire.setTimeOut(20);
  for (int a = 8; a < 120; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      if (r.length()) r += ",";
      r += "\"0x" + String(a, HEX) + "\"";
    }
  }
  return "[" + r + "]";
}

void testI2c() {
  if (refuseIfBusy()) return;  // blocks everything for seconds: never with the motors on
  String j = "{";
  Wire.end();
  pinMode(I2C_SDA, INPUT_PULLDOWN);
  pinMode(I2C_SCL, INPUT_PULLDOWN);
  delay(5);
  j += "\"sda_pulled_up\":" + String(digitalRead(I2C_SDA)) + ",\"scl_pulled_up\":" + String(digitalRead(I2C_SCL));
  pinMode(I2C_SDA, INPUT_PULLUP);
  pinMode(I2C_SCL, INPUT_PULLUP);
  delay(5);
  j += ",\"sda_free\":" + String(digitalRead(I2C_SDA)) + ",\"scl_free\":" + String(digitalRead(I2C_SCL));
  digitalWrite(I2C_SDA, LOW);
  pinMode(I2C_SDA, OUTPUT_OPEN_DRAIN);
  digitalWrite(I2C_SDA, LOW);
  delayMicroseconds(50);
  j += ",\"sda_low\":" + String(digitalRead(I2C_SDA)) + ",\"scl_with_sda_low\":" + String(digitalRead(I2C_SCL));
  pinMode(I2C_SDA, INPUT_PULLUP);
  delay(2);
  // SCL that stays high = touches 3V3.
  pinMode(I2C_SCL, OUTPUT_OPEN_DRAIN);
  digitalWrite(I2C_SCL, LOW);
  delayMicroseconds(50);
  j += ",\"scl_low\":" + String(digitalRead(I2C_SCL)) + ",\"sda_with_scl_low\":" + String(digitalRead(I2C_SDA));
  pinMode(I2C_SCL, INPUT_PULLUP);
  delay(2);
  pinMode(I2C_SDA, INPUT);
  pinMode(I2C_SCL, INPUT);
  j += ",\"mV_sda\":" + String(analogReadMilliVolts(I2C_SDA)) + ",\"mV_scl\":" + String(analogReadMilliVolts(I2C_SCL));
  j += ",\"swapped\":" + scanI2c(I2C_SCL, I2C_SDA);
  j += ",\"found\":" + scanI2c(I2C_SDA, I2C_SCL);
  Wire.beginTransmission(0x68);
  Wire.write(0x75);
  int whoAmI = -1;
  if (Wire.endTransmission(false) == 0 && Wire.requestFrom(0x68, 1) == 1) whoAmI = Wire.read();
  j += ",\"who_am_i\":" + String(whoAmI);
  Wire.setClock(400000);
  Wire.setTimeOut(10);
  if (server.hasArg("screen")) {
    wakeUp();
    bool ok = display.begin(SSD1306_SWITCHCAPVCC, OLED_I2C_ADDR, true, false);
    display.fillScreen(SSD1306_WHITE);
    display.display();
    delay(3000);
    setScreenLight(light, false);  // begin() has turned it on: back to the chosen brightness
    setFace("rest");
    j += ",\"screen_restarted\":" + String(ok ? "true" : "false");
  }
  server.send(200, "application/json", j + "}");
}

// API endpoint for network clients to send commands (JSON-based)
void handleApiCommand() {
  if (server.method() != HTTP_POST) {
    server.send(405, "application/json", "{\"error\":\"Method not allowed\"}");
    return;
  }
  
  String body = server.arg("plain");
  
  Serial.println("API Command received:");
  Serial.println(body);
  
  // Check for face-only command (no movement)
  int faceOnlyStart = body.indexOf("\"face\":\"");
  if (faceOnlyStart == -1) {
    faceOnlyStart = body.indexOf("\"face\": \"");
  }
  
  // If we have a face but no command field, it's face-only
  bool faceOnly = (faceOnlyStart > 0 && body.indexOf("\"command\":") == -1 && body.indexOf("\"command\": ") == -1);
  
  String command = "";
  String face = "";
  
  // Parse face
  if (faceOnlyStart > 0) {
    faceOnlyStart = body.indexOf("\"", faceOnlyStart + 6) + 1;
    int faceEnd = body.indexOf("\"", faceOnlyStart);
    if (faceEnd > faceOnlyStart) {
      face = body.substring(faceOnlyStart, faceEnd);
      Serial.print("Parsed face: ");
      Serial.println(face);
    }
  }
  
  // Parse command (if not face-only)
  if (!faceOnly) {
    int cmdStart = body.indexOf("\"command\":\"");
    if (cmdStart == -1) {
      cmdStart = body.indexOf("\"command\": \"");
    }
    
    if (cmdStart == -1) {
      Serial.println("Error: command field not found");
      server.send(400, "application/json", "{\"error\":\"Missing command field\"}");
      return;
    }
    
    cmdStart = body.indexOf("\"", cmdStart + 10) + 1;
    int cmdEnd = body.indexOf("\"", cmdStart);
    
    if (cmdEnd <= cmdStart) {
      Serial.println("Error: invalid command format");
      server.send(400, "application/json", "{\"error\":\"Invalid command format\"}");
      return;
    }
    
    command = body.substring(cmdStart, cmdEnd);
    Serial.print("Parsed command: ");
    Serial.println(command);
  }
  
  // Set face if provided
  if (face.length() > 0) {
    wakeUp();
    recordInput();
    exitIdle();
    setFace(face);
  }
  
  // If face-only, just acknowledge
  if (faceOnly) {
    recordInput();
    server.send(200, "application/json", "{\"status\":\"ok\",\"message\":\"Face updated\"}");
    return;
  }
  
  // Execute command
  if (command == "stop") {
    stopRobot();
    recordInput();
    server.send(200, "application/json", "{\"status\":\"ok\",\"message\":\"Command stopped\"}");
  } else if (!isValidCommand(command)) server.send(400, "application/json", "{\"error\":\"unknown command\"}");
  else if (!startCommand(command, -1)) {
    server.send(409, "application/json", "{\"error\":\"" + String(NOT_NOW) + "\"}");
  } else {
    server.send(200, "application/json", "{\"status\":\"ok\",\"message\":\"Command executed\"}");
  }
}

// Escape a string for embedding in a JSON string literal. Handles backslash,
// double-quote, and control characters (SSIDs are arbitrary octets — a nearby
// network with a newline in its name must not break the whole response).
String jsonEscape(const String& s) {
  String out;
  out.reserve(s.length() + 8);
  for (unsigned int i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '\\') out += "\\\\";
    else if (c == '"') out += "\\\"";
    else if ((uint8_t)c < 0x20) {
      char buf[8];
      snprintf(buf, sizeof(buf), "\\u%04x", (uint8_t)c);
      out += buf;
    } else out += c;
  }
  return out;
}

// Start (or restart, after MDNS.end()) the mDNS responder. Tracks the result
// in mdnsOk so the API can avoid advertising a .local name that won't resolve.
bool startMdns() {
  mdnsOk = MDNS.begin(deviceHostname.c_str());
  if (mdnsOk) {
    MDNS.addService("http", "tcp", 80);
    Serial.println("mDNS responder started: http://" + deviceHostname + ".local");
  } else {
    Serial.println("Error setting up mDNS responder!");
  }
  return mdnsOk;
}

// Post-join side effects shared by the boot path and the web provisioning
// path: re-announce mDNS on the new station interface and rebuild the OLED
// scroll text for the joined network.
void announceNetwork(const String& ssid) {
  MDNS.end();
  startMdns();
  wifiInfoText = String(tr("Rete ", "Network ")) + ssid + "  http://" + networkIP.toString() + "   ";
}

// OLED scroll text for AP-only operation (no station connection).
void setApOnlyInfoText() {
  wifiInfoText = "Connect to WiFi: " + String(AP_SSID) + "  |  Pass: " + ownWifiPassword() +
                 "  |  IP: " + WiFi.softAPIP().toString() + "  |  Captive Portal will auto-open!  |  ";
}

// Force the WiFi info scroll back on, even if the user has already driven the
// robot (recordInput() normally suppresses it permanently). Used after web
// provisioning so the new address is actually visible on the OLED.
void showWifiInfoNow() {
  firstInputReceived = false;
  lastInputTime = millis() - 30000;  // make the idle check pass immediately
  hideWifiInfo();           // let updateWifiInfoScroll re-init scroll state
}

// true = a password of its own, false = back to the factory one. It counts from the next power-on.
bool changeOwnPassword(bool own) {
  if (!saveText("ap", own ? makePassword() : String())) return false;
  wifiInfoText = String(tr("Dalla prossima accensione  ", "From the next power-on  ")) + AP_SSID + "  |  Pass: " + ownWifiPassword() + "   ";
  showWifiInfoNow();
  return true;
}

// Blocking connect for the BOOT path only (the web server isn't running yet,
// so waiting here is harmless). Keeps the SoftAP alive via WIFI_AP_STA.
// Fast-fails on terminal states (wrong password / SSID not found) and stops
// background retries on failure. The web path uses updateWifiSetup() instead.
bool connectToWifi(const String& ssid, const String& pass, uint32_t timeoutMs) {
  if (ssid.length() == 0) return false;

  Serial.println("Connecting to WiFi network: " + ssid);
  WiFi.mode(WIFI_AP_STA);                 // keep AP up alongside station
  WiFi.setHostname(deviceHostname.c_str());
  WiFi.begin(ssid.c_str(), pass.c_str());

  unsigned long start = millis();
  while ((millis() - start) < timeoutMs) {
    wl_status_t st = WiFi.status();
    if (st == WL_CONNECTED) break;
    // Terminal states — waiting longer won't help.
    if ((millis() - start) > 1000 && (st == WL_CONNECT_FAILED || st == WL_NO_SSID_AVAIL)) break;
    delay(250);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi connect failed.");
    WiFi.disconnect();  // stop the driver retrying bad credentials in the background
    return false;
  }

  networkConnected = true;
  networkIP = WiFi.localIP();
  Serial.print("Connected! IP: ");
  Serial.println(networkIP);
  return true;
}

// Finish a web-initiated connect attempt (success or failure).
void finishWifiSetup(const String& err) {
  wifiSetupError = err;
  wifiSetupPass = "";  // don't keep the password in RAM longer than needed
  wifiSetupState = WIFI_SETUP_IDLE;
}

// Drives the non-blocking web connect from loop(). Also acts as a watchdog
// that keeps the cached networkConnected/networkIP honest if the router
// drops (or restores) the station link later.
bool apOn = true;
void updateWifiSetup() {
  if (wifiSetupState == WIFI_SETUP_IDLE) {
    static unsigned long lastCheckMs = 0;
    if (millis() - lastCheckMs >= 5000) {
      lastCheckMs = millis();
      bool live = (WiFi.status() == WL_CONNECTED);
      if (live != networkConnected) {
        networkConnected = live;
        if (live) {
          networkIP = WiFi.localIP();
          announceNetwork(joinedNetwork());
        } else {
          Serial.println("Station link lost.");
        }
      }
      static unsigned long homeSince = 0;
      if (!live)
        homeSince = 0;
      else if (!homeSince)
        homeSince = millis();
      // Home network lost: turns its own back on.
      if (!live && !apOn) {
        WiFi.mode(WIFI_AP_STA);
        WiFi.softAP(AP_SSID, ownWifiPassword().c_str());
        dnsServer.start(DNS_PORT, "*", WiFi.softAPIP());
        apOn = true;
        setApOnlyInfoText();
      }
      // At home for a minute: turns its own off (it uses power, keeps the radio awake and has an easy password).
      else if (live && apOn && millis() - homeSince > 60000 && WiFi.softAPgetStationNum() == 0) {
        dnsServer.stop();
        WiFi.softAPdisconnect(true);
        apOn = false;
      }
      if (!live && homeSsid.length() > 0 && millis() - homeTryMs > 60000 && WiFi.softAPgetStationNum() == 0)
        joinHomeWifi();
    }
    return;
  }

  if (wifiSetupState == WIFI_SETUP_QUEUED) {
    // Wait for the HTTP response to reach the client: joining a router on
    // another channel drags the SoftAP with it and deauths AP clients.
    if (millis() - wifiSetupQueuedMs < WIFI_SETUP_START_DELAY_MS) return;
    Serial.println("Connecting to WiFi network: " + wifiSetupSsid);
    // With its own network off, WIFI_AP_STA would turn it on again without name and password.
    WiFi.mode(apOn ? WIFI_AP_STA : WIFI_STA);
    WiFi.setHostname(deviceHostname.c_str());
    WiFi.begin(wifiSetupSsid.c_str(), wifiSetupPass.c_str());
    wifiSetupStartMs = millis();
    wifiSetupState = WIFI_SETUP_CONNECTING;
    return;
  }

  // WIFI_SETUP_CONNECTING
  wl_status_t st = WiFi.status();
  if (st == WL_CONNECTED) {
    networkConnected = true;
    networkIP = WiFi.localIP();
    Serial.println("Connected! IP: " + networkIP.toString());
    announceNetwork(wifiSetupSsid);
    showWifiInfoNow();
    finishWifiSetup("");
    return;
  }
  // Grace period before trusting terminal states: right after WiFi.begin()
  // the status can still reflect the previous attempt.
  bool terminal = (millis() - wifiSetupStartMs > 1000) &&
                  (st == WL_CONNECT_FAILED || st == WL_NO_SSID_AVAIL);
  if (terminal || (millis() - wifiSetupStartMs) >= WIFI_CONNECT_TIMEOUT_MS) {
    String err = (st == WL_NO_SSID_AVAIL)  ? "Network not found"
               : (st == WL_CONNECT_FAILED) ? "Wrong password or connection rejected"
                                           : "Connection timed out";
    Serial.println("WiFi connect failed: " + err);
    WiFi.disconnect();        // cancel the attempt; stop background retries
    networkConnected = false; // WiFi.begin() already tore down any previous link
    setApOnlyInfoText();      // OLED must not keep advertising a dead network IP
    finishWifiSetup(err);
  }
}

// GET /api/wifi/scan -> {"scanning":true} while the async scan runs, then a
// JSON array of nearby networks (raw; the UI dedups/sorts). Async keeps the
// captive portal responsive — the blocking scan stalls loop() for 2-4s.
void handleWifiScan() {
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) {
    server.send(200, "application/json", "{\"scanning\":true}");
    return;
  }
  if (n < 0) {  // no scan results yet -> start one (unless a connect is mid-flight)
    if (wifiSetupState != WIFI_SETUP_IDLE) {
      server.send(200, "application/json", "{\"scanning\":true}");
      return;
    }
    if (WiFi.getMode() == WIFI_AP) {
      WiFi.mode(WIFI_AP_STA);   // station iface must be up to scan
      wifiRestoreApOnly = true; // drop it again once the scan is done
    }
    WiFi.scanNetworks(true /*async*/);
    server.send(200, "application/json", "{\"scanning\":true}");
    return;
  }

  String json = "[";
  json.reserve(n * 64 + 2);
  for (int i = 0; i < n; i++) {
    if (i > 0) json += ",";
    json += "{\"ssid\":\"" + jsonEscape(WiFi.SSID(i)) + "\",";
    json += "\"rssi\":" + String(WiFi.RSSI(i)) + ",";
    json += "\"secure\":" + String(WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "false" : "true") + "}";
  }
  json += "]";
  WiFi.scanDelete();
  // Restore the deliberate AP-only fallback if the scan was the only reason
  // the station interface came up.
  if (wifiRestoreApOnly && wifiSetupState == WIFI_SETUP_IDLE && WiFi.status() != WL_CONNECTED) {
    WiFi.mode(WIFI_AP);
  }
  wifiRestoreApOnly = false;
  server.send(200, "application/json", json);
}

// POST /api/wifi/connect (form: ssid, password) -> {"success":true,"pending":true}.
// The attempt itself runs from loop() (updateWifiSetup) so this handler never
// blocks; the UI polls /api/wifi/status for the outcome.
void handleWifiConnect() {
  if (server.method() != HTTP_POST) {
    server.send(405, "application/json", "{\"success\":false,\"error\":\"Method not allowed\"}");
    return;
  }
  String ssid = server.arg("ssid");
  if (ssid.length() > 32 || server.arg("password").length() > 64) {  // the core drops the link first, then refuses
    server.send(400, "application/json", "{\"success\":false,\"error\":\"Network name or password too long\"}");
    return;
  }
  if (ssid.length() == 0) {
    server.send(400, "application/json", "{\"success\":false,\"error\":\"SSID required\"}");
    return;
  }
  if (wifiSetupState != WIFI_SETUP_IDLE) {
    server.send(409, "application/json", "{\"success\":false,\"error\":\"Connection attempt already in progress\"}");
    return;
  }

  wifiSetupSsid = ssid;
  wifiSetupPass = server.arg("password");
  wifiSetupError = "";
  wifiSetupQueuedMs = millis();
  wifiSetupState = WIFI_SETUP_QUEUED;
  wifiRestoreApOnly = false;  // an explicit connect supersedes scan cleanup
  server.send(200, "application/json", "{\"success\":true,\"pending\":true}");
}

// GET /api/wifi/status -> station state for the Settings panel, including
// in-progress attempts and the last error so the UI can poll for the result.
void handleWifiStatus() {
  bool connected = (WiFi.status() == WL_CONNECTED);
  String json = "{\"connected\":" + String(connected ? "true" : "false");
  json += ",\"connecting\":" + String(wifiSetupState != WIFI_SETUP_IDLE ? "true" : "false");
  if (wifiSetupError.length() > 0) {
    json += ",\"lastError\":\"" + jsonEscape(wifiSetupError) + "\"";
  }
  if (connected) {
    json += ",\"ssid\":\"" + jsonEscape(joinedNetwork()) + "\"";
    json += ",\"ip\":\"" + WiFi.localIP().toString() + "\"";
    json += ",\"host\":\"" + deviceHostname + ".local\"";
    json += ",\"mdns\":" + String(mdnsOk ? "true" : "false");
    json += ",\"rssi\":" + String(WiFi.RSSI());
  }
  json += "}";
  server.send(200, "application/json", json);
}

// Unmatched routes: JSON 404 for API paths (a typo'd /api/* URL must not get
// 200 + portal HTML), captive-portal redirect for everything else.
void handleNotFound() {
  if (server.uri().startsWith("/api/")) {
    server.send(404, "application/json", "{\"error\":\"Not found\"}");
    return;
  }
  handleRoot();
}

void setup() {
  // A restart of the program (home Wi-Fi saved, update, crash) does not stop the PWM: the legs would stay powered while
  // this program believes that they are off, and STOP would do nothing.
  for (int p : servoPins) pinMatrixOutDetach(p, false, false);
  for (int p : {TAIL_PIN, PAN_PIN, GRIP_PIN}) {  // low at once: PAN_PIN on 43 would go on with what the UART writes
    pinMatrixOutDetach(p, false, false);
    pinMode(p, OUTPUT);
    digitalWrite(p, LOW);
  }
  Serial.begin(115200);
  randomSeed(micros());
  
  // I2C Init for ESP32
  Wire.begin(I2C_SDA, I2C_SCL, 400000);
  Wire.setTimeOut(10);  // the longest transfer takes 3 ms: a wire that has come off must not hold up a STOP

  // OLED Init
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_I2C_ADDR)) {
    Serial.println(F("SSD1306 allocation failed."));
    while (1);
  }
  
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0,0);
  display.println(F("Setting up WiFi..."));
  display.display();

  // --- WIFI CONFIGURATION ---
  // Don't write credentials to NVS flash: runtime WiFi setup is session-only
  // (see firmware/README.md), and passwords shouldn't persist silently.
  WiFi.persistent(false);

  // Try to connect to network first if configured
  if (ENABLE_NETWORK_MODE && String(NETWORK_SSID).length() > 0) {
    if (!connectToWifi(NETWORK_SSID, NETWORK_PASS)) {
      Serial.println("Failed to connect to network. Running in AP-only mode.");
      WiFi.mode(WIFI_AP); // Fall back to AP-only
    }
  } else {
    WiFi.mode(WIFI_AP);
    Serial.println("Network mode disabled. Running in AP-only mode.");
  }
  
  // --- ACCESS POINT CONFIGURATION ---
  prefs.begin("sesame", false);
  WiFi.softAP(AP_SSID, ownWifiPassword().c_str());
  IPAddress myIP = WiFi.softAPIP();
  
  Serial.print("AP Created. IP: ");
  Serial.println(myIP);

  // Build WiFi info text for scrolling + start mDNS responder
  if (networkConnected) {
    announceNetwork(NETWORK_SSID);
  } else {
    setApOnlyInfoText();
    startMdns();
  }

  // Initialize input tracking
  lastInputTime = millis();
  firstInputReceived = false;
  hideWifiInfo();

  // Start DNS Server for Captive Portal
  // This redirects ALL domain requests to the ESP32's IP
  dnsServer.start(DNS_PORT, "*", myIP);

  homeSsid = prefs.getString("ssid", "");
  homePass = prefs.getString("pass", "");
  if (homeSsid.length() > 0) joinHomeWifi();

  // Web Server Routes
  static const char *HEADERS[] = {"Origin", "Referer", "User-Agent", "Cookie"};
  server.collectHeaders(HEADERS, 4);
  server.on("/", handleRoot);
  onProtected("/cmd", handleCommandWeb);
  server.on("/getSettings", handleGetSettings);
  onProtected("/setSettings", handleSetSettings);
  
  // API endpoints for network communication
  server.on("/api/status", handleGetStatus);
  onProtected("/i2c", testI2c);
  startDrive();
  onProtected("/waves", []() {
    if ((server.hasArg("off") && !server.hasArg("on")) || !refuseIfBusy()) wavesRoute(server);
  });
  onProtected("/api/command", handleApiCommand);

  // WiFi provisioning endpoints (runtime network setup from the web UI)
  onProtected("/api/wifi/scan", handleWifiScan);
  onProtected("/api/wifi/connect", handleWifiConnect);
  server.on("/api/wifi/status", handleWifiStatus);
  
  // Catch-all route for captive portal
  // This ensures any URL redirects to the controller page
  // (except /api/* paths, which get a JSON 404 — see handleNotFound)
  server.onNotFound(handleNotFound);
  
  server.begin();

  startOta();

  // PWM Init
  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  ESP32PWM::allocateTimer(2);
  ESP32PWM::allocateTimer(3);
  
  for (int i = 0; i < 8; i++) {
    servos[i].setPeriodHertz(50);
    // They attach at the first command (attachServo): on but still, they draw nothing.
    // Miuzei MG90S: 0-180 degrees = 500-2500 us. The original has 732-2929, which ESP32Servo 3.0.9 cuts to 2500 anyway.
  }
  delay(10);
  
  // Show rest face on startup without moving motors
  setFace("rest");
  
  Serial.println(F("HTTP server & Captive Portal started."));
  lastPollMs = millis();
}

void loop() {
  if (stopping) {  // the stopped move is back here: new orders are accepted again
    stopping = false;
    if (fallLock) showHelp();
    else enterIdle();
  }
  // Process DNS requests for captive portal
  dnsServer.processNextRequest();

  server.handleClient();
  updateDrive();
  // Never with the motors on: it can wait 2 s for the end of the line, and then it restarts. readSerial() refuses it.
  if (Serial.available() && Serial.peek() == '@' && !motorsOn() && currentCommand == "") readHomeFromUsb();
  updateAnimatedFace();
  updateIdleBlink();
  updateWifiInfoScroll();

  if (currentCommand != "") {
    String cmd = currentCommand;
    moveRunning = true;
    moveInterrupted = false;  // a STOP during a motor moved from the cable sets it too
    forgetGlides();
    lastPollMs = millis();
    if (cmd != "dance" && cmd != "rest" && cmd != "stand") activeMove = cmd;
    if (runDriveCommand(cmd)) moveInterrupted = false;
    else if (cmd == "forward") walkFor("forward", 14000, 0, 1, 3);
    else if (cmd == "backward") walkFor("backward", 14000, 0, -1, 3);
    else if (cmd == "left") walkFor("left", 14000, -1, 0, 3);
    else if (cmd == "right") walkFor("right", 14000, 1, 0, 3);
    else if (cmd == "rest") { runRestPose(); if (currentCommand == "rest") currentCommand = ""; }
    else if (cmd == "stand") { runStandPose(1); if (currentCommand == "stand") currentCommand = ""; }
    else if (cmd == "wave") runWavePose();
    else if (cmd == "dance") runDancePose();
    else if (cmd == "swim") runSwimPose();
    else if (cmd == "point") runPointPose();
    else if (cmd == "pushup") runPushupPose();
    else if (cmd == "bow") runBowPose();
    else if (cmd == "cute") runCutePose();
    else if (cmd == "freaky") runFreakyPose();
    else if (cmd == "worm") runWormPose();
    else if (cmd == "shake") runShakePose();
    else if (cmd == "shrug") runShrugPose();
    else if (cmd == "dead") runDeadPose();
    else if (cmd == "crab") runCrabPose();
    else currentCommand = "";
    activeMove = "";
    forgetGlides();
    if (moveInterrupted) {
      moveInterrupted = false;
      endMove();
    }
    moveRunning = false;
  }

  readSerial();
}

// Serial CLI for debugging (can be used to diagnose servo position issues and wiring)
// It is read during the moves too: then only "stop" (or "s") counts.
void readSerial() {
  if (Serial.available()) {
    static char command_buffer[32];
    static byte buffer_pos = 0;
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (buffer_pos > 0) {
        command_buffer[buffer_pos] = '\0';
        int motorNum, angle;
        recordInput();
        if (strcmp(command_buffer, "stop") == 0 || strcmp(command_buffer, "s") == 0) stopRobot();
        else if (moveRunning || command_buffer[0] == '@') Serial.println("busy: send stop first");
        else if(strcmp(command_buffer, "run walk") == 0 || strcmp(command_buffer, "rn wf") == 0) startCommand("forward", -1);
        else if(strcmp(command_buffer, "rn wb") == 0) startCommand("backward", -1);
        else if(strcmp(command_buffer, "rn tl") == 0) startCommand("left", -1);
        else if(strcmp(command_buffer, "rn tr") == 0) startCommand("right", -1);
        else if(strcmp(command_buffer, "run rest") == 0 || strcmp(command_buffer, "rn rs") == 0) startCommand("rest", -1);
        else if(strcmp(command_buffer, "run stand") == 0 || strcmp(command_buffer, "rn st") == 0) startCommand("stand", -1);
        else if(strcmp(command_buffer, "rn wv") == 0) startCommand("wave", -1);
        else if(strcmp(command_buffer, "rn dn") == 0) startCommand("dance", -1);
        else if(strcmp(command_buffer, "rn sw") == 0) startCommand("swim", -1);
        else if(strcmp(command_buffer, "rn pt") == 0) startCommand("point", -1);
        else if(strcmp(command_buffer, "rn pu") == 0) startCommand("pushup", -1);
        else if(strcmp(command_buffer, "rn bw") == 0) startCommand("bow", -1);
        else if(strcmp(command_buffer, "rn ct") == 0) startCommand("cute", -1);
        else if(strcmp(command_buffer, "rn fk") == 0) startCommand("freaky", -1);
        else if(strcmp(command_buffer, "rn wm") == 0) startCommand("worm", -1);
        else if(strcmp(command_buffer, "rn sk") == 0) startCommand("shake", -1);
        else if(strcmp(command_buffer, "rn sg") == 0) startCommand("shrug", -1);
        else if(strcmp(command_buffer, "rn dd") == 0) startCommand("dead", -1);
        else if(strcmp(command_buffer, "rn cb") == 0) startCommand("crab", -1);
        else if (strncmp(command_buffer, "face ", 5) == 0 || strncmp(command_buffer, "fc ", 3) == 0) {
          const char* faceName = (command_buffer[1] == 'c') ? command_buffer + 3 : command_buffer + 5;
          if (strlen(faceName) > 0) {
            wakeUp();
            exitIdle();
            setFace(String(faceName));
            Serial.print("Face set to ");
            Serial.println(faceName);
          } else {
            Serial.println("Usage: face <name>");
          }
        }
        else if (strcmp(command_buffer, "subtrim") == 0 || strcmp(command_buffer, "st") == 0) {
          Serial.println("Subtrim values:");
          for (int i = 0; i < 8; i++) {
            Serial.print("Motor "); Serial.print(i); Serial.print(": ");
            if (servoSubtrim[i] >= 0) Serial.print("+");
            Serial.println(servoSubtrim[i]);
          }
        }
        else if (strcmp(command_buffer, "subtrim save") == 0 || strcmp(command_buffer, "st save") == 0) {
          Serial.println("Copy and paste this into your code:");
          Serial.print("int8_t servoSubtrim[8] = {");
          for (int i = 0; i < 8; i++) {
            Serial.print(servoSubtrim[i]);
            if (i < 7) Serial.print(", ");
          }
          Serial.println("};");
        }
        else if (strncmp(command_buffer, "subtrim reset", 13) == 0 || strncmp(command_buffer, "st reset", 8) == 0) {
          for (int i = 0; i < 8; i++) servoSubtrim[i] = 0;
          Serial.println("All subtrim values reset to 0");
        }
        else if (strncmp(command_buffer, "subtrim ", 8) == 0 || strncmp(command_buffer, "st ", 3) == 0) {
          const char* params = (command_buffer[1] == 't') ? command_buffer + 3 : command_buffer + 8;
          int trimMotor, trimValue;
          if (sscanf(params, "%d %d", &trimMotor, &trimValue) == 2) {
            if (trimMotor >= 0 && trimMotor < 8) {
              if (trimValue >= -90 && trimValue <= 90) {
                servoSubtrim[trimMotor] = trimValue;
                Serial.print("Motor "); Serial.print(trimMotor); Serial.print(" subtrim set to ");
                if (trimValue >= 0) Serial.print("+");
                Serial.println(trimValue);
              } else {
                Serial.println("Subtrim value must be between -90 and +90");
              }
            } else {
              Serial.println("Invalid motor number (0-7)");
            }
          }
        }
        else if (strncmp(command_buffer, "all ", 4) == 0) {
             if (sscanf(command_buffer + 4, "%d", &angle) == 1) {
                 if (startMotion(-1)) {
                     buffer_pos = 0;  // the cable is read during the waits too: there only "stop" counts
                     moveRunning = fromCable = true;
                     for (int i = 0; i < 8; i++) setServoAngle(i, angle);
                     moveRunning = fromCable = false;
                     if (!stopping) { Serial.print("All servos set to "); Serial.println(angle); }
                     return;  // buffer_pos stays: half a "stop" can already be there
                 } else Serial.println(NOT_NOW);
             }
        }
        else if (sscanf(command_buffer, "%d %d", &motorNum, &angle) == 2) {
             if (motorNum < 0 || motorNum >= 8) {
                 Serial.println("Invalid motor number (0-7)");
             } else if (startMotion(-1)) {
                 setServoAngle(motorNum, angle);
                 Serial.print("Servo "); Serial.print(motorNum); Serial.print(" set to "); Serial.println(angle);
             } else Serial.println(NOT_NOW);
        }
        buffer_pos = 0;
      }
    } else if (buffer_pos < sizeof(command_buffer) - 1) {
      command_buffer[buffer_pos++] = c;
    }
  }
}

// Function to update the robot's face
void updateFaceBitmap(const unsigned char* bitmap) {
  display.clearDisplay();
  display.drawBitmap(0, 0, bitmap, 128, 64, SSD1306_WHITE);
  display.display();
}

uint8_t countFrames(const unsigned char* const* frames, uint8_t maxFrames) {
  if (frames == nullptr || frames[0] == nullptr) return 0;
  uint8_t count = 0;
  for (uint8_t i = 0; i < maxFrames; i++) {
    if (frames[i] == nullptr) break;
    count++;
  }
  return count;
}

void setFace(const String& faceName) {
  if (themeRestFace(faceName)) return;
  if (eyeMode) {
    eyeMode = 0;
    currentFaceFrames = nullptr;
  }
  if (faceName == currentFaceName && currentFaceFrames != nullptr) return;

  bool wasRaccoon = raccoonOn;
  raccoonOn = faceName == "rest" || faceName == "idle" || faceName == "idle_blink" || faceName == "default";
  if (raccoonOn && !wasRaccoon) {
    raccoonStep = 0;
    raccoonMs = millis();
  }
  currentFaceName = faceName;
  currentFaceFrameIndex = 0;
  lastFaceFrameMs = 0;
  faceFrameDirection = 1;
  faceAnimFinished = false;
  currentFaceFps = getFaceFpsForName(faceName);

  currentFaceFrames = face_defualt_frames;
  currentFaceFrameCount = countFrames(face_defualt_frames, MAX_FACE_FRAMES);

  for (size_t i = 0; i < (sizeof(faceEntries) / sizeof(faceEntries[0])); i++) {
    if (faceName.equalsIgnoreCase(faceEntries[i].name)) {
      currentFaceFrames = faceEntries[i].frames;
      currentFaceFrameCount = countFrames(faceEntries[i].frames, faceEntries[i].maxFrames);
      break;
    }
  }

  if (currentFaceFrameCount == 0) {  // no drawing for this name ("stand", or an unknown one): the resting face
    raccoonOn = wasRaccoon;
    enterIdle();
    return;
  }

  if (raccoonOn) {
    if (!wasRaccoon) drawRaccoon();
  } else if (currentFaceFrameCount > 0 && currentFaceFrames[0] != nullptr) {
    updateFaceBitmap(currentFaceFrames[0]);
  }
}

void setFaceMode(FaceAnimMode mode) {
  currentFaceMode = mode;
  faceFrameDirection = 1;
  faceAnimFinished = false;
}

void setFaceWithMode(const String& faceName, FaceAnimMode mode) {
  setFaceMode(mode);
  setFace(faceName);
}

int getFaceFpsForName(const String& faceName) {
  for (size_t i = 0; i < (sizeof(faceFpsEntries) / sizeof(faceFpsEntries[0])); i++) {
    if (faceName.equalsIgnoreCase(faceFpsEntries[i].name)) {
      return faceFpsEntries[i].fps;
    }
  }
  return faceFps;
}

void updateAnimatedFace() {
  if (!screenVisible()) return;
  if (eyeMode) {
    updateEyes();
    return;
  }
  if (raccoonOn) {
    if (!showingWifiInfo && millis() - raccoonMs >= RACCOON_SCENE[raccoonStep].ms) {
      raccoonMs = millis();
      raccoonStep = (raccoonStep + 1) % RACCOON_STEPS;
      drawRaccoon();
    }
    return;
  }
  if (currentFaceFrames == nullptr || currentFaceFrameCount <= 1) return;
  if (currentFaceMode == FACE_ANIM_ONCE && faceAnimFinished) return;

  unsigned long now = millis();
  int fps = max(1, (currentFaceFps > 0 ? currentFaceFps : faceFps));
  unsigned long interval = 1000UL / fps;
  if (now - lastFaceFrameMs >= interval) {
    lastFaceFrameMs = now;
    if (currentFaceMode == FACE_ANIM_LOOP) {
      currentFaceFrameIndex = (currentFaceFrameIndex + 1) % currentFaceFrameCount;
    } else if (currentFaceMode == FACE_ANIM_ONCE) {
      if (currentFaceFrameIndex + 1 >= currentFaceFrameCount) {
        currentFaceFrameIndex = currentFaceFrameCount - 1;
        faceAnimFinished = true;
      } else {
        currentFaceFrameIndex++;
      }
    } else {
      if (faceFrameDirection > 0) {
        if (currentFaceFrameIndex + 1 >= currentFaceFrameCount) {
          faceFrameDirection = -1;
          if (currentFaceFrameIndex > 0) currentFaceFrameIndex--;
        } else {
          currentFaceFrameIndex++;
        }
      } else {
        if (currentFaceFrameIndex == 0) {
          faceFrameDirection = 1;
          if (currentFaceFrameCount > 1) currentFaceFrameIndex++;
        } else {
          currentFaceFrameIndex--;
        }
      }
    }
    updateFaceBitmap(currentFaceFrames[currentFaceFrameIndex]);
  }
}

void delayWithFace(unsigned long ms) {
  unsigned long start = millis();
  while (millis() - start < ms) {
    if (stopping || (activeMove.length() && currentCommand != activeMove)) {
      moveInterrupted = true;
      forgetGlides();
      return;
    }
    glide();
    updateAnimatedFace();
    server.handleClient();
    updateDrive();
    dnsServer.processNextRequest();
    delay(5);
  }
}

void scheduleNextIdleBlink(unsigned long minMs, unsigned long maxMs) {
  unsigned long now = millis();
  unsigned long interval = (unsigned long)random(minMs, maxMs);
  nextIdleBlinkMs = now + interval;
}

void enterIdle() {
  idleActive = true;
  idleBlinkActive = false;
  idleBlinkRepeatsLeft = 0;
  setFaceWithMode("idle", FACE_ANIM_BOOMERANG);
  scheduleNextIdleBlink(3000, 7000);
}

void exitIdle() {
  idleActive = false;
  idleBlinkActive = false;
}

void updateIdleBlink() {
  if (!idleActive || raccoonOn) return;

  if (!idleBlinkActive) {
    if (millis() >= nextIdleBlinkMs) {
      idleBlinkActive = true;
      if (idleBlinkRepeatsLeft == 0 && random(0, 100) < 30) {
        idleBlinkRepeatsLeft = 1; // double blink
      }
      setFaceWithMode("idle_blink", FACE_ANIM_ONCE);
    }
    return;
  }

  if (currentFaceMode == FACE_ANIM_ONCE && faceAnimFinished) {
    idleBlinkActive = false;
    setFaceWithMode("idle", FACE_ANIM_BOOMERANG);
    if (idleBlinkRepeatsLeft > 0) {
      idleBlinkRepeatsLeft--;
      scheduleNextIdleBlink(120, 220);
    } else {
      scheduleNextIdleBlink(3000, 7000);
    }
  }
}

// ====== HELPERS ======
void setServoAngle(uint8_t channel, int angle) {
  if (stopping || (activeMove.length() && currentCommand != activeMove)) {
    moveInterrupted = true;
    return;
  }
  if (channel < 8) {
    bool wasOff = !servos[channel].attached();
    if (moveRunning && !fromCable) {
      if (wasOff) writeAngle(channel, readAngle(channel));  // it comes on where it should already be
      glideTo(channel, angle);
    } else
      writeAngle(channel, angle);
    delayWithFace(wasOff ? max(20, motorCurrentDelay) : motorCurrentDelay);
  }
}

// The moves of the original project only say where a motor must arrive. Sent as it is, the leg snaps there with all the
// force of the motor. Here it glides: it starts and ends gently, and at full speed goes as fast as the motor can
// follow. The angles are written while delayWithFace() waits.
const float GLIDE_SPEED = 360;  // degrees per second at most
struct Glide {
  float from, to, ms = 0;  // ms = how long it takes, 0 = there is none
  unsigned long since;
} glides[8];

void glideTo(uint8_t ch, float angle) {
  Glide &g = glides[ch];
  g.from = readAngle(ch);
  g.to = constrain(angle, 0.0f, 180.0f);
  g.since = millis();
  g.ms = fabsf(g.to - g.from) / GLIDE_SPEED * 4000 / 3;
  if (!g.ms) writeAngle(ch, g.to);  // already there, but its zero can have been corrected
}

void forgetGlides() {
  for (Glide &g : glides) g.ms = 0;
}

// False when all of them have arrived.
bool glide() {
  bool going = false;
  for (int i = 0; i < 8; i++) {
    Glide &g = glides[i];
    if (!g.ms) continue;
    float t = min(1.0f, (millis() - g.since) / g.ms);
    // A quarter of the time to get to full speed and a quarter to slow down.
    float way = t < 0.25f ? t * t * 8 / 3 : t > 0.75f ? 1 - (1 - t) * (1 - t) * 8 / 3 : (t - 0.125f) * 4 / 3;
    writeAngle(i, g.from + (g.to - g.from) * way);
    if (t >= 1)
      g.ms = 0;
    else
      going = true;
  }
  return going;
}

// Waits until every motor is where the move wants it.
void settle() {
  while (!stopping && !moveInterrupted && glide()) delayWithFace(5);
}

// Also after detachMotors().
void attachServo(uint8_t ch) {
  if (!servos[ch].attached()) servos[ch].attach(servoPins[ch], 500, 2500);
}

// The only function that writes to the motors: nothing passes after STOP or a fall.
void writeAngle(uint8_t ch, float ang) {
  if (stopping || (fallLock && !gettingUp) || !isfinite(ang)) return;
  ang = constrain(ang, 0.0f, 180.0f);
  attachServo(ch);
  lastAngle[ch] = ang;
  // Same 500-2500 us as attach().
  servos[ch].writeMicroseconds(500 + (int)(constrain(ang + servoSubtrim[ch], 0.0f, 180.0f) * 2000 / 180 + 0.5f));
}

float readAngle(uint8_t ch) {
  return lastAngle[ch];
}

bool dancePause(int seconds) {
  unsigned long t0 = millis();
  int last = -1;
  hideWifiInfo();
  setFaceWithMode("idle", FACE_ANIM_BOOMERANG);
  while (currentCommand == "dance") {
    int r = seconds - (int)((millis() - t0) / 1000);
    if (r <= 0) break;
    if (r != last) {
      last = r;
      display.clearDisplay();
      display.setTextColor(SSD1306_WHITE);
      display.setTextSize(2);
      display.setCursor(r > 5 ? 34 : 16, 4);
      display.print(r > 5 ? tr("PAUSA", "PAUSE") : tr("VIA MANI", "HANDS OFF"));
      display.setTextSize(4);
      display.setCursor(r > 9 ? 40 : 52, 28);
      display.print(r);
      display.display();
    }
    server.handleClient();
    updateDrive();
    dnsServer.processNextRequest();
    delay(5);
  }
  enterIdle();
  if (raccoonOn) drawRaccoon();
  return currentCommand == "dance";
}

bool pressingCheck(String cmd, int ms) {
  unsigned long start = millis();
  while (millis() - start < ms) {
    server.handleClient();
    updateDrive();
    dnsServer.processNextRequest();
    updateAnimatedFace();
    if (currentCommand == "drive" && millis() - lastDriveMs > 700)
      currentCommand = "";  // joystick: 0.7 s without news from the phone
    if (millis() - lastInputTime > 15000)
      currentCommand = "";  // no command for 15 s (Wi-Fi lost, phone closed): it stops
    if (currentCommand != cmd) {
      runStandPose(1);
      return false;
    }
    yield();
  }
  return true;
}

// The line can hold the password of the robot's own Wi-Fi, and /screen gives the picture to whoever asks: it goes away
// from the memory of the screen together with the flag.
void hideWifiInfo() {
  if (showingWifiInfo) display.fillRect(0, 0, 128, 10, SSD1306_BLACK);
  showingWifiInfo = false;
}

void recordInput() {
  lastInputTime = lastOrderMs = millis();
  if (!firstInputReceived) {
    firstInputReceived = true;
    hideWifiInfo();
  }
}

void updateWifiInfoScroll() {
  // Don't show WiFi info if first input has been received
  if (firstInputReceived) {
    if (showingWifiInfo) {
      hideWifiInfo();
      // Restore the current face
      if (raccoonOn) drawRaccoon();
      else if (eyeMode) updateEyes();
      else if (currentFaceFrames != nullptr && currentFaceFrameCount > 0) {
        updateFaceBitmap(currentFaceFrames[currentFaceFrameIndex]);
      }
    }
    return;
  }
  
  unsigned long now = millis();
  
  // Check if 30 seconds have passed without input
  if (!showingWifiInfo && (now - lastInputTime >= 30000)) {
    showingWifiInfo = true;
    scrollLoops = 0;
    wifiScrollPos = 0;
    lastWifiScrollMs = now;
  }
  
  if (!showingWifiInfo) return;
  
  // Update scroll every 150ms
  if (now - lastWifiScrollMs >= 150) {
    lastWifiScrollMs = now;
    
    // Clear and redraw with current face in background
    display.clearDisplay();
    
    // Draw the face bitmap in the background
    if (drawBoxerBackground()) {}
    else if (raccoonOn) display.drawBitmap(0, 0, RACCOON_FRAMES[RACCOON_SCENE[raccoonStep].f], 128, 64, SSD1306_WHITE);
    else if (currentFaceFrames != nullptr && currentFaceFrameCount > 0) {
      display.drawBitmap(0, 0, currentFaceFrames[currentFaceFrameIndex], 128, 64, SSD1306_WHITE);
    }
    
    // Draw black bar for text background on top row
    display.fillRect(0, 0, 128, 10, SSD1306_BLACK);
    
    // Draw scrolling text
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setTextWrap(false);
    display.setCursor(-wifiScrollPos, 1);
    display.print(wifiInfoText);
    display.setTextWrap(true);
    
    display.display();
    
    // Advance scroll position
    wifiScrollPos += 2;
    if (wifiScrollPos >= (int)(wifiInfoText.length() * 6)) {
      wifiScrollPos = 0;
      if (++scrollLoops >= 2) firstInputReceived = true;  // two passes, then the face comes back
    }
  }
}

#include "drive.h"  // joystick for the phone: at the end because it uses the functions above
#include "eyes.h"

bool isValidCommand(const String &c) {
  return inList(MOVES, c.c_str());
}

bool screenVisible() {
  return light > 0 && !screenOff;
}

bool drawBoxerBackground() {
  if (eyeMode != EYES_BOXER) return false;
  display.drawBitmap(0, 0, BOXER_FRAMES[1], 128, 64, SSD1306_WHITE);
  return true;
}
