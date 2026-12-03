#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"

platform=${1:-}
mode=${2:-debug}
if [ "$#" -gt 2 ] || { [ "$mode" != debug ] && [ "$mode" != release ]; }; then
    echo "Usage: $0 <macos|linux> [debug|release]" >&2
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
    core_lib="libs/fmod/core/lib/linux/$arch"
    studio_lib="libs/fmod/studio/lib/linux/$arch"
    extension=so
    main=src/main.c
    platform_flags=(-DSOKOL_GLCORE)
    platform_libs=(-lX11 -lXi -lXcursor -lGL -lasound -ldl -lm -pthread '-Wl,-rpath,$ORIGIN')
else
    hashcmd=(shasum -a 256)
    core_lib=libs/fmod/core/lib
    studio_lib=libs/fmod/studio/lib
    extension=dylib
    main=src/main.m
    platform_flags=()
    platform_libs=(-framework Foundation -framework AudioToolbox -framework AVFoundation
        -framework Metal -framework MetalKit -framework QuartzCore -framework Cocoa
        -Wl,-rpath,@loader_path)
fi

for lib in "$core_lib/libfmod.$extension" "$studio_lib/libfmodstudio.$extension"; do
    if [ ! -f "$lib" ]; then
        echo "Missing FMOD library: $lib" >&2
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
                "${SDKROOT:-}" "${MACOSX_DEPLOYMENT_TARGET:-}"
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

if library_needs_build spine libspine.a libs/spine-c/spine-c/src/spine libs/spine-c/spine-c/include; then
    rm -f "$out/spine.key"
    spine_objects=()
    for source in libs/spine-c/spine-c/src/spine/*.c; do
        name=${source##*/}
        object="$out/spine/${name%.c}.o"
        "$cc" "${flags[@]}" -Ilibs/spine-c/spine-c/include -c "$source" -o "$object"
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
"$cc" "${flags[@]}" ${platform_flags[@]+"${platform_flags[@]}"} -std=c99 -c "$main" -o "$out/main.o" \
    -Ilibs/fmod/core/inc -Ilibs/fmod/studio/inc -Ilibs/stb -Ilibs/sokol -Ilibs/sokol/util \
    -Ilibs/spine-c/spine-c/include -Ilibs/fontstash
"$cxx" "${flags[@]}" "$out/main.o" "$out/clipper.o" "$out/clipper_c.o" \
    "$out/libonig.a" "$out/libdcimgui.a" "$out/libspine.a" \
    -L"$core_lib" -L"$studio_lib" -lfmod -lfmodstudio "${platform_libs[@]}" -o "$out/weird"
if [ "$platform" = linux ]; then
    cp -P "$core_lib"/libfmod.so* "$studio_lib"/libfmodstudio.so* "$out/"
else
    cp "$core_lib/libfmod.$extension" "$studio_lib/libfmodstudio.$extension" "$out/"
fi
echo "Built $out/weird"
