@echo off

REM build dcimgui static library
if not exist obj mkdir obj

REM Using cl.exe (MSVC). Replace with clang-cl if using Clang for Windows
cl /c /nologo /Zi /Od libs\dcimgui\src-docking\cimgui.cpp /Foobj\cimgui.obj
cl /c /nologo libs\dcimgui\src-docking\cimgui_internal.cpp /Foobj\cimgui_internal.obj
cl /c /nologo libs\dcimgui\src-docking\imgui_demo.cpp /Foobj\imgui_demo.obj
cl /c /nologo libs\dcimgui\src-docking\imgui_draw.cpp /Foobj\imgui_draw.obj
cl /c /nologo libs\dcimgui\src-docking\imgui_tables.cpp /Foobj\imgui_tables.obj
cl /c /nologo libs\dcimgui\src-docking\imgui_widgets.cpp /Foobj\imgui_widgets.obj
cl /c /nologo libs\dcimgui\src-docking\imgui.cpp /Foobj\imgui.obj

REM Create static library
lib /out:obj\libdcimgui.lib obj\cimgui.obj obj\cimgui_internal.obj obj\imgui_demo.obj obj\imgui_draw.obj obj\imgui_tables.obj obj\imgui_widgets.obj obj\imgui.obj
