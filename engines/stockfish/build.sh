#!/usr/bin/env bash
# build.sh
# Chess — Terminal Chess Platform
# Copyright (C) 2026 ax82l
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program. If not, see <https://www.gnu.org/licenses/>.

# Builds Stockfish (tag sf_19) twice: plain armv8 for every arm64 phone, dotprod for newer CPUs.
set -euo pipefail
NDK="${ANDROID_NDK_HOME:-$ANDROID_NDK_LATEST_HOME}"
export PATH="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin:$PATH"
OUT="$PWD/android/app/src/main/jniLibs/arm64-v8a"
mkdir -p "$OUT"
rm -rf /tmp/sf
git clone --depth 1 --branch sf_19 https://github.com/official-stockfish/Stockfish.git /tmp/sf
cd /tmp/sf/src
build() {
    make objclean
    make -j"$(nproc)" build ARCH="$1" COMP=ndk EXTRALDFLAGS="-Wl,-z,max-page-size=16384"
    make strip ARCH="$1" COMP=ndk
    cp stockfish "$OUT/$2"
}
build armv8 libstockfish.so
build armv8-dotprod libstockfish_dotprod.so
