// The real robot program, driven line by line by test_together.py as if over the network and the cable. Its clock moves
// only when it is told to.
//   pass MS            time goes on; answers with everything that has happened since, then "state ..."
//   open N, close N    phone N connects, or leaves
//   text N MESSAGE     from phone N
//   web N URL          request number N; answered later with "web N CODE BODY", BODY in hexadecimal
//   cable TEXT         a line from the cable
//   tilt DEGREES       it is turned over to there in 0.3 s, which the gyroscope feels
//   heading DEGREES    where the gyroscope says it points
#include "robot.h"
#include <iostream>
#include <sstream>

void report() {
  static size_t printed = 0;
  static float phaseBefore = 0;
  static unsigned long stepped = 0;
  static int writesBefore = 0;
  if (ws.reply != "") std::cout << "to " << ws.reply << "\n";
  if (ws.news != "") std::cout << "news " << ws.news << "\n";
  ws.reply = ws.news = "";
  size_t end;
  while ((end = world.printed.find('\n', printed)) != std::string::npos) {
    std::cout << "printed " << world.printed.substr(printed, end - printed) << "\n";
    printed = end + 1;
  }
  int motors = 0;
  for (Servo &s : servos) motors += s.attached();
  if (phase != phaseBefore) stepped = world.ms;
  bool walking = stepped && world.ms - stepped < 50;  // the legs are making steps: one every 30 ms while it draws
  std::cout << "state " << motors << " " << world.writes - writesBefore << " " << (walking ? walkX : 0) << " "
            << (walking ? walkY : 0) << " " << currentCommand << std::endl;
  phaseBefore = phase;
  writesBefore = world.writes;
}

void listen() {
  static bool first = true;
  if (!first) report();
  first = false;
  for (std::string line; std::getline(std::cin, line);) {
    std::istringstream in(line);
    std::string what, rest;
    int n = 0;
    in >> what;
    if (what != "tilt" && what != "heading" && what != "cable") in >> n;
    std::getline(in >> std::ws, rest);
    if (what == "pass") {
      world.events.push_back({world.ms + n, WORLD, 0, listen});
      return;
    }
    if (what == "tilt") {
      world.tilt = std::stof(rest);
      world.carried = 200;
      world.events.push_back({world.ms + 300, WORLD, 0, [] { world.carried = 0; }});
    }
    if (what == "heading") heading = std::stof(rest);
    if (what == "cable") world.events.push_back({world.ms, CABLE, 0, [=] { world.cable += rest + "\n"; }});
    if (what == "open" || what == "close" || what == "text")
      world.events.push_back(
          {world.ms, PHONE, n, [=] {
             WStype_t type = what == "text" ? WStype_TEXT : what == "open" ? WStype_CONNECTED : WStype_DISCONNECTED;
             ws.handler(n, type, (uint8_t *)rest.data(), rest.size());
           }});
    if (what == "web")
      world.events.push_back({world.ms, WEB, 0, [=] {
                                server.request(rest);
                                std::cout << "web " << n << " " << server.code << " ";
                                for (unsigned char c : server.text) {
                                  char hex[3];
                                  snprintf(hex, sizeof hex, "%02x", c);
                                  std::cout << hex;
                                }
                                std::cout << "\n";
                              }});
  }
  _Exit(0);  // nobody is talking to it any more
}

int main() {
  prefs.texts = {{"ssid", "home"}, {"pass", "12345678"}, {"ota", "the main password"}};
  WiFi.state = WL_CONNECTED;
  setup();
  world.events.push_back({world.ms, WORLD, 0, listen});
  for (;;) {
    loop();
    world.pass(1);
  }
}
