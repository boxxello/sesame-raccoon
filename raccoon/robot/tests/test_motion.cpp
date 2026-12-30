// STOP, falls, silent phones and walk of the REAL robot program, with a fake clock and fake motors (fake_arduino.h).
// Run with ./run.sh
#include "robot.h"
#include <sstream>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

// Every trial runs in its own process, so each one starts from a robot just switched on. What it finds comes back here.
struct Shared {
  int trials, checks, bad;
  unsigned long number;
} *shared;

std::string trialName;

void check(bool ok, const std::string &what) {
  shared->checks++;
  if (ok) return;
  if (++shared->bad <= 60) printf("  BAD  %s: %s\n", trialName.c_str(), what.c_str());
}

template <typename F>
void trial(const std::string &name, F f) {
  fflush(stdout);
  if (!fork()) {
    trialName = name;
    setup();
    f();
    fflush(stdout);
    _exit(0);
  }
  int status;
  wait(&status);
  shared->trials++;
  if (status) {
    shared->bad++;
    printf("  BAD  %s: the program crashed\n", name.c_str());
  }
}

// ---- What happens, and when (ms after power-on)
void at(unsigned long ms, Where where, std::function<void()> what, int phone = 0) {
  world.events.push_back({ms + 1000, where, phone, what});
}

void say(unsigned long ms, const std::string &message, int phone = 0) {
  at(ms, PHONE, [=] { ws.handler(phone, WStype_TEXT, (uint8_t *)message.data(), message.size()); }, phone);
}

void leave(unsigned long ms, int phone = 0) {
  at(ms, PHONE, [=] { ws.handler(phone, WStype_DISCONNECTED, nullptr, 0); }, phone);
}

void hold(unsigned long from, unsigned long to, const std::string &stick, int phone = 0, int every = 120) {
  for (; from < to; from += every) say(from, "g " + stick, phone);
}

void web(unsigned long ms, const std::string &url, int code = 200) {
  at(ms, WEB, [=] {
    int got = server.request(url);
    if (code) check(got == code, url + " answered " + std::to_string(got));
  });
}

void type(unsigned long ms, const std::string &line) {
  at(ms, CABLE, [=] { world.cable += line + "\n"; });
}

void then(unsigned long ms, std::function<void()> what) {
  at(ms, WORLD, what);
}

void run(unsigned long ms) {
  world.end = ms + 1000;
  try {
    for (;;) {
      loop();
      world.pass(1);
    }
  } catch (TimeUp) {
  }
}

// The number of STOPs in the news, "|3": what follows is for the map.
std::string toldStops() {
  std::istringstream in(ws.news);
  std::string field;
  for (int i = 0; i < 11; i++) field = "", std::getline(in, field, '|');
  return "|" + field;
}

int attached() {
  int n = 0;
  for (Servo &s : servos) n += s.attached();
  return n;
}

bool standing() {
  for (int i = 0; i < 8; i++)
    if (fabsf(readAngle(i) - STANDING[i]) > 1) return false;
  return true;
}

// From now on not a single write, all motors off.
void mustBeCut(const std::string &when, unsigned long from, unsigned long to) {
  static std::map<std::string, int> before;
  then(from, [=] {
    before[when] = world.writes;
    check(!attached(), when + ": motors still on " + std::to_string(attached()));
  });
  then(to, [=] {
    check(world.writes == before[when], when + ": writes afterwards " + std::to_string(world.writes - before[when]));
    check(!attached(), when + ": motors on again " + std::to_string(attached()));
    check(currentCommand == "", when + ": still doing " + currentCommand);
  });
}

const char *const ALL[] = {"up",     "down",   "sleep", "stretch", "wag",     "spin",     "race",
                           "square", "home",   "box",    "stand", "rest",    "forward", "backward", "left",
                           "right",  "wave",   "dance", "swim",    "point",   "pushup",   "bow",
                           "cute",   "freaky", "worm",  "shake",   "shrug",   "dead",     "crab",
                           "level"};

// How long a move lasts from the start (sitting or standing), until the last write.
unsigned long lengthOf(const std::string &move, bool fromStanding) {
  trial("length of " + move, [&] {
    if (fromStanding) say(10, "p up");
    say(3000, "p " + move);
    run(33000);
    shared->number = world.lastWrite - 4000;
  });
  return shared->number;
}

// STOP in every move, at many instants, in the four ways it can arrive.
void stopEverywhere() {
  int way = 0;
  for (std::string move : ALL)
    for (bool fromStanding : {false, true}) {
      unsigned long length = lengthOf(move, fromStanding);
      std::vector<unsigned long> when = {5,    40,   90,   200,  450,  800,  1300, 1700,
                                         2100, 2600, 3300, 4100, 5200, 6500, 8000, 11000};
      if (move == "dance") when.insert(when.end(), {4900, 5050, 5300, 6000, 15000, 25000, 29000, 29800, 30000, 34000});
      for (unsigned long before : {30, 90, 150, 190})  // the final return to standing
        if (length > before) when.push_back(length - before);
      for (unsigned long t : when) {
        const char *const WAYS[] = {"its phone", "another phone", "web request", "cable"};
        way = (way + 1) % 4;
        trial(move + (fromStanding ? " from standing" : " from sitting") + ", STOP after " + std::to_string(t) +
                  " ms from " + WAYS[way],
              [&] {
                if (fromStanding) say(10, "p up");
                say(3000, "p " + move);
                unsigned long s = 3000 + t;
                if (way < 2) say(s, "s", way);
                if (way == 2) web(s, "/cmd?stop=1");
                if (way == 3) type(s, "stop");
                // The time to notice it: a frame or two (the screen takes 25 ms); one letter of "stop" per frame.
                unsigned long noticed = s + (way == 3 ? 160 : 80);
                mustBeCut("STOP", noticed, noticed + 40000);
                then(noticed + 300, [] { check(currentFaceName == "idle", "face " + currentFaceName); });
                then(noticed + 1000, [] { check(ws.news[0] == '|', "the page still shows " + ws.news); });
                // It is not broken: a new order works.
                say(noticed + 40100, "p up");
                then(noticed + 43000, [] { check(attached() == 8 && standing(), "does not stand up after STOP"); });
                run(noticed + 43500);
              });
      }
    }
}

int wiredPins() {
  return std::count(wired, std::end(wired), true);
}

// Exactly zero writes from the moment the message is handled, in the walk and in the dance.
void stopAtOnce() {
  for (std::string move : ALL)
    for (int t : {100, 700, 2300, 5400})
      trial(move + ", writes after STOP", [&] {
        static int writes;
        static unsigned long stop = 0;
        say(3000, "p " + move);
        for (int i = t; i < t + 100; i++)  // the STOP itself takes some time
          then(3000 + i, [] { check(!stop || world.ms == stop || !wiredPins(), "pulses during the STOP"); });
        at(3000 + t, PHONE, [] {
          stop = world.ms;
          ws.handler(0, WStype_TEXT, (uint8_t *)"s", 1);
          writes = world.writes;
          check(!attached() && !wiredPins(), "motors on right after STOP");
          // A second phone in the same round, and the same phone: too late, they were behind the STOP.
          ws.handler(1, WStype_TEXT, (uint8_t *)"g 0 1", 5);
          ws.handler(1, WStype_TEXT, (uint8_t *)"p dance", 7);
          check(server.request("/cmd?pose=up") == 409, "an order in the same round as STOP was accepted");
          check(server.request("/cmd?motor=1&value=20") == 409, "a slider in the same round as STOP was accepted");
        });
        run(3000 + t + 30000);
        check(world.writes == writes, "writes " + std::to_string(world.writes - writes));
        check(!attached() && !wiredPins(), "motors on");
      });
  // The PWM goes on when only the program starts again: at power-on nothing may be connected to the motors.
  trial("the program starts again while the robot stands", [] {
    for (int p : servoPins) wired[p] = true;
    wired[TAIL_PIN] = wired[PAN_PIN] = true;
    setup();
    check(!wiredPins(), "legs powered without the program knowing it");
  });
}

// Somebody presses STOP while a PC, or a finger on another phone, goes on sending the stick (phone 1).
void stopAgainstStick() {
  const char *const WAYS[] = {"another phone", "a web request", "the cable"};
  for (int way = 0; way < 3; way++)
    for (bool gap : {false, true})
      for (bool rising : {false, true}) {  // STOP while it is still standing up, or while it walks
        trial(std::string("stick sent for 5 s after a STOP from ") + WAYS[way] + (gap ? ", with a gap of 400 ms" : "") +
                  (rising ? ", still standing up" : ""),
              [&] {
                unsigned long stop = rising ? 3700 : 7000, end = stop + 5000;
                hold(3000, gap ? stop + 200 : end, "0 1", 1, 100);
                if (gap) hold(stop + 600, end, "0 1", 1, 100);
                if (way == 0) say(stop, "s", 0);
                if (way == 1) web(stop, "/cmd?stop=1");
                if (way == 2) type(stop, "stop");
                mustBeCut("STOP", stop + (way == 2 ? 160 : 80), end + 100);
                // The finger is lifted and comes back: it works at once.
                say(end + 110, "r", 1);
                then(end + 200, [] { check(!attached(), "lifting the finger made it stand up"); });
                hold(end + 210, end + 2500, "0 1", 1, 100);
                then(end + 300, [] { check(currentCommand == "drive" && attached(), "a new touch does not work"); });
                run(end + 2500);
              });
      }
  auto after = [](const std::string &name, std::function<void()> what, unsigned long when, bool drives) {
    trial("after a STOP: " + name, [&] {
      hold(3000, 7100, "0 1", 1, 100);
      say(7100, "s", 0);
      what();
      then(when, [=] { check((currentCommand == "drive") == drives, "doing '" + currentCommand + "'"); });
      run(when + 10);
    });
  };
  after("a stick that comes back after 1.3 s", [] { hold(8400, 12000, "0 1", 1); }, 11900, false);
  after("a stick that comes back after 1.6 s", [] { hold(8700, 9000, "0 1", 1); }, 8900, true);
  after(
      "a held finger that passes through the centre",
      [] { hold(7200, 8000, "0 1", 1), hold(8000, 8500, "0 0", 1), hold(8500, 9000, "0 1", 1); }, 8900, false);
  after("the finger of a third phone", [] { hold(7200, 9000, "0 1", 1), hold(7300, 9000, "0 1", 2); }, 7500, true);
  after("the same finger after an accepted move", [] { say(7300, "p up", 1), hold(7400, 9000, "0 1", 1); }, 8900, true);
  after(
      "the same finger after a new connection",
      [] {
        leave(7200, 1);
        at(7250, PHONE, [] { ws.handler(1, WStype_CONNECTED, nullptr, 0); }, 1);
        hold(7300, 9000, "0 1", 1);
      },
      8900, true);
  trial("at power-on the place of a blocked stick is taken by a new phone", [] {
    hold(20, 200, "0 1", 1);
    say(200, "s", 0);
    leave(250, 1);
    hold(300, 1400, "0 1", 1);
    then(1300, [] { check(currentCommand == "drive", "the first touch of the new phone is refused"); });
    run(1400);
  });
  after("the finger that pressed STOP", [] { say(7150, "s", 1), hold(7300, 9000, "0 1", 1); }, 8900, true);
  trial("a blocked stick is as good as nothing", [] {
    hold(3000, 20000, "0 1", 1);
    say(5000, "s", 0);
    say(6000, "p dance", 2);
    leave(20000, 1);  // it is not the one that drives
    then(21000, [] { check(currentCommand == "dance", "it ended the dance of another phone"); });
    run(21100);
  });
  trial("a blocked stick does not keep it awake", [] {
    hold(3000, 80000, "0 1", 1);
    say(5000, "s", 0);
    run(70000);
    check(lowPower, "still awake");
  });
  for (std::string message : {"r", "g 0 0"}) {
    for (int phone : {0, 1})  // the one that started the dance, another one
      trial("finger lifted from the joystick during a dance, " + message, [&] {
        say(3000, "p dance", 0);
        say(5000, message, phone);
        then(6000, [] { check(currentCommand == "dance", "the dance has ended"); });
        run(6010);
      });
    trial("another finger lifted during a walk, " + message, [&] {
      say(10, "p up");
      hold(3000, 6000, "0 1", 0);
      say(5000, message, 1);
      then(5020, [] { check(currentCommand == "drive", "ended by the wrong phone"); });
      run(5100);
    });
  }
}

// A stick carries the number of STOPs that its sender knew when the finger went down. The messages of a phone that has
// lost the Wi-Fi for a while arrive all together, long after a STOP: they must not count, however long the gap was.
void lateSticks() {
  for (int gap : {1200, 1600, 1800, 2200, 2700, 3500, 6000})
    for (bool early : {true, false})  // STOP at the beginning of the gap, at the end
      trial("STOP from another phone, sticks that arrive " + std::to_string(gap) + " ms late", [&] {
        unsigned long stop = early ? 7050 : 6950 + gap, back = 7000 + gap;
        hold(3000, 7000, "0 1 0", 1, 100);
        say(stop, "s", 0);
        for (int i = 0; i < 25; i++) say(back + i, "g 0 1 0", 1);
        say(back + 30, "r", 1);
        mustBeCut("STOP", stop + 80, back + 20000);
        hold(back + 20100, back + 21000, "0 1 1", 1);
        then(back + 20900, [] { check(currentCommand == "drive", "a new touch does not work"); });
        run(back + 21000);
      });
  trial("a phone that touches before the news of the STOP has arrived", [] {
    hold(3000, 5000, "0 1 0", 1);
    say(5000, "s", 0);
    hold(5020, 7000, "0 1 0", 2);
    mustBeCut("STOP", 5080, 7000);
    run(7010);
  });
  trial("the number of STOPs, for the phones and for the PC", [] {
    say(3000, "s");
    web(3500, "/cmd?stop=1");
    type(4000, "stop");
    then(4100, [] {
      check(toldStops() == "|3", "the phones read " + ws.news);
      server.request("/body");
      check(server.text.find("\"stops\":3}") != std::string::npos, "the PC reads " + server.text);
    });
    run(4600);
  });
  for (int time : {1700, 4000})
    trial("stuck for " + std::to_string(time) + " ms while it sends the news, finger lifted meanwhile", [&] {
      hold(3000, 7500, "0 1 0");
      say(7500, "r");
      at(7000, PHONE, [=] { delay(time); }, 4);  // after the sticks of phone 0 have been read
      mustBeCut("stuck", 7000 + time + 100, 7000 + time + 20000);
      run(7000 + time + 20010);
    });
}

// The pages send every STOP on both ways with the same number, "s 17" and /cmd?stop=17. The web copy can come seconds
// later: it must not cut what was ordered in the meantime. Alone, or with another number, it is a STOP like any other.
void twoWays() {
  for (bool stick : {true, false})
    trial(std::string("STOP on both ways, the web copy late, meanwhile ") + (stick ? "the stick" : "Stand up"), [&] {
      say(10, "p up 0");
      say(3000, "s 1766880000123");
      if (stick)
        hold(3600, 9000, "0 1 1");
      else
        say(3600, "p up 1");
      then(3100, [] { check(!attached(), "motors on after STOP"); });
      then(4400, [] { check(attached() == 8, "the new order does not work"); });
      web(4500, "/cmd?stop=1766880000123");
      then(5500, [=] {
        check(attached() == 8 && stops == 1, "cut by the second copy");
        if (stick) check(currentCommand == "drive", "not walking");
      });
      web(5600, "/cmd?stop=1766880000123");  // only one copy is expected: this one counts
      mustBeCut("a second web request", 5700, 9000);
      run(9100);
    });
  for (std::string url : {"/cmd?stop=1", "/cmd?stop=1766880000124"})
    trial("after a STOP on the WebSocket, " + url, [&] {
      say(10, "p up");
      say(3000, "s 1766880000123");
      say(3600, "p dance 1");
      web(4500, url);
      mustBeCut("web STOP", 4580, 9000);
      run(9100);
    });
  // Any program on the network can send "s 1": the web STOP of the PC programs, always 1, must count all the same.
  for (std::string number : {"1", "17", "123456789"})
    trial("after \"s " + number + "\" by another program, the web STOP with the same short number", [&] {
      say(10, "p up");
      say(3000, "s " + number);
      say(3600, "p dance 1");
      web(4500, "/cmd?stop=" + number);
      mustBeCut("web STOP", 4580, 9000);
      run(9100);
    });
  trial("after a STOP without a number, /cmd?stop=", [] {
    say(3000, "s");
    say(3600, "p up");
    web(4500, "/cmd?stop=");
    mustBeCut("web STOP", 4580, 9000);
    run(9100);
  });
  trial("the web copy first: a dance still waiting on the WebSocket does not start", [] {
    say(10, "p up 0");
    web(3000, "/cmd?stop=17");
    say(3400, "p dance 0");
    say(3900, "s 17");
    mustBeCut("STOP", 3080, 9000);
    run(9100);
  });
  for (std::string message : {"p up 0", "p dance 0", "z 0"})
    trial("ordered before a STOP, arrives after it: " + message, [&] {
      say(10, "p up 0");
      say(3000, "s", 1);
      say(3100, message);
      web(3200, "/cmd?motor=1&value=33&stops=0", 409);
      web(3300, "/cmd?pose=wave&stops=0", 409);
      mustBeCut("STOP", 3080, 9000);
      say(9100, "p up 1");
      web(12000, "/cmd?pose=down&stops=1");
      then(11900, [] { check(attached() == 8 && standing(), "the right number does not work"); });
      run(15000);
      check(!attached(), "the right number does not work on the web");
    });
  for (int ms : {3300, 3700, 101000, 103500})  // awake, in low power
    trial("a phone that arrives after " + std::to_string(ms) + " ms", [&] {
      say(1000, "s", 1);
      then(ms, [] { ws.news = ""; });
      at(ms, PHONE, [] { ws.handler(2, WStype_CONNECTED, nullptr, 0); }, 2);
      then(ms + 60, [] {
        bool known = ws.news.size() && toldStops() == "|1";
        check(known, "it does not know the number of STOPs: " + ws.news);
      });
      run(ms + 100);
    });
}

// The finger is lifted: gentle return to standing, and it stays there.
void release() {
  for (std::string message : {"r", "g 0 0"})
    for (int t : {2400, 2550, 2700, 2900})
      trial("walk, then " + message, [&] {
        say(10, "p up");
        hold(2000, 2000 + t, "0 1");
        say(2000 + t, message);
        then(2000 + t + 400, [] {
          check(standing(), "not standing");
          check(attached() == 8, "motors off");
          check(world.lastWrite < world.ms - 100, "still moving");
          check(currentCommand == "", "still doing " + currentCommand);
        });
        run(2000 + t + 60000);
        check(standing() && attached() == 8, "does not stay standing");
      });
  trial("finger lifted while it is still standing up", [] {
    hold(2000, 2400, "0 1");
    say(2400, "r");
    run(6000);
    check(standing(), "left half way");
    check(currentCommand == "", "still doing " + currentCommand);
    check(world.lastWrite - 1000 < 4200, "it walked");
    check(world.biggestStep < 9, "jump of " + std::to_string(world.biggestStep));
  });
  // A tap so short that the walk does not even start must not leave it half way either.
  for (std::string move : {"up", "down"})
    for (int touch : {5, 40, 300, 700, 1000, 1300})
      for (int length : {1, 20, 60})
        trial(move + ", after " + std::to_string(touch) + " ms a tap of " + std::to_string(length) + " ms", [&] {
          if (move == "down") say(10, "p up");
          say(3000, "p " + move);
          say(3000 + touch, "g 0 1");
          say(3000 + touch + length, "r");
          run(8000);
          check(standing() && attached() == 8, "left half way, motors on: " + std::to_string(attached()));
        });
  trial("the shortest tap during the countdown of the dance, motors off", [] {
    say(3000, "p dance");
    say(5000, "g 0 1");
    say(5001, "r");
    run(20000);
    check(!world.writes && !attached(), "it stands up");
  });
  trial("finger lifted with nothing running", [] {
    say(2000, "r");
    say(2200, "g 0 0");
    run(5000);
    check(!world.writes && !attached(), "it moved by itself");
  });
  trial("arrow of the advanced page, then lifted", [] {
    say(10, "p up");
    web(3000, "/cmd?go=left");
    web(5000, "/cmd?release=1");
    then(5400, [] { check(standing() && attached() == 8 && currentCommand == "", "not standing still"); });
    run(5500);
  });
  // The same on the advanced page as it is now: the arrow is sent again and again, like the stick.
  for (std::string end : {"r", "", "s"})
    trial("arrow of the advanced page, then " + (end == "" ? "silence" : end), [&] {
      say(10, "p up");
      for (int t = 3000; t < 5000; t += 120) say(t, "a -1 0 0");
      then(4900, [] { check(currentCommand == "drive" && walkX < -0.9f && walkY == 0, "it does not turn left"); });
      if (end != "") say(5000, end);
      then(6000, [=] {
        check(currentCommand == "" && standing() == (end != "s"), "it goes on");
        check(attached() == (end == "s" ? 0 : 8), "motors on: " + std::to_string(attached()));
      });
      run(6100);
    });
  trial("arrow of the advanced page without the number of STOPs", [] {
    say(3000, "a 0 1");
    run(4000);
    check(!world.writes, "accepted");
  });
  for (std::string move : {"down", "sleep"})
    trial("finger lifted during " + move, [&] {
      say(10, "p up");
      say(3000, "p " + move);
      say(3500, "r");
      run(9000);
      check(!attached() && fabsf(readAngle(R4) - 90) < 1, "did not finish sitting down");
    });
}

// The phone goes away: without a word (vanished), or closing the connection.
void phoneGone() {
  for (std::string move : {"dance", "square"})
    for (int t : {1000, 5300, 6500, 9000, 14000, 26000})
      for (bool vanished : {true, false})
        trial(move + (vanished ? ", phone vanished after " : ", phone closed after ") + std::to_string(t) + " ms", [&] {
          world.turning = [] { return currentCommand == "square" ? -90 * walkX : 0; };  // or it stops at a corner
          say(10, "p up");
          say(3000, "p " + move);
          if (move == "dance" || t < 10000)  // the square lasts 12 s
            then(3000 + t - 10, [=] { check(currentCommand == move.c_str(), "it ended before the phone left"); });
          if (vanished)
            then(3000 + t, [] {
              world.gone[0] = true;
              world.goneAt[0] = world.ms;
            });
          else
            leave(3000 + t);
          unsigned long over = 3000 + t + (vanished ? 6000 : 0) + 2200;
          then(over, [] {
            check(currentCommand == "", "still doing " + currentCommand);
            check(standing(), "not standing");
            world.writes = 0;
          });
          run(over + 290000);
          check(!world.writes, "it moved again");
        });
  for (std::string move : {"dance", "square", "bow", "box"})
    trial(move + ", another phone leaves", [&] {
      say(3000, "p " + move, 1);
      leave(4500, 0);
      then(5500, [=] { check(currentCommand == move.c_str(), "ended with the wrong phone"); });
      run(5600);
    });
  trial("walk, another phone leaves", [] {
    hold(3000, 9000, "0 1", 1);
    leave(6500, 0);
    then(8000, [] { check(currentCommand == "drive", "ended with the wrong phone"); });
    run(8100);
  });
  trial("walk, the phone goes silent", [] {
    say(10, "p up");
    hold(3000, 5000, "0 1");
    then(6000, [] { check(currentCommand == "" && standing() && attached() == 8, "not standing still"); });
    run(6100);
    check(world.lastWrite - 1000 < 5900, "still moving after 0.9 s");
  });
  for (std::string move : {"dance", "square"})
    for (bool cable : {false, true})
      trial(move + (cable ? " from the cable" : " from a web request"), [&] {
        if (cable && move == "square") return;  // the cable has no word for it
        cable ? type(3000, "rn dn") : web(3000, "/cmd?pose=" + move);
        if (move == "dance") {
          then(3000 + 28000, [] { check(currentCommand == "dance", "cut before the end of the dance"); });
          then(3000 + 118000, [] { check(currentCommand == "dance", "ended before 2 minutes"); });
        }
        then(3000 + 122500, [] {
          check(currentCommand == "" && standing(), "still going after 2 minutes");
          world.writes = 0;
        });
        run(400000);
        check(!world.writes, "it danced again");
      });
  trial("the network comes back during a long dance", [] {
    homeSsid = "home";
    WiFi.state = WL_CONNECTED;
    web(3000, "/cmd?pose=dance");
    then(20000, [] {
      WiFi.state = WL_DISCONNECTED;
      world.wifiTries = 0;
      apOn = false;
    });
    then(100000, [] {
      check(currentCommand == "dance", "not dancing");
      check(world.wifiTries > 0, "never tried to join again");
      check(apOn, "its own network is still off");
    });
    run(100100);
  });
}

// It falls (80 degrees) during every move, ramp, wait and hold.
void falls() {
  for (std::string move : ALL)
    for (int t : {0, 300, 900, 1700, 2600, 4000, 5400, 7000, 12000})
      trial(move + ", fall after " + std::to_string(t) + " ms", [&] {
        say(10, "p up");
        say(3000, "p " + move);
        then(3000 + t, [] { world.tilt = 80; });
        bool off = move == "down" || move == "sleep";  // these switch the motors off by themselves
        mustBeCut("fall", 3000 + t + (off ? 2100 : 1250), 60000);
        if (!off)
          then(50000, [] {
            check(fallLock, "not locked");
            check(world.face == "HELP!" || world.face == "AIUTO!", "the screen does not ask for help");
          });
        run(60100);
      });
  trial("fall with the stick held, then upright", [] {
    hold(3000, 14000, "0 1");
    then(6000, [] { world.tilt = 80; });
    then(9000, [] { world.tilt = 0; });
    mustBeCut("fall", 7300, 14800);
    say(14900, "r");
    hold(15000, 17000, "0 1");
    then(16900, [] { check(currentCommand == "drive" && attached() == 8, "a new touch does not start it again"); });
    run(17000);
  });
  trial("a touch that starts while it is still on its side", [] {
    hold(3000, 5000, "0 1");
    then(4500, [] { world.tilt = 80; });
    hold(8000, 12000, "0 1");
    then(10000, [] { world.tilt = 0; });
    mustBeCut("fall", 5800, 12800);
    run(13000);
  });
  trial("orders while it is on its side", [] {
    say(10, "p up");
    then(3000, [] { world.tilt = 80; });
    mustBeCut("fall", 4300, 9000);
    say(5000, "p bow");
    web(5500, "/cmd?pose=up", 409);
    web(6000, "/cmd?motor=3&value=20", 409);
    type(6500, "all 90");
    type(6700, "2 90");
    then(7000, [] { check(world.printed.find("set to") == std::string::npos, "the cable says it has moved them"); });
    type(7000, "rn st");
    then(9100, [] { world.tilt = 0; });
    web(12000, "/cmd?pose=down");
    then(12200, [] { check(attached() && !fallLock, "it does not obey once it is upright"); });
    web(15000, "/cmd?motor=3&value=20");
    then(15200, [] { check(attached() == 1, "the slider does not work once it is upright"); });
    run(16000);
  });
  trial("the sensor dies after a fall", [] {
    say(10, "p up");
    then(3000, [] { world.tilt = 80; });
    then(5000, [] {
      check(fallLock, "not locked");
      world.sensor = false;
    });
    then(6000, [] { world.tilt = 0; });
    say(8000, "p up");
    then(11000, [] { check(attached() == 8 && !fallLock, "it refuses to move for ever"); });
    run(11100);
  });
  trial("the sensor dies during the square", [] {
    say(3000, "p square");
    then(5500, [] { world.sensor = false; });
    then(6500, [] { check(currentCommand == "" && standing(), "it goes on blind"); });
    run(7000);
  });
  trial("the sensor dies while it stands up for the square", [] {
    say(3000, "p square");
    then(3300, [] { world.sensor = false; });
    run(7000);
    check(currentCommand == "" && standing() && attached() == 8, "it drops half way up");
    check(world.face == "SENSOR?" || world.face == "SENSORE?", "the screen does not say why");
  });
  for (std::string move : {"up", "down"})
    for (int t : {100, 300, 700, 1000, 1300})
      trial("without the sensor, Square " + std::to_string(t) + " ms after " + move, [&] {
        world.sensor = false;
        then(6000, [] { check(!bodyOk, "the sensor works"); });
        if (move == "down") say(6010, "p up");
        say(9000, "p " + move);
        say(9000 + t, "p square");
        run(14000);
        check(standing() && attached() == 8 && currentCommand == "", "left half way, on " + std::to_string(attached()));
      });
  trial("the sensor dies during a level walk", [] {
    hold(3000, 12000, "0 1");
    then(6000, [] { world.sensor = false; });
    then(11900, [] { check(currentCommand == "drive" && attached() == 8, "it stops for nothing"); });
    run(12000);
  });
  trial("the fall pulls off the wire of the sensor", [] {
    hold(3000, 12000, "0 1");
    then(5000, [] { world.tilt = 80; });
    then(5560, [] { world.sensor = false; });
    mustBeCut("fall", 5900, 11900);
    run(12000);
  });
  for (int fall : {200, 300, 600})  // the wire can go at the impact, when the smoothed tilt is still far behind
    for (int after : {0, 100, 200})
      trial("it falls in " + std::to_string(fall) + " ms, sensor off " + std::to_string(after) + " ms after", [&] {
        hold(3000, 12000, "0 1");
        for (int t = 0; t <= fall; t += 10) then(5000 + t, [=] { world.tilt = 90.0f * t * t / fall / fall; });
        then(5000 + fall + after, [=] { after == 100 ? world.asleep = true : world.sensor = false; });
        mustBeCut("fall", 5700 + fall + after, 11900);
        run(12000);
      });
  for (int silence : {60, 150, 1000})
    trial("the sensor loses contact for " + std::to_string(silence) + " ms, then it falls", [&] {
      hold(3000, 14000, "0 1");
      then(5000, [] { world.sensor = false; });
      then(5000 + silence, [] { world.sensor = true; });
      then(5250 + silence, [] { world.tilt = 80; });
      mustBeCut("fall", 6550 + silence, 14000);
      run(14100);
    });
  trial("a sensor that gives only zeros", [] {
    then(100, [] { world.asleep = true, world.wakes = false; });
    // Every 5 s it is started again, and for 0.3 s its zeros are not yet an error.
    static bool believed = false;
    for (int t = 1000; t < 16000; t += 50) then(t, [] { believed |= bodyOk; });
    run(16000);
    check(!believed, "zeros taken for a good reading");
  });
  trial("a leg held by a slider, it rolls over slowly", [] {
    web(3300, "/cmd?motor=1&value=100");
    for (int i = 1; i <= 80; i++) then(4000 + 500 * i, [=] { world.tilt = i; });  // too slow for the gyroscope
    run(46000);
    check(fallLock && !attached(), "motors on, tilt " + std::to_string(tilt));
  });
  trial("a leg held by a slider, turned on its back, then the slider again", [] {
    web(3000, "/cmd?motor=1&value=100");
    then(4000, [] { world.tilt = 170, world.carried = 200; });
    then(4500, [] { world.carried = 0; });
    mustBeCut("turned over", 5600, 9000);
    web(10000, "/cmd?motor=1&value=80");
    then(10200, [] { check(attached() == 1, "the legs cannot be tried on its back"); });
    run(10300);
  });
  trial("it falls after a STOP, then the orders", [] {
    say(100, "p up");
    say(2200, "s");
    then(2500, [] { world.tilt = 80; });
    then(4800, [] { world.writes = 0; });
    web(5000, "/cmd?motor=1&value=100", 409);
    web(5200, "/cmd?pose=bow", 409);
    type(5400, "2 90");
    say(5800, "p up");
    run(9000);
    check(!world.writes, "writes on its side " + std::to_string(world.writes));
  });
  trial("a slider holds a leg and it falls", [] {
    web(3000, "/cmd?motor=1&value=100");
    then(4000, [] { world.tilt = 80, world.carried = 200; });
    then(4300, [] { world.carried = 0; });
    mustBeCut("fall", 5250, 20000);
    run(20100);
  });
  trial("switched on upside down in the hand, then put on the floor", [] {
    // setup() has already run: the first readings are taken at 80 degrees.
    world.tilt = 80;
    then(3000, [] { world.tilt = 0; });
    say(9000, "p up");
    hold(12000, 14000, "0 1");
    then(13900, [] { check(currentCommand == "drive" && attached() == 8, "it refuses to walk"); });
    run(14000);
  });
  for (int wait : {300, 1500, 1900, 2600})
    trial("switched on in the hand, Stand up " + std::to_string(wait) + " ms after it is on the floor", [&] {
      world.tilt = 80;
      then(3500, [] { world.carried = 100; });
      then(4000, [] { world.tilt = world.carried = 0; });
      say(4000 + wait, "p up");
      say(9000, "p up");  // at worst the first one is refused
      then(11500, [] { check(attached() == 8 && standing() && !fallLock, "it refuses to stand up"); });
      run(11600);
    });
  trial("on its back, a motor moved from the cable, then upright", [] {
    then(100, [] { world.tilt = 170; });
    type(5000, "0 90");
    then(5500, [] { check(attached() == 1, "the motor does not move"); });
    type(6000, "stop");
    then(8000, [] { world.tilt = 0; });
    say(12000, "p up");
    then(14500, [] { check(attached() == 8 && standing(), "it refuses to stand up"); });
    run(14600);
  });
  trial("first order given while it is carried", [] {
    then(3000, [] { world.tilt = 80, world.carried = 100; });
    say(4000, "p up");
    then(4500, [] {
      check(!attached() && !world.writes, "it moved in the hand");
      world.tilt = world.carried = 0;
    });
    say(8000, "p up");
    then(10500, [] { check(attached() == 8 && standing(), "it refuses to stand up on the floor"); });
    run(10600);
  });
  // An MPU-6050 that has lost its power for a moment sleeps: it answers, but only zeros.
  trial("the sensor sleeps during a dance, then it falls", [] {
    say(3000, "p dance");
    then(9000, [] { world.asleep = true; });
    then(9200, [] { world.tilt = 80; });
    mustBeCut("fall", 10800, 20000);
    run(20100);
  });
  trial("the sensor sleeps after a fall", [] {
    world.wakes = false;
    say(10, "p up");
    then(3000, [] { world.tilt = 80; });
    then(5000, [] { world.asleep = true; });
    then(6000, [] { world.tilt = 0; });
    say(8000, "p up");
    then(11000, [] { check(attached() == 8 && !fallLock, "it refuses to move for ever"); });
    run(11100);
  });
  trial("the sensor sleeps during the square", [] {
    say(3000, "p square");
    then(5500, [] { world.asleep = true; });
    then(6500, [] { check(currentCommand == "" && standing(), "it goes on blind"); });
    run(7000);
  });
  trial("the heading counts the jerks of the steps, with readings that come late", [] {
    run(4000);
    world.end = ~0UL;
    currentCommand = "drive";
    // It turns by jerks, three in a second; at each one the screen or the Wi-Fi keeps the program for 60 ms.
    static unsigned long start;
    start = millis();
    world.turning = [] { return 60 + 200 * sinf((millis() - start) * 2 * PI / 300); };
    readBody();
    float before = heading;
    for (int step = 0; step < 100; step++) {
      for (int i = 0; i < 24; i++) world.pass(10), readBody();
      world.pass(60);
      readBody();
    }
    float turned = heading - before;
    check(fabsf(turned - 60 * 30) < 120, "it has turned by 1800 degrees, it counts " + std::to_string(turned));
  });
  trial("the correction of the compass, and only good ones", [] {
    for (std::string m : {"d x", "d nan", "d 0", "d 0.8", "d 1.2", "d inf"}) say(1000, m);
    then(1500, [] { check(compassScale == 1 && !attached(), "a wrong number counts"); });
    say(2000, "d 1.05");
    hold(3000, 5000, "1 0 0");
    world.turning = [] { return currentCommand == "drive" ? -100 : 0; };
    static float before;
    then(3500, [] { before = heading; });
    then(4500, [] {
      check(fabsf(before - heading - 105) < 3, "100 real degrees become " + std::to_string(before - heading));
    });
    run(5100);
  });
  trial("turned over in one go: no invalid number", [] {
    then(3000, [] { world.tilt = 180; });
    then(3400, [] { world.tilt = 0; });
    then(3800, [] { world.tilt = 180; });
    run(8000);
    check(isfinite(tilt) && isfinite(heading), "invalid number");
  });
  trial("turned over: a reading in which up and down cancel out exactly", [] {
    run(4000);
    world.end = ~0UL;
    currentCommand = "forward";  // at rest the heading is not updated
    float k = 10000 / 1e6f * 3, z = -k / (1 - k);
    for (int i = 0; i < 4000; i++) z = nextafterf(z, -1);
    while (z + (1 - z) * k != 0 && z < 0) z = nextafterf(z, 1);
    world.pass(10);
    readBody();
    upNow[0] = upNow[1] = 0;
    upNow[2] = z;
    world.pass(10);
    readBody();
    check(upNow[2] == 0, "the test does not reach zero: " + std::to_string(upNow[2]));
    world.pass(10);
    readBody();
    check(isfinite(tilt) && isfinite(heading), "invalid number");
  });
}

// Standing or holding a pose without orders: after 5 minutes it goes limp, without a single movement.
void limp() {
  struct {
    const char *name;
    std::function<void()> start;
  } holds[] = {{"standing", [] { say(3000, "p up"); }},
               {"after a walk", [] { hold(3000, 9000, "0 1"), say(9000, "r"); }},
               {"dead", [] { say(3000, "p dead"); }},
               {"stand", [] { say(3000, "p stand"); }},
               {"slider", [] { web(3000, "/cmd?motor=1&value=100"); }}};

  for (auto &h : holds)
    trial(std::string("5 minutes, ") + h.name, [&] {
      h.start();
      // Screen and settings are not orders to move.
      for (int s = 20; s < 330; s += 10) say(s * 1000, s % 20 ? "l 2" : "f happy");
      then(20000, [] { world.writes = 0; });
      then(295000, [] { check(attached() > 0, "too early"); });
      run(312000);
      check(!attached(), "motors still on after 5 minutes");
      check(!world.writes, "it moved by itself");
    });
}

// The program is stuck on the network for a while in the middle of a move.
void stuck() {
  // The wires of the sensor and of the screen are the same two: when they are stuck a STOP must not wait for them.
  for (int t = 0; t < 700; t += 70)
    trial("the wires of sensor and screen stuck, STOP after " + std::to_string(t) + " ms", [&] {
      hold(3000, 6000 + t, "0 1");
      then(5000, [] { world.busStuck = true; });
      say(6000 + t, "s");
      mustBeCut("STOP", 6160 + t, 12000);
      run(12100);
    });
  for (std::string move : {"forward", "box", "dance", "bow", "up", "down", "race"})
    for (int time : {900, 2000, 9000})
      trial(move + ", stuck for " + std::to_string(time) + " ms", [&] {
        unsigned long when = move == "dance" ? 12000 : 3700;
        if (move == "down") say(10, "p up");
        say(3000, "p " + move);
        at(when, WEB, [=] { delay(time); });
        if (time < 1500)
          then(when + time + 100, [=] { check(attached() == 8 || move == "down", "cut for a short wait"); });
        else
          mustBeCut("stuck", when + time + 60, when + time + 30000);
        run(when + time + 30100);
      });
  for (bool overWeb : {false, true})
    trial(std::string("stuck between the order and the first movement, ") + (overWeb ? "web request" : "phone"), [&] {
      if (overWeb)
        web(3000, "/cmd?pose=up");
      else
        say(3000, "p up");
      at(3000, PHONE, [] { delay(2100); }, 1);
      run(6000);
      check(!world.writes && !attached(), "an old order starts, writes " + std::to_string(world.writes));
      check(currentCommand == "", "still doing " + currentCommand);
    });
  trial("an order that has waited while the program was stuck", [] {
    at(3000, WEB, [] { delay(2100); });
    say(3050, "p up");
    then(6000, [] { check(!world.writes, "an old order starts, writes " + std::to_string(world.writes)); });
    say(6100, "p up");
    run(9000);
    check(standing() && attached() == 8, "a new order does not work");
  });
  // The network hands over one message of each phone at a time: the order can come a round after the end of the wait.
  for (int time : {2100, 6000})
    for (std::string first : {"m 0", "l 2", "f happy", "r", "web request"})
      trial("stuck for " + std::to_string(time) + " ms, " + first + " and then an order are waiting", [&] {
        at(3000, first == "web request" ? PHONE : WEB, [=] { delay(time); });
        if (first == "web request") {
          web(3040, "/getSettings");
          web(3050, "/cmd?pose=up&stops=0", 409);
        } else {
          say(3040, first);
          say(3050, "p up 0");
        }
        then(3000 + time + 3000, [] {
          check(!world.writes, "an old order starts, writes " + std::to_string(world.writes));
          check(toldStops() == "|1", "the phones do not know: " + ws.news);
        });
        say(3000 + time + 3100, "p up 1");
        run(3000 + time + 6000);
        check(standing() && attached() == 8, "a new order does not work");
      });
  trial("a long start is not a wait", [] {
    delay(5000);  // the home Wi-Fi does not answer
    setup();
    run(8000);
    check(!stops, "it starts counting from " + std::to_string(stops));
  });
  trial("a stick pushed while the program was stuck", [] {
    say(10, "p up 0");
    at(3000, WEB, [] { delay(6000); });
    say(3300, "m 0");
    hold(3500, 4500, "0 1 0");
    say(4500, "r");
    then(2990, [] { world.writes = 0; });
    run(12000);
    check(!world.writes && attached() == 8, "it walks now, writes " + std::to_string(world.writes));
  });
  // Shorter than that the move goes on, from where it was: the legs do not jump to where they should be by now.
  for (std::string move : {"up", "down"})
    for (int time : {200, 400, 700, 1000, 1400})
      trial(move + ", the network waits " + std::to_string(time) + " ms", [&] {
        if (move == "down") say(10, "p up");
        say(3000, "p " + move);
        at(move == "up" ? 3800 : 3200, WEB, [=] { delay(time); });
        run(8000);
        check(world.biggestJump < 9, "jump of " + std::to_string(world.biggestJump) + " degrees");
        check(move == "up" ? standing() && attached() == 8 : !attached(), "it does not get to the end");
      });
  for (std::string move : {"stretch", "wag", "wave", "box", "dance"})
    for (int t = 200; t < 7000; t += 400)
      trial(move + ", the network waits 700 ms after " + std::to_string(t) + " ms", [&] {
        if (move != "dance") say(10, "p up");  // the dance has its own way to stand up, after the countdown
        say(3000, "p " + move);
        at(3000 + t + (move == "dance" ? 5000 : 0), WEB, [] { delay(700); });
        run(17000);
        check(world.biggestJump < 25, "jump of " + std::to_string(world.biggestJump) + " degrees");
        check(move == "dance" ? currentCommand == "dance" : currentCommand == "" && standing(), "it does not go on");
      });
}

// Motors that are off come on one at a time, and the robot is never left with only some of its legs powered.
void comingOn() {
  // Most motors that came on within 15 ms.
  auto together = [] {
    static unsigned long on[8];
    static bool before[8];
    static int most = 0;
    for (int t = 0; t < 9000; t++)
      then(t, [] {
        int n = 0;
        for (int i = 0; i < 8; i++) {
          bool now = servos[i].attached();
          if (now && !before[i]) on[i] = world.ms;
          before[i] = now;
          n += now && world.ms - on[i] < 15;
        }
        most = max(most, n);
      });
    then(8999, [] { check(most == 1, "together: " + std::to_string(most)); });
  };
  for (std::string move : ALL)
    for (bool afterStop : {false, true})
      trial(move + (afterStop ? " after a STOP" : " from sitting") + ", motors that come on", [&] {
        web(100, "/setSettings?motorCurrentDelay=0");
        if (afterStop) say(200, "p up"), say(2500, "s");
        together();
        say(3000, "p " + move);
        run(9100);
      });
  trial("walk after a STOP, motors that come on", [&] {
    say(200, "p up");
    say(2500, "s");
    together();
    hold(3000, 9000, "0 1");
    run(9100);
  });
  for (int touch : {20, 60, 120, 300})
    trial("STOP, then a touch of " + std::to_string(touch) + " ms", [&] {
      say(10, "p up");
      say(3000, "s");
      hold(5000, 5000 + touch, "0 1");
      say(5000 + touch, "r");
      then(7500,
           [] { check(attached() == 8 && standing() && idleActive, "motors on: " + std::to_string(attached())); });
      run(7600);
    });
  // The first pulse of a leg that comes on must not be the last one of the leg that had its PWM channel.
  for (const char *move : {"up", "down", "stand", "rest", "wag", "dance"})
    for (int t = 0; t < 20; t += 3)
      trial(std::string("STOP while standing, then ") + move + ", first pulses, " + std::to_string(t), [&] {
        say(10, "p up");
        say(3000 + t, "s");
        web(3022 + t, std::string("/cmd?pose=") + move);
        run(10000);
        check(world.wrongPulse < 2, "wrong by " + std::to_string(world.wrongPulse) + " degrees");
      });
  trial("the phone leaves at the first leg of a pose", [&] {
    web(1000, "/setSettings?motorCurrentDelay=200");
    say(3000, "p bow");
    leave(3050);
    together();
    then(4500, [] { check(attached() == 8 && standing(), "it does not go back to standing"); });
    run(9100);
  });
  trial("STOP while the motors come on", [] {
    say(10, "p up");
    say(3000, "s");
    say(5000, "p dance");
    say(10080, "s");  // the countdown is over at 10000
    mustBeCut("STOP", 10120, 20000);
    run(20100);
  });
}

// Walk: how far the legs jump, in degrees every 15 ms.
void walkSmoothly() {
  auto jump = [](const std::string &name, std::function<void()> orders, unsigned long from, unsigned long to) {
    trial(name, [&] {
      say(10, "p up");
      orders();
      then(from, [] { world.biggestStep = 0; });
      then(to, [] { shared->number = world.biggestStep * 100; });
      run(to + 10);
    });
    return shared->number / 100.0f;
  };
  float normal = jump("walk", [] { hold(3000, 8000, "0 1"); }, 4500, 7900);
  float before = 0, reverse = jump("walk back", [] { hold(3000, 8000, "0 -1"); }, 4500, 7900);
  printf("  normal walk: at most %.1f degrees every 15 ms, back %.1f\n", normal, reverse);
  for (const char *end : {"r", "s"})
    for (int quarter = 0; quarter < 4; quarter++) {
      unsigned long stop = 6000 + quarter * 179;  // a step lasts 714 ms
      float j = jump(
          "start again", [&] { hold(3000, stop, "0 1"), say(stop, end), hold(stop + 1000, stop + 3000, "0 1"); },
          stop + 900, stop + 2900);
      before = max(before, j);
      trialName = "start again after " + std::string(end) + ", quarter " + std::to_string(quarter);
      check(j < normal + 8, "jump of " + std::to_string(j) + " degrees");
    }
  printf("  start again from standing or from a STOP: at most %.1f\n", before);
  before = 0;
  for (int t = 0; t < 720; t += 60) {
    unsigned long turn = 6000 + t;
    float j = jump(
        "forward to back", [&] { hold(3000, turn, "0 1"), hold(turn, turn + 1500, "0 -1"); }, turn - 20, turn + 1400);
    float k = jump(
        "back to forward", [&] { hold(3000, turn, "0 -1"), hold(turn, turn + 1500, "0 1"); }, turn - 20, turn + 1400);
    before = max(before, max(j, k));
  }
  trialName = "forward to back";
  printf("  forward to back and the other way: at most %.1f\n", before);
  check(before < normal + 1.5f, "jump of " + std::to_string(before) + " degrees");
  trial("a move right after a STOP", [] {
    say(10, "p up");
    hold(3000, 5000, "0 1");
    say(5000, "s");
    say(6000, "p wag");
    then(5900, [] { world.biggestStep = 0; });
    run(7700);
    check(world.biggestStep < 9, "jump of " + std::to_string(world.biggestStep));
  });
  // The advanced page: its speed setting changes the steps, and only there.
  auto steps = [](const std::string &settings, const std::string &move) {
    trial("speed", [&] {
      if (settings != "") web(2000, "/setSettings?frameDelay=" + settings);
      say(10, "p up");
      if (move == "drive")
        hold(3000, 9000, "0 1");
      else if (move == "arrow")
        for (int t = 3000; t < 9000; t += 120) say(t, "a 0 1 0");
      else
        web(3000, "/cmd?go=" + move);
      static int n;
      static bool raised;
      for (int t = 4000; t < 9000; t += 10)
        then(t, [] {
          bool now = readAngle(L3) > 25;
          n += now && !raised;
          raised = now;
        });
      run(9000);
      shared->number = n;
    });
    return (int)shared->number;
  };
  trialName = "speed setting";
  check(abs(steps("", "forward") - 7) <= 1 && abs(steps("100", "forward") - 7) <= 1, "normal speed changed");
  check(abs(steps("", "arrow") - 7) <= 1, "normal speed of an arrow changed");
  check(abs(steps("200", "arrow") - 3) <= 1 && abs(steps("60", "arrow") - 12) <= 1, "an arrow does not follow it");
  check(abs(steps("200", "forward") - 3) <= 1, "200 ms is not slower");
  check(abs(steps("60", "forward") - 12) <= 1, "60 ms is not faster");
  check(abs(steps("200", "drive") - 8) <= 1, "it changes the joystick too");  // 1.7 steps/s
}

// Sliders and cable: only real numbers, never past 180, and low power.
void smallThings() {
  trial("sliders", [] {
    int ms = 2000;
    for (std::string v : {"bad", "", "181", "-5", "1e2", "9999", "4x"}) web(ms += 50, "/cmd?motor=1&value=" + v, 400);
    for (std::string m : {"9", "0", "1X", "12", "", "R9"}) web(ms += 50, "/cmd?motor=" + m + "&value=90", 400);
    then(ms += 50, [] { check(!attached(), "a wrong value moved a motor"); });
    web(ms += 50, "/cmd?motor=R2&value=100");
    then(ms += 50, [] { check(attached() == 1 && readAngle(R2) == 100, "the slider does not work"); });
    type(ms += 50, "0 360");
    then(ms += 500, [] { check(readAngle(0) == 180, "impossible angle kept: " + std::to_string(readAngle(0))); });
    run(ms + 10);
  });
  // The sliders of the page start at 90: one touch must not send a standing robot's leg there in one jump.
  for (bool afterStop : {false, true})
    trial(std::string("sliders while it stands") + (afterStop ? ", after a STOP" : ""), [&] {
      say(10, "p up");
      if (afterStop) say(2500, "s");
      then(2900, [] { world.writes = 0; });
      for (int m = 1; m <= 8; m++) web(3000 + m * 50, "/cmd?motor=" + std::to_string(m) + "&value=91", 409);
      then(3900, [] { check(!world.writes, "a leg jumps, writes " + std::to_string(world.writes)); });
      say(4000, "p down");
      for (int m = 1; m <= 8; m++) web(7000 + m * 50, "/cmd?motor=" + std::to_string(m) + "&value=91");
      run(8000);
      check(attached() == 8 && readAngle(4) == 91, "they do not work once it is sitting");
    });
  trial("sliders before the first order: every angle, all the legs", [] {
    for (int m = 1; m <= 8; m++)
      for (int v : {0, 180, 45, 135, 0})
        web(2000 + m * 200 + v, "/cmd?motor=" + std::to_string(m) + "&value=" + std::to_string(v));
    run(5000);
    check(attached() == 8, "motors on: " + std::to_string(attached()));
  });
  trial("a slider during a move", [] {
    say(3000, "p box");
    for (int t = 3500; t < 13000; t += 250) web(t, "/cmd?motor=1&value=20", 409);
    run(13000);
  });
  trial("Low power, already asleep", [] {
    then(70000, [] { check(lowPower, "it never falls asleep"); });
    say(71000, "z");
    run(75000);
    check(!world.writes, "it moved");
    check(lowPower, "it woke up");
  });
  trial("Low power, standing", [] {
    say(3000, "p up");
    say(6000, "z");
    then(8200, [] { check(!attached() && lowPower, "it does not sit down and sleep at once"); });
    web(9000, "/cmd?motor=1&value=100");
    then(9100, [] { check(!lowPower, "a slider does not wake it up"); });
    run(9200);
  });
  trial("battery", [] {
    then(2000, [] { volts = 6.98f; });
    then(4000, [] { check(ws.news.find("|6.98|") != std::string::npos, "sent as " + ws.news); });
    say(4100, "c");
    say(4200, "c abc");
    then(4300, [] { whUsed = BATTERY_WH - 0.001f; });
    then(30000, [] { prefs.writes = 0; });
    run(400000);
    check(whUsed == BATTERY_WH, "used " + std::to_string(whUsed) + " Wh out of 5.9");
    check(!prefs.writes, "it keeps writing to the memory");
  });
  trial("boxer theme, countdown of the dance", [] {
    say(1000, "t 1");
    say(3000, "p dance");
    then(8100, [] { check(!raccoonOn && eyeMode == EYES_BOXER, "the raccoon shows up"); });
    run(8200);
  });
  trial("STOP while the cable moves the motors, then rest", [] {
    say(1000, "p up");
    type(5000, "all 90");
    say(5030, "s");
    web(8000, "/cmd?pose=rest");
    run(12000);
    check(fabsf(readAngle(R3) - 90) < 1 && fabsf(readAngle(R4) - 90) < 1, "it stands up by itself");
  });
  trial("cable: STOP while it moves all the motors", [] {
    web(1000, "/setSettings?motorCurrentDelay=200");
    type(3000, "all 37");
    type(3050, "stop");
    mustBeCut("STOP", 3250, 6000);
    run(6100);
    check(world.printed.find("set to") == std::string::npos, "it says that it has moved them all");
  });
  trial("cable: STOP half typed while it moves all the motors", [] {
    type(3000, "all 37");
    at(3130, CABLE, [] { world.cable += "st"; });
    at(3400, CABLE, [] { world.cable += "op\n"; });
    mustBeCut("STOP", 3480, 6000);
    run(6100);
  });
  trial("cable: stuck while it moves all the motors", [] {
    type(3000, "all 37");
    at(3050, WEB, [] { delay(2100); });
    run(6000);
    check(world.writes <= 3 && !attached(), "it goes on, writes " + std::to_string(world.writes));
  });
  trial("cable: all the motors, one motor, home line while they are on", [] {
    type(3000, "all 60");
    type(4000, "2 100");
    type(5000, "@home\tMy net\t12345678\ta main password");
    then(5500, [] {
      check(readAngle(0) == 60 && readAngle(7) == 60 && readAngle(2) == 100, "the motors are not where they should be");
      check(world.printed.find("All servos set to 60") != std::string::npos, "no answer to all");
      check(world.printed.find("Servo 2 set to 100") != std::string::npos, "no answer to 2");
      check(!world.restarts && attached() == 8, "it restarts with the motors on");
      check(world.printed.find("busy: send stop first") != std::string::npos, "the home line is not refused");
      check(world.printed.find("My net") == std::string::npos, "it prints the line");
    });
    type(6000, "stop");
    type(7000, "@home\tMy net\t12345678\ta main password");
    run(8000);
    check(world.restarts == 1 && prefs.texts["ssid"] == "My net", "home not saved after a STOP");
  });
  trial("cable: a home line without its end while it stands, STOP from the phone", [] {
    say(10, "p up");
    at(3000, CABLE, [] { world.cable += "@home\tMy net"; });
    say(3100, "s");
    mustBeCut("STOP", 3180, 6000);
    run(6100);
  });
  trial("home line on the cable during a dance, then stop", [] {
    web(1000, "/cmd?pose=dance");
    type(9000, "@home\tMy net\t12345678\ta main password");
    type(9500, "stop");
    mustBeCut("STOP", 9700, 30000);
    then(30000, [] { check(world.printed.find("My net") == std::string::npos, "it prints the line"); });
    run(30100);
  });
  for (bool cable : {true, false})
    trial(std::string("face from ") + (cable ? "the cable" : "a program") + " after a STOP, screen asleep", [&] {
      say(3000, "s");
      then(400000, [] { check(screenOff, "the screen is still on"); });
      server.verb = HTTP_POST;
      cable ? type(400100, "face happy") : web(400100, "/api/command?plain={\"face\":\"happy\"}");
      run(420000);
      check(!screenOff && currentFaceName == "happy", "shows " + currentFaceName);
    });
  for (const char *name : {"default", "stand", "nonsense"})
    trial(std::string("resting face for ") + name, [=] {
      type(3000, "face happy");
      type(4000, std::string("face ") + name);
      then(3990, [] { check(world.picture == epd_bitmap_happy, "happy does not show"); });
      then(4200, [] { check(raccoonOn && world.picture != epd_bitmap_happy, "the raccoon does not show"); });
      run(4300);
    });
  trial("the square ends happy, then the resting face comes back", [] {
    world.turning = [] { return currentCommand == "square" ? -90 * walkX : 0; };
    say(3000, "p square");
    static bool happy = false;
    for (int t = 10000; t < 25000; t += 100) then(t, [] { happy |= currentFaceName == "happy"; });
    run(30000);
    check(happy && raccoonOn, "at the end it shows " + currentFaceName);
  });
  trial("name of the face", [] {
    say(3000, "f angry");
    then(3100, [] { check(currentFaceName == "angry", "says " + currentFaceName); });
    run(3200);
  });
}

// A body on the floor, apart from what the robot believes: it turns and walks as the legs push it.
struct Body {
  float x = 0, y = 0, a = 0;  // cm and degrees, as in place.h
  float speed = 1, crab = 0;  // how much faster than the table, degrees of slip to the left
  float drift = 0;            // degrees/s that the gyroscope adds while it walks
  float counted = 1;          // degrees that the gyroscope counts for each real one
} body;

bool pushing = false;  // the legs have made a step in the last 60 ms

void bodyOnFloor(unsigned long to) {
  world.turning = [] { return pushing ? -46 * walkX * body.counted + body.drift : 0; };
  for (unsigned long t = 1500; t < to; t += 10)
    then(t, [] {
      static float before = 0;
      static int still = 0;
      still = phase == before ? still + 1 : 0;
      before = phase;
      pushing = still < 6 && attached();
      if (!pushing) return;
      body.a += -46 * walkX * 0.01f;
      float v = roadSpeed(stepRate[gait], walkY < 0) * walkY * body.speed * 0.01f, a = (body.a + body.crab) * PI / 180;
      body.x -= sinf(a) * v;
      body.y += cosf(a) * v;
    });
}

// Away from the start with a curve in the middle: about 70 cm, until 14 s.
void walkAway() {
  hold(3000, 9000, "0 1 0");
  hold(9000, 10500, "1 0 0");
  hold(10500, 14000, "0 1 0");
  say(14000, "r");
}

std::string cm(float x, float y) {
  return std::to_string((int)roundf(x)) + ", " + std::to_string((int)roundf(y));
}

// The place on the map and the way back to the start.
void home() {
  for (float counted : {0.966f, 1.03f, 0.8f})
    trial("five turns, then straight again: the compass counts " + std::to_string(counted), [=] {
      body.counted = counted;
      bodyOnFloor(100000);
      say(2000, "d");
      then(2100, [] { check(compassScale == 1, "it counts without the turns"); });
      say(3000, "p turns");
      then(66000, [] { check(currentCommand == "" && standing(), "it is still turning"); });
      for (int t = 67000; t < 90000; t += 100)  // the user puts it straight
        at(t, PHONE, [] {
          float left = body.a - 1800;
          std::string m = fabsf(left) > 2 ? left > 0 ? "g 0.6 0" : "g -0.6 0" : "r";
          ws.handler(0, WStype_TEXT, (uint8_t *)m.data(), m.size());
        });
      say(92000, "d");
      then(92100, [=] {
        float right = counted < 0.9f ? 1 : 1 / counted;
        check(fabsf(compassScale - right) < 0.004f, "the correction is " + std::to_string(compassScale));
        check(isnan(turnsFrom), "it can be pressed twice");
      });
      run(92200);
    });
  // Measured with the webcam on 28 December 2026: the same seconds ahead and backwards, twice at each speed.
  static const float BACK[3] = {1.01f, 0.93f, 0.92f};
  for (int speed = 0; speed < 3; speed++)
    trial("backwards the map counts what the floor says, speed " + std::to_string(speed), [=] {
      static float ahead;
      say(1500, "m " + std::to_string(speed));
      say(2000, "p up 0");
      hold(6000, 9000, "0 1 0");
      then(10500, [] { ahead = placeY; });
      hold(11000, 14000, "0 -1 0");
      then(15500, [=] {
        float share = (ahead - placeY) / ahead;
        check(ahead > 12 && fabsf(share - BACK[speed]) < 0.04f, "backwards it counts " + std::to_string(share));
      });
      run(15600);
    });
  trial("the place follows the body", [] {
    bodyOnFloor(15000);
    walkAway();
    then(7000, [] {
      bool moving = placeY > 5 && toldStops() == "|0" && ws.news.find("|0|0|0|1|1|1") == std::string::npos;
      check(moving, "the news do not move: " + ws.news);
    });
    then(14500, [] {
      check(hypotf(body.x, body.y) > 50, "the body has not walked: " + cm(body.x, body.y));
      check(hypotf(placeX - body.x, placeY - body.y) < 5,
            "it believes " + cm(placeX, placeY) + ", it is at " + cm(body.x, body.y));
      check(fabsf(wrapDegrees(placeDirection() - body.a)) < 6, "direction " + std::to_string(placeDirection()));
      check(trailLength > 6, "trail of " + std::to_string(trailLength));
      check(server.request("/map") == 200 && server.text.find("\"sure\":true") != std::string::npos &&
                server.text.find("\"trail\":[[0,0],") != std::string::npos,
            "/map says " + server.text);
      check(server.request("/map.js") == 200 && server.text.find("showMap") != std::string::npos, "no /map.js");
    });
    run(15000);
  });
  for (float speed : {1.0f, 0.85f, 1.15f})
    for (int from : {0, 1})  // standing, or sitting down first
      trial("back to the start, speed " + std::to_string(speed) + (from ? " after sitting" : ""), [=] {
        body.speed = speed;
        bodyOnFloor(45000);
        walkAway();
        if (from) say(14500, "p down");
        say(17000, "p home 0");
        static bool happy = false;
        for (int t = 18000; t < 45000; t += 100) then(t, [] { happy |= currentFaceName == "happy"; });
        run(45000);
        check(currentCommand == "" && standing(), "still doing " + currentCommand);
        check(hypotf(placeX, placeY) < 8, "it believes to be at " + cm(placeX, placeY));
        check(hypotf(body.x, body.y) < 14, "it is at " + cm(body.x, body.y));
        check(fabsf(wrapDegrees(body.a)) < 18, "turned by " + std::to_string(body.a));
        check(happy, "no happy face");
      });
  const char *const WAYS[] = {"its phone", "another phone", "web request", "cable", "gone phone", "stick", "fall"};
  for (int way = 0; way < 7; way++)
    for (int t : {200, 3000, 6000})
      trial(std::string("on the way back, after ") + std::to_string(t) + " ms: " + WAYS[way], [=] {
        unsigned long s = 15000 + t;
        bodyOnFloor(s);
        walkAway();
        say(15000, "p home 0");
        then(s - 10, [] { check(currentCommand == "home" && attached(), "it is not walking"); });
        if (way < 2) say(s, "s", way);
        if (way == 2) web(s, "/cmd?stop=1");
        if (way == 3) type(s, "stop");
        if (way == 4) leave(s);
        if (way == 5) {
          hold(s, s + 2000, "0 1 0", 1);
          then(s + 300, [] { check(currentCommand == "drive", "the stick does not count: " + currentCommand); });
          say(s + 2000, "r", 1);
        }
        if (way == 6) {
          then(s, [] { world.tilt = 90, world.carried = 200; });
          then(s + 300, [] { world.carried = 0; });
          then(s + 2500, [] { check(!placeSure, "after a fall it is still sure of its place"); });
          then(s + 6000, [] { world.tilt = 0, world.carried = 200; });
          then(s + 6300, [] { world.carried = 0; });
          say(s + 9000, "p home 1");
          say(s + 12000, "h");
          then(s + 12100, [] { check(placeSure && !placeX && !placeY, "The start is here does not count"); });
        }
        if (way < 4) mustBeCut("STOP", s + (way == 3 ? 160 : 80), s + 6000);
        if (way == 6) mustBeCut("fall", s + 2200, s + 12000);
        if (way == 4 || way == 5)
          then(s + 5000, [] { check(currentCommand == "" && standing() && attached() == 8, "it does not stop well"); });
        run(s + (way == 6 ? 12200 : 6100));
      });
  // The gyroscope of the real one drifts by 20 to 40 degrees a minute while it walks.
  for (float drift : {-0.6f, 0.6f})
    trial("back to the start, the gyroscope drifts by " + std::to_string(drift), [=] {
      body.drift = drift;
      bodyOnFloor(45000);
      walkAway();
      say(15000, "p home 0");
      run(45000);
      check(currentCommand == "" && standing(), "still doing " + currentCommand);
      check(hypotf(body.x, body.y) < 30, "it is at " + cm(body.x, body.y));
    });
  trial("back to the start around an obstacle", [] {
    bodyOnFloor(45000);
    hold(3000, 13000, "0 1 0");
    say(13000, "r");
    say(1600, "q 3 4 45 12 1");
    say(15000, "p home 0");
    static float nearest = 1e9;
    for (int t = 15000; t < 45000; t += 50)
      then(t, [] { nearest = min(nearest, hypotf(body.x - 4, body.y - 45)); });
    run(45000);
    check(hypotf(body.x, body.y) < 14, "it is at " + cm(body.x, body.y));
    check(nearest > 22, "it has passed at " + std::to_string(nearest) + " cm from the middle");
  });
  trial("after a restart the numbers of the map are others", [] {
    unsigned before = mapNumber;
    world.dice = 4321;
    startDrive();
    check(startNumber == 4322 && mapNumber != before, "the page goes on with the old trail");
  });
  // Robot and start free, obstacles anywhere: going from point to point it must arrive, and never over a thing.
  for (bool startNear : {false, true})
    trial(startNear ? "ways around, a thing 12 cm from the start" : "ways around", [=] {
      srand(7);
      auto some = [](float a, float b) { return a + (b - a) * (rand() % 10001) / 10000; };
      int over = 0, never = 0;
      for (int n = 0; n < 3000; n++) {
        float a = some(-PI, PI), far = some(80, 250);
        placeX = cosf(a) * far;
        placeY = sinf(a) * far;
        for (Obstacle &o : obstacles) o.radius = 0;
        for (int i = 0; i < 1 + n % 5;) {
          Obstacle o = {some(-250, 250), some(-250, 250), some(5, 40)};
          float start = hypotf(o.x, o.y) - o.radius, robot = hypotf(o.x - placeX, o.y - placeY) - o.radius;
          bool near = startNear && !i;
          if (robot < 17 || start < (near ? 11 : 17) || (near && start > 13)) continue;
          obstacles[i++] = o;
        }
        bool touched = false;
        int legs = 0;
        for (; legs < 40 && hypotf(placeX, placeY) > 5; legs++) {
          float x, y;
          if (!nextPoint(x, y)) break;
          float dx = x - placeX, dy = y - placeY, road = hypotf(dx, dy);
          for (const Obstacle &o : obstacles) {
            float along = constrain(((o.x - placeX) * dx + (o.y - placeY) * dy) / road / road, 0.0f, 1.0f);
            float distance = hypotf(o.x - placeX - dx * along, o.y - placeY - dy * along);
            touched = touched || (o.radius && distance < o.radius);
          }
          placeX = x;
          placeY = y;
        }
        over += touched;
        never += hypotf(placeX, placeY) > 5;
      }
      check(!over, "over a thing in " + std::to_string(over) + " maps of 3000");
      check(!never, "does not arrive in " + std::to_string(never) + " maps of 3000");
    });
  trial("a start closed all around", [] {
    bodyOnFloor(30000);
    hold(3000, 13000, "0 1 0");
    say(13000, "r");
    for (int i = 0; i < 8; i++)
      say(1600, "q " + std::to_string(i) + " " + std::to_string(45 * cosf(i * PI / 4)) + " " +
                    std::to_string(45 * sinf(i * PI / 4)) + " 12 1");
    say(15000, "p home 0");
    then(17500, [] { check(currentCommand == "" && standing(), "it looks for a way that is not there"); });
    run(17600);
    check(world.face == "NO WAY?" || world.face == "CHIUSO?", "the screen does not say why: " + world.face);
  });
  trial("an obstacle that appears on the way back", [] {
    bodyOnFloor(45000);
    hold(3000, 13000, "0 1 0");
    say(13000, "r");
    say(15000, "p home 0");
    then(20000, [] { check(placeY > 80, "it is already past the place of the obstacle"); });
    say(20000, "q 3 4 45 12 1");
    static float nearest = 1e9;
    for (int t = 20000; t < 45000; t += 50)
      then(t, [] { nearest = min(nearest, hypotf(body.x - 4, body.y - 45)); });
    run(45000);
    check(hypotf(body.x, body.y) < 14, "it is at " + cm(body.x, body.y));
    check(nearest > 22, "it has passed at " + std::to_string(nearest) + " cm from the middle");
  });
  trial("moved by the PC during the last turn", [] {
    bodyOnFloor(60000);
    walkAway();
    say(15000, "p home 0");
    static bool moved = false;
    for (int t = 16000; t < 40000; t += 20)
      then(t, [] {
        if (moved || hypotf(placeX, placeY) > 5 || currentCommand != "home") return;
        moved = true;
        body.y += 40;  // a hand pushes it, the webcam sees it
        char m[60];
        int n = snprintf(m, sizeof m, "x %.1f %.1f 0 1", body.x, body.y);
        ws.handler(1, WStype_TEXT, (uint8_t *)m, n);
      });
    run(60000);
    check(moved, "it never turns at the end");
    check(hypotf(body.x, body.y) < 14 && fabsf(wrapDegrees(body.a)) < 14,
          "it is at " + cm(body.x, body.y) + " turned by " + std::to_string(body.a));
  });
  trial("the correction of the direction arrives while it turns", [] {
    say(10, "p up");
    hold(3000, 5000, "1 0 0");
    world.turning = [] { return -46 * walkX; };
    static float before;
    then(4000, [] { before = placeDirection() - heading; });
    say(4005, "x 10 0 20 1");
    then(4500, [] {
      float turned = wrapDegrees(placeDirection() - heading - before);
      check(fabsf(turned - 20) < .5f, "turned by " + std::to_string(turned) + " instead of 20");
    });
    run(5100);
  });
  trial("The start is here right after a fall, before any order", [] {
    hold(3000, 5000, "0 1 0");
    then(5000, [] { world.tilt = 90, world.carried = 200; });
    then(5300, [] { world.carried = 0; });
    say(7000, "h");
    then(7500, [] { check(!placeSure, "it is sure of its place while it lies on its side"); });
    then(9000, [] { world.tilt = 0, world.carried = 200; });
    then(9300, [] { world.carried = 0; });
    say(12000, "h");
    then(12500, [] { check(placeSure && fallLock && !attached(), "the button does not count"); });
    run(12600);
  });
  trial("corrected by the PC on the way", [] {
    body.crab = 12;
    body.speed = 0.8f;
    body.drift = 0.6f;
    bodyOnFloor(45000);
    walkAway();
    say(15000, "p home 0");
    for (int t = 4000; t < 45000; t += 1000)
      at(t, PHONE, [] {
        char m[60];
        int n = snprintf(m, sizeof m, "x %.1f %.1f %.1f 1", body.x, body.y, wrapDegrees(body.a - placeDirection()));
        ws.handler(1, WStype_TEXT, (uint8_t *)m, n);
      }, 1);
    run(45000);
    check(hypotf(body.x, body.y) < 12, "it is at " + cm(body.x, body.y));
  });
  trial("messages for the map: only good ones, for this start, and they do not wake it up", [] {
    then(70000, [] { check(lowPower, "it never falls asleep"); });  // no walk here: the clock runs fast
    for (std::string m : {"x", "x 1 2", "x nan 2 3 1", "x inf 2 3 1", "x 9999 2 3 1", "x 1 2 3", "x 1 2 3 7", "q",
                          "q 1 2", "q -1 5 5 5 1", "q 24 5 5 5 1", "q 1 5 nan 5 1", "q 1 5 5 5 2", "xx", "q x y z k"})
      say(70100, m);
    then(71000, [] {
      check(!placeX && !placeY && !placeDirection() && mapNumber == 1, "a wrong message counts");
      for (Obstacle &o : obstacles) check(!o.radius, "an obstacle from a wrong message");
    });
    say(72000, "x 10 20 90 1");
    say(72000, "q 0 10 50 8 1");
    then(72500, [] {
      check(placeX == 10 && placeY == 20 && placeDirection() == 90 && mapNumber == 2, "a good message does not count");
      check(lowPower && !attached(), "it wakes up");
    });
    say(73000, "h");
    then(73500, [] {
      check(!obstacles[0].radius, "after a new start an obstacle is left, in the wrong place");
      check(!placeX && !placeY && startNumber == 2 && !trailLength, "the start has not changed");
    });
    say(74000, "x 5 5 5 1");
    run(74500);
    check(!placeX, "a correction for the old start counts");
    check(!world.writes, "it moved");
  });
  trial("without the sensor", [] {
    then(2000, [] { bodyOk = bodyStarted = false, world.sensor = false; });
    hold(3000, 5000, "0 1 0");
    say(5000, "r");
    then(6000, [] { check(!placeSure, "it is sure of its place"); });
    say(6100, "p home 0");
    then(6500, [] { check(currentCommand == "", "it goes"); });
    run(7000);
  });
}

// The robot on a board that tilts: the body leans with the board, less what the bent knees make up for.
float boardNose = 0, boardSide = 0;  // degrees

void bodyOnBoard() {
  boardNose = boardSide = 0;
  world.lean = [](float &nose, float &side) {
    // The motors arrive late: about 80 ms.
    static float knee[4] = {};
    static unsigned long when = millis();
    const float ASKED[4] = {180 - readAngle(R3), readAngle(L3), readAngle(R4), 180 - readAngle(L4)};
    float k = 1 - expf(-(float)(millis() - when) / 80);
    when = millis();
    for (int i = 0; i < 4; i++) knee[i] += (ASKED[i] - knee[i]) * k;
    auto drop = [](float knee) { return 47.5f * (cosf(6 / 57.3f) - cosf((knee - 6) / 57.3f)); };
    float fr = drop(knee[0]), fl = drop(knee[1]), rr = drop(knee[2]), rl = drop(knee[3]);
    nose = boardNose / 57.3f + (rr + rl - fr - fl) / 2 / 94;
    side = boardSide / 57.3f + (fl + rl - fr - rr) / 2 / 114;
  };
}

void leansBy(float nose, float side, const char *when) {
  float n, s;
  world.lean(n, s);
  check(fabsf(n * 57.3f - nose) < 1.6f && fabsf(s * 57.3f - side) < 1.6f,
        std::string(when) + ": nose " + std::to_string(n * 57.3f) + " side " + std::to_string(s * 57.3f));
}

void keepLevel() {
  struct Board {
    float nose, side;
  };
  for (Board b : {Board{8, 0}, Board{-8, 0}, Board{0, 8}, Board{0, -8}, Board{4, -5}})
    for (bool across : {false, true})
      trial("a board at " + std::to_string((int)b.nose) + " and " + std::to_string((int)b.side) +
                (across ? " degrees, sensor turned" : " degrees"),
            [=] {
        world.mountedAcross = across;
        bodyOnBoard();
        say(3000, "p level");
        for (int t = 0; t <= 1000; t += 10)
          then(9000 + t, [=] { boardNose = b.nose * t / 1000, boardSide = b.side * t / 1000; });
        then(8900, [] { leansBy(0, 0, "flat floor"); });
        then(12500, [] {
          check(currentCommand == "level", "it stopped keeping level");
          leansBy(0, 0, "tilted board");
          world.biggestJump = 0;
        });
        then(15000, [] { check(world.biggestJump < 0.5f, "the motors hum on a still board"); });
        say(15000, "p up");
        then(17000, [] { check(standing() && currentCommand == "", "it does not go back to standing"); });
        run(17100);
      });
  trial("a steeper board than the legs can make up for", [] {
    bodyOnBoard();
    say(3000, "p level");
    for (int t = 0; t <= 2000; t += 10) then(9000 + t, [=] { boardSide = 25.0f * t / 2000; });
    then(14000, [] {
      for (int i : {L3, R4}) check(readAngle(i) >= 0 && readAngle(i) < 70, "a knee too far");
      for (int i : {R3, L4}) check(readAngle(i) > 110 && readAngle(i) <= 180, "a knee too far");
    });
    for (int t = 0; t <= 1000; t += 10) then(14000 + t, [=] { boardSide = 25 - 25.0f * t / 1000; });
    then(17000, [] { leansBy(0, 0, "back on the flat"); });
    run(17100);
  });
  trial("leaning on purpose from the PC", [] {
    bodyOnBoard();
    say(3000, "p level");
    say(9000, "y 5 0");
    then(12000, [] { leansBy(5, 0, "nose up"); });
    say(12000, "y 0 -5");
    then(15000, [] { leansBy(0, -5, "right side down"); });
    say(15000, "y nan 3");
    say(15100, "y 90");
    then(16000, [] { leansBy(0, -5, "after two broken messages"); });
    run(16100);
  });
  for (int t : {100, 400, 1200, 1500, 2000, 2800, 3100, 5000, 7000})
    trial("STOP " + std::to_string(t) + " ms after the order to keep level", [=] {
      bodyOnBoard();
      if (t > 6000) then(8000, [] { boardSide = 7; });
      say(10, "p up");
      say(3000, "p level");
      say(3000 + t, "s");
      mustBeCut("STOP", 3080 + t, 14000);
      run(14100);
    });
  for (int t : {500, 2000, 5000})
    trial("it falls " + std::to_string(t) + " ms after the order to keep level", [=] {
      bodyOnBoard();
      say(3000, "p level");
      then(4600 + t, [] { boardSide = 85; });
      mustBeCut("fall", 6700 + t, 14000);
      run(14100);
    });
  for (int t : {700, 2500, 6000})
    trial("the stick takes over after " + std::to_string(t) + " ms", [=] {
      bodyOnBoard();
      say(10, "p up");
      say(3000, "p level");
      hold(3000 + t, 6000 + t, "0 1");
      then(5000 + t, [] { check(currentCommand == "drive" && attached() == 8, "the stick is not obeyed"); });
      then(8000 + t, [] { check(standing() && currentCommand == "", "it does not end standing"); });
      run(8100 + t);
    });
  for (int t : {500, 2000, 6000})
    trial("the sensor dies " + std::to_string(t) + " ms after the order to keep level", [=] {
      bodyOnBoard();
      say(10, "p up");
      say(3000, "p level");
      then(3000 + t, [] { world.sensor = false; });
      run(7000 + t);
      check(currentCommand == "" && standing() && attached() == 8, "it goes on blind");
      check(world.face == "SENSOR?" || world.face == "SENSORE?", "the screen does not say why");
    });
  trial("a sensor that does not feel the nod", [] {
    say(10, "p up");
    say(3000, "p level");
    run(9000);
    check(currentCommand == "" && standing() && attached() == 8, "it keeps level without knowing where the nose is");
    check(world.face == "SENSOR?" || world.face == "SENSORE?", "the screen does not say why");
  });
  // A hand moves it while it nods: with a front learned from that it would lean on a flat floor, for ever.
  for (Board hand : {Board{-5, 0}, Board{-12, 0}, Board{12, 0}, Board{0, 5}, Board{0, 12}})
    trial("a hand leans it by " + std::to_string((int)hand.nose) + " and " + std::to_string((int)hand.side) +
              " degrees while it nods",
          [=] {
            bodyOnBoard();
            auto onFloor = world.lean;
            world.lean = [](float &nose, float &side) { nose = boardNose / 57.3f, side = boardSide / 57.3f; };
            say(10, "p up");
            say(3000, "p level");
            for (int t = 0; t <= 1000; t += 10)
              then(4600 + t, [=] { boardNose = hand.nose * t / 1000, boardSide = hand.side * t / 1000; });
            for (int t = 0; t <= 1000; t += 10)
              then(8000 + t, [=] {
                boardNose = hand.nose * (1 - t / 1000.0f);
                boardSide = hand.side * (1 - t / 1000.0f);
              });
            then(9500, [=] { world.lean = onFloor; });
            say(10000, "p up");
            say(12000, "p level");
            for (int t = 0; t <= 1000; t += 10) then(16500 + t, [=] { boardNose = boardSide = 3.0f * t / 1000; });
            then(20000, [] {
              check(currentCommand == "level", "it does not keep level");
              leansBy(0, 0, "put back on a floor that tilts a little");
            });
            run(20100);
          });
  for (float turning : {4.0f, 8.0f, 15.0f})
    trial("switched on in a hand that turns it by " + std::to_string((int)turning) + " degrees/s", [=] {
      bodyOnBoard();
      for (int t = 0; t <= 3000; t += 10) then(t, [=] { boardNose = turning * (t - 3000) / 1000; });
      say(20000, "p level");
      then(19900, [] { check(fabsf(placeDirection()) < 2, "turned on the map: " + std::to_string(placeDirection())); });
      then(27000, [] { leansBy(0, 0, "flat floor"); });
      run(27100);
    });
  for (int t : {20, 500, 1500, 2500})
    trial("leaning asked " + std::to_string(t) + " ms after the order to keep level", [=] {
      bodyOnBoard();
      say(3000, "p level");
      say(3000 + t, "y 5 0");
      then(12000, [] { leansBy(5, 0, "nose up"); });
      run(12100);
    });
  trial("it keeps level for 5 minutes at most", [] {
    bodyOnBoard();
    say(3000, "p level");
    then(300000, [] { check(currentCommand == "level", "too early"); });
    then(312000, [] { check(currentCommand == "" && standing(), "it never ends"); });
    run(312100);
  });
}

// ---- The tail that puts it back on its feet (tail.h). It falls on its back at 3000 and nobody helps it.
bool allLimp() { return !attached() && !tailPulse; }

void every(unsigned long ms, unsigned long to, unsigned long step, std::function<void()> what) {
  if (ms < to) then(ms, [=] { what(); every(ms + step, to, step, what); });
}

void fallsOnItsBack(int mode) {
  say(5, "u " + std::to_string(mode));
  say(10, "p up");
  then(3000, [] { world.tilt = 150; });
}

// The robot turns over at the end of the n-th try. The second one must be the mirror image of the first.
void turnsOverAt(int n, unsigned long from) {
  static int seen = 0, still = 0;
  static float leg = 0;
  every(from, from + 40000, 10, [=] {
    still = gettingUp && getUpPose == 4 && readAngle(R1) == leg ? still + 1 : 0;  // the pause at the end of the pose
    leg = readAngle(R1);
    if (still < 5 || getUpTry == seen) return;
    seen = getUpTry;
    bool other = seen % 2 == 0;
    check((tailPulse < 1500) == other && fabsf(readAngle(R1) - (other ? 180 - GET_UP[3].legs[2] : GET_UP[3].legs[0])) < 2 &&
              fabsf(readAngle(R3) - (other ? 180 - GET_UP[3].legs[6] : GET_UP[3].legs[5])) < 2,
          "try " + std::to_string(seen) + " is not on the right side");
    if (seen == n) then(world.ms - 1000 + 60, [] { world.tilt = 5; });
  });
}

void neverMoves(const std::string &when, unsigned long from, unsigned long to) {
  every(from, to, 20, [=] { if (!allLimp()) check(false, when + ": it moves at " + std::to_string(world.ms - 1000)); });
  then(to, [=] { check(allLimp() && !gettingUp && currentCommand == "", when + ": not at rest"); });
}

void tailGetsItUp() {
  trial("off from the factory", [] {
    say(10, "p up");
    then(3000, [] { world.tilt = 150; });
    say(6000, "p getup");
    neverMoves("switched off", 4300, 30000);
    then(29000, [] { check(fallLock && tailMode == 0, "it is not locked"); });
    run(30100);
  });
  for (int n : {1, 2, 3})
    trial("up at try " + std::to_string(n), [&] {
      fallsOnItsBack(1);
      say(6000, "p getup");
      neverMoves("before the order", 4300, 5990);
      for (int t = 6100; t < 8950; t += 50)
        then(t, [] { check(allLimp() && (world.face.find("HANDS OFF") == 0 || world.face.find("VIA MANI") == 0), "it moves during the countdown, or does not say so: " + world.face); });
      turnsOverAt(n, 6000);
      then(6000 + 4500 + n * 3800 + 3500, [] {
        check(attached() == 8 && standing() && !fallLock && currentCommand == "", "it is not standing: " + std::string(currentCommand.c_str()) + " " + std::to_string(attached()));
        check(!tailPulse && !gettingUp, "the tail is still on");
      });
      say(6000 + 4500 + n * 3800 + 4000, "p bow");
      then(6000 + 4500 + n * 3800 + 4600, [] { check(currentCommand == "bow", "a new order does not work"); });
      run(40000);
    });
  trial("it never turns over", [] {
    fallsOnItsBack(1);
    say(6000, "p getup");
    neverMoves("after three tries", 26000, 60000);
    then(59000, [] { check(fallLock && (world.face == "HELP!" || world.face == "AIUTO!"), "it does not ask for help: " + world.face); });
    run(60100);
  });
  for (int t = 6100; t < 20000; t += 230)
    for (const char *how : {"s", "leave", "web"})
      trial(std::string("cut by ") + how + " at " + std::to_string(t), [&] {
        fallsOnItsBack(1);
        say(6000, "p getup");
        turnsOverAt(2, 6000);
        every(6000, t + 200, 1, [] { check(!tailPulse || attached(), "legs off and tail on"); });
        if (how[0] == 's') say(t, "s");
        else if (how[0] == 'l') leave(t);
        else web(t, "/cmd?stop=1");
        bool gentle = how[0] == 'l';  // a phone that goes away: a robot that is already standing stays so
        then(t + 100, [=] { check(!tailPulse && (gentle ? !attached() || !fallLock : !attached()), "motors still on"); });
        then(t + 9000, [=] { check(!tailPulse && !gettingUp && (gentle || !attached()), "it starts again"); });
        run(t + 9100);
      });
  for (int t : {6100, 7000, 8800})
    trial("picked up at " + std::to_string(t), [&] {
      fallsOnItsBack(1);
      say(6000, "p getup");
      then(t, [] { world.carried = 80; });
      then(t + 2000, [] { world.carried = 0; });
      neverMoves("in the hand", 4300, 30000);
      run(30100);
    });
  for (int speed : {15, 40})
    trial("turned slowly by a hand, " + std::to_string(speed), [&] {  // around a level axis: turnRate stays 0
      static float turn;
      turn = speed;
      fallsOnItsBack(1);
      say(6000, "p getup");
      every(6200, 12000, 10, [] {
        world.rolled = fmodf((world.ms - 7200) / 1000.0f, 1.6f) < 0.8f ? turn : -turn;
        world.tilt += world.rolled * 0.01f;
      });
      then(12000, [] { world.rolled = 0; });
      neverMoves("in the hand", 4300, 30000);
      run(30100);
    });
  for (int t : {9500, 11000, 12500, 15000})
    trial("the sensor goes silent at " + std::to_string(t), [&] {
      fallsOnItsBack(1);
      say(6000, "p getup");
      then(t, [] { world.sensor = false; });
      then(t + 700, [] { check(allLimp(), "it goes on blind"); });
      neverMoves("blind", t + 700, 40000);
      run(40100);
    });
  trial("upright it does nothing", [] {
    say(5, "u 1");
    say(10, "p up");
    say(4000, "p getup");
    then(9000, [] { check(attached() == 8 && standing() && !tailPulse && currentCommand == "", "it does something"); });
    run(9100);
  });
  trial("switched on upside down", [] {
    world.tilt = 150;
    say(5, "u 2");
    say(4000, "p getup");
    neverMoves("it does not know what upright is", 100, 20000);
    run(20100);
  });
  trial("turned over in the hand before its first order", [] {
    say(5, "u 2");
    then(2900, [] { world.carried = 80; });
    then(3000, [] { world.tilt = 150; });
    then(3300, [] { world.carried = 0; });
    say(3700, "p getup");  // it takes 2 seconds to learn that this is how it rests now
    say(5000, "p getup");
    every(3500, 9000, 50, [] { check(world.face.find("HANDS OFF") && world.face.find("VIA MANI"), "it has accepted the order"); });
    neverMoves("nobody has asked it anything yet", 100, 20000);
    run(20100);
  });
  trial("by itself, once per fall", [] {
    fallsOnItsBack(2);
    every(4300, 9500, 20, [] { check(allLimp(), "it does not wait"); });
    then(8000, [] { check(world.face.find("HANDS OFF") == 0 || world.face.find("VIA MANI") == 0, "it does not warn"); });
    then(12500, [] { check(gettingUp && attached() == 8 && tailPulse, "it does not start by itself"); });
    neverMoves("after three tries", 31000, 90000);
    run(90100);
  });
  trial("mode 1 never by itself", [] {
    fallsOnItsBack(1);
    neverMoves("without an order", 4300, 60000);
    run(60100);
  });
  trial("other orders while it gets up", [] {
    fallsOnItsBack(1);
    say(6000, "p getup");
    say(9800, "p bow");
    hold(10000, 11000, "0 1");
    then(11500, [] { check(gettingUp && currentCommand == "getup", "an order has cut it"); });
    turnsOverAt(1, 6000);
    then(18000, [] { check(standing() && !fallLock, "it is not standing"); });
    run(18100);
  });
}

// ---- What it does when nobody gives it orders (life.h)
const unsigned long MIN = 60000;

void eachMs(unsigned long from, unsigned long to, unsigned long step, std::function<void()> what) {
  if (from < to) then(from, [=] { what(); eachMs(from + step, to, step, what); });
}

void neverByItself(const std::string &when, unsigned long from, unsigned long to) {
  eachMs(from, to, 3, [=] { if (attached() || currentCommand != "") check(false, when + ": it moves at " + std::to_string(world.ms - 1000)); });
  then(to, [=] { check(!attached(), when + ": motors on"); });
}

// An order at 1 s, then it lies down: from 10 s on nobody touches it.
void usedAndLeft(int mode) {
  say(5, "j " + std::to_string(mode));
  say(1000, "p up");
  say(5000, "p down");
}

bool warns() { return world.face == "STRETCH" || world.face == "MI STIRO"; }

int alones = 0;  // how many times it has started by itself
void countAlones(unsigned long from, unsigned long to) {
  static unsigned long since = 0, seen = 0;
  eachMs(from, to, 10, [] {
    bool now = currentCommand == "alone";
    if (now && world.ms - seen > 1000) alones++, since = world.ms;  // between its two parts there is a short pause
    if (now) seen = world.ms;
    if (now && world.ms - since < 2950) check(!attached() && (warns() || world.ms - since < 60), "it does not say it first: " + world.face);
    if (currentCommand != "" && !now) check(false, "it does " + currentCommand);
  });
}

// The home router restarts in the middle of the night: joining again is not an order.
void routerRestarts() {
  for (int mode : {0, 1, 2})
    trial("alone in mode " + std::to_string(mode) + ", the router restarts", [=] {
      homeSsid = "home";
      WiFi.state = WL_CONNECTED;
      usedAndLeft(mode);
      then(30 * MIN, [] { WiFi.state = WL_DISCONNECTED, world.wifiTries = 0; });
      static bool shown;
      eachMs(30 * MIN + 50, 36 * MIN, 50, [] {
        static int tries = 0;
        if (world.wifiTries > tries && ++tries == 2) WiFi.state = WL_CONNECTED;  // the router answers while the robot tries
        shown |= showingWifiInfo;
      });
      neverByItself("router", 29 * MIN, 45 * MIN);
      then(45 * MIN, [] { check(shown, "it has not joined again: this trial proves nothing"); });
      run(45 * MIN + 100);
    });
}

// A program that arrived without the cable is kept only when it has shown that it works.
void onTrial() {
  auto kept = [](unsigned long ms, int n) { then(ms, [=] { check(programsKept == n, "kept " + std::to_string(programsKept) + " times at " + std::to_string(world.ms)); }); };
  trial("new program, at home: kept after a minute", [=] {
    check(verifyRollbackLater(), "the core keeps it at once");
    WiFi.state = WL_CONNECTED;
    kept(58000, 0);
    kept(63000, 1);
    kept(300000, 1);
    run(300100);
  });
  trial("new program, nobody can reach it: not kept", [=] {
    WiFi.state = WL_DISCONNECTED;
    kept(300000, 0);
    then(300100, [] { WiFi.state = WL_CONNECTED; });
    kept(302000, 1);
    run(302100);
  });
  trial("new program: not in the middle of a move", [=] {
    WiFi.state = WL_CONNECTED;
    say(50000, "p dance");
    kept(100000, 0);
    say(100100, "s");
    kept(103000, 1);
    run(103100);
  });
}

void remembers() {
  trial("the choices are still there after the power-on", [] {
    for (const char *m : {"u 1", "j 2", "o 1", "D 0", "G 1", "L 1", "t 1", "l 2"}) say(1000, m);
    then(2000, [] {
      tailMode = lifeMode = roofMode = gripMode = longLegs = 0, frontMode = 1;
      setup();
      check(tailMode == 1 && lifeMode == 2 && roofMode == 1 && frontMode == 0 && gripMode == 1 && longLegs == 1, "forgotten");
      check(!attached() && !gripPulse && !panPulse && !tailPulse, "something moves at power-on");
    });
    run(2100);
  });
}

void ownLife() {
  trial("off from the factory", [] {
    say(1000, "p up");
    say(5000, "p down");
    neverByItself("off", 9000, 12 * MIN);
    then(5 * MIN, [] { check(!lifeMode && eyeMode != EYES_SLEEPY, "it looks sleepy"); });
    then(6 * MIN, [] { check(screenOff, "the screen is on"); });
    then(7 * MIN, [] { world.bump = 0.6f; });
    then(7 * MIN + 300, [] { world.bump = 0; });
    then(7 * MIN + 1000, [] { check(screenOff, "it wakes up"); });
    run(12 * MIN + 100);
  });
  for (float knock : {0.3f, 0.6f})
    trial("screen only, knock " + std::to_string(knock), [&] {
      usedAndLeft(1);
      neverByItself("screen only", 9000, 12 * MIN);
      then(3 * MIN, [] { check(raccoonOn && lowPower && !screenOff, "not at rest"); });
      then(4 * MIN + 30000, [] { check(eyeMode == EYES_SLEEPY && !screenOff, "not sleepy"); });
      then(5 * MIN + 30000, [] { check(screenOff, "the screen is on"); });
      then(7 * MIN, [=] { world.bump = knock; });
      then(7 * MIN + 300, [] { world.bump = 0; });
      then(7 * MIN + 1000, [] { check(!screenOff && !lowPower && eyeMode == EYES_SURPRISED, "a touch does not wake it"); });
      then(7 * MIN + 5000, [] { check(raccoonOn && !screenOff, "the resting face does not come back"); });
      then(11 * MIN + 30000, [] { check(eyeMode == EYES_SLEEPY, "it does not get sleepy again"); });
      run(12 * MIN + 100);
    });
  trial("a light knock is not a touch", [] {
    usedAndLeft(1);
    then(7 * MIN, [] { world.bump = 0.15f; });
    then(7 * MIN + 300, [] { world.bump = 0; });
    then(8 * MIN, [] { check(screenOff, "it wakes up for nothing"); });
    run(8 * MIN + 10);
  });
  trial("legs: three times, then it sleeps", [] {
    usedAndLeft(2);
    countAlones(9000, 25 * MIN);
    then(80000, [] { check(alones == 0, "too early"); });
    then(120000, [] { check(alones == 1 && !attached() && raccoonOn, "after the first: " + std::to_string(alones) + ", motors " + std::to_string(attached())); });
    then(9 * MIN, [] { check(alones == 3 && !attached(), "not three: " + std::to_string(alones)); });
    then(12 * MIN, [] { check(screenOff && lowPower, "it does not fall asleep"); });
    then(25 * MIN - 100, [] { check(alones == 3, "it goes on all night: " + std::to_string(alones)); });
    run(25 * MIN);
  });
  trial("an order starts the count again", [] {
    usedAndLeft(2);
    countAlones(9000, 60000);
    say(2 * MIN + 40000, "f happy");
    then(4 * MIN, [] { check(currentCommand == "" && lifeTurns == 0, "it did not listen"); });
    run(4 * MIN + 100);
  });
  trial("never used since power-on", [] {
    say(5, "j 2");
    neverByItself("never used", 100, 12 * MIN);
    run(12 * MIN + 100);
  });
  for (int t : {8000, 40000})
    trial("after a STOP at " + std::to_string(t), [&] {
      usedAndLeft(2);
      say(t, "s");
      neverByItself("after a STOP", 9000, 12 * MIN);
      run(12 * MIN + 100);
    });
  for (int t : {500, 2900, 3500, 5000, 8000, 11000})
    for (const char *how : {"s", "web"})
      trial(std::string("STOP by ") + how + " while it stretches, " + std::to_string(t), [&] {
        usedAndLeft(2);
        static bool done = false;
        eachMs(80000, 120000, 1, [=] {
          if (done || currentCommand != "alone") return;
          done = true;
          unsigned long now = world.ms - 1000;
          if (how[0] == 's') say(now + t, "s");
          else web(now + t, "/cmd?stop=1");
          mustBeCut("STOP", now + t + 100, now + t + 10000);
          neverByItself("after that STOP", now + t + 200, 12 * MIN);
        });
        run(12 * MIN + 100);
        check(done, "it never started");
      });
  struct {
    const char *name;
    std::function<void()> begin, end;
  } hands[] = {{"tilted", [] { world.tilt = 20; }, [] { world.tilt = 0; }},
               {"turned slowly", [] {  // a hand is never steady; a steady turn would be taken for the zero of the gyroscope
                  eachMs(world.ms - 1000 + 10, 3 * MIN, 50, [] { world.carried = 6 * sinf(world.ms / 400.0f); });
                }, [] { world.carried = 0; }},
               {"shaken", [] { world.bump = 0.1f; }, [] { world.bump = 0; }}};
  for (auto &h : hands) {
    trial(std::string("in the hand: ") + h.name, [&] {
      usedAndLeft(2);
      then(60000, h.begin);
      then(3 * MIN, h.end);
      neverByItself("in the hand", 9000, 3 * MIN + 29000);
      then(3 * MIN + 29000, [] { check(alones == 0, "too early"); });
      run(3 * MIN + 29100);
    });
    trial(std::string("taken while it warns: ") + h.name, [&] {
      usedAndLeft(2);
      static bool done = false;
      eachMs(80000, 120000, 1, [=] {
        if (done || currentCommand != "alone") return;
        done = true;
        then(world.ms - 1000 + 1500, [=] { h.name[0] == 's' ? (void)(world.bump = 0.3f) : h.begin(); });
        then(world.ms - 1000 + 1500, [=] { if (h.name[1] == 'u') world.carried = 30; });
        eachMs(world.ms - 1000 + 20, world.ms - 1000 + 9000, 10, [] { check(!attached(), "it moves in the hand"); });
        then(world.ms - 1000 + 2500, [] { check(currentCommand == "" && !warns(), "it still wants to stretch"); });
      });
      run(120000);
      check(done, "it never started");
    });
  }
  trial("standing, fallen, flat battery", [] {
    say(5, "j 2");
    say(1000, "p up");
    eachMs(9000, 4 * MIN, 50, [] { check(currentCommand == "", "it starts from standing"); });
    run(4 * MIN + 100);
  });
  trial("flat battery", [] {
    usedAndLeft(2);
    say(8000, "c 5.5");
    neverByItself("flat battery", 9000, 12 * MIN);
    run(12 * MIN + 100);
  });
  trial("wrong settings", [] {
    say(5, "j 2");
    say(200, "j 3");
    say(300, "j");
    then(400, [] { check(lifeMode == 2, "a wrong value counts"); });
    run(500);
  });
  trial("something: on the spot, never twice the same", [] {
    say(1000, "p up");
    static std::string last;
    static std::map<std::string, int> seen;
    for (int i = 0; i < 40; i++) {
      say(5000 + i * 16000, "p something");
      then(5000 + i * 16000 + 300, [] {
        std::string now = currentCommand.c_str();
        check(now != last && std::string(" stretch wag wave bow cute shrug point shake ").find(" " + now + " ") != std::string::npos, "it does '" + now + "' after '" + last + "'");
        last = now;
        seen[now]++;
      });
      say(5000 + i * 16000 + 14000, "p up");
    }
    then(5000 + 40 * 16000, [] { check(seen.size() == 8, "only " + std::to_string(seen.size()) + " different moves"); });
    run(5100 + 40 * 16000);
  });
  trial("demo, whole", [] {
    say(1000, "p demo");
    static int moods = 0;
    static uint8_t mood = 0;
    eachMs(1000, 60000, 20, [] { if (currentCommand == "demo" && eyeMode != mood) mood = eyeMode, moods++; });
    then(12000, [] { check(currentCommand == "demo", "it ends too early"); });
    then(60000, [] { check(currentCommand == "" && !attached() && moods >= 5, "not at rest, or parts missing: " + std::to_string(moods) + " " + currentCommand); });
    run(60100);
  });
  trial("demo, the phone leaves while it says hello", [] {
    say(1000, "p demo");
    leave(1800);
    then(5000, [] { check(currentCommand == "" && raccoonOn && !attached(), "the text stays: " + world.face); });
    run(5100);
  });
  for (int t = 1200; t < 40000; t += 1700)
    trial("demo, STOP at " + std::to_string(t), [&] {
      say(1000, "p demo");
      say(t, "s");
      mustBeCut("STOP", t + 100, t + 15000);
      run(t + 15100);
    });
  for (int t : {4000, 9000, 15000})
    trial("demo, another order at " + std::to_string(t), [&] {
      say(1000, "p demo");
      say(t, "p bow");
      then(t + 1500, [] { check(currentCommand == "bow", "it does not listen: " + currentCommand); });
      run(t + 1600);
    });
}

// ---- The distance sensor in the nose (front.h)
void wallAhead(bool l1x) {
  static float pose[8];
  static bool moved;
  auto wall = [](int from) { world.front = from; };
  auto boot = [=](int from) {  // power-on with the sensor in its place
    world.front = from;
    world.frontIsL1X = l1x;
    frontBegin();
    check(frontModel == (l1x ? MODEL_L1X : MODEL_L0X), "it does not know which sensor it is");
  };
  auto trial = [=](const std::string &name, auto what) { ::trial((l1x ? "L1X, " : "L0X, ") + name, what); };
  auto still = [](unsigned long from, unsigned long to) {
    moved = false;
    then(from, [] { for (int i = 0; i < 8; i++) pose[i] = readAngle(i); });
    eachMs(from + 5, to, 10, [] { for (int i = 0; i < 8; i++) { moved |= fabsf(readAngle(i) - pose[i]) > 0.01f; } });
  };
  trial("stops in front of a wall, the legs where they are", [&] {
    boot(2000);
    hold(1000, 9000, "0 1");
    then(5000, [=] { wall(250); });
    still(5160, 9000);
    then(8900, [] {
      check(!moved, "the legs still move");
      check(attached() == 8 && currentCommand == "drive", "the motors go off: it could fall");
    });
    then(12000, [] { check(currentCommand == "" && standing(), "it does not go back to standing: " + currentCommand); });
    run(12100);
    check(world.biggestStep < 25, "the legs jump: " + std::to_string(world.biggestStep));
  });
  for (const char *way : {"0 -1", "1 0"})
    trial(std::string("from the wall it still goes ") + way, [&] {
      boot(200);
      hold(1000, 6000, way);
      still(4000, 5900);
      then(5950, [] { check(moved, "it does not move"); });
      run(9000);
    });
  trial("the wall goes away, it walks on", [&] {
    boot(200);
    hold(1000, 9000, "0 1");
    then(5000, [=] { wall(320); });  // between the two limits: still
    still(5100, 6000);
    then(6050, [=] { check(!moved, "it starts again too early"); wall(900); });
    still(6400, 8000);
    then(8100, [] { check(moved, "it does not start again"); });
    run(10000);
    check(world.biggestStep < 25, "the legs jump: " + std::to_string(world.biggestStep));
  });
  trial("one wrong reading is not a wall", [&] {
    boot(2000);
    hold(1000, 6000, "0 1");
    then(4000, [=] { wall(100); });
    then(4030, [=] { wall(2000); });
    still(4060, 5900);
    then(5950, [] { check(moved && !frontClose, "it has stopped"); });
    run(8000);
  });
  trial("a move by itself gives up", [&] {
    boot(200);
    say(1000, "p race");
    then(9000, [] { check(currentCommand == "" && standing(), "it is still racing: " + currentCommand); });
    run(9100);
  });
  trial("switched off, silent sensor, no sensor", [&] {
    boot(200);
    say(500, "D 0");
    hold(1000, 5000, "0 1");
    still(3000, 4900);
    then(4950, [] { check(moved, "it stops though it is off "); });
    say(6000, "D 1");
    then(7000, [=] { wall(-1); });
    hold(8000, 12000, "0 1");
    then(10000, [] { moved = false; });
    still(10050, 11900);
    then(11950, [] { check(moved && frontMm == -1, "a silent sensor stops it"); });
    run(14000);
  });
  trial("STOP while it stands in front of a wall", [&] {
    boot(200);
    hold(1000, 6000, "0 1");
    say(4000, "s", 1);
    eachMs(4060, 9000, 10, [] { check(!attached(), "motors on after the STOP"); });
    run(9100);
  });
  if (!l1x) return;
  // The L1X says apart whether its number can be trusted.
  for (int nothing : {2, 4, 7})
    trial("nothing in sight, status " + std::to_string(nothing), [&] {
      boot(2000);
      hold(1000, 6000, "0 1");
      then(3000, [=] { world.frontStatus = nothing, world.front = 120; });
      still(3100, 5900);
      then(5950, [] { check(moved && frontMm == FRONT_NOTHING, "it stops for a number that means nothing"); });
      run(8000);
    });
  for (int near : {1, 3, 6, 13})
    trial("something near, status " + std::to_string(near), [&] {
      boot(2000);
      hold(1000, 6000, "0 1");
      then(3000, [=] { world.frontStatus = near, world.front = 90; });
      still(3300, 5900);
      then(5950, [] { check(!moved && frontClose, "it goes on against it: " + std::to_string(frontMm)); });
      run(8000);
    });
}

void noSensorAhead() {
  for (bool l1x : {false, true})
    trial(l1x ? "no distance sensor, L1X" : "no distance sensor, L0X", [=] {
      world.front = 0, world.frontIsL1X = l1x;
      frontBegin();
      hold(1000, 5000, "0 1");
      then(4000, [] { check(!frontModel && frontMm == -1 && frontState() == -1 && currentCommand == "drive", "it finds one"); });
      run(7000);
    });
}

// ---- The gripper (grip.h)
void gripper() {
  static bool same;
  static float pose[8];
  auto isPose = [](const float *p) {
    for (int i = 0; i < 8; i++)
      if (fabsf(readAngle(i) - p[i]) > 1) return false;
    return true;
  };
  trial("limp until somebody asks, and not there from the factory", [] {
    say(500, "K o");
    say(1000, "p pick");
    then(1500, [] { check(!gripOn && !gripPulse && currentCommand == "", "it moves without being there"); });
    say(2000, "G 1");
    eachMs(2050, 5000, 20, [] { check(!gripPulse, "it moves by itself"); });
    say(5100, "K o");
    then(6500, [] { check(gripPulse == 1923 && gripState() == 2, "not open: " + std::to_string(gripPulse)); });
    say(7000, "K c");
    then(7300, [] { check(gripPulse > 1030 && gripPulse < 1900, "it jumps"); });
    then(8500, [] { check(gripPulse == 1024 && gripState() == 3, "not closed: " + std::to_string(gripPulse)); });
    say(9000, "K");
    then(9100, [] { check(!gripPulse && gripState() == 1, "it does not let go"); });
    run(9200);
  });
  trial("the width it is told", [] {
    gripMode = 1;
    float before = -1e9;
    for (int mm = -4; mm <= 64; mm++) {
      float t = gripCrankFor(mm);
      check(t > before, "the crank goes back at " + std::to_string(mm) + " mm");
      check(fabsf(2 * (11.5f + 28 * sinf(t * PI / 180) - 4) - mm) < 0.1f, "wrong width at " + std::to_string(mm) + " mm");
      before = t;
    }
    for (const char *m : {"K nan", "K x", "K inf", "K ", "Ko", "K 500", "K -9"}) say(1000, m);
    then(3000, [] { check(gripWidth >= GRIP_TIGHT && gripWidth <= GRIP_WIDE && (!gripPulse || (gripPulse >= 1020 && gripPulse <= 1930)), "nonsense counts"); });
    run(3100);
  });
  trial("it pushes less once arrived, and lets go after two minutes", [] {
    gripMode = 1;
    say(1000, "K o");
    say(3000, "K c");
    then(3900, [] { check(!gripGentle, "gentle too early"); });
    then(5000, [] { check(gripGentle && gripOn, "still at full strength"); });
    then(122000, [] { check(gripOn, "it lets go too early"); });
    then(125000, [] { check(!gripOn && !gripPulse, "the motor stays under load"); });
    run(125100);
  });
  trial("picks up, carries, puts down", [&] {
    gripMode = 1;
    say(1000, "p up");
    say(4000, "p pick");
    eachMs(4000, 4900, 10, [] {  // all open the fingers are where the front legs stand
      check(gripWidth != GRIP_WIDE || (readAngle(0) < 121 && readAngle(2) > 59), "it opens before the hips are out of the way");
    });
    then(6200, [=] { check(gripWidth == GRIP_WIDE, "closed while it goes down"); });
    then(6400, [=] { check(isPose(PICK_LOW) && gripState() == 2, "not down with the fingers open"); });
    then(7450, [=] { check(isPose(PICK_LOW) && gripPulse == 1024, "it gets up before it has closed"); });
    then(9500, [=] { check(isPose(PICK_CARRY) && gripState() == 3 && currentCommand == "" && attached() == 8, "it does not carry"); });
    say(9600, "m 2");
    hold(9700, 13000, "0 -1");
    eachMs(9800, 13000, 50, [] { check(gripState() == 3, "it drops it while walking"); });
    say(15000, "p place");
    then(16150, [=] { check(isPose(PICK_LOW) && gripState() == 3, "it opens in the air"); });
    eachMs(16200, 19900, 10, [] {
      check(gripPulse < 1500 || readAngle(0) < 121, "the hips go back with the fingers all open");
    });
    then(19900, [=] { check(standing() && gripState() == 2 && gripWidth == GRIP_WALK && currentCommand == "", "it does not put it down"); });
    run(20000);
    check(world.biggestStep < 25, "the legs jump: " + std::to_string(world.biggestStep));
  });
  for (int t : {4200, 5000, 6300, 6900, 7800})
    trial("STOP while it picks up, at " + std::to_string(t), [&] {
      gripMode = 1;
      say(1000, "p up");
      say(4000, "p pick");
      say(t, "s", 1);
      eachMs(t + 60, t + 6000, 20, [] { check(!attached() && !gripPulse && currentCommand == "", "it goes on after the STOP"); });
      run(t + 6100);
    });
  trial("another order while it picks up", [&] {
    gripMode = 1;
    say(1000, "p up");
    say(4000, "p pick");
    say(6300, "p cute");
    then(6500, [] { check(currentCommand == "cute", "it does not listen: " + currentCommand); });
    then(16000, [] { check(standing() && currentCommand == "", "it stays down: " + currentCommand); });
    run(16100);
  });
  for (int t : {4300, 5300, 6300, 7300})
    trial("the phone goes away while it picks up, at " + std::to_string(t), [&] {
      gripMode = 1;
      say(1000, "p up");
      say(4000, "p pick");
      leave(t);
      then(t + 6000, [] { check(standing() && currentCommand == "", "it stays down: " + currentCommand); });
      run(t + 6100);
    });
  trial("not the moves that push it into the floor", [&] {
    gripMode = 1;
    say(1000, "p up");
    int t = 4000;
    for (const char *m : {"bow", "pushup", "worm", "shake", "dance", "freaky", "level"}) {
      say(t, std::string("p ") + m);
      then(t + 200, [=] { check(currentCommand == "", std::string("it does it: ") + m); });
      t += 300;
    }
    for (const char *m : {"stretch", "race", "demo", "box", "wag", "pick"}) check(possible(m), std::string("it refuses ") + m);
    for (int i = 0; i < 60; i++) check(possible(somethingToDo().c_str()), "it would choose one of them by itself");
    run(t + 100);
  });
  trial("its servo in front of the nose is not a wall", [&] {
    gripMode = 1;
    world.front = 30, world.frontIsL1X = false;
    frontBegin();
    hold(1000, 5000, "0 1");
    same = true;
    then(3000, [] { for (int i = 0; i < 8; i++) pose[i] = readAngle(i); });
    eachMs(3100, 4900, 10, [] { for (int i = 0; i < 8; i++) same &= fabsf(readAngle(i) - pose[i]) < 0.01f; });
    then(4950, [] { check(!same && frontState() == -1, "it does not walk"); });
    run(7000);
  });
  trial("walks with the fingers narrow, slower while it holds", [] {
    gripMode = 1;
    say(500, "K o");
    hold(2000, 6000, "0 1");
    then(4000, [] { check(gripWidth == GRIP_WALK && gripState() == 2, "wide open among the legs: " + std::to_string(gripWidth)); });
    run(8000);
  });
  for (const char *m : {"home", "spin", "cute", "drive"})
    trial(std::string("the fingers go narrow for ") + m, [=] {
      gripMode = 1;
      say(500, "p up");
      say(3000, "K o");
      if (std::string(m) == "drive") hold(5000, 8000, "1 0");
      else say(5000, std::string("p ") + m);
      then(5700, [] { check(gripWidth == GRIP_WALK, "wide open among the legs: " + std::to_string(gripWidth)); });
      run(8000);
    });
  for (bool holds : {false, true})
    trial(holds ? "with something in its fingers it does not run" : "with nothing in its fingers it runs", [=] {
      static float turns, before;
      static bool ran;
      gripMode = 1;
      say(500, holds ? "K c" : "K 16");
      say(900, "m 2");
      hold(1000, 9000, "0 1");
      eachMs(4000, 9000, 10, [] {
        if (before) turns += fmodf(phase - before + 4 * PI, 2 * PI) / (2 * PI);
        before = phase;
        ran |= eyeMode == EYES_RUN;
      });
      then(9050, [=] {
        float rate = turns / 5;
        check(holds ? rate > 1 && rate < GRIP_RATE + 0.1f && !ran : rate > 2 && ran, "steps a second: " + std::to_string(rate));
      });
      run(11000);
    });
  trial("a fall opens it", [] {
    gripMode = 1;
    say(500, "K c");
    say(1000, "p up");
    then(6000, [] { world.tilt = 80; });
    then(9000, [] { check(!gripOn && !gripPulse, "it still holds"); });
    run(9100);
  });
}

// ---- The camera that turns (pan.h)
void cameraTurns() {
  static float worst;
  static auto watch = [](unsigned long from, unsigned long to) {
    static float last;
    static bool was;
    worst = 0;
    eachMs(from, to, 10, [] {
      if (panPulse && was) worst = max(worst, fabsf(panAngle - last));
      check(!panPulse || panPulse == 1500 + (int)lroundf(panAngle * 1000 / 90), "the pulse is wrong");
      was = panPulse, last = panAngle;
    });
  };
  trial("limp until somebody asks", [] {
    say(1000, "p up");
    hold(3000, 6000, "0 1");
    say(8000, "p down");
    eachMs(10, 30000, 20, [] { check(!panPulse && !panOn, "it moves by itself"); });
    run(30100);
  });
  for (int to : {60, -80, 7})
    trial("turns to " + std::to_string(to), [&] {
      watch(900, 9000);
      say(1000, "v " + std::to_string(to));
      then(1000 + abs(to) * 1000 / 60 - 100, [=] { check(panAngle != to, "too fast"); });
      then(1000 + abs(to) * 1000 / 60 + 150, [=] { check(panAngle == to && panPulse, "not there: " + std::to_string(panAngle)); });
      run(9100);
      check(worst < 3.1f, "it jumps by " + std::to_string(worst));
    });
  trial("too far, and nonsense", [] {
    say(1000, "v 500");
    then(4000, [] { check(panAngle == 80, "past the end: " + std::to_string(panAngle)); });
    for (const char *m : {"v nan", "v x", "v inf", "v ", "vs"}) say(4100, m);
    then(7000, [] { check(panAngle == 80 && panGoal == 80, "nonsense counts: " + std::to_string(panGoal)); });
    run(7100);
  });
  for (const char *how : {"s", "web"})
    for (int t : {1200, 1700, 3500})
      trial(std::string("STOP by ") + how + " at " + std::to_string(t), [&] {
        say(1000, "v s");
        if (how[0] == 's') say(t, "s");
        else web(t, "/cmd?stop=1");
        eachMs(t + 60, t + 20000, 10, [] { check(!panPulse && !panOn, "it goes on after the STOP"); });
        then(t + 21000, [] { check(fabsf(panAngle) < 90, "?"); });
        say(t + 21000, "v 10");
        then(t + 25000, [] { check(panAngle == 10, "no new order after a STOP"); });
        run(t + 25100);
      });
  trial("fallen", [] {
    say(500, "p up");
    say(3000, "v 80");
    then(3500, [] { world.tilt = 90; });
    eachMs(4500, 20000, 20, [] { check(!panPulse, "it turns lying on its side"); });
    say(6000, "v -40");
    run(20100);
  });
  trial("lying down it lets go", [] {
    say(1000, "v 60");
    then(11500, [] { check(panPulse, "too early"); });
    then(12500, [] { check(!panPulse && panAngle == 60, "it never lets go"); });
    watch(13000, 18000);
    say(14000, "v 0");
    then(14100, [] { check(panAngle > 50, "it does not start from where it was"); });
    then(16000, [] { check(panAngle == 0, "it does not come back"); });
    run(18100);
    check(worst < 3.1f, "it jumps by " + std::to_string(worst));
  });
  trial("standing it holds, then the 5 minutes", [] {
    say(500, "p up");
    say(3000, "v 60");
    then(200000, [] { check(panPulse, "it lets go while standing"); });
    then(330000, [] { check(!panPulse && !attached(), "still on after 5 minutes"); });
    run(330100);
  });
  trial("sitting down does not cut it", [] {
    say(500, "p up");
    say(3000, "p down");
    say(4300, "v 80");
    then(6500, [] { check(panAngle == 80, "cut half way: " + std::to_string(panAngle)); });
    run(6600);
  });
  trial("camera on the roof: gets up with it sideways, then ahead", [] {
    static float first;
    static bool early;
    first = NAN, early = false;
    say(300, "o 1");
    say(400, "u 1");
    fallsOnItsBack(1);
    say(6000, "p getup");
    eachMs(6000, 40000, 5, [] {
      if (getUpPose == 1 && isnan(first)) first = panAngle;
      if (gettingUp && getUpTry == 1 && getUpPose >= 1 && panAngle != 80) early = true;
      if (getUpTry == 1 && getUpPose == 4 && gettingUp) world.tilt = 5;
    });
    then(40000, [] {
      check(first == 80 && !early, "the camera is at " + std::to_string(first));
      check(panAngle == 0 && !gettingUp && standing(), "not standing with the camera ahead: " + std::to_string(panAngle));
    });
    run(40100);
  });
  for (int stop : {4500, 6000, 7000})
    trial("tail by itself: a STOP after the fall counts, at " + std::to_string(stop), [=] {
      fallsOnItsBack(2);
      say(stop, "s", 1);
      eachMs(stop + 100, 30000, 10, [] { check(!attached() && !tailPulse, "it moves by itself after a STOP"); });
      run(30100);
    });
  for (int later : {20000, 120000})
    trial("tail by itself: put upright by hand, an old fall does not count, " + std::to_string(later), [=] {
      fallsOnItsBack(2);
      then(4000, [] { world.carried = 60; });
      then(5000, [] { world.tilt = 3; });
      then(6000, [] { world.carried = 0; });
      then(later, [] { world.tilt = 170; });
      eachMs(4100, later + 20000, 20, [] { check(!attached() && !tailPulse, "it moves in somebody's hands"); });
      run(later + 20100);
    });
  trial("camera on the roof: while it gets up it stays sideways", [] {
    say(300, "o 1");
    say(400, "u 1");
    fallsOnItsBack(1);
    say(6000, "p getup");
    static bool sent, moved;
    sent = moved = false;
    eachMs(6000, 20000, 5, [] {
      if (getUpPose < 1 || !gettingUp) return;
      if (!sent) say(world.ms - 1000 + 20, "v s"), say(world.ms - 1000 + 300, "v 0");
      sent = true;
      moved |= panAngle != 80;
    });
    then(20000, [] { check(sent && !moved, "the camera turns while it gets up"); });
    run(20100);
  });
  for (bool roof : {true, false})
    trial(std::string("the limit of 1.7 steps/s holds for the web requests too, camera ") + (roof ? "on" : "off"), [=] {
      static float turns, before;
      turns = 0;
      say(100, roof ? "o 1" : "o 0");
      web(200, "/setSettings?frameDelay=10");
      web(1000, "/cmd?go=forward");
      then(4000, [] { before = phase; });
      eachMs(4005, 9000, 5, [] {
        float step = phase - before;
        turns += step < 0 ? step + 2 * PI : step;
        before = phase;
      });
      then(9100, [=] {
        float rate = turns / (2 * PI) / 5;
        check(roof ? rate > 1.5f && rate < 1.75f : rate > 2.8f, "steps/s: " + std::to_string(rate));
      });
      run(9200);
    });
  trial("camera on the roof: B, B mirrored, A", [] {
    static float off[4];  // the smallest distance from the last pose of the right move, tries 1 to 3
    static const uint8_t OTHER[8] = {2, 3, 0, 1, 7, 6, 5, 4};  // the same leg on the other side
    for (float &o : off) o = 999;
    say(300, "o 1");
    say(400, "u 1");
    fallsOnItsBack(1);
    say(6000, "p getup");
    eachMs(6000, 40000, 5, [] {
      if (!gettingUp || getUpPose != 4 || getUpTry < 1 || getUpTry > 3) return;
      float worst = 0;
      for (int i = 0; i < 8; i++) {
        float right = getUpTry == 1   ? GET_UP_B[3].legs[i]
                      : getUpTry == 2 ? 180 - GET_UP_B[3].legs[OTHER[i]]
                                      : GET_UP_A[3].legs[i];
        worst = max(worst, fabsf(readAngle(i) - right));
      }
      off[getUpTry] = min(off[getUpTry], worst);
    });
    then(40000, [] {
      for (int n = 1; n < 4; n++)
        check(off[n] < 2, "try " + std::to_string(n) + " is another move, off by " + std::to_string(off[n]));
    });
    run(40100);
  });
  trial("camera on the roof: STOP while it gets up", [] {
    say(300, "o 1");
    say(400, "u 1");
    fallsOnItsBack(1);
    say(6000, "p getup");
    say(10600, "s");
    eachMs(10700, 25000, 10, [] { check(!panPulse && !attached() && !tailPulse, "something still moves"); });
    run(25100);
  });
  trial("camera on the roof: moves refused, legs limp after half a minute", [] {
    say(300, "o 1");
    for (const char *m : {"p wave", "p box", "p freaky"}) say(1000, m);
    then(1500, [] { check(currentCommand == "" && !attached(), "it starts " + currentCommand); });
    say(2000, "p up");
    then(25000, [] { check(attached() == 8, "limp too early"); });
    then(40000, [] { check(!attached(), "the knees stay on"); });
    run(40100);
  });
  trial("a camera on the roof: no running, no worm", [] {
    static float most;
    most = 0;
    say(500, "o 1");
    say(600, "m 2");
    say(1000, "p worm");
    then(1500, [] { check(currentCommand == "" && !attached(), "it does the worm with the camera on"); });
    hold(2000, 9000, "0 1");
    eachMs(4000, 9000, 10, [] {
      static float before = 0;
      float step = fmodf(phase - before + 4 * PI, 2 * PI);
      if (before && step < 1) most = max(most, step);
      before = phase;
    });
    then(9500, [] { check(most > 0.05f && most < 0.45f, "it runs: " + std::to_string(most)); });
    say(10000, "o 0");
    say(10500, "p worm");
    then(11500, [] { check(currentCommand == "worm", "no worm without the camera"); });
    say(12000, "s");
    run(13000);
  });
  trial("looks around while it walks", [] {
    static float most = 0, least = 0;
    hold(1000, 12000, "0 1");
    say(3000, "v s");
    eachMs(3000, 11500, 10, [] { most = max(most, panAngle), least = min(least, panAngle); });
    then(8000, [] { check(currentCommand == "drive" && attached() == 8, "it has stopped walking"); });
    then(11500, [] { check(most == 80 && least == -80 && panAngle == 0 && !panLook, "it has not looked everywhere: " + std::to_string(least) + " " + std::to_string(most)); });
    run(12100);
    check(world.biggestStep < 25, "the legs jump");
  });
}

// The moves of the original project only say where each motor must arrive: the legs must glide there, not snap.
void originalMoves() {
  for (const char *m : {"swim", "point", "pushup", "bow", "cute", "freaky", "worm", "shake", "shrug", "dead", "rest", "stand"})
    for (bool fromStanding : {false, true})
      trial(std::string(m) + (fromStanding ? " from standing" : " from sitting") + " glides", [=] {
        if (fromStanding) say(10, "p up");
        then(2990, [] { world.biggestStep = world.biggestJump = world.wrongPulse = 0; });
        say(3000, std::string("p ") + m);
        static bool ended;
        then(16000, [=] {
          ended = currentCommand == "";
          check(ended, "it never ends");
          check(world.biggestStep < 9, "jump of " + std::to_string(world.biggestStep) + " degrees in 15 ms");
          check(world.wrongPulse < 1, "a motor comes on " + std::to_string(world.wrongPulse) + " degrees away");
          bool lying = !strcmp(m, "dead") || !strcmp(m, "rest");
          for (int i = 0; i < 8; i++)
            check(fabsf(readAngle(i) - (lying && (i > 3 || !strcmp(m, "rest")) ? 90 : STANDING[i])) < 1, "it ends in another pose");
        });
        run(16100);
      });
  // What a STOP leaves half way must not start again when a motor is tried from the cable.
  for (int t = 0; t < 600; t += 37)
    trial("STOP in the middle of a glide, " + std::to_string(t), [=] {
      say(10, "p up");
      say(3000, "p worm");
      say(4000 + t, "s");
      type(6000, "0 120");
      then(7000, [] { check(attached() == 1 && fabsf(readAngle(0) - 120) < 1, std::to_string(attached()) + " motors on"); });
      run(7100);
    });
  trial("the push-ups go all the way down and up", [] {
    say(10, "p up");
    say(3000, "p pushup");
    static float low = 0, high = 180;
    static int times = 0;
    static bool down = false;
    eachMs(3000, 9000, 5, [] {
      low = max(low, readAngle(L3)), high = min(high, readAngle(L3));
      if (!down && readAngle(L3) > 85) down = true, times++;
      if (down && readAngle(L3) < 5) down = false;
    });
    then(9010, [] { check(low > 89 && high < 1 && times == 5, "from " + std::to_string(high) + " to " + std::to_string(low) + ", " + std::to_string(times) + " times"); });
    run(9100);
  });
}

// The fourth number of the stick: to the side without turning.
void sideways() {
  auto place = [](const char *stick, const char *speed, std::function<void()> what) {
    trial(std::string("stick ") + stick + ", speed " + speed, [=] {
      say(2000, std::string("m ") + speed);
      say(2010, "p up");
      then(3990, [] { world.biggestStep = 0; });
      hold(4000, 8000, stick);
      then(7900, [] { check(currentCommand == "drive", "it does not walk"); });
      then(9500, [=] {
        check(world.biggestStep < 15, "jump of " + std::to_string(world.biggestStep));
        check(standing() && currentCommand == "", "it does not stop");
        what();
      });
      run(9600);
    });
  };
  place("0 0 0 1", "1", [] { check(placeX > 30 && fabsf(placeY) < 1, "to the right it goes to " + cm(placeX, placeY)); });
  place("0 0 0 -1", "2", [] { check(placeX < -50 && fabsf(placeY) < 1, "to the left it goes to " + cm(placeX, placeY)); });
  place("0 0.7 0 0.7", "1", [] { check(placeX > 15 && placeY > 20, "ahead and to the right it goes to " + cm(placeX, placeY)); });
  place("0 -0.7 0 0.7", "1", [] { check(placeX > 15 && placeY < -20, "back and to the right it goes to " + cm(placeX, placeY)); });
  trial("sideways the diagonals push opposite ways", [] {
    say(2000, "p up");
    hold(4000, 8000, "0 0 0 1");
    eachMs(6000, 7900, 10, [] {
      // Hips: R1 and L2 go ahead with a larger angle, L1 and R2 with a smaller one. Never beyond what the frame allows.
      for (int i : {R1, R2, L1, L2}) check(fabsf(readAngle(i) - 90) > 5 && fabsf(readAngle(i) - 90) < 81, "a hip at " + std::to_string(readAngle(i)));
    });
    run(8000);
  });
  for (float drift : {-12.0f, 12.0f})  // the floor turns it towards the side where it goes, or the other way round
    trial("sideways it learns to go straight, drift " + std::to_string(drift), [=] {
      say(2000, "p up");
      static float turned = 0, first = 0;
      static bool walks = false;
      world.turning = [=]() -> float {
        if (!walks) return 0;
        // Degrees/s to the left: what the floor does, less what front and rear do.
        return -drift * walkAcross - 40 * (walkX + acrossTwist * walkAcross);
      };
      eachMs(3990, 20000, 10, [] { walks = currentCommand == "drive"; });
      hold(4000, 9000, "0 0 0 1");
      then(8900, [] { first = heading; });
      hold(11000, 15000, "0 0 0 -1");
      then(10900, [] { turned = heading; });
      then(14900, [] {
        check(fabsf(first) < 8, "the first time it turns by " + std::to_string(first));
        check(fabsf(heading - turned) < 5, "the second time by " + std::to_string(heading - turned));
        check(fabsf(acrossTwist) > 0.1f, "it has learned nothing");
      });
      run(16000);
    });
  trial("the crab runs to both sides and comes back", [] {
    say(2000, "p up");
    say(4000, "p crab");
    static float right = 0, left = 0;
    eachMs(4000, 11000, 20, [] { right = max(right, placeX), left = min(left, placeX); });
    then(5000, [] { check(currentFaceName == "crab", "its face is " + currentFaceName); });
    then(11000, [] {
      check(right > 10 && left < -10, "from " + std::to_string(left) + " to " + std::to_string(right));
      check(hypotf(placeX, placeY) < 5 && standing() && currentCommand == "", "it ends at " + cm(placeX, placeY));
      check(currentFaceName != "crab", "it still has the face of the crab");
    });
    run(11100);
  });
  trial("the face of the crab goes away when it walks ahead again", [] {
    say(2000, "p up");
    hold(4000, 5500, "0 0 0 1");
    then(5400, [] { check(currentFaceName == "crab" && !eyeMode, "sideways its face is " + currentFaceName); });
    hold(5500, 7000, "0 1 0");
    then(6900, [] { check(eyeMode == EYES_DRIVE, "ahead it has other eyes"); });
    run(7100);
  });
  trial("sideways: the phone goes silent", [] {
    say(2000, "p up");
    hold(4000, 5000, "0 0 0 1");
    then(5900, [] { check(currentCommand == "" && standing(), "it goes on"); });
    run(6000);
  });
  for (const char *wrong : {"0 0 0 nan", "0 0 7 1", "0 0 0 0"})
    trial(std::string("stick ") + wrong, [=] {
      say(2000, "p up");
      hold(4000, 5000, wrong);
      then(4900, [] { check(currentCommand == "" && standing() && !placeX, "it walks"); });
      run(5000);
    });
}

void fasterTurns() {
  static int raised;
  auto steps = [](const std::string &move) {
    trial("steps of " + move, [&] {
      bodyOnFloor(30000);
      say(2000, "p up");
      say(4000, "p " + move);
      raised = 0;
      eachMs(4500, 6000, 5, [] {
        static bool up = false;
        bool now = readAngle(L3) > 25;
        raised += now && !up;
        up = now;
      });
      then(6100, [] { shared->number = raised; });
      run(6200);
    });
    return (int)shared->number;
  };
  int spin = steps("spin"), turns = steps("turns");
  trialName = "turning on the spot";
  check(spin >= 4 && turns <= 3, "in 1.5 s it makes " + std::to_string(spin) + " steps, for the compass " + std::to_string(turns));
  trial("the spin ends where it began", [] {
    bodyOnFloor(30000);
    say(2000, "p up");
    say(4000, "p spin");
    then(25000, [] { check(currentCommand == "" && standing() && fabsf(body.a - 360) < 20, "it has turned by " + std::to_string(body.a)); });
    run(25100);
  });
}

void thighs() {
  static float road[2];
  for (int legs : {0, 1}) {
    trial("thighs " + std::to_string(legs), [=] {
      say(1500, "L " + std::to_string(legs));
      say(2000, "p up");
      hold(4000, 8000, "0 1 0");
      then(9000, [] { shared->number = placeY * 100; });
      run(9100);
    });
    road[legs] = shared->number / 100.0f;
  }
  trialName = "longer thighs";
  check(road[0] > 50 && fabsf(road[1] / road[0] - ROAD_LONG_LEGS) < 0.02f, "road " + std::to_string(road[0]) + " and " + std::to_string(road[1]));
}

int main(int n, char **v) {
  shared = (Shared *)mmap(nullptr, sizeof(Shared), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);

  struct {
    const char *name;
    void (*f)();
  } parts[] = {{"STOP in every move", stopEverywhere},
               {"nothing passes after STOP", stopAtOnce},
               {"STOP against a held stick", stopAgainstStick},
               {"sticks that arrive late", lateSticks},
               {"STOP on both ways", twoWays},
               {"finger lifted", release},
               {"phone gone", phoneGone},
               {"falls", falls},
               {"5 minutes", limp},
               {"program stuck", stuck},
               {"motors that come on", comingOn},
               {"walk", walkSmoothly},
               {"the original moves glide", originalMoves},
               {"sideways", sideways},
               {"faster turns", fasterTurns},
               {"longer thighs", thighs},
               {"map and way back", home},
               {"keeping level", keepLevel},
               {"the tail gets it up", tailGetsItUp},
               {"sliders, cable, power", smallThings},
               {"a life of its own", ownLife},
               {"the router restarts", routerRestarts},
               {"new program on trial", onTrial},
               {"choices kept", remembers},
               {"a wall ahead, L0X", [] { wallAhead(false); }},
               {"a wall ahead, L1X", [] { wallAhead(true); }},
               {"no distance sensor", noSensorAhead},
               {"the gripper", gripper},
               {"the camera turns", cameraTurns}};

  for (auto &p : parts) {
    if (n > 1 && !strstr(p.name, v[1])) continue;  // one part alone
    int bad = shared->bad, trials = shared->trials;
    p.f();
    printf("%-28s %4d trials, %s\n", p.name, shared->trials - trials,
           shared->bad == bad ? "OK" : (std::to_string(shared->bad - bad) + " BAD").c_str());
  }
  return shared->bad > 0;
}
