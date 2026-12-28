#!/usr/bin/env bash
# Cross-platform macOS build script for @cap/ui-host (Metal + AppKit + CoreText + NSAccessibility)
# References Blood MIT native macOS host sources:
#   _ref/blood/pkg/ui/mac/{metal_mac.m,shell_mac.m,a11y_mac.m,shaders.metal.inc,ui_types.h}
set -euo pipefail

if [[ "$(uname -s)" != "Darwin" ]]; then
  echo "[ui-host] build_macos.sh must be run on macOS (Darwin) with Xcode Command Line Tools." >&2
  exit 1
fi

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PKG_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
ARCH="$(uname -m)"
OUT_DIR="${PKG_DIR}/prebuilt/macos-${ARCH}"
OUT_DYLIB="${OUT_DIR}/libcp_ui_host.dylib"
BLOOD_MAC="${BLOOD_MAC_DIR:-${PKG_DIR}/../../_ref/blood/pkg/ui/mac}"

mkdir -p "${OUT_DIR}"

echo "[ui-host] Compiling macOS Metal/AppKit host (${OUT_DYLIB})..."
clang -O2 -fPIC -shared -fobjc-arc \
  -I"${SCRIPT_DIR}/include" \
  -I"${BLOOD_MAC}" -I"${BLOOD_MAC}/.." \
  "${BLOOD_MAC}/metal_mac.m" \
  "${BLOOD_MAC}/shell_mac.m" \
  "${BLOOD_MAC}/a11y_mac.m" \
  -framework Metal -framework QuartzCore -framework Cocoa -framework CoreText \
  -framework CoreGraphics -framework CoreFoundation -framework IOSurface \
  -install_name "@rpath/libcp_ui_host.dylib" \
  -o "${OUT_DYLIB}"

echo "[ui-host] Built ${OUT_DYLIB}"
