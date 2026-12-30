// Who may command the robot: pages of other sites, PIN, STOP without the PIN. Then the settings that must survive a
// broken connection: update, home Wi-Fi from the cable, the robot's own network, the Wi-Fi waves.
#include "robot.h"

int wrong = 0;

void check(const char *what, bool good) {
  printf("%s %s\n", good ? "ok   " : "WRONG", what);
  wrong += !good;
}

void check(const std::string &what, bool good) {
  check(what.c_str(), good);
}

const IPAddress HOME = {"192.168.1.50"}, OWN = {"192.168.4.1"};  // the robot's two addresses
const IPAddress AT_HOME = {"192.168.1.7"}, ON_OWN = {"192.168.4.2"};  // a phone, on the one or on the other network
const char PASSWORD[] = "a main password of 64 characters, with a space here > <---------";

void wait(unsigned long ms) {
  for (unsigned long end = world.ms + ms; world.ms < end;) {
    loop();
    delay(5);
  }
}

// ---- A browser or a program that asks for a page
int ask(const std::string &url, IPAddress from = HOME, const char *referer = "", const char *cookie = "",
        const char *agent = "Mozilla/5.0") {
  server.headers = {{"User-Agent", agent}, {"Referer", referer}, {"Cookie", cookie}};
  server.browser.local = from;
  server.browser.remote = from == OWN ? ON_OWN : AT_HOME;
  server.host = from.toString();
  return server.request(url);
}

int program(const std::string &url, IPAddress from = HOME) {
  return ask(url, from, "", "", "Python-urllib/3.12");
}

// ---- A phone on the WebSocket
std::string lastNumber;  // that the robot has sent with #1, #2 or #3

std::string answer() {
  std::string r = ws.reply;
  if (r[0] != '#' || r.size() < 4) return r;
  lastNumber = r.substr(3);
  return r.substr(0, 2);
}

std::string say(int phone, std::string message) {
  ws.reply = "";
  ws.handler(phone, WStype_TEXT, (uint8_t *)message.data(), message.size());
  return answer();
}

std::string enter(int phone, IPAddress from, IPAddress remote) {
  ws.connections[phone].local = from;
  ws.connections[phone].remote = remote;
  ws.reply = "";
  ws.handler(phone, WStype_CONNECTED, nullptr, 0);
  return answer();
}

// The answer to the last number of the robot, from who knows this password.
std::string proof(const std::string &password) {
  SHA256Builder sha;
  sha.begin();
  sha.add(lastNumber + ":" + password);
  return "n =" + sha.toString();
}

std::string enter(int phone, IPAddress from) {
  return enter(phone, from, from == OWN ? ON_OWN : AT_HOME);
}

bool obeys(int phone) {
  currentCommand = "";
  int before = gait;
  say(phone, before == 1 ? "m 2" : "m 1");
  bool changed = gait != before;
  gait = before;
  return changed;
}

void atHome(bool yes, const char *network = "home") {
  WiFi.state = yes ? WL_CONNECTED : WL_DISCONNECTED;
  WiFi.network = network;
}

void forgetErrors() {
  world.ms += 61000;
}

// ---- Tests
void testOrigin() {
  const char *ours[] = {"http://192.168.1.50",        "http://192.168.4.1",      "http://sesame-robot",
                        "http://SESAME-ROBOT.local",  "http://sesame-robot.lan", "http://sesame-robot.local:80",
                        "http://sesame-robot.local/x"};
  const char *others[] = {"http://192.168.1.5",
                          "http://192.168.1.50:8080",
                          "https://sesame-robot.local",
                          "http://sesame-robot.local:8000/drive",
                          "http://evil.com",
                          "http://sesame-robot.local.evil.com",
                          "http://sesame-robot.local@evil.com",
                          "http://evil.com/?http://192.168.1.50",
                          "http://captive.apple.com",
                          "http://0.0.0.0",
                          "file://",
                          "file://sesame-robot.local",
                          "null",
                          ""};
  for (bool home : {true, false}) {
    atHome(home);
    std::string where = home ? "at home, " : "own network, ";
    for (const char *o : ours) {
      if (!home && strstr(o, "192.168.1.50")) continue;  // there the robot does not have this address
      check(where + "accepted " + o, isOurPage(o) && ws.headerIsGood("Origin", o));
      check(where + "command accepted from " + o, ask("/cmd?pose=rest", home ? HOME : OWN, o) == 200);
    }
    for (const char *o : others) {
      check(where + "refused " + o, !isOurPage(o) && !ws.headerIsGood("Origin", o));
      if (*o) check(where + "command refused from " + o, ask("/cmd?pose=rest", home ? HOME : OWN, o) == 403);
    }
    check(where + "browser that does not say from where: refused", ask("/cmd?pose=rest", OWN) == 403);
    check(where + "Python and curl", program("/cmd?pose=rest") == 200);
    // websocket-client of Python sends the address with the port of the WebSocket.
    check(where + "Python on the WebSocket", ws.headerIsGood("Origin", "http://192.168.4.1:81"));
    check(where + "other headers do not matter", ws.headerIsGood("Host", "anything"));
  }
}

// Under another name the page would open but the robot would refuse its commands: it moves to the address.
void testNames() {
  for (bool home : {true, false}) {
    atHome(home);
    std::string where = home ? "at home, " : "own network, ";
    IPAddress from = home ? HOME : OWN;
    std::string address = "http://" + from.s;
    for (const char *name : {"captive.apple.com", "sesame-robot.fritz.box", "sesame-robot.local.", "192.168.1.50:8080"})
      for (const char *path : {"/", "/drive", "/advanced", "/hotspot-detect.html"}) {
        ask("/", from);
        server.host = name;
        bool moved = server.request(path) == 302 && !server.sent["Location"].find(address + "/");
        check(where + "moves " + name + path, moved);
      }
    for (std::string name : {from.s, std::string("sesame-robot.local"), std::string("Sesame-Robot:80")}) {
      server.host = name;
      check(where + "opens " + name, server.request("/") == 200 && server.request("/drive") == 200 &&
                                         server.request("/advanced") == 200 && server.request("/x") == 200);
    }
    server.host = "captive.apple.com";
    check(where + "the page keeps its place",
          server.request("/advanced") == 302 && server.sent["Location"] == address + "/advanced");
    check(where + "unknown API address: 404", server.request("/api/x") == 404);
  }
  server.host = "";
  check("a program that does not send the name gets the page", server.request("/") == 200);
  atHome(true);
  // After an update the back key of the browser must not show the page of the old program.
  for (const char *path : {"/", "/advanced"})
    check(std::string("the browser must not keep ") + path,
          ask(path) == 200 && server.sent["Cache-Control"] == "no-store");
  // The arrows of an advanced page left open since before the update: one request, then 14 s of walk.
  const char *page = "http://192.168.1.50/advanced";
  currentCommand = "";
  check("arrow of an old page: refused, and it says why",
        ask("/cmd?go=forward", HOME, page) == 409 && server.text.find("open it again") != std::string::npos &&
            currentCommand == "");
  check("the same from a program", program("/cmd?go=forward") == 200 && currentCommand == "forward");
  check("lifted, from an old page", ask("/cmd?release=1", HOME, page) == 200 && currentCommand == "");
}

void testPin() {
  prefs.texts["ssid"] = homeSsid = "home";
  otaKey = PASSWORD;
  pin = "4826";
  atHome(true);
  check("home Wi-Fi: no PIN", enter(0, HOME) == "" && obeys(0));
  check("robot at home, phone on the robot's network: PIN", enter(1, OWN) == "#1" && !obeys(1));
  check("the same with the web commands", program("/cmd?pose=rest", OWN) == 401 && program("/cmd?pose=rest") == 200);
  // The robot answers under both addresses on both networks.
  check("phone on the robot's network that uses the home address: PIN", enter(2, HOME, ON_OWN) == "#1" && !obeys(2));
  server.browser.remote = ON_OWN;
  check("the same with the web commands", server.request("/cmd?pose=rest") == 401);
  check("wrong PIN", say(1, "n 1111") == "#2" && !obeys(1));
  check("empty PIN", say(1, "n ") == "#2" && say(1, "n") == "#2" && !obeys(1));
  check("right PIN", say(1, "n 4826") == "#0" && obeys(1));
  check("another phone still needs it", enter(2, OWN) == "#1" && !obeys(2));
  check("PIN of a phone that leaves is forgotten", enter(1, OWN) == "#1" && !obeys(1));
  // The messages for the map, and the way back to the start.
  enter(2, OWN);
  say(2, "x 10 20 30 1");
  say(2, "q 0 10 20 5 1");
  say(2, "h");
  say(2, "p home");
  check("without the PIN nobody touches the map", !placeX && !obstacles[0].radius && startNumber == 1 &&
                                                       currentCommand == "" && answer() == "#1");
  check("the way back on the web: PIN, and only from our pages",
        program("/cmd?pose=home", OWN) == 401 && ask("/cmd?pose=home", HOME, "http://evil.com") == 403);
  say(2, "n 4826");
  say(2, "x 10 20 30 1");
  say(2, "q 0 10 20 5 1");
  check("with the PIN the map changes", placeX == 10 && placeY == 20 && obstacles[0].radius == 5);
  say(2, "h");
  check("with the PIN a new start", !placeX && !placeY && startNumber == 2);
  atHome(true, "cafe");
  check("another Wi-Fi: PIN", enter(3, HOME) == "#1" && !obeys(3));
  atHome(true, "");
  homeSsid = "";
  check("no home Wi-Fi stored: PIN", enter(3, HOME) == "#1" && !obeys(3));
  homeSsid = "home";
  atHome(true);
  enter(0, HOME);
  say(0, "n 9999");
  atHome(true, "cafe");
  check("a wrong key given at home is worth nothing away", !obeys(0));
  atHome(false);
  forgetErrors();
  check("only the robot's network: PIN", enter(1, OWN) == "#1" && !obeys(1));
  check("main password in the clear: no", say(1, std::string("n ") + PASSWORD) == "#2" && !obeys(1));
  std::string old = proof(PASSWORD);
  world.dice++;
  check("main password", say(1, old) == "#0" && obeys(1));
  otaKey = "";
  check("no main password stored: no proof opens", enter(1, OWN) == "#1" && say(1, proof("")) == "#2" && !obeys(1));
  otaKey = "too short";
  check("main password too short: no", say(1, proof("too short")) == "#2" && !obeys(1));
  otaKey = PASSWORD;
  forgetErrors();
  check("the same proof again: no", enter(1, OWN) == "#1" && say(1, old) == "#2" && !obeys(1));
  world.dice++;
  check("a new number after every try", say(1, "n 1") == "#2" && proof(PASSWORD) != old && say(1, proof(PASSWORD)) == "#0");
  forgetErrors();
  enter(1, OWN);
  std::string shorter(PASSWORD, strlen(PASSWORD) - 1);
  check("main password, last letter missing", say(1, proof(shorter)) == "#2" && !obeys(1));
  check("long messages are only for the password", say(1, std::string(41, 'm')) == "");
  forgetErrors();

  const char *page = "http://192.168.4.1/advanced";
  check("cookie", ask("/cmd?pose=rest", OWN, page, "a=1; pin=4826; b=2") == 200);
  check("no cookie", ask("/cmd?pose=rest", OWN, page) == 401);
  for (const char *c : {"pin=48261", "pin=482", "xpin=4826", "pin=4826x; a=1", "a=pin=4826"})
    check(std::string("cookie ") + c, ask("/cmd?pose=rest", OWN, page, c) == 401);
  forgetErrors();

  // A phone that remembers an old PIN sends it with every request.
  for (int i = 0; i < 20; i++) ask("/api/wifi/scan", OWN, page, "pin=1111");
  check("an old cookie does not lock the others out", ask("/cmd?pose=rest", OWN, page, "pin=4826") == 200);

  // Five errors: one minute.
  for (int i = 0; i < 5; i++) say(1, "n 000" + std::to_string(i));
  check("too many errors", say(1, "n 4826") == "#3" && program("/cmd?pose=rest", OWN) == 401);
  check("too many errors: the main password still opens", say(1, proof(PASSWORD)) == "#0" && obeys(1));
  enter(1, OWN);

  // STOP works anyway.
  currentCommand = "up";
  say(2, "s");
  check("STOP without the PIN, WebSocket", currentCommand == "");
  wait(10);
  currentCommand = "up";
  check("STOP without the PIN, web", program("/cmd?stop=1", OWN) == 200 && currentCommand == "");
  currentCommand = "up";
  check("STOP from a page under any name", ask("/cmd?stop=1", OWN, "http://captive.apple.com/") == 200);
  check("STOP and something else: PIN", program("/cmd?stop=1&pose=up", OWN) == 401);
  check("STOP and a motor: PIN", program("/cmd?motor=1&stop=1&value=90", OWN) == 401);
  check("stop only on /cmd", program("/i2c?stop=1", OWN) == 401 && program("/setSettings?stop=1", OWN) == 401 &&
                                 program("/api/wifi/scan?stop=1", OWN) == 401);
  forgetErrors();
}

void testNewPin() {
  pin = prefs.texts["pin"] = "";
  atHome(false);
  enter(0, OWN);
  enter(1, OWN);
  prefs.full = true;
  check("memory full: not stored", say(0, "w 4826") == "#5" && pin == "" && obeys(0) && obeys(1));
  prefs.full = false;
  check("new PIN stored", say(0, "w 4826") == "#4" && pin == "4826" && prefs.texts["pin"] == "4826");
  check("who set it goes on, the others must give it", obeys(0) && !obeys(1));
  prefs.full = true;
  check("memory full: the PIN stays", say(0, "w -") == "#5" && pin == "4826" && prefs.texts["pin"] == "4826");
  prefs.full = false;
  check("not a PIN", say(0, "w 12") == "#5" && say(0, "w 12345") == "#5" && say(0, "w abcd") == "#5" && pin == "4826");
  check("without the PIN it cannot be changed", say(1, "w 0000") == "#1" && pin == "4826");
  check("removed", say(0, "w -") == "#4" && pin == "" && prefs.texts["pin"] == "" && obeys(1));

  atHome(true);
  enter(2, HOME);
  check("set from home", say(2, "w 4826") == "#4" && obeys(2));
  atHome(true, "cafe");
  check("set from home, then another Wi-Fi: it must be given", !obeys(2));
  pin = "";
  atHome(true);
}

// The robot makes the password of its own Wi-Fi, and only its screen says it.
void testOwnPassword() {
  atHome(false);
  pin = "4826";
  enter(0, OWN);
  check("own Wi-Fi: not without the PIN", say(0, "N") == "#1" && ownWifiPassword() == "12345678");
  say(0, "n 4826");
  for (std::string bad : {"N ", "N a password of mine", "Nx", "N --"})
    check("own Wi-Fi: nobody chooses it, " + bad, say(0, bad) == "#7" && ownWifiPassword() == "12345678");
  prefs.full = true;
  check("own Wi-Fi: memory full", say(0, "N") == "#7" && ownWifiPassword() == "12345678");
  prefs.full = false;
  std::string before;
  for (int i = 0; i < 40; i++) {
    world.dice += 7919;
    std::string answer = say(0, "N"), now = ownWifiPassword();
    check("own Wi-Fi: made " + now, answer == "#6" && now.size() == 10 && now != before &&
                                        now.find_first_not_of("abcdefghjkmnpqrstuvwxyz23456789") == std::string::npos);
    check("own Wi-Fi: on the screen, not on the network",
          wifiInfoText.find(now) != std::string::npos && ws.reply.find(now) == std::string::npos);
    before = now;
  }
  screenOff = true;
  check("own Wi-Fi: the screen was off", say(0, "N") == "#6" && !screenOff);
  setScreenLight(0, false);
  check("own Wi-Fi: the light was at zero", say(0, "N") == "#6" && light);
  before = ownWifiPassword();
  // /screen gives the picture of the screen to everybody on the network.
  enter(0, OWN);
  say(0, "n 4826");
  wait(1000);
  check("own Wi-Fi: it scrolls on the screen", display.topLine.find(before) != std::string::npos);
  check("own Wi-Fi: no picture meanwhile", server.request("/screen") == 409);
  for (int way = 0; way < 3; way++) {
    showWifiInfoNow();
    wait(1000);
    bool was = display.topLine.find(before) != std::string::npos;
    if (way == 0) recordInput();
    if (way == 1) showText("HELLO", 2);
    if (way == 2) setEyes(EYES_HAPPY);
    check("own Wi-Fi: the picture comes back without it, " + std::to_string(way),
          was && server.request("/screen") == 200 && display.topLine.find(before) == std::string::npos);
  }
  setup();
  check("own Wi-Fi: after the power-on", WiFi.ownPassword == before && wifiInfoText.find(before) != std::string::npos);
  check("own Wi-Fi: back to the factory one",
        (pin = "", enter(0, OWN), say(0, "N -")) == "#6" && ownWifiPassword() == "12345678");
  atHome(true);
}

// ---- Update over the network, with the calls that the web server of core 4.0.0 makes (Parsing.cpp)
void part(int status, size_t size = 0) {
  if (status == UPLOAD_FILE_START) server.file.totalSize = 0;
  static uint8_t bytes[2048];
  server.file.status = status;
  server.file.buf = bytes;
  server.file.currentSize = size;
  server.file.totalSize += size;
  server.uploads["/update"]();
}

void file(size_t size = 1300000) {
  part(UPLOAD_FILE_START);
  for (size_t left = size; left;) {
    size_t n = min(left, (size_t)1436);
    part(UPLOAD_FILE_WRITE, n);
    left -= n;
  }
  server.file.currentSize = 0;
  part(UPLOAD_FILE_END);
}

void testUpdate() {
  currentCommand = "";
  auto untouched = [](const char *what) {
    check(what, !Update.chosen && !world.restarts && !Update.running);
    Update.chosen = world.restarts = 0;
    Update.running = false;
  };
  file();
  check("file arrived, request not finished: old program", Update.chosen == 0);
  part(UPLOAD_FILE_ABORTED);
  untouched("connection lost after the file");
  part(UPLOAD_FILE_START);
  part(UPLOAD_FILE_WRITE, 1436);
  part(UPLOAD_FILE_ABORTED);
  untouched("connection lost in the file");
  check("request without a file", server.request("/update") == 500);
  untouched("old program");
  file(10);
  check("file of 10 bytes", server.request("/update") == 500);
  untouched("old program");
  file();
  file();
  check("two files", server.request("/update") == 500);
  untouched("old program");
  for (int i = 0; i < 3; i++) file();
  check("three files", server.request("/update") == 500);
  untouched("old program");
  for (int i = 0; i < 257; i++) file(8192);
  check("file count cannot wrap", server.request("/update") == 500);
  untouched("old program after many files");
  server.loggedIn = false;
  file();
  check("without the password", server.request("/update") == 401);
  untouched("old program");
  server.loggedIn = true;
  servos[0].attach(4, 500, 2500);
  file();
  check("motors on", server.request("/update") == 500);
  untouched("old program");
  servos[0].detach();
  file();
  part(UPLOAD_FILE_ABORTED);
  file();
  int code = server.request("/update");
  check("one whole file, after all of these", code == 200 && server.text == "updated, restarting");
  check("new program, restart", Update.chosen == 1 && world.restarts == 1);
}

// ---- Home Wi-Fi from the cable
std::string cable(std::string line) {
  prefs.texts = {{"ssid", "old"}, {"pass", "old password"}, {"ota", "old main password"}};
  world.printed = "";
  world.restarts = 0;
  world.cable = line;
  wait(4000);
  world.cable = "";
  return prefs.texts["ssid"] + "|" + prefs.texts["pass"] + "|" + prefs.texts["ota"];
}

void testCable() {
  std::string old = "old|old password|old main password", key = PASSWORD;
  atHome(true);
  currentCommand = "";
  check("line", cable("@home\tMy net\t12345678\t" + key + "\n") == "My net|12345678|" + key);
  check("answer", world.printed.find("home saved") != std::string::npos && world.restarts == 1);
  check("the values are never printed",
        world.printed.find("12345678") == std::string::npos && world.printed.find(key) == std::string::npos);
  check("line that ends with CR LF", cable("@home\tMy net\t12345678\t" + key + "\r\n") == "My net|12345678|" + key);
  check("open Wi-Fi", cable("@home\tcafe\t\t" + key + "\n") == "cafe||" + key && world.restarts == 1);
  check("line cut in the main password", cable("@home\tMy net\t12345678\tshort main pass") == old && !world.restarts);
  check("then a good one", cable("@home\tMy net\t12345678\t" + key + "\n") == "My net|12345678|" + key);
  std::string bad[] = {"@home\t\t12345678\t" + key,
                       "@home\t" + std::string(33, 'n') + "\t12345678\t" + key,
                       "@home\tMy net\t1234567\t" + key,
                       "@home\tMy net\t" + std::string(65, 'p') + "\t" + key,
                       "@home\tMy net\t12345678\ttoo short",
                       "@home\tMy net\t12345678\t" + std::string(65, 'k'),
                       "@home\tMy net\t12345678",
                       "@home\tMy net\t12345678\t" + key + "\tmore",
                       "@home" + std::string(5000, 'x')};
  for (std::string &line : bad) {
    bool same = cable(line + "\n") == old && !world.restarts;
    check("refused: " + line.substr(6, 50), same && world.printed.find("home saved") == std::string::npos);
  }
  prefs.full = true;
  cable("@home\tcafe\t\t" + key + "\n");
  prefs.full = false;
  check("memory full: says so", world.printed.find("home NOT saved") != std::string::npos && !world.restarts);
}

// ---- The robot's own network
void testOwnNetwork() {
  homeSsid = "home";
  atHome(true);
  wait(70000);
  check("at home for a minute: own network off", !(WiFi.current & WIFI_AP));
  atHome(false);
  wait(6000);
  check("home Wi-Fi lost: own network on, with its name", WiFi.current & WIFI_AP && WiFi.own == AP_SSID);
  check("home Wi-Fi lost: the screen says where to connect", wifiInfoText.indexOf(AP_SSID) >= 0);
  atHome(true);
  wait(70000);
  check("home again: own network off", !(WiFi.current & WIFI_AP));
  server.verb = HTTP_POST;
  int code = ask("/api/wifi/connect?ssid=other&password=12345678", HOME, "http://192.168.1.50/advanced");
  server.verb = HTTP_GET;
  check("joining another Wi-Fi from the page", code == 200 && wifiSetupState == WIFI_SETUP_QUEUED);
  wait(1000);
  check("joining another Wi-Fi: no open network of its own", !(WiFi.current & WIFI_AP) || WiFi.own != "");

  atHome(true, "a network name of 32 characters.");
  homeSsid = "a network name of 32 characters.";
  pin = "4826";
  check("long name: still home", enter(0, HOME) == "" && obeys(0));
  ask("/api/wifi/status");
  check("long name: the password does not leave the robot", server.text.find(WiFi.password) == std::string::npos);
  wait(12000);
  check("long name: nor on the screen", wifiInfoText.indexOf(WiFi.password.c_str()) < 0);
  pin = "";
  atHome(true);
  homeSsid = "home";
}

// ---- Wi-Fi waves
void testWaves() {
  WiFi.sleep = WIFI_PS_MAX_MODEM;
  WiFi.routerSeen = false;
  check("waves, link just gone: refused", program("/waves?on=1") == 200 && !wavesOn && !waves);
  WiFi.routerSeen = true;
  csiError = 1;
  program("/waves?on=1");
  check("waves, error: memory and power saving given back", !wavesOn && !waves && WiFi.sleep == WIFI_PS_MAX_MODEM);
  csiError = 0;
  program("/waves?on=1");
  check("waves on", wavesOn && waves && WiFi.sleep == WIFI_PS_NONE && !server.text.find("on, slots"));
  program("/waves?on=1");
  check("waves on twice: same answer", wavesOn && !server.text.find("on, slots"));

  static int8_t bytes[128];
  wifi_csi_info_t packet = {};
  packet.buf = bytes;
  packet.len = 128;
  auto receive = [&](int n) {
    while (n--) onWave(nullptr, &packet);
  };
  receive(240);
  program("/waves?from=100");
  WaveSample *w = (WaveSample *)server.text.data();
  bool inOrder = server.text.size() == 140 * sizeof(WaveSample);
  for (int i = 0; inOrder && i < 140; i++) inOrder = w[i].n == 100u + i;
  check("waves: every sample, in order", inOrder);
  server.whileSending = [&]() { receive(60); };  // slow network: new samples cover the ones still to be sent
  program("/waves?from=100");
  w = (WaveSample *)server.text.data();
  size_t got = server.text.size() / sizeof(WaveSample);
  inOrder = true;
  for (size_t i = 0; i < got; i++) inOrder = inOrder && w[i].n == w[0].n + i;
  check("waves: never a newer sample in place of a lost one", inOrder && server.browser.cut);
  server.whileSending = nullptr;
  attachServo(0);
  check("waves, motors on: refused", program("/waves?from=0") == 409);
  check("waves on and off together, motors on: refused", program("/waves?on=1&off=1") == 409);
  program("/waves?off=1");
  detachMotors();
  check("waves off, also with the motors on", !wavesOn && !waves && WiFi.sleep == WIFI_PS_MAX_MODEM);
  receive(1);
  check("waves: a late packet does no harm", !waves);
  program("/waves?on=1");
  wakeUp();
  program("/waves?off=1");
  check("waves off after an order: the Wi-Fi stays awake", !waves && WiFi.sleep == WIFI_PS_NONE);
}

// A name or a password too long for the Wi-Fi: refused before the present link is dropped.
void testLongNames() {
  atHome(true);
  server.verb = HTTP_POST;
  auto join = [](size_t name, size_t password) {
    wifiSetupState = WIFI_SETUP_IDLE;
    int code = program("/api/wifi/connect?ssid=" + std::string(name, 'a') + "&password=" + std::string(password, 'b'));
    bool queued = wifiSetupState != WIFI_SETUP_IDLE;
    wifiSetupState = WIFI_SETUP_IDLE;
    return code == 200 && queued;
  };
  check("name of 32, password of 64: accepted", join(32, 64));
  check("name of 33, password of 65: refused", !join(33, 8) && !join(8, 65));
  server.verb = HTTP_GET;
}

int main() {
  setvbuf(stdout, nullptr, _IOLBF, 0);
  prefs.texts = {{"ssid", "home"}, {"pass", "12345678"}, {"ota", PASSWORD}};
  setup();
  wait(2000);
  testOrigin();
  testNames();
  testPin();
  testNewPin();
  testOwnPassword();
  testUpdate();
  testCable();
  testOwnNetwork();
  testWaves();
  testLongNames();
  printf(wrong ? "%d WRONG\n" : "all ok\n", wrong);
  return wrong > 0;
}
