#!/bin/sh
set -eu
cd "$(dirname "$0")/../android/app"
exec ./gradlew --max-workers=2 assembleDebug -PnxApp=peanuts \
  -PnxPackage=com.p3r.mali.dev '-PnxLabel=P3R Mali Dev' \
  -PnxGames=040091C0232EE000 -PnxPackEngine=fake -PnxLsfg=false
