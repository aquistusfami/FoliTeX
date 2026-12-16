#!/usr/bin/env bash
# Run in MSYS2 CLANG64 after cmake --install.
set -euo pipefail
out=portable/FoliTeX
mkdir -p "$out"
cp stage/bin/folitex.exe LICENSE "$out/"
cp -R "$MINGW_PREFIX/share/licenses" "$out/"
pacman -Q | grep '^mingw-w64-clang-x86_64-' > "$out/msys2-packages.txt"

plugins=$(dirname "$(find "$MINGW_PREFIX" -iname qwindows.dll -print -quit)")/..
for plugin in platforms/qwindows platforms/qoffscreen imageformats/qjpeg imageformats/qico imageformats/qgif imageformats/qsvg iconengines/qsvgicon; do
    mkdir -p "$out/${plugin%/*}"
    cp "$plugins/$plugin.dll" "$out/$plugin.dll"
done

# Walk PE imports for both the application and the dynamically loaded Qt plugins.
files=("$out/folitex.exe" "$out"/*/*.dll)
for extra in nssckbi softokn3 freebl3; do
    if [[ -f "$MINGW_PREFIX/bin/$extra.dll" ]]; then
        cp "$MINGW_PREFIX/bin/$extra.dll" "$out/"
        files+=("$out/$extra.dll")
    fi
done
while (( ${#files[@]} )); do
    imports=$(llvm-objdump -p "${files[@]}" | awk '/DLL Name:/{print $3}' | tr -d '\r' | sort -u)
    files=()
    for dll in $imports; do
        if [[ ! -f "$out/$dll" && -f "$MINGW_PREFIX/bin/$dll" ]]; then
            cp "$MINGW_PREFIX/bin/$dll" "$out/"
            files+=("$out/$dll")
        fi
    done
done
PATH=/usr/bin:/c/Windows/System32:/c/Windows "$out/folitex.exe" -platform offscreen --quit-after 1000
