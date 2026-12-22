#!/bin/sh
# Run inside the pinned ounce-devkit environment.
set -eu
cd "$(dirname "$0")/.."
case "${1:-}" in
    probes) probes=ON ;;
    game) probes=OFF ;;
    *) echo "usage: sh tools/build-switch2.sh probes|game" >&2; exit 2 ;;
esac
out=build/switch2-$1
cmake -S . -B "$out" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="${DEVKITPRO:?}/libounce/cmake/Switch2.cmake" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
    -DOUNCE_SHARED=OFF -DSH3_PROBES="$probes"
cmake --build "$out" --parallel "${JOBS:-4}"
if [ "$1" = game ]; then
    cp src/recomp/gen/sh3-input.json "$out/sh3-input.json"
    (cd "$out" && sha256sum *.nro *.elf *.nacp *.map sh3-input.json > SHA256SUMS && cat SHA256SUMS)
else
    (cd "$out" && sha256sum *.nro *.elf *.nacp *.map > SHA256SUMS && cat SHA256SUMS)
fi
