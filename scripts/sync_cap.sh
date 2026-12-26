#!/usr/bin/env bash
# Atomic build & deploy script for pure-CP `cap` 2.0 (`cap_cp/`) to /root/.cap/bin/cap.
# Usage:
#   bash scripts/sync_cap.sh           # Debug build + atomic deploy
#   bash scripts/sync_cap.sh release   # ReleaseFast build + strip slim + atomic deploy
#   bash scripts/sync_cap.sh fmt       # cpc fmt cap_cp/src + Debug build + atomic deploy
set -euo pipefail

ROOT="/data/dev/cp"
CAP_CP_DIR="$ROOT/cap_cp"
DEST="/root/.cap/bin/cap"
MODE="${1:-debug}"

BUILD_ARGS="-f"
if [ "$MODE" = "release" ]; then
    BUILD_ARGS="-r -f"
elif [ "$MODE" = "fmt" ]; then
    /root/.cap/bin/cpc fmt "$CAP_CP_DIR/src" >/dev/null
fi

TMP_LOG="$(mktemp)"
trap 'rm -f "$TMP_LOG"' EXIT

T0=$(date +%s%3N)
if (cd "$CAP_CP_DIR" && "$DEST" build $BUILD_ARGS >"$TMP_LOG" 2>&1); then
    OUT_BIN="$CAP_CP_DIR/bin/cap_cp"
    if [ "$MODE" = "release" ] && command -v strip >/dev/null 2>&1; then
        strip --strip-all "$OUT_BIN" 2>/dev/null || true
    fi
    T1=$(date +%s%3N)
    mkdir -p "$(dirname "$DEST")"
    cp "$OUT_BIN" "${DEST}.new"
    mv "${DEST}.new" "$DEST"
    SIZE=$(ls -lh "$DEST" | awk '{print $5}')
    echo "[sync_cap] OK (${MODE}, $((T1 - T0))ms, ${SIZE}) -> $DEST"
else
    RC=$?
    cat "$TMP_LOG" | tail -n 40 >&2
    exit "$RC"
fi
