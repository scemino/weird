@echo off
setlocal EnableExtensions EnableDelayedExpansion
cd /d "%~dp0"

set "mode=%~1"
if not defined mode set "mode=debug"
if not "%~2"=="" goto usage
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

set "core=libs\fmod\core\lib\%arch%"
set "studio=libs\fmod\studio\lib\%arch%"
for %%F in ("%core%\fmod_vc.lib" "%studio%\fmodstudio_vc.lib" "%core%\fmod.dll" "%studio%\fmodstudio.dll") do (
    if not exist "%%~F" (echo Missing FMOD file: %%~F 1>&2 & exit /b 1)
)
set "out=obj\windows\%arch%\%mode%"
for %%D in ("%out%\onig" "%out%\spine" "%out%\imgui") do (
    if not exist "%%~D" mkdir "%%~D" || exit /b 1
)

powershell -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "%~dp0build_cache.ps1" -OutputDirectory "%out%" -Options "%flags%" || exit /b 1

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
    for %%F in (libs\spine-c\spine-c\src\spine\*.c) do (
        call :compile_c "%%F" "%out%\spine\%%~nF.obj" "/Ilibs\spine-c\spine-c\include" || exit /b 1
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
cl /c /nologo /std:c11 %flags% /DONIG_STATIC /DSOKOL_WIN32_NO_D3D11_DEBUG ^
    /Ilibs\fmod\core\inc /Ilibs\fmod\studio\inc /Ilibs\stb /Ilibs\sokol /Ilibs\sokol\util ^
    /Ilibs\spine-c\spine-c\include /Ilibs\fontstash src\main.c /Fo"%out%\main.obj" /Fd"%out%\main.pdb" || exit /b 1

set "linkflags="
if "%mode%"=="debug" set "linkflags=/DEBUG"
link /nologo %linkflags% /out:"%out%\weird.exe" ^
    "%out%\main.obj" "%out%\clipper.obj" "%out%\clipper_c.obj" ^
    "%out%\libonig.lib" "%out%\libdcimgui.lib" "%out%\libspine.lib" ^
    /LIBPATH:"%core%" /LIBPATH:"%studio%" fmod_vc.lib fmodstudio_vc.lib ^
    User32.lib Winmm.lib d3d11.lib dxgi.lib d3dcompiler.lib || exit /b 1
copy /y "%core%\fmod.dll" "%out%\" >nul || exit /b 1
copy /y "%studio%\fmodstudio.dll" "%out%\" >nul || exit /b 1
echo Built %out%\weird.exe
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
echo Usage: %~nx0 [debug^|release] 1>&2
exit /b 1
