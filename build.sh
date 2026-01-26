#!/bin/bash

# build main executable
clang main.m -g libdcimgui.a -o weird -lc++ -fsanitize=address -DSOKOL_METAL -Ilibs/pico-match -Ilibs/stb -Ilibs/sokol -Ilibs/sokol/util -Ilibs/spine-c/spine-c/include -framework Foundation -framework AudioToolbox -framework AVFoundation -framework Metal -framework MetalKit -framework QuartzCore -framework Cocoa
