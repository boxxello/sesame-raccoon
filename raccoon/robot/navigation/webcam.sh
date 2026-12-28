#!/bin/bash
# Webcam for the automatic guide: webcam.sh start | stop | photo FILE.jpg | clip SECONDS NAME
# clip writes NAME.mp4 and NAME.jpg with 9 frames. The webcam stays on for 6 hours at most.
VIDEO=$HOME/.cache/sesame-navigation/video
UNIT=sesame-webcam
mkdir -p "$VIDEO"
case $1 in
start)
  v4l2-ctl -d /dev/video0 --set-ctrl=brightness=90,backlight_compensation=0
  systemctl --user reset-failed $UNIT 2>/dev/null
  systemd-run --user --unit=$UNIT --collect -p RuntimeMaxSec=6h -p Nice=10 \
    ffmpeg -nostdin -loglevel error -y -f v4l2 -input_format mjpeg -video_size 1280x720 -framerate 30 -i /dev/video0 \
    -map 0:v -vf fps=10,format=yuv420p -c:v libx264 -preset ultrafast -crf 24 -g 10 -f segment -segment_time 5 \
    -segment_wrap 120 -reset_timestamps 1 "$VIDEO/s%03d.ts" \
    -map 0:v -vf fps=5 -q:v 3 -f image2 -update 1 -atomic_writing 1 "$VIDEO/live.jpg"
  ;;
stop)
  systemctl --user stop $UNIT
  ;;
photo)
  [ -n "$2" ] || { echo "webcam.sh photo FILE.jpg"; exit 1; }
  age=$(($(date +%s) - $(stat -c %Y "$VIDEO/live.jpg" 2>/dev/null || echo 0)))
  [ $age -ge -1 ] && [ $age -le 3 ] || { echo "webcam not running"; exit 1; }
  cp "$VIDEO/live.jpg" "$2" && date +%T
  ;;
clip)
  [[ $2 =~ ^[1-9][0-9]*$ && -n $3 ]] || { echo "webcam.sh clip SECONDS NAME"; exit 1; }
  # only the pieces of the last seconds: older ones can be left from the last time the webcam was on
  find "$VIDEO" -maxdepth 1 -name 's*.ts' -newermt "$(($2 + 6)) seconds ago" -printf '%T@ %p\n' | sort -n |
    tail -n $((($2 + 4) / 5 + 1)) | sed "s/[^ ]* //;s/.*/file '&'/" >"$VIDEO/list.txt"
  [ -s "$VIDEO/list.txt" ] || { echo "webcam not running"; exit 1; }
  ffmpeg -nostdin -loglevel error -y -f concat -safe 0 -i "$VIDEO/list.txt" -c copy "$3.mp4" &&
    ffmpeg -nostdin -loglevel error -y -sseof -$2 -i "$3.mp4" -vf "fps=9/$2,scale=640:-1,tile=3x3" -frames:v 1 "$3.jpg" &&
    date +%T
  ;;
*)
  echo "webcam.sh start | stop | photo FILE.jpg | clip SECONDS NAME"
  exit 1
  ;;
esac
