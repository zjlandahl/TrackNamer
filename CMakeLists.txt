# TrackNamer Mac app (68k). Build in WSL: ./build-mac.sh
# Host unit tests use the Makefile instead (make test).
cmake_minimum_required(VERSION 3.10)
project(TrackNamer C CXX)

add_application(TrackNamer
    src/main.c src/cdtoc.c src/cdremote_mac.c src/net.c src/prefs_mac.c
    src/discid.c src/charset.c src/cddb.c src/cdremote.c src/prefs.c
    src/tracknamer.r
    CREATOR TrkN)
target_include_directories(TrackNamer PRIVATE src)
set_target_properties(TrackNamer PROPERTIES
    COMPILE_OPTIONS "-ffunction-sections;-Wall;-Wno-multichar"
    LINK_FLAGS "-Wl,-gc-sections -Wl,--mac-strip-macsbug")
