#!/bin/bash

# build main executable
clang src/unpack.m -g obj/libdcimgui.a obj/libspine.a -o unpack -lc++ -fsanitize=address -DSOKOL_METAL -Ilibs/pico-match -Ilibs/stb -Ilibs/sokol -Ilibs/sokol/util -Ilibs/spine-c/spine-c/include -framework Foundation -framework AudioToolbox -framework AVFoundation -framework Metal -framework MetalKit -framework QuartzCore -framework Cocoa