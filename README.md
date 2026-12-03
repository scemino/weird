# Weird

`Weird` is an experimental adventure game engine.

This is a rewrite of the `Return to Monkey Island` game engine.

## Build

The scripts build the libraries and executable together. Pass `debug` (the
default) or `release`; each platform, architecture and mode has its own output
directory under `obj/`. Debug builds include symbols and disable optimization;
release builds use optimization but retain assertions.

Unchanged libraries are reused between builds. A library is rebuilt when its
sources, headers, compiler, or build options change. To force a full rebuild,
delete the corresponding platform/architecture/mode output directory under `obj/`.
The application itself is compiled on every run.

### macOS

Install the Xcode command-line tools, then run:

```sh
./build.sh debug
./build.sh release
```

For example, the Apple Silicon debug executable is
`obj/macos/arm64/debug/weird`. FMOD dylibs are copied beside the executable.

### Linux

Install Clang, a C++ compiler, `ar`, and the development packages for X11,
XInput, Xcursor, OpenGL and ALSA. Provide the FMOD Linux SDK libraries for the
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
```

The Linux build uses the X11/OpenGL backend. Linux support has not yet been
validated on a Linux machine.

### Windows

From a Visual Studio Developer Command Prompt targeting x64 or ARM64:

```bat
build_windows.bat debug
build_windows.bat release
```

`build.bat` is also available as an alias. FMOD DLLs for the selected
architecture are copied beside the executable. Windows support has not yet
been validated on a Windows machine.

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
* spine-c runtime (https://github.com/EsotericSoftware/spine-runtimes)
* stb: stb_image & stb_truetype (https://github.com/nothings/stb)

