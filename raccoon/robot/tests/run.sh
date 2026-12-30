#!/bin/bash
# All the checks that need no robot, about a minute: the robot program, the phone page, the PC programs.
# Nothing is sent to a real robot. The parts run together and the results come at the end; the complete output of each
# part is in build/NAME.log.
# Needs g++ and Google Chrome. The Python packages arrive by themselves with:  uv run --group dev ./run.sh
# Another Python or Chrome: PYTHON=path CHROME=path ./run.sh
cd "$(dirname "$0")"
PYTHON=${PYTHON:-python3}
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 PYTHONDONTWRITEBYTECODE=1
mkdir -p build
rm -f build/*.log build/*.code
names=()

part() {  # NAME COMMAND...: runs it in the background
  names+=("$1")
  (nice "${@:2}" > "build/$1.log" 2>&1; echo $? > "build/$1.code") &
}

directions() {
  build/test_directions > build/directions.txt
  diff directions.txt build/directions.txt && echo "the walking directions are the same as always"
}

# ---- PC programs and phone page. The slowest file in as many parts as its groups of tests.
for group in $(sed -n 's/^class \([A-Za-z]*\)(.*/\1/p' test_navigator.py | grep -v Trip); do
  part "guide-$group" "$PYTHON" test_navigator.py $group
done
part tools "$PYTHON" test_tools.py
for page in main advanced; do
  part "$page-page" "$PYTHON" test_page.py $page
done

# ---- Robot program: the real one, compiled for the PC. Every library it asks for is the same stand-in.
for h in Arduino SHA2Builder VL53L0X VL53L1X WiFi WebServer DNSServer ESPmDNS Update Preferences Wire ESP32Servo Adafruit_GFX Adafruit_SSD1306 \
  WebSocketsServer FluxGarage_RoboEyes esp_wifi esp_ota_ops; do
  echo '#include "../fake_arduino.h"' > build/$h.h
done
for source in test_motion.cpp test_network.cpp ../tools/test_directions.cpp ../tools/test_dance.cpp \
  ../tools/test_wave.cpp robot_in_a_pipe.cpp; do
  name=$(basename $source .cpp)
  nice g++ -std=c++17 -O1 -w -I build $source -o build/$name || rm -f build/$name
done
export -f directions
part robot-motion build/test_motion
part robot-network build/test_network
part robot-directions bash -c directions
part robot-dance build/test_dance
part robot-wave build/test_wave
# ---- The robot program together with the PC programs and with a browser
for group in Guide Tools Cable PhonePage; do
  part "together-$group" "$PYTHON" test_together.py $group
done
wait

failed=0
for name in "${names[@]}"; do
  if [ "$(cat "build/$name.code")" = 0 ]; then
    echo "ok     $name"
  else
    failed=1
    echo "WRONG  $name"
    grep -a "BAD\|WRONG\|^FAIL\|^ERROR\|Error:\|No such file" "build/$name.log" | head -12 | sed 's/^/         /'
  fi
done
[ $failed = 0 ] && echo "ALL OK" || echo "SOMETHING IS WRONG: see build/NAME.log"
exit $failed
