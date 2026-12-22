#!/bin/sh
# mali-memsample.sh <out dir> [package]
# Samples phone memory while a P3R test game runs; reads only, changes nothing on the phone except clearing logcat at the start.
# Set ANDROID_SERIAL when more than one device is connected. Stop with Ctrl+C. Keep <out dir> outside the repository.
#   system.tsv : every 2 s, system memory and the game process's RSS and swap
#   gfx.txt    : every 6 s, dumpsys meminfo of the game process (Graphics, EGL and GL mtrack, PSS)
#   events.log : low-memory kills, GPU fault and hang lines, game process start and death
set -u
OUT=${1:?usage: mali-memsample.sh <out dir> [package]}
PKG=${2:-com.tdt8102.p3rmali.probe}
mkdir -p "$OUT"
printf 'time\tMemFree_kB\tMemAvailable_kB\tCached_kB\tAnonPages_kB\tMapped_kB\tShmem_kB\tSwapFree_kB\tSUnreclaim_kB\tVmallocUsed_kB\tgame_pid\tVmRSS_kB\tVmSwap_kB\n' > "$OUT/system.tsv"

adb logcat -c
adb logcat -b all -v time 2>&1 | grep --line-buffered -E "am_kill|lmkd|kbase: CSF|GPU hang: (vkWait|the driver)|am_proc_start.*$PKG|am_proc_died.*$PKG" > "$OUT/events.log" &
EV=$!
trap 'kill $EV 2>/dev/null; exit 0' INT TERM

i=0
while true; do
  adb shell "
    t=\$(date +%H:%M:%S)
    m=\$(awk '/^MemFree:/{a=\$2}/^MemAvailable:/{b=\$2}/^Cached:/{c=\$2}/^AnonPages:/{d=\$2}/^Mapped:/{e=\$2}/^Shmem:/{f=\$2}/^SwapFree:/{g=\$2}/^SUnreclaim:/{h=\$2}/^VmallocUsed:/{j=\$2}END{print a\"\t\"b\"\t\"c\"\t\"d\"\t\"e\"\t\"f\"\t\"g\"\t\"h\"\t\"j}' /proc/meminfo)
    p=\$(pidof $PKG:game)
    r='-\t-'
    if [ -n \"\$p\" ]; then r=\$(awk '/^VmRSS:/{a=\$2}/^VmSwap:/{b=\$2}END{print a\"\t\"b}' /proc/\$p/status 2>/dev/null); fi
    echo \"\$t\t\$m\t\${p:--}\t\$r\"
  " >> "$OUT/system.tsv" 2>/dev/null
  if [ $((i % 3)) -eq 0 ]; then
    adb shell "p=\$(pidof $PKG:game); if [ -n \"\$p\" ]; then echo \"== \$(date +%H:%M:%S) pid \$p\"; dumpsys meminfo \$p 2>/dev/null | grep -E 'Native Heap|Graphics|GL mtrack|EGL mtrack|Gfx dev|TOTAL PSS|Unknown'; fi" >> "$OUT/gfx.txt" 2>/dev/null
  fi
  i=$((i + 1))
  sleep 2
done
