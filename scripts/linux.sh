#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 minelogy-dev
# SPDX-License-Identifier: MIT

# Run from the source tree after testing a native Linux build.
set -euo pipefail
build=$(realpath "${1:-build}")
out=$(realpath -m "${2:-packages}")
mkdir -p "$out"
stage=$(mktemp -d)
trap 'rm -rf -- "$stage"' EXIT
arch=$(uname -m)
case $arch in
    x86_64)
        deploy_sha=c20cd71e3a4e3b80c3483cef793cda3f4e990aca14014d23c544ca3ce1270b4d
        runtime_sha=2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d ;;
    aarch64)
        deploy_sha=620095110d693282b8ebeb244a95b5e911cf8f65f76c88b4b47d16ae6346fcff
        runtime_sha=00cbdfcf917cc6c0ff6d3347d59e0ca1f7f45a6df1a428a0d6d8a78664d87444 ;;
    *) echo "Unsupported architecture: $arch" >&2; exit 1 ;;
esac

# System packages use the distribution's Qt. Keep their dependencies separate
# from those of the portable bundle.
(cd "$build" && cpack -G DEB -B "$stage/deb" && cpack -G RPM -B "$stage/rpm")
cp "$stage"/deb/*.deb "$stage"/rpm/*.rpm "$out/"
deb=("$stage"/deb/*.deb)
rpmfile=("$stage"/rpm/*.rpm)
version=$(dpkg-deb -f "$deb" Version)
test "$(dpkg-deb -f "$deb" Architecture)" = "$(dpkg --print-architecture)"
test "$(rpm -qp --qf '%{ARCH}' "$rpmfile")" = "$arch"
test "$(rpm -qp --qf '%{VERSION}' "$rpmfile")" = "$version"
test "$(rpm -qp --qf '%{LICENSE}' "$rpmfile")" = MIT
rpm -qpR "$rpmfile"
dpkg-deb -x "$deb" "$stage/unpacked-deb"
mkdir "$stage/unpacked-rpm"
(cd "$stage/unpacked-rpm" && rpm2cpio "$rpmfile" | cpio -idm --quiet)
export QT_QPA_PLATFORM=offscreen
expected="SSH Desk $version"
for pkg in deb rpm; do
    cmp LICENSE "$stage/unpacked-$pkg/usr/share/doc/sshdesk/copyright"
    test "$("$stage/unpacked-$pkg/usr/bin/SshDesk" --version)" = "$expected"
done

fetch() {
    curl -fLsS --retry 4 --retry-all-errors "$1" -o "$2"
    printf '%s  %s\n' "$3" "$2" | sha256sum -c -
    chmod +x "$2"
}
fetch "https://github.com/linuxdeploy/linuxdeploy/releases/download/1-alpha-20251107-1/linuxdeploy-$arch.AppImage" "$stage/linuxdeploy" "$deploy_sha"
fetch "https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-$arch" "$stage/runtime" "$runtime_sha"

dir="$stage/SSH-Desk"
cmake --install "$build" --strip --prefix "$dir/usr"
plugins=$(qmake6 -query QT_INSTALL_PLUGINS)
mkdir -p "$dir/usr/plugins/platforms" "$dir/usr/share/doc/sshdesk"
cp "$plugins"/platforms/{libqxcb,libqoffscreen}.so "$dir/usr/plugins/platforms/"
cp -r "$plugins"/xcbglintegrations "$dir/usr/plugins/"
cp "$plugins"/platforms/libqwayland*.so "$dir/usr/plugins/platforms/"
for group in "$plugins"/wayland-*; do
    case $group in *-server|*compositor*) continue ;; esac
    cp -r "$group" "$dir/usr/plugins/"
done
cp third_party/qt/*txt "$dir/usr/share/doc/sshdesk/"
cp /usr/share/doc/libqt6core6t64/copyright "$dir/usr/share/doc/sshdesk/qtbase-copyright"
cat > "$dir/usr/bin/qt.conf" <<'EOF'
[Paths]
Prefix=..
Plugins=plugins
EOF
# linuxdeploy visits a single directory level for --deploy-deps-only.
# Ask it to inspect every Qt plugin directory, including XCB and Wayland.
deps=()
for group in "$dir"/usr/plugins/*/; do
    deps+=(--deploy-deps-only "$group")
done
"$stage/linuxdeploy" --appimage-extract-and-run --appdir "$dir" \
    "${deps[@]}" --custom-apprun scripts/AppRun
test -f "$dir/usr/lib/libQt6Widgets.so.6"

# linuxdeploy excludes these by default. Minimal desktops such as WSLg can
# have working graphics drivers but no OpenGL entry points or X session libs.
# Keep graphics drivers and the GL dispatch implementation on the host.
multiarch=$(dpkg-architecture -qDEB_HOST_MULTIARCH)
bundle_lib() {
    cp -L "/usr/lib/$multiarch/$1" "$dir/usr/lib/$1"
    cp -L "/usr/share/doc/$2/copyright" "$dir/usr/share/doc/sshdesk/$2-copyright"
}
bundle_lib libOpenGL.so.0 libopengl0
bundle_lib libSM.so.6 libsm6
bundle_lib libICE.so.6 libice6
for bin in "$dir/usr/bin/SshDesk" "$dir"/usr/plugins/*/*.so; do
    libs=$(LD_LIBRARY_PATH="$dir/usr/lib" ldd "$bin")
    if grep -q 'not found' <<< "$libs"; then
        printf 'Missing library for %s\n%s\n' "$bin" "$libs" >&2
        exit 1
    fi
    while read -r library; do
        if [[ $(realpath "$library") != "$dir/usr/lib/"* ]]; then
            echo "$bin depends on system Qt: $library" >&2
            exit 1
        fi
    done < <(awk '/libQt6.* => / {print $3}' <<< "$libs")
done
test "$("$dir/AppRun" --version)" = "$expected"

name="SSH-Desk-$version-linux-$arch"
tar -cJf "$out/$name.tar.xz" -C "$stage" SSH-Desk
image="$out/$name.AppImage"
mksquashfs "$dir" "$stage/filesystem" -noappend -all-root -no-progress -comp zstd
cat "$stage/runtime" "$stage/filesystem" > "$image"
chmod +x "$image"
test "$("$image" --appimage-extract-and-run --version)" = "$expected"
