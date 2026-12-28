#!/usr/bin/env bash
# Cross-platform Windows build script for @cap/ui-host (D3D12 + DirectComposition + DirectWrite + UIA)
# References Blood MIT native Windows host sources:
#   _ref/blood/pkg/ui/win/{d3d12_win.c,shell_win.c,text_win.c,uia_win.c,shaders.hlsl,ui_win.h}
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PKG_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
OUT_DIR="${PKG_DIR}/prebuilt/windows-x86_64"
OUT_DLL="${OUT_DIR}/cp_ui_host.dll"
BLOOD_WIN="${BLOOD_WIN_DIR:-${PKG_DIR}/../../_ref/blood/pkg/ui/win}"

if [[ "${OS:-}" != "Windows_NT" ]] && ! command -v x86_64-w64-mingw32-clang >/dev/null 2>&1; then
  echo "[ui-host] build_windows.sh requires Windows (clang-cl/MSVC/LLVM-MinGW) or x86_64-w64-mingw32-clang." >&2
  exit 1
fi

mkdir -p "${OUT_DIR}"
CC_WIN="${CC_WIN:-clang}"

echo "[ui-host] Compiling Windows D3D12/DirectWrite/UIA host (${OUT_DLL})..."
"${CC_WIN}" -std=c23 -O2 -shared \
  -I"${SCRIPT_DIR}/include" \
  -I"${BLOOD_WIN}" -I"${BLOOD_WIN}/.." \
  "${BLOOD_WIN}/d3d12_win.c" \
  "${BLOOD_WIN}/shell_win.c" \
  "${BLOOD_WIN}/text_win.c" \
  "${BLOOD_WIN}/uia_win.c" \
  -ld3d12 -ldxgi -ldcomp -ldwrite -ldwmapi -luser32 -lgdi32 -lole32 -luuid -limm32 -lshcore \
  -o "${OUT_DLL}"

echo "[ui-host] Built ${OUT_DLL}"
