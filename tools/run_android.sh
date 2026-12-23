#!/usr/bin/env bash
# Exports a debug APK and runs it on the connected phone or emulator.
# Usage: tools/run_android.sh [device]   (see "adb devices"; build the C++ first)
# Uses its own Godot settings folder, so your editor settings stay as they are.
set -euo pipefail
cd "$(dirname "$0")/.."

GODOT="${GODOT:-$(ls "$HOME"/Godot/Editors/4.7*-stable/Godot_v4.7*-stable_linux.x86_64 | sort -V | tail -1)}"
SDK="${ANDROID_HOME:-$HOME/Android/Sdk}"
JAVA="${JAVA_HOME:-$(ls -d /usr/lib/jvm/jdk-* | sort -V | tail -1)}"
APK=build/tiny-ad-debug.apk
PACKAGE=com.tinyad.game

mkdir -p build/godot-config/godot
touch build/.gdignore
cat > build/godot-config/godot/editor_settings-4.7.tres <<SETTINGS
[gd_resource type="EditorSettings" format=3]

[resource]
export/android/android_sdk_path = "$SDK"
export/android/java_sdk_path = "$JAVA"
SETTINGS

# The debug key every Android developer has, not a secret one.
export GODOT_ANDROID_KEYSTORE_DEBUG_PATH="$HOME/.android/debug.keystore"
export GODOT_ANDROID_KEYSTORE_DEBUG_USER=androiddebugkey
export GODOT_ANDROID_KEYSTORE_DEBUG_PASSWORD=android
rm -f "$APK"
XDG_CONFIG_HOME="$PWD/build/godot-config" "$GODOT" --headless --path . --export-debug Android "$APK"
[ -f "$APK" ] || { echo "The export failed, see the messages above." >&2; exit 1; }

adb=("$SDK/platform-tools/adb")
[ -z "${1:-}" ] || adb+=(-s "$1")
"${adb[@]}" install -r "$APK"
"${adb[@]}" shell am start -W -a android.intent.action.MAIN -c android.intent.category.LAUNCHER -p "$PACKAGE"
