#!/usr/bin/env bash
# Origin: Derived from _ref/blood/pkg/ui/ios/ (MIT, anomalyco/blood, commit 302a713fa5f2)
# Build script for @cap/ui-host iOS UIKit + Metal host static library & optional XCFramework.
# Compiles CapViewController.m + mac/metal_mac.m using Xcode (`xcrun -sdk iphoneos|iphonesimulator`).
# Usage:
#   bash build_ios.sh                      # defaults to iphoneos (arm64)
#   bash build_ios.sh iphonesimulator      # builds simulator static lib (arm64/x86_64)
#   bash build_ios.sh xcframework          # builds both device + simulator and bundles XCFramework
set -euo pipefail

if [[ "$(uname -s)" != "Darwin" ]]; then
  echo "[ui-host/ios] build_ios.sh must be run on macOS (Darwin) with Xcode installed." >&2
  exit 1
fi

MODE="${1:-iphoneos}"
IOS_MIN="${IOS_DEPLOYMENT_TARGET:-15.0}"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
NATIVE_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
PKG_DIR="$(cd "${NATIVE_DIR}/.." && pwd)"
BLOOD_MAC="${BLOOD_MAC_DIR:-${PKG_DIR}/../../_ref/blood/pkg/ui/mac}"

build_slice() {
  local sdk="$1"
  local arch="$2"
  local out_dir="${PKG_DIR}/prebuilt/ios-${sdk}-${arch}"
  local obj_dir="${out_dir}/obj"
  local out_lib="${out_dir}/libcp_ui_ios_host.a"

  mkdir -p "${obj_dir}"
  local cc
  cc="$(xcrun --sdk "${sdk}" --find clang)"
  local sysroot
  sysroot="$(xcrun --sdk "${sdk}" --show-sdk-path)"
  local target_flag="-miphoneos-version-min=${IOS_MIN}"
  if [[ "${sdk}" == "iphonesimulator" ]]; then
    target_flag="-mios-simulator-version-min=${IOS_MIN}"
  fi

  local common_flags=(
    -O2 -fobjc-arc -arch "${arch}" -isysroot "${sysroot}" "${target_flag}"
    -I"${SCRIPT_DIR}"
    -I"${NATIVE_DIR}/include"
    -I"${BLOOD_MAC}"
    -I"${BLOOD_MAC}/.."
  )

  echo "[ui-host/ios] Compiling CapViewController.m + metal_mac.m (${sdk}/${arch})..."
  "${cc}" "${common_flags[@]}" -c "${SCRIPT_DIR}/CapViewController.m" -o "${obj_dir}/CapViewController.o"
  "${cc}" "${common_flags[@]}" -c "${BLOOD_MAC}/metal_mac.m" -o "${obj_dir}/metal_mac.o"

  xcrun --sdk "${sdk}" libtool -static -o "${out_lib}" \
    "${obj_dir}/CapViewController.o" \
    "${obj_dir}/metal_mac.o"

  rm -rf "${obj_dir}"
  echo "[ui-host/ios] Built ${out_lib}"
}

case "${MODE}" in
  iphoneos)
    build_slice iphoneos arm64
    ;;
  iphonesimulator)
    build_slice iphonesimulator "$(uname -m)"
    ;;
  xcframework)
    build_slice iphoneos arm64
    build_slice iphonesimulator "$(uname -m)"
    SIM_ARCH="$(uname -m)"
    XCFW="${PKG_DIR}/prebuilt/CapUiIosHost.xcframework"
    rm -rf "${XCFW}"
    xcodebuild -create-xcframework \
      -library "${PKG_DIR}/prebuilt/ios-iphoneos-arm64/libcp_ui_ios_host.a" \
      -headers "${SCRIPT_DIR}" \
      -library "${PKG_DIR}/prebuilt/ios-iphonesimulator-${SIM_ARCH}/libcp_ui_ios_host.a" \
      -headers "${SCRIPT_DIR}" \
      -output "${XCFW}"
    echo "[ui-host/ios] Created ${XCFW}"
    ;;
  *)
    echo "Usage: $0 [iphoneos|iphonesimulator|xcframework]" >&2
    exit 1
    ;;
esac
