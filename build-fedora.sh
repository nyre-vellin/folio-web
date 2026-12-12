#!/usr/bin/env bash
set -euo pipefail

# Build Folio as a standalone native C++20 + Qt 6 QWebEngineView desktop app on Fedora KDE.
#
# Usage:
#   ./build-fedora.sh            # Build ./build/folio
#   ./build-fedora.sh --install  # Build & install to ~/.local (appears in KDE Launcher)
#   ./build-fedora.sh --rpm      # Build native Fedora .rpm package via CPack

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT_DIR"

MODE="build"
for arg in "$@"; do
  case "$arg" in
    --install) MODE="install" ;;
    --rpm)     MODE="rpm" ;;
    -h|--help)
      echo "Usage: ./build-fedora.sh [--install | --rpm]"
      exit 0
      ;;
  esac
done

missing=()
for cmd in cmake g++ npm; do
  command -v "$cmd" >/dev/null 2>&1 || missing+=("$cmd")
done

if [ ${#missing[@]} -gt 0 ]; then
  echo "Missing build tools: ${missing[*]}"
  echo "On Fedora, install all dependencies with:"
  echo "  sudo dnf install gcc-c++ cmake ninja-build nodejs qt6-qtbase-devel qt6-qtsvg-devel qt6-qtwayland-devel qt6-qtwebengine-devel qt6-qtwebchannel-devel"
  exit 1
fi

echo "==> 1/2 Building 100% offline Notion UI bundle (dist/)..."
if [ ! -d node_modules ]; then
  npm install
fi
npm run build

echo "==> 2/2 Compiling native C++20 / Qt 6 WebEngine desktop app (./build/folio)..."
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"

case "$MODE" in
  install)
    echo "==> Installing Folio to ~/.local (no sudo needed)..."
    cmake --install build --prefix "$HOME/.local"
    command -v update-desktop-database >/dev/null 2>&1 && update-desktop-database "$HOME/.local/share/applications" || true
    command -v gtk-update-icon-cache >/dev/null 2>&1 && gtk-update-icon-cache -f "$HOME/.local/share/icons/hicolor" || true
    echo "Done! Launch 'Folio' from your KDE Plasma Application Launcher or run: ~/.local/bin/folio"
    ;;
  rpm)
    echo "==> Building Fedora RPM package..."
    (cd build && cpack -G RPM)
    echo "Done! Install with: sudo dnf install ./build/folio-*.rpm"
    ;;
  *)
    echo "Done! Launch standalone desktop app with:"
    echo "  ./build/folio"
    echo "Or install into KDE Plasma Launcher with:"
    echo "  ./build-fedora.sh --install"
    ;;
esac
