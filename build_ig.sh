#!/bin/bash

# build dcimgui static library
mkdir -p obj
clang -c libs/dcimgui/src-docking/cimgui.cpp -o obj/cimgui.o
clang -c libs/dcimgui/src-docking/cimgui_internal.cpp  -o obj/cimgui_internal.o
clang -c libs/dcimgui/src-docking/imgui_demo.cpp -o obj/imgui_demo.o
clang -c libs/dcimgui/src-docking/imgui_draw.cpp -o obj/imgui_draw.o
clang -c libs/dcimgui/src-docking/imgui_tables.cpp -o obj/imgui_tables.o
clang -c libs/dcimgui/src-docking/imgui_widgets.cpp -o obj/imgui_widgets.o
clang -c libs/dcimgui/src-docking/imgui.cpp -o obj/imgui.o

llvm-ar rc obj/libdcimgui.a obj/cimgui.o obj/cimgui_internal.o obj/imgui_demo.o obj/imgui_draw.o obj/imgui_tables.o obj/imgui_widgets.o obj/imgui.o
