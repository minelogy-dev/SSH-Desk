#!/bin/sh
# SPDX-FileCopyrightText: 2026 minelogy-dev
# SPDX-License-Identifier: MIT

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
app="$build/dist/SshDesk.app"
mkdir -p "$app/Contents/Resources"
cp "$root/LICENSE" "$app/Contents/Resources/LICENSE"
"$qtbin/macdeployqt" "$app" -always-overwrite -codesign=-
codesign --verify --deep --strict "$app"
arch=$(uname -m)
version=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleVersion' "$app/Contents/Info.plist")
name="SSH-Desk-$version-macos-$arch"
packages="$root/packages"
mkdir -p "$packages"
zip="$packages/$name.zip"
ditto -c -k --keepParent "$app" "$zip"

pkgbuild --root "$build/dist" --install-location /Applications --version "$version" \
    --identifier app.sshdesk.editor "$packages/$name.pkg"
pkgutil --payload-files "$packages/$name.pkg" > "$build/pkg-contents.txt"
grep -q 'SshDesk.app/Contents/MacOS/SshDesk' "$build/pkg-contents.txt"

# Embed the compressed .app in a native launcher, keeping Qt dynamically linked.
portable="$packages/$name-portable"
clang++ -std=c++17 -Os -arch "$arch" "$root/scripts/macos-portable.cpp" \
    -Xlinker -sectcreate -Xlinker __DATA -Xlinker __sshdesk -Xlinker "$zip" -o "$portable"
codesign --force --sign - "$portable"
codesign --verify --strict "$portable"
lipo "$app/Contents/MacOS/SshDesk" -verify_arch "$arch"
lipo "$portable" -verify_arch "$arch"
unset QT_PLUGIN_PATH QT_QPA_PLATFORM_PLUGIN_PATH DYLD_LIBRARY_PATH DYLD_FRAMEWORK_PATH
test "$("$app/Contents/MacOS/SshDesk" --version)" = "SSH Desk $version"
test "$("$portable" --version)" = "SSH Desk $version"
printf 'Created packages in %s\n' "$packages"
