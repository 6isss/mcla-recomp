#!/usr/bin/env bash
set -euo pipefail

here="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
default_sdk="$here/../../toolchain/android-sdk"

export ANDROID_HOME="${ANDROID_HOME:-${ANDROID_SDK_ROOT:-$default_sdk}}"
export ANDROID_SDK_ROOT="$ANDROID_HOME"

if [ ! -d "$ANDROID_HOME/platforms/android-35" ]; then
    echo "Android SDK (platforms/android-35) not found at $ANDROID_HOME" >&2
    echo "Set ANDROID_HOME to an SDK with platform 35, build-tools 35.0.0, cmake 3.22.1, ndk 27.2.12479018." >&2
    exit 1
fi

cd "$here"
if [ -x ./gradlew ]; then
    gradle_cmd=./gradlew
else
    gradle_cmd=gradle
fi

"$gradle_cmd" :app:assembleDebug --no-daemon --console=plain

mkdir -p dist
cp -f app/build/outputs/apk/debug/app-debug.apk dist/mcla-android-debug.apk
echo "APK: $here/dist/mcla-android-debug.apk"
