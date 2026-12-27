@echo off
setlocal EnableExtensions EnableDelayedExpansion
cd /d "%~dp0"

set "mode=%~1"
if not defined mode set "mode=debug"
set "backend=%~2"
if not defined backend set "backend=sokol"
if not "%~3"=="" goto usage
if /i "%backend%"=="sokol" (set "backend=sokol") else if /i "%backend%"=="sdl3" (set "backend=sdl3") else (goto usage)
if /i "%mode%"=="debug" (
    set "mode=debug"
    set "flags=/Od /Zi /MDd"
) else if /i "%mode%"=="release" (
    set "mode=release"
    set "flags=/O2 /MD"
) else (
    goto usage
)

where cl >nul 2>nul || (echo Run this script from a Visual Studio Developer Command Prompt. 1>&2 & exit /b 1)
where lib >nul 2>nul || (echo MSVC lib.exe was not found. 1>&2 & exit /b 1)
set "arch=%VSCMD_ARG_TGT_ARCH%"
if /i "%arch%"=="x64" set "arch=x64"
if /i "%arch%"=="arm64" set "arch=arm64"
if not "%arch%"=="x64" if not "%arch%"=="arm64" (
    echo Use a Visual Studio Developer Command Prompt targeting x64 or arm64. 1>&2
    exit /b 1
)

if not defined FMOD_DIR set "FMOD_DIR=libs\fmod"
if "%FMOD_DIR%"=="" set "FMOD_DIR=libs\fmod"
set "fmod_root=%FMOD_DIR%"
if exist "%FMOD_DIR%\api\core\inc\fmod.h" set "fmod_root=%FMOD_DIR%\api"
if exist "%fmod_root%\core\inc\fmod.h" if exist "%fmod_root%\studio\inc\fmod_studio.h" goto fmod_ok
echo FMOD Studio API not found under "%fmod_root%". 1>&2
echo The FMOD SDK is not distributed with Weird. Download the FMOD Studio API for Windows from https://www.fmod.com/download 1>&2
echo and either set FMOD_DIR to the extracted SDK folder or copy its api\core and api\studio directories into libs\fmod\. 1>&2
exit /b 1
:fmod_ok

if not defined SPINE_DIR set "SPINE_DIR=libs\spine-c"
if "%SPINE_DIR%"=="" set "SPINE_DIR=libs\spine-c"
set "spine_root=%SPINE_DIR%"
if exist "%SPINE_DIR%\spine-c\include\spine\Skeleton.h" set "spine_root=%SPINE_DIR%\spine-c"
if exist "%spine_root%\include\spine\Skeleton.h" if exist "%spine_root%\src\spine" goto spine_ok
echo Spine Runtimes (spine-c) not found under "%spine_root%". 1>&2
echo The Spine Runtimes are not distributed with Weird. Using them requires a valid Spine Editor license from https://esotericsoftware.com/. 1>&2
echo Download the runtimes and either set SPINE_DIR to the spine-c directory (containing include\ and src\) or place them in libs\spine-c\. 1>&2
exit /b 1
:spine_ok

set "core=%fmod_root%\core\lib\%arch%"
set "studio=%fmod_root%\studio\lib\%arch%"
for %%F in ("%core%\fmod_vc.lib" "%studio%\fmodstudio_vc.lib" "%core%\fmod.dll" "%studio%\fmodstudio.dll") do (
    if not exist "%%~F" (echo Missing FMOD file: %%~F 1>&2 & exit /b 1)
)
set "out=obj\windows\%arch%\%mode%"
for %%D in ("%out%\onig" "%out%\spine" "%out%\imgui") do (
    if not exist "%%~D" mkdir "%%~D" || exit /b 1
)

set "app_out=%out%"
if "%backend%"=="sdl3" (
    if not defined SDL3_DIR (echo Set SDL3_DIR to the SDL3 development SDK directory. 1>&2 & exit /b 1)
    if not exist "%SDL3_DIR%\include\SDL3\SDL.h" (echo SDL3 headers not found under SDL3_DIR. 1>&2 & exit /b 1)
    if not exist "%SDL3_DIR%\lib\%arch%\SDL3.lib" (echo SDL3.lib not found for %arch%. 1>&2 & exit /b 1)
    if not exist "%SDL3_DIR%\lib\%arch%\SDL3.dll" (echo SDL3.dll not found for %arch%. 1>&2 & exit /b 1)
    set "app_out=%out%\sdl3"
    if not exist "!app_out!\imgui" mkdir "!app_out!\imgui" || exit /b 1
)

powershell -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "%~dp0build_cache.ps1" -OutputDirectory "%out%" -Options "%flags%" -Backend "%backend%" -SpineDir "%spine_root%" || exit /b 1

call :cache_check onig "%out%\libonig.lib"
if errorlevel 2 exit /b 1
if errorlevel 1 (
    if exist "%out%\onig.key" (
        del "%out%\onig.key" || exit /b 1
    )
    set "objects="
    for %%N in (ascii big5 onig_init regcomp regenc regerror regexec regext reggnu regparse regposerr regposix regsyntax regtrav regversion sjis sjis_prop st unicode unicode_fold1_key unicode_fold2_key unicode_fold3_key unicode_fold_data unicode_unfold_key utf16_be utf16_le utf32_be utf32_le utf8) do (
        call :compile_c "libs\onig\src\%%N.c" "%out%\onig\%%N.obj" "/Ilibs\onig\include /Ilibs\onig\src" || exit /b 1
        set "objects=!objects! "%out%\onig\%%N.obj""
    )
    lib /nologo /out:"%out%\libonig.lib" !objects! || exit /b 1
    copy /y "%out%\onig.next" "%out%\onig.key" >nul || exit /b 1
) else (
    echo Using cached onig library
)

call :cache_check spine "%out%\libspine.lib"
if errorlevel 2 exit /b 1
if errorlevel 1 (
    if exist "%out%\spine.key" (
        del "%out%\spine.key" || exit /b 1
    )
    set "objects="
    for %%F in ("%spine_root%\src\spine\*.c") do (
        call :compile_c "%%~F" "%out%\spine\%%~nF.obj" "/I%spine_root%\include" || exit /b 1
        set "objects=!objects! "%out%\spine\%%~nF.obj""
    )
    lib /nologo /out:"%out%\libspine.lib" !objects! || exit /b 1
    copy /y "%out%\spine.next" "%out%\spine.key" >nul || exit /b 1
) else (
    echo Using cached spine library
)

call :cache_check dcimgui "%out%\libdcimgui.lib"
if errorlevel 2 exit /b 1
if errorlevel 1 (
    if exist "%out%\dcimgui.key" (
        del "%out%\dcimgui.key" || exit /b 1
    )
    set "objects="
    for %%N in (cimgui cimgui_internal imgui_demo imgui_draw imgui_tables imgui_widgets imgui) do (
        cl /c /nologo /EHsc %flags% "libs\dcimgui\src-docking\%%N.cpp" /Fo"%out%\imgui\%%N.obj" /Fd"%out%\imgui.pdb" || exit /b 1
        set "objects=!objects! "%out%\imgui\%%N.obj""
    )
    lib /nologo /out:"%out%\libdcimgui.lib" !objects! || exit /b 1
    copy /y "%out%\dcimgui.next" "%out%\dcimgui.key" >nul || exit /b 1
) else (
    echo Using cached dcimgui library
)

call :cache_check clipper "%out%\clipper.obj"
if errorlevel 2 exit /b 1
if errorlevel 1 (
    if exist "%out%\clipper.key" (
        del "%out%\clipper.key" || exit /b 1
    )
    cl /c /nologo /EHsc %flags% libs\clipper\clipper.cpp /Fo"%out%\clipper.obj" /Fd"%out%\clipper.pdb" || exit /b 1
    copy /y "%out%\clipper.next" "%out%\clipper.key" >nul || exit /b 1
) else (
    echo Using cached clipper library
)
cl /c /nologo /EHsc %flags% /Ilibs\clipper src\clipper_c.cpp /Fo"%out%\clipper_c.obj" /Fd"%out%\clipper_c.pdb" || exit /b 1
set "backend_flags=/DSOKOL_WIN32_NO_D3D11_DEBUG"
set "backend_libs=User32.lib Winmm.lib d3d11.lib dxgi.lib d3dcompiler.lib"
if "%backend%"=="sdl3" (
    call :cache_check imgui_sdl3 "%app_out%\libimgui_sdl3.lib"
    if errorlevel 2 exit /b 1
    if errorlevel 1 (
        if exist "%out%\imgui_sdl3.key" del "%out%\imgui_sdl3.key" || exit /b 1
        for %%N in (imgui_impl_sdl3 imgui_impl_sdlgpu3) do (
            cl /c /nologo /EHsc %flags% /I"%SDL3_DIR%\include" /Ilibs\dcimgui\src-docking "libs\imgui-sdl3\%%N.cpp" /Fo"%app_out%\imgui\%%N.obj" /Fd"%app_out%\imgui.pdb" || exit /b 1
        )
        cl /c /nologo /EHsc %flags% /I"%SDL3_DIR%\include" /Ilibs\dcimgui\src-docking src\backend_sdl3_imgui.cpp /Fo"%app_out%\imgui\backend_sdl3_imgui.obj" /Fd"%app_out%\imgui.pdb" || exit /b 1
        lib /nologo /out:"%app_out%\libimgui_sdl3.lib" "%app_out%\imgui\imgui_impl_sdl3.obj" "%app_out%\imgui\imgui_impl_sdlgpu3.obj" "%app_out%\imgui\backend_sdl3_imgui.obj" || exit /b 1
        copy /y "%out%\imgui_sdl3.next" "%out%\imgui_sdl3.key" >nul || exit /b 1
    ) else (
        echo Using cached SDL3 ImGui backend
    )
    set "backend_flags=/DWEIRD_BACKEND_SDL3 /I"%SDL3_DIR%\include""
    set "backend_libs="%app_out%\libimgui_sdl3.lib" "%SDL3_DIR%\lib\%arch%\SDL3.lib" User32.lib Winmm.lib"
)
cl /c /nologo /std:c11 %flags% /DONIG_STATIC %backend_flags% ^
    /I"%fmod_root%\core\inc" /I"%fmod_root%\studio\inc" /Ilibs\stb /Ilibs\sokol /Ilibs\sokol\util ^
    /I"%spine_root%\include" /Ilibs\fontstash src\main.c /Fo"%app_out%\main.obj" /Fd"%app_out%\main.pdb" || exit /b 1

set "linkflags="
if "%mode%"=="debug" set "linkflags=/DEBUG"
link /nologo %linkflags% /out:"%app_out%\weird.exe" ^
    "%app_out%\main.obj" "%out%\clipper.obj" "%out%\clipper_c.obj" ^
    "%out%\libonig.lib" "%out%\libdcimgui.lib" "%out%\libspine.lib" ^
    /LIBPATH:"%core%" /LIBPATH:"%studio%" fmod_vc.lib fmodstudio_vc.lib ^
    %backend_libs% || exit /b 1
copy /y "%core%\fmod.dll" "%app_out%\" >nul || exit /b 1
copy /y "%studio%\fmodstudio.dll" "%app_out%\" >nul || exit /b 1
if "%backend%"=="sdl3" copy /y "%SDL3_DIR%\lib\%arch%\SDL3.dll" "%app_out%\" >nul || exit /b 1
echo Built %app_out%\weird.exe
exit /b 0

:cache_check
if not exist "%~2" exit /b 1
if not exist "%out%\%~1.key" exit /b 1
fc /b "%out%\%~1.key" "%out%\%~1.next" >nul
if errorlevel 2 (echo Failed to compare the %~1 cache key. 1>&2 & exit /b 2)
if errorlevel 1 exit /b 1
exit /b 0

:compile_c
cl /c /nologo /std:c11 %flags% /DONIG_STATIC %~3 "%~1" /Fo"%~2" /Fd"%out%\libraries.pdb"
exit /b %errorlevel%

:usage
echo Usage: %~nx0 [debug^|release] [sokol^|sdl3] 1>&2
exit /b 1
