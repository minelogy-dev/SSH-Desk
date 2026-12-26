#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
build="$root/build-macos"
if [ -n "${QT_ROOT_DIR:-}" ]; then
    export CMAKE_PREFIX_PATH="$QT_ROOT_DIR"
elif [ -z "${CMAKE_PREFIX_PATH:-}" ] && command -v brew >/dev/null; then
    export CMAKE_PREFIX_PATH="$(brew --prefix qt)"
fi
cmake -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build "$build" --config Release --parallel
ctest --test-dir "$build" -C Release --output-on-failure
cmake --install "$build" --config Release --prefix "$build/dist"
if [ -n "${QT_ROOT_DIR:-}" ]; then
    mkdir -p "$build/dist/SshDesk.app/Contents/Resources/licenses"
    cp "$root"/third_party/qt/*.txt "$build/dist/SshDesk.app/Contents/Resources/licenses/"
fi
qtbin=$(dirname "$(command -v macdeployqt || printf '%s/bin/macdeployqt' "$CMAKE_PREFIX_PATH")")
"$qtbin/macdeployqt" "$build/dist/SshDesk.app" -always-overwrite
ditto -c -k --keepParent "$build/dist/SshDesk.app" "$build/SSH-Desk-macOS.zip"
printf 'Created %s\n' "$build/SSH-Desk-macOS.zip"
