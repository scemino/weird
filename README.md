# Weird

![Weird gameplay](doc/screenshot.png)

**Weird** is an adventure game engine, a rewrite of the *Return to Monkey Island* game engine.

> [!IMPORTANT]
> `Weird` does not include the original game or its assets. To use this engine, you must own a purchased copy of *Return to Monkey Island*.

## Original game

*Return to Monkey Island* was developed by **Terrible Toybox** and published by **Devolver Digital** in collaboration with **Lucasfilm Games**. It was created by **Ron Gilbert**, co-written by **Dave Grossman**, with art direction by **Rex Crowle** and music by **Peter McConnell**, **Michael Land** and **Clint Bajakian**.

You can buy it from:

- [Steam](https://store.steampowered.com/app/2060130/Return_to_Monkey_Island/)
- [GOG.com](https://www.gog.com/en/game/return_to_monkey_island)

## Quick start

### macOS

Requires the Xcode command-line tools.

```sh
./build.sh              # debug build (default)
./build.sh release
./build.sh debug sdl3   # optional SDL3 backend
```

The executable is written to `obj/macos/<arch>/<mode>/weird`
(for example, `obj/macos/arm64/debug/weird`). FMOD dylibs are copied beside it.
SDL3 builds are written to `obj/macos/<arch>/<mode>/sdl3/weird` and also
require SDL3 >= 3.2 and `pkg-config`.

### Linux

Install Clang, a C++ compiler, `ar`, and the development packages for X11,
XInput, Xcursor, Xrandr, OpenGL and ALSA.

Provide the FMOD Linux SDK libraries for your architecture:

```text
libs/fmod/core/lib/linux/<x64|arm64>/libfmod.so
libs/fmod/studio/lib/linux/<x64|arm64>/libfmodstudio.so
```

Keep any versioned `.so` files and symlinks supplied by FMOD in the same
directories. They are copied beside the executable for runtime loading.

```sh
./build_linux.sh              # debug build (default)
./build_linux.sh release
./build_linux.sh debug sdl3   # optional SDL3 backend
```

The default backend uses X11/OpenGL. SDL3 builds require SDL3 >= 3.2
development files and `pkg-config`. Linux support has not yet been validated
on a Linux machine.

### Windows

Run these commands from a Visual Studio Developer Command Prompt targeting
x64 or ARM64:

```bat
build_windows.bat debug
build_windows.bat release
set SDL3_DIR=C:\path\to\SDL3-devel
build_windows.bat debug sdl3
```

`build.bat` is an alias for `build_windows.bat`. FMOD DLLs for the selected
architecture are copied beside the executable. For SDL3, `SDL3_DIR` must
contain `include\SDL3` and `lib\<x64|arm64>` with `SDL3.lib` and `SDL3.dll`.
Windows support has not yet been validated on a Windows machine.

## Build options

Each build script builds the libraries and executable together. The first
argument selects the build mode and the second selects the rendering backend:

| Argument | Values | Default | Notes |
| --- | --- | --- | --- |
| Mode | `debug`, `release` | `debug` | Debug includes symbols and disables optimization. Release optimizes but keeps assertions. |
| Backend | `sokol`, `sdl3` | `sokol` | Sokol is the default backend. |
| `ASAN=1` | `0`, `1` | `0` | macOS/Linux only. Enables AddressSanitizer for all compiled code, e.g. `ASAN=1 ./build.sh debug`. |
| `CC`, `CXX` | compiler paths | `clang`, `clang++` | macOS/Linux only. Overrides the default compilers. |

The SDL3 backend requires a GPU that supports BC7 textures and uses 4x MSAA
when available. Precompiled shaders are included, so shader compilers are not
needed for normal builds.

### Build cache

Each platform, architecture and mode has its own output directory under
`obj/`. Unchanged libraries are reused between builds and are rebuilt when
their sources, headers, compiler or build options change. The application
itself is compiled on every run. To force a full rebuild, delete the
corresponding output directory under `obj/`.

## Credits

Thanks to the authors of these projects, which help make this project possible:

- [clipper](https://sourceforge.net/projects/polyclipping/) — polygon clipping
- [Dear ImGui](https://github.com/ocornut/imgui) — immediate-mode GUI
- [FMOD](https://www.fmod.com/) — audio ([legal information](https://www.fmod.com/legal))
- [fontstash](https://github.com/memononen/fontstash) — font rendering
- [mattiasgustavsson/libs](https://github.com/mattiasgustavsson/libs) — single-file libraries
- [Oniguruma](https://github.com/kkos/oniguruma) — regular expressions
- [sokol](https://github.com/floooh/sokol) — cross-platform graphics
- [SDL3](https://github.com/libsdl-org/SDL) — optional backend
- [spine-c runtime](https://github.com/EsotericSoftware/spine-runtimes) — 2D animation
- [stb](https://github.com/nothings/stb) — `stb_image` and `stb_truetype`
