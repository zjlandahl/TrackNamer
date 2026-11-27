# NetSpike: Phase 1 networking spike. Build in WSL with ./build.sh
cmake_minimum_required(VERSION 3.10)
project(NetSpike C CXX)

add_application(NetSpike netspike.c ../../src/net.c CONSOLE)
target_include_directories(NetSpike PRIVATE ../../src)
set_target_properties(NetSpike PROPERTIES
    COMPILE_OPTIONS "-ffunction-sections;-Wall"
    LINK_FLAGS "-Wl,-gc-sections -Wl,--mac-strip-macsbug")
