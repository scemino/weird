#!/bin/bash

# build main executable
clang src/main.m -g obj/libdcimgui.a obj/libspine.a -o weird -lc++ -fsanitize=address -Ilibs/fmod/core/inc -Ilibs/fmod/studio/inc -Ilibs/pico-match -Ilibs/stb -Ilibs/sokol -Ilibs/sokol/util -Ilibs/spine-c/spine-c/include -framework Foundation -framework AudioToolbox -framework AVFoundation -framework Metal -framework MetalKit -framework QuartzCore -framework Cocoa -Llibs/fmod/core/lib -Llibs/fmod/studio/lib -lfmod -lfmodstudio
