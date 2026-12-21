#!/bin/sh
set -eu
cd "$(dirname "$0")/../android/diagnostics"
../app/gradlew --max-workers=2 assembleDebug
cd build/outputs/apk/debug
sha256sum diagnostics-debug.apk > SHA256SUMS
