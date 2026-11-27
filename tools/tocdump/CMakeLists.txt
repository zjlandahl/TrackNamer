# TOCDump: Phase 0 helper. Build in WSL:
#   mkdir build && cd build
#   cmake .. -DCMAKE_TOOLCHAIN_FILE=$HOME/Retro68-build/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake
#   make
cmake_minimum_required(VERSION 3.10)
project(TOCDump C CXX)

add_application(TOCDump tocdump.c CONSOLE)
set_target_properties(TOCDump PROPERTIES
    COMPILE_OPTIONS "-ffunction-sections;-Wall"
    LINK_FLAGS "-Wl,-gc-sections -Wl,--mac-strip-macsbug")
