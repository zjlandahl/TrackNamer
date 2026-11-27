#!/bin/bash
# Build TOCDump with Retro68 (run inside WSL). Output: build/TOCDump.{bin,dsk,APPL}
set -e
cd "$(dirname "$0")"
mkdir -p build && cd build
cmake .. -DCMAKE_TOOLCHAIN_FILE=$HOME/Retro68-build/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake >/dev/null
make 2>&1
ls -la TOCDump.*
