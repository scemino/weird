# Third-Party Notices

Weird's original source code is licensed under the MIT License (see `LICENSE`).
Third-party components and assets are not covered by that license and remain
under their respective licenses, reproduced in the `licenses/` directory.

The MIT License does not apply to:

- the components listed below;
- the original *Return to Monkey Island* game, its assets, characters, names
  or trademarks, which remain the property of their respective owners;
- screenshots of the original game (including `doc/screenshot.png`), which are
  shown for illustration only;
- the Spine Runtimes or the FMOD SDK, which are not included in this repository.

## Bundled components

| Component | Location | License | License text |
| --- | --- | --- | --- |
| sokol | `libs/sokol` | zlib/libpng | `licenses/sokol.txt` |
| Dear ImGui (dcimgui, imgui-sdl3) | `libs/dcimgui`, `libs/imgui-sdl3` | MIT | `licenses/imgui.txt` |
| Oniguruma | `libs/onig` | BSD-2-Clause | `licenses/oniguruma.txt` |
| Clipper | `libs/clipper` | Boost Software License 1.0 | `licenses/clipper.txt` |
| fontstash | `libs/fontstash` | zlib/libpng | `licenses/fontstash.txt` |
| mattiasgustavsson/libs | `libs/mgustavsson` | MIT or Unlicense (dual) | `licenses/mattiasgustavsson.txt` |
| stb | `libs/stb` | MIT or public domain (dual) | `licenses/stb.txt` |
| Courier Prime font | `src/courier_prime_ttf.h` | SIL Open Font License 1.1 | `licenses/OFL-CourierPrime.txt` |

## Optional runtime dependency: SDL3

The optional SDL3 backend links dynamically against SDL3. SDL3 is licensed
under the zlib license (`licenses/sdl3.txt`). SDL3 is not bundled in this
repository; build setup fetches it separately.

## Runtime dependency: FMOD

**FMOD Studio by Firelight Technologies Pty Ltd**

Weird uses the FMOD Engine for audio. The FMOD SDK (headers, import libraries,
tools, examples) is not distributed in this repository. Compiled release
archives may include the FMOD Engine runtime libraries in accordance with the
FMOD End User Licence Agreement.

- FMOD legal information: https://www.fmod.com/legal
- FMOD licensing: https://www.fmod.com/licensing
- License/notice text: `licenses/fmod.txt`

The FMOD End User Licence Agreement requires Products to include an in-game
credit line with the words "FMOD Studio" and "Firelight Technologies Pty Ltd".
Users and distributors of builds are responsible for complying with the
applicable FMOD licence terms (including attribution and any commercial
licence requirements).

## Not bundled: Spine Runtimes

Weird's source code uses the Spine Runtimes (`spine-c`) API for 2D animation,
but the Spine Runtimes are **not** included in this repository or in release
archives.

The Spine Runtimes are proprietary software of Esoteric Software LLC governed
by the Spine Runtimes License Agreement (`licenses/spine-runtimes.txt`,
https://esotericsoftware.com/spine-runtimes-license). Using or distributing
the Spine Runtimes requires compliance with that agreement, which in general
requires a valid Spine Editor license (or each user obtaining their own Spine
Editor license). Obtain the runtimes directly from Esoteric Software and do
not redistribute them unless you are entitled to do so.
