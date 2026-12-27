#!/bin/bash

# build main executable
spine_root=${SPINE_DIR:-libs/spine-c}
if [ -d "$spine_root/spine-c/include/spine" ]; then spine_root="$spine_root/spine-c"; fi
clang src/dinky.m -g obj/libdcimgui.a obj/libspine.a -o dinky -lc++ -fsanitize=address -Ilibs/stb -Ilibs/sokol -Ilibs/sokol/util -I"$spine_root/include" -framework Foundation -framework AudioToolbox -framework AVFoundation -framework Metal -framework MetalKit -framework QuartzCore -framework Cocoa