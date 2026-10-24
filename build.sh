#!/bin/bash

clang -c -g libs/clipper/clipper.cpp -o obj/clipper.o
clang -c -g src/clipper_c.cpp -o obj/clipper_c.o -Ilibs/clipper

# build main executable
clang -std=c99 -Wall src/main.m -g obj/clipper.o obj/clipper_c.o obj/libdcimgui.a obj/libspine.a -o weird -lc++ -fsanitize=address -Ilibs/fmod/core/inc -Ilibs/fmod/studio/inc -Ilibs/pico-match -Ilibs/stb -Ilibs/sokol -Ilibs/sokol/util -Ilibs/spine-c/spine-c/include -Ilibs/fontstash -framework Foundation -framework AudioToolbox -framework AVFoundation -framework Metal -framework MetalKit -framework QuartzCore -framework Cocoa -Llibs/fmod/core/lib -Llibs/fmod/studio/lib -lfmod -lfmodstudio
