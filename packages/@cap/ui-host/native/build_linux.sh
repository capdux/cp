#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PKG_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
OUT_DIR="${PKG_DIR}/prebuilt/linux-x86_64"
OUT_SO="${OUT_DIR}/libcp_ui_host.so"

mkdir -p "${OUT_DIR}"

CC="${CC:-gcc}"
PKG_CFLAGS="$(pkg-config --cflags wayland-client xcb xkbcommon freetype2 harfbuzz fontconfig)"
PKG_LIBS="$(pkg-config --libs wayland-client xcb xkbcommon freetype2 harfbuzz fontconfig)"

EXTRA_FLAGS=()
if [[ "${CAP_UI_HAS_WGPU:-0}" == "1" ]]; then
  EXTRA_FLAGS+=(-DCAP_UI_HAS_WGPU=1)
fi

echo "[ui-host] Building ${OUT_SO} with ${CC}..."
"${CC}" -std=c11 -O2 -fPIC -shared \
  -Wall -Wextra -Werror -Wno-unused-parameter \
  -I"${SCRIPT_DIR}/include" \
  ${PKG_CFLAGS} \
  "${EXTRA_FLAGS[@]}" \
  "${SCRIPT_DIR}/linux/cap_ui_host_linux.c" \
  ${PKG_LIBS} -lm -lpthread -ldl \
  -Wl,-soname,libcp_ui_host.so \
  -o "${OUT_SO}"

strip --strip-unneeded "${OUT_SO}" 2>/dev/null || true

SYM_COUNT="$(nm -D --defined-only "${OUT_SO}" | grep -c ' T cap_ui_')"
SO_SIZE="$(stat -c%s "${OUT_SO}")"
echo "[ui-host] Built OK: ${OUT_SO} (${SO_SIZE} bytes, ${SYM_COUNT} exported cap_ui_* symbols)"
ldd "${OUT_SO}" | head -n 15
