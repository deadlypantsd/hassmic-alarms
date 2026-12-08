# hassmic-alarms

Experimental local recurring alarms for Echo Dot Assist.

## Build

Requires Python 3 with timezone data, Zig, make, a host C compiler, and the matching Echo Dot Assist checkout next to this repository.

```sh
make test
make package HASSMIC=../echo-dot-assist
```

The package is build/alarms-1.hmp. Keep secrets/author.key backed up privately: updates must use the same author key. This is not the firmware update key.

Default zones: America/New_York, UTC, Etc/UTC. Override ZONES with the Echo's actual IANA timezone if needed. The generated table covers 2025 through 2039.

## Install

In the Echo's Plugins page enable community plugins, install the local .hmp, review capabilities and confirm with the physical button. No firmware update is needed if the plugin launcher is already operational.

## Actions

Set takes slot (1–8), hour (0–23), minute (0–59), and days (bitmask Sunday=1, Monday=2, Tuesday=4, Wednesday=8, Thursday=16, Friday=32, Saturday=64). Weekdays=62, weekends=65, every day=127. Enable, disable and remove take a slot. Test, dismiss and snooze take no arguments.

Alarm sound uses the existing music channel and current speaker volume. It stops after five minutes. Snooze is nine minutes. Schedules persist; snooze does not survive reboot. Alarms require a synchronized clock and supported timezone. Missed minutes are not replayed; simultaneous alarms are not guaranteed to ring independently. LED and voice configuration are not included. Music resumption and hardware behavior require testing.

This is an experimental first build, not a verified wake-up alarm.
