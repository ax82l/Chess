#!/usr/bin/env bash
set -euo pipefail
export PATH="$ANDROID_NDK_LATEST_HOME/toolchains/llvm/prebuilt/linux-x86_64/bin:$PATH"
OUT="$PWD/android/app/src/main/jniLibs/arm64-v8a"
mkdir -p "$OUT"
git clone --depth 1 --branch sf_19 https://github.com/official-stockfish/Stockfish.git /tmp/sf
cd /tmp/sf/src
make -j"$(nproc)" build ARCH=armv8 COMP=ndk EXTRALDFLAGS="-Wl,-z,max-page-size=16384"
make strip ARCH=armv8 COMP=ndk
cp stockfish "$OUT/libstockfish.so"
