#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"

platform=${1:-}
mode=${2:-debug}
backend=${3:-sokol}
if [ "$#" -gt 3 ] || { [ "$mode" != debug ] && [ "$mode" != release ]; } ||
    { [ "$backend" != sokol ] && [ "$backend" != sdl3 ]; }; then
    echo "Usage: $0 <macos|linux> [debug|release] [sokol|sdl3]" >&2
    exit 1
fi

case "$platform:$(uname -s)" in
    macos:Darwin) ;;
    linux:Linux) ;;
    *) echo "Unsupported platform: $platform on $(uname -s)" >&2; exit 1 ;;
esac

case "$(uname -m)" in
    arm64|aarch64) arch=arm64 ;;
    x86_64|amd64) arch=x64 ;;
    *) echo "Unsupported architecture: $(uname -m)" >&2; exit 1 ;;
esac

fmod_root=${FMOD_DIR:-libs/fmod}
if [ -d "$fmod_root/api" ]; then
    fmod_root="$fmod_root/api"
fi
spine_root=${SPINE_DIR:-libs/spine-c}
if [ -d "$spine_root/spine-c/include/spine" ]; then
    spine_root="$spine_root/spine-c"
fi

if [ ! -f "$fmod_root/core/inc/fmod.h" ] || [ ! -f "$fmod_root/studio/inc/fmod_studio.h" ]; then
    echo "FMOD Studio API not found under '$fmod_root'." >&2
    echo "The FMOD SDK is not distributed with Weird. Download the FMOD Studio API for your platform from https://www.fmod.com/download" >&2
    echo "and either set FMOD_DIR to the extracted SDK folder or copy its api/core and api/studio directories into libs/fmod/." >&2
    exit 1
fi
if [ ! -d "$spine_root/src/spine" ] || [ ! -f "$spine_root/include/spine/Skeleton.h" ]; then
    echo "Spine Runtimes (spine-c) not found under '$spine_root'." >&2
    echo "The Spine Runtimes are not distributed with Weird. Using them requires a valid Spine Editor license from https://esotericsoftware.com/." >&2
    echo "Download the runtimes and either set SPINE_DIR to the spine-c directory (containing include/ and src/) or place them in libs/spine-c/." >&2
    exit 1
fi

out="obj/$platform/$arch/$mode"
mkdir -p "$out/onig" "$out/spine" "$out/imgui"

flags=(-Wall)
if [ "$mode" = debug ]; then
    flags+=(-O0 -g)
else
    flags+=(-O2)
fi
if [ "${ASAN:-0}" = 1 ]; then
    flags+=(-fsanitize=address -fno-omit-frame-pointer)
elif [ "${ASAN:-0}" != 0 ]; then
    echo "ASAN must be 0 or 1" >&2
    exit 1
fi

cc=${CC:-clang}
cxx=${CXX:-clang++}
if [ "$platform" = linux ]; then
    hashcmd=(sha256sum)
    flags+=(-pthread -D_GNU_SOURCE)
    core_lib="$fmod_root/core/lib/linux/$arch"
    studio_lib="$fmod_root/studio/lib/linux/$arch"
    extension=so
    main=src/main.c
    platform_flags=(-DSOKOL_GLCORE)
    platform_libs=(-lX11 -lXi -lXcursor -lXrandr -lGL -lasound -ldl -lm -pthread '-Wl,-rpath,$ORIGIN')
else
    hashcmd=(shasum -a 256)
    core_lib="$fmod_root/core/lib"
    studio_lib="$fmod_root/studio/lib"
    extension=dylib
    main=src/main.m
    platform_flags=()
    platform_libs=(-framework Foundation -framework AudioToolbox -framework AVFoundation
        -framework Metal -framework MetalKit -framework QuartzCore -framework Cocoa
        -Wl,-rpath,@loader_path)
fi

app_out=$out
backend_flags=()
backend_libs=()
sdl_cflags=()
if [ "$backend" = sdl3 ]; then
    if ! command -v pkg-config >/dev/null || ! pkg-config --atleast-version=3.2.0 sdl3; then
        echo "SDL3 >= 3.2 and pkg-config are required for the SDL3 backend." >&2
        exit 1
    fi
    read -r -a sdl_cflags <<< "$(pkg-config --cflags sdl3)"
    read -r -a sdl_libs <<< "$(pkg-config --libs sdl3)"
    sdl_include="$(pkg-config --variable=includedir sdl3)/SDL3"
    app_out="$out/sdl3"
    mkdir -p "$app_out/imgui"
    main=src/main.c
    platform_flags=()
    backend_flags=(-DWEIRD_BACKEND_SDL3 "${sdl_cflags[@]}")
    if [ "$platform" = linux ]; then
        platform_libs=(-ldl -lm -pthread '-Wl,-rpath,$ORIGIN')
    fi
fi

for lib in "$core_lib/libfmod.$extension" "$studio_lib/libfmodstudio.$extension"; do
    if [ ! -f "$lib" ]; then
        echo "Missing FMOD runtime library: $lib" >&2
        echo "Make sure FMOD_DIR points to the FMOD Studio API package for this platform and architecture." >&2
        exit 1
    fi
done

cc_info="$(command -v "$cc")"$'\n'"$("$cc" --version)"
cxx_info="$(command -v "$cxx")"$'\n'"$("$cxx" --version)"

library_needs_build() {
    local library=$1 artifact=$2
    shift 2
    cache_key=$(
        {
            "${hashcmd[@]}" build_unix.sh
            printf '%s\n' "$cc_info" "$cxx_info" "${flags[@]}" \
                "${CPATH:-}" "${C_INCLUDE_PATH:-}" "${CPLUS_INCLUDE_PATH:-}" \
                "${SDKROOT:-}" "${MACOSX_DEPLOYMENT_TARGET:-}" "${cache_extra:-}"
            find "$@" -type f -exec "${hashcmd[@]}" {} + | LC_ALL=C sort
        } | "${hashcmd[@]}"
    ) || { echo "Failed to calculate cache key for $library" >&2; exit 1; }
    [ ! -f "$out/$artifact" ] || [ ! -f "$out/$library.key" ] ||
        [ "$( < "$out/$library.key" )" != "$cache_key" ]
}

onig_sources=(
    ascii big5 onig_init regcomp regenc regerror regexec regext reggnu regparse
    regposerr regposix regsyntax regtrav regversion sjis sjis_prop st unicode
    unicode_fold1_key unicode_fold2_key unicode_fold3_key unicode_fold_data
    unicode_unfold_key utf16_be utf16_le utf32_be utf32_le utf8
)
onig_dirs=(libs/onig/src)
if [ -d libs/onig/include ]; then
    onig_dirs+=(libs/onig/include)
fi
if library_needs_build onig libonig.a "${onig_dirs[@]}"; then
    rm -f "$out/onig.key"
    onig_objects=()
    for name in "${onig_sources[@]}"; do
        object="$out/onig/$name.o"
        "$cc" "${flags[@]}" -Ilibs/onig/include -Ilibs/onig/src -c "libs/onig/src/$name.c" -o "$object"
        onig_objects+=("$object")
    done
    rm -f "$out/libonig.a"
    ar rc "$out/libonig.a" "${onig_objects[@]}"
    printf '%s\n' "$cache_key" > "$out/onig.key"
else
    echo "Using cached onig library"
fi

if library_needs_build spine libspine.a "$spine_root/src/spine" "$spine_root/include"; then
    rm -f "$out/spine.key"
    spine_objects=()
    for source in "$spine_root"/src/spine/*.c; do
        name=${source##*/}
        object="$out/spine/${name%.c}.o"
        "$cc" "${flags[@]}" -I"$spine_root/include" -c "$source" -o "$object"
        spine_objects+=("$object")
    done
    rm -f "$out/libspine.a"
    ar rc "$out/libspine.a" "${spine_objects[@]}"
    printf '%s\n' "$cache_key" > "$out/spine.key"
else
    echo "Using cached spine library"
fi

if library_needs_build dcimgui libdcimgui.a libs/dcimgui/src-docking; then
    rm -f "$out/dcimgui.key"
    imgui_objects=()
    for name in cimgui cimgui_internal imgui_demo imgui_draw imgui_tables imgui_widgets imgui; do
        object="$out/imgui/$name.o"
        "$cxx" "${flags[@]}" -c "libs/dcimgui/src-docking/$name.cpp" -o "$object"
        imgui_objects+=("$object")
    done
    rm -f "$out/libdcimgui.a"
    ar rc "$out/libdcimgui.a" "${imgui_objects[@]}"
    printf '%s\n' "$cache_key" > "$out/dcimgui.key"
else
    echo "Using cached dcimgui library"
fi

if library_needs_build clipper clipper.o libs/clipper; then
    rm -f "$out/clipper.key"
    "$cxx" "${flags[@]}" -c libs/clipper/clipper.cpp -o "$out/clipper.o"
    printf '%s\n' "$cache_key" > "$out/clipper.key"
else
    echo "Using cached clipper library"
fi
"$cxx" "${flags[@]}" -Ilibs/clipper -c src/clipper_c.cpp -o "$out/clipper_c.o"
if [ "$backend" = sdl3 ]; then
    cache_extra="$(pkg-config --modversion sdl3) ${sdl_cflags[*]}"
    if library_needs_build imgui_sdl3 sdl3/libimgui_sdl3.a libs/imgui-sdl3 libs/dcimgui/src-docking "$sdl_include" src/backend_sdl3_imgui.cpp src/backend_sdl3_imgui.h; then
        rm -f "$out/imgui_sdl3.key"
        imgui_sdl_objects=()
        for source in libs/imgui-sdl3/imgui_impl_sdl3.cpp libs/imgui-sdl3/imgui_impl_sdlgpu3.cpp src/backend_sdl3_imgui.cpp; do
            name=${source##*/}
            object="$app_out/imgui/${name%.cpp}.o"
            "$cxx" "${flags[@]}" "${sdl_cflags[@]}" -Ilibs/dcimgui/src-docking -c "$source" -o "$object"
            imgui_sdl_objects+=("$object")
        done
        rm -f "$app_out/libimgui_sdl3.a"
        ar rc "$app_out/libimgui_sdl3.a" "${imgui_sdl_objects[@]}"
        printf '%s\n' "$cache_key" > "$out/imgui_sdl3.key"
    else
        echo "Using cached SDL3 ImGui backend"
    fi
    backend_libs=("$app_out/libimgui_sdl3.a")
fi
"$cc" "${flags[@]}" ${platform_flags[@]+"${platform_flags[@]}"} ${backend_flags[@]+"${backend_flags[@]}"} -std=c99 -c "$main" -o "$app_out/main.o" \
    -I"$fmod_root/core/inc" -I"$fmod_root/studio/inc" -Ilibs/stb -Ilibs/sokol -Ilibs/sokol/util \
    -I"$spine_root/include" -Ilibs/fontstash
"$cxx" "${flags[@]}" "$app_out/main.o" "$out/clipper.o" "$out/clipper_c.o" \
    ${backend_libs[@]+"${backend_libs[@]}"} \
    "$out/libonig.a" "$out/libdcimgui.a" "$out/libspine.a" \
    -L"$core_lib" -L"$studio_lib" -lfmod -lfmodstudio "${platform_libs[@]}" \
    ${sdl_libs[@]+"${sdl_libs[@]}"} -o "$app_out/weird"
if [ "$platform" = linux ]; then
    cp -P "$core_lib"/libfmod.so* "$studio_lib"/libfmodstudio.so* "$app_out/"
else
    cp "$core_lib/libfmod.$extension" "$studio_lib/libfmodstudio.$extension" "$app_out/"
fi
echo "Built $app_out/weird"
