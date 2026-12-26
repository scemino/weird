# Weird

`Weird` is an experimental adventure game engine.

This is a rewrite of the `Return to Monkey Island` game engine.

## Build

The scripts build the libraries and executable together. Pass `debug` (the
default) or `release`; each platform, architecture and mode has its own output
directory under `obj/`. Debug builds include symbols and disable optimization;
release builds use optimization but retain assertions.

Sokol is the default backend. Pass `sdl3` as the second argument to select the
SDL3 GPU backend at compile time. SDL3 requires a GPU that supports BC7
textures; 4x MSAA is used when available. Precompiled shaders are included, so
shader compilers are not needed for normal builds.

Unchanged libraries are reused between builds. A library is rebuilt when its
sources, headers, compiler, or build options change. To force a full rebuild,
delete the corresponding platform/architecture/mode output directory under `obj/`.
The application itself is compiled on every run.

### macOS

Install the Xcode command-line tools, then run:

```sh
./build.sh debug
./build.sh release
./build.sh debug sdl3
```

For example, the Apple Silicon debug executable is
`obj/macos/arm64/debug/weird`. FMOD dylibs are copied beside the executable.
For SDL3, install SDL3 >= 3.2 and `pkg-config`; the executable is
`obj/macos/arm64/debug/sdl3/weird`.

### Linux

Install Clang, a C++ compiler, `ar`, and the development packages for X11,
XInput, Xcursor, Xrandr, OpenGL and ALSA. Provide the FMOD Linux SDK libraries for the
target architecture as:

```text
libs/fmod/core/lib/linux/<x64|arm64>/libfmod.so
libs/fmod/studio/lib/linux/<x64|arm64>/libfmodstudio.so
```

Keep any versioned `.so` files and symlinks supplied by FMOD in the same
directories. They are copied beside the executable for runtime loading.
Then run:

```sh
./build_linux.sh debug
./build_linux.sh release
./build_linux.sh debug sdl3
```

The default Linux backend uses X11/OpenGL. SDL3 builds instead require SDL3
>= 3.2 development files and `pkg-config`. Linux support has not yet been
validated on a Linux machine.

### Windows

From a Visual Studio Developer Command Prompt targeting x64 or ARM64:

```bat
build_windows.bat debug
build_windows.bat release
set SDL3_DIR=C:\path\to\SDL3-devel
build_windows.bat debug sdl3
```

`build.bat` is also available as an alias. FMOD DLLs for the selected
architecture are copied beside the executable. For SDL3, `SDL3_DIR` must
contain `include\SDL3` and `lib\<x64|arm64>` with `SDL3.lib` and `SDL3.dll`.
Windows support has not yet been validated on a Windows machine.

On macOS and Linux, set `ASAN=1` to enable AddressSanitizer for all compiled
code, for example `ASAN=1 ./build.sh debug`. Set `CC` and `CXX` to override
the default `clang` and `clang++`.

## Dependencies

* clipper (https://sourceforge.net/projects/polyclipping/)
* dearimgui (https://github.com/ocornut/imgui)
* FMOD (https://www.fmod.com/), legal information: https://www.fmod.com/legal
* fontstash (https://github.com/memononen/fontstash)
* https://github.com/mattiasgustavsson/libs
* Oniguruma (https://github.com/kkos/oniguruma)
* sokol (https://github.com/floooh/sokol)
* SDL3, optional (https://github.com/libsdl-org/SDL)
* spine-c runtime (https://github.com/EsotericSoftware/spine-runtimes)
* stb: stb_image & stb_truetype (https://github.com/nothings/stb)

