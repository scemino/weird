# Weird

![Weird gameplay](doc/screenshot.png)

*Screenshot from Return to Monkey Island © Terrible Toybox / Devolver Digital.
Shown for illustration only; not covered by this project's license.*

**Weird** is an adventure game engine, a rewrite of the *Return to Monkey Island* game engine.

> [!IMPORTANT]
> `Weird` does not include the original game or its assets. To use this engine, you must own a purchased copy of *Return to Monkey Island*.
>
> Weird also does not bundle the third-party SDKs required to build it and run audio/animation (the FMOD Studio API and the Spine Runtimes). See [Building requirements](#building-requirements) and [License](#license).

## Download

Prebuilt binaries for macOS (arm64), Windows (x64) and Linux (x64) are
available in the [latest release](https://github.com/scemino/weird/releases/latest).
Download the zip for your platform (`sokol` builds are the default; `sdl3`
builds are an alternative backend), extract it, and run it with your own copy
of the *Return to Monkey Island* game files.

## Original game

*Return to Monkey Island* was developed by **Terrible Toybox** and published by **Devolver Digital** in collaboration with **Lucasfilm Games**. It was created by **Ron Gilbert**, co-written by **Dave Grossman**, with art direction by **Rex Crowle** and music by **Peter McConnell**, **Michael Land** and **Clint Bajakian**.

You can buy it from:

- [Steam](https://store.steampowered.com/app/2060130/Return_to_Monkey_Island/)
- [GOG.com](https://www.gog.com/en/game/return_to_monkey_island)

## Building requirements

Two third-party dependencies are not distributed in this repository (their
licenses do not allow redistribution here). Both are covered by `.gitignore`.

### FMOD Studio API

The FMOD SDK (headers, import libraries, tools) must be obtained directly from
Firelight Technologies:

1. Create a free account and download the **FMOD Studio API** package for your
   platform (macOS, Windows or Linux) from <https://www.fmod.com/download>.
2. Either set `FMOD_DIR` to the extracted SDK directory (the directory
   containing `api/`), or copy `api/core` and `api/studio` into `libs/fmod/`.

By using the FMOD Engine you agree to the
[FMOD End User Licence Agreement](https://www.fmod.com/legal). Check your
usage against the FMOD licence tiers (`https://www.fmod.com/licensing`):
non-commercial use is free, commercial use may require a paid licence or
registration. Products using FMOD must credit
**FMOD Studio by Firelight Technologies Pty Ltd** (see
`THIRD_PARTY_NOTICES.md`).

### Spine Runtimes

Weird's animation system uses the Spine Runtimes (`spine-c`). They are **not**
included in this source repository. Use of the Spine Runtimes is governed by
the [Spine Editor License Agreement](https://esotericsoftware.com/spine-editor-license)
and the [Spine Runtimes License Agreement](https://esotericsoftware.com/spine-runtimes-license);
there is no special open-source exemption.

- **Building Weird with the Spine Runtimes, or developing/modifying the Spine
  integration**, requires your own valid Spine Editor license (evaluation is
  the only exception). This applies to contributors as well (Sections 2.3(a)
  and 2.4 of the Spine Editor License Agreement).
- **Prebuilt release binaries** built by a maintainer who holds a valid Spine
  Editor license are distributed under Section 2 of that agreement: end users
  of those binaries do not need their own Spine Editor licenses.
- The maintainer must hold a valid Spine Editor license whenever a build
  integrating the Spine Runtimes is created or modified. Spine Professional is
  sufficient while the revenue threshold of Section 1.1.1 is met.
- Any distribution containing the Spine Runtimes must include the Spine
  Runtimes License Agreement and copyright notice
  (`licenses/spine-runtimes.txt`).

To build locally, obtain the `spine-c` runtime from Esoteric Software's
official distribution (with your own license) and either set `SPINE_DIR` to
the `spine-c` directory (the one containing `include/` and `src/`), or place
it under `libs/spine-c/`.

## Quick start

### macOS

Requires the Xcode command-line tools, the FMOD Studio API and the Spine
Runtimes (see [Building requirements](#building-requirements)).

```sh
./build.sh              # debug build (default)
./build.sh release
./build.sh debug sdl3   # optional SDL3 backend
```

The executable is written to `obj/macos/<arch>/<mode>/weird`
(for example `obj/macos/arm64/debug/weird`). FMOD dylibs are copied beside it.
SDL3 builds are written to `obj/macos/<arch>/<mode>/sdl3/weird` and also
require SDL3 >= 3.2 and `pkg-config`.

### Linux

Install Clang, a C++ compiler, `ar`, and the development packages for X11,
XInput, Xcursor, Xrandr, OpenGL and ALSA.

Provide the Linux FMOD Studio API libraries for your architecture from
<https://www.fmod.com/download> (either set `FMOD_DIR` or copy them to):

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
x64 or ARM64, with the FMOD Studio API and Spine Runtimes available (see
[Building requirements](#building-requirements)):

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
| `FMOD_DIR` | SDK path | `libs/fmod` | Directory containing `core/` and `studio/` (or an extracted FMOD Studio API package containing `api/`). |
| `SPINE_DIR` | runtime path | `libs/spine-c` | Directory containing the `spine-c` `include/` and `src/` directories. |

The SDL3 backend requires a GPU that supports BC7 textures and uses 4x MSAA
when available. Precompiled shaders are included, so shader compilers are not
needed for normal builds.

## Build cache

Each platform, architecture and mode has its own output directory under
`obj/`. Unchanged libraries are reused between builds and are rebuilt when
their sources, headers, compiler or build options change. The application
itself is compiled on every run. To force a full rebuild, delete the
corresponding output directory under `obj/`.

## Continuous integration

The GitHub Actions workflow (`.github/workflows/build.yml`) is **manual-only**
(`workflow_dispatch`) because the runner must have the FMOD SDK and the Spine
Runtimes available. Normal builds are done locally as described above.

The build job can obtain the SDKs in three ways:

1. **Private SDK repository (recommended for GitHub-hosted runners).**
   Create a private repository, by default `<owner>/<repo>-sdk`
   (`scemino/weird-sdk` here; override it with the `SDK_REPO` repository
   variable), and add a `SDK_TOKEN` repository secret containing a fine-grained
   personal access token with **Contents: Read-only** access to that private
   repository. Optionally set the `SDK_REF` variable to pick a branch or tag
   (default `main`). The private repository must contain the licensed files
   and never be made public:

   ```text
   fmod/
     macos/      # extracted FMOD Studio API for macOS (or containing api/)
     windows/    # extracted FMOD Studio API for Windows (or containing api/)
     linux/      # extracted FMOD Studio API for Linux (or containing api/)
   spine-c/      # spine-c runtime (containing include/ and src/)
   ```

   A single merged `fmod/` directory is also accepted when the per-platform
   subdirectories are not present. The workflow clones this repository on the
   runner and exports `FMOD_DIR` and `SPINE_DIR`; the SDK files are never
   committed to the public repository.

2. **Self-hosted runner paths.** Set the `FMOD_DIR` and `SPINE_DIR` repository
   variables to the SDK locations on the runner.

3. **Self-hosted runner default locations.** Place the SDKs under
   `libs/fmod` and `libs/spine-c` on the runner (both are ignored by Git).

The build job fails with an explicit error if neither SDK can be found. The
release job attaches `LICENSE`, `THIRD_PARTY_NOTICES.md` and `licenses/` to
every archive.

## Contributing

Do not commit `libs/fmod/` or `libs/spine-c/`; both directories are ignored
and must be obtained separately by each developer.

Anyone building Weird with the Spine Runtimes, or developing or modifying the
Spine integration, must hold their own valid Spine Editor license (beyond
evaluation), as required by Sections 2.3(a) and 2.4 of the Spine Editor
License Agreement. End users of release binaries distributed by the
maintainer under Section 2 do not need their own Spine license.

## Credits

Thanks to the authors of these projects, which help make this project possible:

- [clipper](https://sourceforge.net/projects/polyclipping/) — polygon clipping
- [Courier Prime](https://github.com/quoteunquoteapps/CourierPrime) — debug font
- [Dear ImGui](https://github.com/ocornut/imgui) — immediate-mode GUI
- [FMOD Studio](https://www.fmod.com/) — audio: FMOD Studio by Firelight Technologies Pty Ltd ([legal information](https://www.fmod.com/legal))
- [fontstash](https://github.com/memononen/fontstash) — font rendering
- [mattiasgustavsson/libs](https://github.com/mattiasgustavsson/libs) — single-file libraries
- [Oniguruma](https://github.com/kkos/oniguruma) — regular expressions
- [sokol](https://github.com/floooh/sokol) — cross-platform graphics
- [SDL3](https://github.com/libsdl-org/SDL) — optional backend
- [Spine Runtimes](https://github.com/EsotericSoftware/spine-runtimes) — 2D animation (source not bundled; see [License](#license))
- [stb](https://github.com/nothings/stb) — `stb_image` and `stb_truetype`

## License

The original source code of Weird is released under the [MIT License](LICENSE).

The MIT License does not cover:

- third-party components under `libs/` or the bundled Courier Prime font;
  see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) and the `licenses/`
  directory for their licenses and notices;
- the original *Return to Monkey Island* game, its assets, names or
  trademarks, or screenshots of the game;
- the FMOD Engine, which is proprietary software of Firelight Technologies
  Pty Ltd and subject to the [FMOD EULA](https://www.fmod.com/legal). Binaries
  may only redistribute the FMOD runtime libraries as permitted by that EULA
  and must include the required credit line;
- the Spine Runtimes, whose source is not included in this repository and
  which are subject to the [Spine Editor License Agreement](https://esotericsoftware.com/spine-editor-license)
  and the [Spine Runtimes License Agreement](https://esotericsoftware.com/spine-runtimes-license).
  Release binaries built by a licensed maintainer may include the Spine
  Runtimes under Section 2 (end users do not need their own Spine licenses);
  contributors who build Weird with the Spine Runtimes or modify the Spine
  integration need their own Spine Editor license beyond evaluation, and
  distributed binaries must include `licenses/spine-runtimes.txt`.
