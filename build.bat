@echo off

REM build main executable for Windows
REM NOTE: This is a template. The source code needs Objective-C to C conversion
REM and macOS frameworks need to be replaced with Windows equivalents.

if not exist obj mkdir obj

REM Compile clipper and clipper wrapper
cl /c /nologo /EHsc /Zi /Od libs\clipper\clipper.cpp /Foobj\clipper.obj
cl /c /nologo /Zi /Od src\clipper_c.cpp /Ilibs\clipper /Foobj\clipper_c.obj

cl /nologo /DONIG_STATIC /DSOKOL_WIN32_NO_D3D11_DEBUG /Zi /Od src\main.c obj\clipper.obj obj\clipper_c.obj obj\libonig.lib obj\libdcimgui.lib obj\libspine.lib ^
  /Ilibs\fmod\core\inc /Ilibs\fmod\studio\inc /Ilibs\stb /Ilibs\sokol /Ilibs\sokol\util ^
  /Ilibs\spine-c\spine-c\include /Ilibs\fontstash ^
  /link /LIBPATH:libs/fmod/core/lib/x64 /LIBPATH:libs/fmod/studio/lib/x64 ^
  fmod_vc.lib fmodstudio_vc.lib User32.lib Winmm.lib d3d11.lib dxgi.lib d3dcompiler.lib /DEBUG ^
  /out:weird.exe