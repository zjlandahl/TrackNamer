#!/bin/bash
# Build the 68k TrackNamer app with Retro68 (run inside WSL) and stage it
# for the LC 575 in transfer/ (served by tools/xfer_server.py).
set -e
cd "$(dirname "$0")"
mkdir -p build-mac && cd build-mac
cmake .. -DCMAKE_TOOLCHAIN_FILE=$HOME/Retro68-build/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake >/dev/null
make 2>&1
ls -la TrackNamer.bin TrackNamerHelper.bin
if command -v python3 >/dev/null; then
    python3 ../tools/stage_app.py TrackNamer.bin ../transfer
    python3 ../tools/stage_app.py TrackNamerHelper.bin ../transfer "TrackNamer Helper"
fi
