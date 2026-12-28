#!/usr/bin/env bash
# Origin: Adapted for @cap/ui-host Android NDK + Vulkan 1.1 build from _ref/blood/pkg/ui/android/ (MIT, anomalyco/blood, commit 302a713fa5f2)
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
NATIVE_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
PKG_DIR="$(cd "${NATIVE_DIR}/.." && pwd)"
HOST_DIR="${SCRIPT_DIR}/host"
SHADER_DIR="${HOST_DIR}/shaders"
OUT_DIR="${PKG_DIR}/prebuilt/android-arm64"
OUT_SO="${OUT_DIR}/libcp_ui_host_android.so"

API_LEVEL="${ANDROID_API_LEVEL:-28}"
NDK_DIR="${ANDROID_NDK_HOME:-${ANDROID_NDK_ROOT:-${NDK_HOME:-}}}"

# 1. Validate & compile all 6 Vulkan 1.1 GLSL shaders with glslangValidator -V
if ! command -v glslangValidator >/dev/null 2>&1; then
  echo "[ui-host-android] ERROR: glslangValidator not found in PATH" >&2
  exit 1
fi

TMP_SPV_DIR="$(mktemp -d)"
trap 'rm -rf "${TMP_SPV_DIR}"' EXIT

echo "[ui-host-android] Compiling 6 Vulkan 1.1 GLSL shaders via glslangValidator -V..."
for stage in quad.vert quad.frag card.vert card.frag text.vert text.frag; do
  glslangValidator -V "${SHADER_DIR}/${stage}" -o "${TMP_SPV_DIR}/${stage}.spv"
done
echo "[ui-host-android] All 6 shaders compiled cleanly to SPIR-V."

if [[ "${CAP_ANDROID_SHADERS_ONLY:-0}" == "1" ]]; then
  exit 0
fi

# 2. Locate Android NDK clang for aarch64-linux-android
if [[ -z "${NDK_DIR}" ]]; then
  echo "[ui-host-android] ERROR: ANDROID_NDK_HOME (or ANDROID_NDK_ROOT / NDK_HOME) is not set" >&2
  exit 1
fi

HOST_TAG=""
for cand in linux-x86_64 darwin-arm64 darwin-x86_64; do
  if [[ -d "${NDK_DIR}/toolchains/llvm/prebuilt/${cand}/bin" ]]; then
    HOST_TAG="${cand}"
    break
  fi
done
if [[ -z "${HOST_TAG}" ]]; then
  echo "[ui-host-android] ERROR: could not locate LLVM prebuilt toolchain under ${NDK_DIR}" >&2
  exit 1
fi

CC="${NDK_DIR}/toolchains/llvm/prebuilt/${HOST_TAG}/bin/aarch64-linux-android${API_LEVEL}-clang"
if [[ ! -x "${CC}" ]]; then
  echo "[ui-host-android] ERROR: NDK compiler not found: ${CC}" >&2
  exit 1
fi

mkdir -p "${OUT_DIR}"

EXTRA_CFLAGS=()
if [[ "${CAP_ANDROID_VIEW:-1}" == "1" ]]; then
  EXTRA_CFLAGS+=(-DBLOOD_ANDROID_VIEW)
fi

SOURCES=(
  "${HOST_DIR}/native_activity.c"
  "${HOST_DIR}/vulkan_android.c"
  "${HOST_DIR}/vulkan_text_android.c"
  "${HOST_DIR}/text_android.c"
  "${HOST_DIR}/text_atlas_android.c"
)
if [[ "${CAP_ANDROID_BOOTSTRAP:-0}" == "1" ]]; then
  SOURCES+=("${HOST_DIR}/bootstrap_android.c")
fi

echo "[ui-host-android] Building ${OUT_SO} (aarch64-linux-android${API_LEVEL})..."
"${CC}" -std=c23 -O2 -fPIC -shared \
  -Wall -Wextra \
  -I"${SCRIPT_DIR}" \
  -I"${HOST_DIR}" \
  -I"${NATIVE_DIR}/include" \
  "${EXTRA_CFLAGS[@]}" \
  "${SOURCES[@]}" \
  -landroid -llog -lm -ldl \
  -Wl,-soname,libcp_ui_host_android.so \
  -o "${OUT_SO}"

echo "[ui-host-android] Built OK: ${OUT_SO}"
