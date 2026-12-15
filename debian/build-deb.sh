#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PKG_VER="0.3.0"
ARCH=$(dpkg --print-architecture 2>/dev/null || uname -m)
if [ "$ARCH" = "x86_64" ]; then ARCH="amd64"; fi

TARGET_DIR="$ROOT_DIR/build/debian/productivity-hub_${PKG_VER}_${ARCH}"
rm -rf "$TARGET_DIR"
mkdir -p "$TARGET_DIR/DEBIAN"
mkdir -p "$TARGET_DIR/usr/bin"
mkdir -p "$TARGET_DIR/usr/share/applications"
mkdir -p "$TARGET_DIR/usr/share/icons/hicolor/scalable/apps"
mkdir -p "$TARGET_DIR/usr/share/doc/productivity-hub"

"$ROOT_DIR/bin/build"

install -m755 "$ROOT_DIR/build/productivity-hub" "$TARGET_DIR/usr/bin/productivity-hub"
install -m644 "$ROOT_DIR/pkgbuild/productivity-hub.desktop" "$TARGET_DIR/usr/share/applications/productivity-hub.desktop"
install -m644 "$ROOT_DIR/pkgbuild/productivity-hub.svg" "$TARGET_DIR/usr/share/icons/hicolor/scalable/apps/productivity-hub.svg"
install -m644 "$ROOT_DIR/LICENSE" "$TARGET_DIR/usr/share/doc/productivity-hub/copyright"

cat <<EOF > "$TARGET_DIR/DEBIAN/control"
Package: productivity-hub
Version: ${PKG_VER}
Section: utils
Priority: optional
Architecture: ${ARCH}
Maintainer: G S Kumar <gskumar25792@gmail.com>
Depends: libc6, libqt6core6t64 | libqt6core6, libqt6gui6t64 | libqt6gui6, libqt6widgets6t64 | libqt6widgets6, libqt6dbus6t64 | libqt6dbus6, libqt6quick6, libqt6quickcontrols2-6, qml6-module-qtquick, qml6-module-qtquick-window, qml6-module-qtquick-controls, qml6-module-qtquick-layouts, qml6-module-qtquick-templates, qml6-module-qtqml-models, qml6-module-qtqml-workerscript
Recommends: git, xdg-desktop-portal, libnotify-bin
Description: Unified keyboard-driven productivity hub
 Manage Markdown notes, quick notes, daily routines with streaks and
 Pomodoro, native todo.txt tasks, checklists, timers, and reminders with
 Git sync.
EOF

dpkg-deb --build --root-owner-group "$TARGET_DIR" "$ROOT_DIR/build/productivity-hub_${PKG_VER}_${ARCH}.deb"
echo "Generated: $ROOT_DIR/build/productivity-hub_${PKG_VER}_${ARCH}.deb"
