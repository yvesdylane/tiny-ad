#!/usr/bin/env bash
# Builds the C++ code for this PC and for Android (phones and the emulator).
# Usage: tools/build_cpp.sh [linux|android|all] [debug|release]
# Needs: a C++ compiler, uv (it fetches SCons), and the Android NDK for Android.
set -euo pipefail
cd "$(dirname "$0")/../cpp"

GODOT_CPP_VERSION=10.0.1-stable
SCONS_VERSION=4.10.1
export ANDROID_HOME="${ANDROID_HOME:-$HOME/Android/Sdk}"
NDK_VERSION="$(ls "$ANDROID_HOME/ndk" 2>/dev/null | sort -V | tail -1)"

[ -d godot-cpp ] || git -c advice.detachedHead=false clone --depth 1 -b "$GODOT_CPP_VERSION" https://github.com/godotengine/godot-cpp.git

build() { uv tool run "scons==$SCONS_VERSION" -j"$(nproc)" target="template_${kind}" "$@"; }

platform="${1:-all}"
kind="${2:-debug}"
if [ "$platform" != android ]; then
  build platform=linux arch=x86_64 use_static_cpp=no  # needs no static C++ library installed
fi
if [ "$platform" != linux ]; then
  for arch in x86_64 arm64; do  # the emulator, then real phones
    build platform=android arch="$arch" ndk_version="$NDK_VERSION"
  done
fi
