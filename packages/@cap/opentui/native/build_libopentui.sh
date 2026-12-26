#!/usr/bin/env bash
# Reproducible build script for libopentui.so from pinned upstream anomalyco/opentui (SHA 56d3791, MIT).
# Zero modifications to upstream Zig/C native source files.
#
# Usage:
#   UPSTREAM_OPENTUI_DIR=/data/dev/capcode/_ref/opentui bash native/build_libopentui.sh
#
# Notes:
# - Upstream build.zig.zon declares `.minimum_zig_version = "0.17.1"`.
# - When building with host Zig 0.17.0, the script stages a read-only copy of
#   `packages/native/` into a temporary build directory and only adjusts
#   `.minimum_zig_version` in the staged copy's `build.zig.zon` if `zig version`
#   is `0.17.0` (never modifying upstream source).
# - Builds with `-Doptimize=ReleaseFast -Dvideo=false` (FFmpeg optional/disabled)
#   for `x86_64-linux-gnu.2.17`, strips distribution symbols, and installs into
#   `prebuilt/linux-x86_64/libopentui.so`.

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PKG_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
UPSTREAM_DIR="${UPSTREAM_OPENTUI_DIR:-/data/dev/capcode/_ref/opentui}"
UPSTREAM_NATIVE="$UPSTREAM_DIR/packages/native"
EXPECTED_SHA="56d3791"
TARGET="${OPENTUI_ZIG_TARGET:-x86_64-linux-gnu.2.17}"
OUT_DIR="$PKG_DIR/prebuilt/linux-x86_64"

if [ ! -d "$UPSTREAM_NATIVE" ]; then
    echo "error: upstream native directory not found: $UPSTREAM_NATIVE" >&2
    exit 1
fi

if command -v git >/dev/null 2>&1 && [ -d "$UPSTREAM_DIR/.git" ]; then
    ACTUAL_SHA="$(git -C "$UPSTREAM_DIR" rev-parse --short=7 HEAD 2>/dev/null || true)"
    if [ -n "$ACTUAL_SHA" ] && [ "$ACTUAL_SHA" != "$EXPECTED_SHA" ]; then
        echo "warning: upstream HEAD is $ACTUAL_SHA (pinned: $EXPECTED_SHA)" >&2
    fi
fi

STAGE_DIR="$(mktemp -d "${TMPDIR:-/tmp}/opentui_build.XXXXXX")"
trap 'rm -rf "$STAGE_DIR"' EXIT

cp -r "$UPSTREAM_NATIVE" "$STAGE_DIR/native"
cd "$STAGE_DIR/native"

# Unpack bundled offline Zig dependencies (src/vendor/zig-deps.tar.gz)
sh scripts/prepare-zig-deps.sh

# Handle Zig 0.17.0 host compatibility in staged build.zig.zon only (zero upstream edits)
ZIG_VER="$(zig version)"
if [ "$ZIG_VER" = "0.17.0" ]; then
    sed -i 's/minimum_zig_version = "0.17.1"/minimum_zig_version = "0.17.0"/' build.zig.zon
fi

zig build -j4 \
    -Doptimize=ReleaseFast \
    -Dvideo=false \
    -Dlibrary-target="$TARGET"

BUILT_SO="$STAGE_DIR/native/lib/x86_64-linux/libopentui.so"
if [ ! -f "$BUILT_SO" ]; then
    echo "error: expected built shared library not found at $BUILT_SO" >&2
    exit 1
fi

mkdir -p "$OUT_DIR"
cp "$BUILT_SO" "$OUT_DIR/libopentui.so"
if command -v strip >/dev/null 2>&1; then
    strip --strip-unneeded "$OUT_DIR/libopentui.so"
fi

ls -lh "$OUT_DIR/libopentui.so"
