#!/bin/sh
set -eu
uid=$(adb shell pm list packages -U com.p3r.mali.dev | tr -d '\r' | sed -n 's/^package:com\.p3r\.mali\.dev uid:\([0-9]*\)$/\1/p')
[ -n "$uid" ] || { echo "Check adb devices and install P3R Mali Dev first" >&2; exit 1; }
exec adb logcat --uid="$uid" -v threadtime
