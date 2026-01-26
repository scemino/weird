#!/bin/bash

# build dcimgui static library
clang -c libs/dcimgui/src-docking/cimgui.cpp -o cimgui.o
clang -c libs/dcimgui/src-docking/cimgui_internal.cpp  -o cimgui_internal.o
clang -c libs/dcimgui/src-docking/imgui_demo.cpp -o imgui_demo.o
clang -c libs/dcimgui/src-docking/imgui_draw.cpp -o imgui_draw.o
clang -c libs/dcimgui/src-docking/imgui_tables.cpp -o imgui_tables.o
clang -c libs/dcimgui/src-docking/imgui_widgets.cpp -o imgui_widgets.o
clang -c libs/dcimgui/src-docking/imgui.cpp -o imgui.o
llvm-ar rc libdcimgui.a cimgui.o cimgui_internal.o imgui_demo.o imgui_draw.o imgui_tables.o imgui_widgets.o imgui.o
