#!/usr/bin/env bash
set -euo pipefail
src=${1:-$HOME/crumpet-sounds}
out=${2:-build/sounds}
mkdir -p "$out"
convert() { ffmpeg -nostdin -hide_banner -loglevel error -y -i "$1" -ac 1 -ar 16000 -c:a pcm_s16le -f s16le "$out/$2.pcm"; }
convert "$src/base/system_alerts_melodic_01.mp3" echo_alarm
convert "$src/base/system_alerts_melodic_02.mp3" echo_timer
if [[ -f "$src/soundlibrary/alarms/beeps_and_bloops/bell_01.mp3" ]]; then
  convert "$src/soundlibrary/alarms/beeps_and_bloops/bell_01.mp3" echo_bell
fi
printf 'Upload the PCM files in %s to the plugin sound library.\n' "$out"
