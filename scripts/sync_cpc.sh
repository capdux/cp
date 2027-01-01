#!/usr/bin/env bash
# scripts/sync_cpc.sh
# Self-Hosted Pure-CP `cpc` Builder & Atomic Deployer (default since v1.0.0-selfhost).
#
# Usage:
#   bash scripts/sync_cpc.sh [debug|small|release]   # Build Pure-CP `cpc_cp` via self-hosting & deploy to cap/bin/cpc
#   bash scripts/sync_cpc.sh rust [debug|release]    # Build Rust Stage-0 cold backup & deploy to cap/bin/cpc-stage0
#   bash scripts/sync_cpc.sh rust-default [mode]     # Emergency rollback: deploy Rust build to cap/bin/cpc

set -euo pipefail

ARG1="${1:-debug}"
ARG2="${2:-release}"

ROOT="/data/dev/cp"
CAP_BIN="$ROOT/cap/bin/cpc"
STAGE0_BIN="$ROOT/cap/bin/cpc-stage0"
CANARY_BIN="/root/.cap/bin/cpc-cp"
CPC_CP_ENTRY="$ROOT/cpc_cp/src/main.cp"
BUILD_LOG="/tmp/cpc_build.log"

atomic_install() {
    local src="$1"
    local dst="$2"
    local tmp="${dst}.tmp.$$"
    install -m 755 "$src" "$tmp"
    mv -f "$tmp" "$dst"
}

if [ "$ARG1" = "rust" ] || [ "$ARG1" = "stage0" ] || [ "$ARG1" = "rust-default" ]; then
    MODE="$ARG2"
    MANIFEST="$ROOT/cpc/Cargo.toml"
    REL_BIN="$ROOT/cpc/target/release/cpc"
    if [ "$MODE" = "release" ]; then
        CARGO_FLAGS="--release"
        TARGET_BIN="$ROOT/cpc/target/release/cpc"
        SHM_DIR="/dev/shm/cpc_target/release"
        TIMEOUT_SEC=300
    else
        CARGO_FLAGS=""
        TARGET_BIN="$ROOT/cpc/target/debug/cpc"
        SHM_DIR="/dev/shm/cpc_target/debug"
        TIMEOUT_SEC=120
    fi

    pkill -f "cargo.*cpc/Cargo.toml" 2>/dev/null || true
    echo -n "[1/2] 构建 Rust cpc-stage0 ($MODE) 二进制 "
    RUSTFLAGS="${RUSTFLAGS:--Awarnings}" cargo build --manifest-path "$MANIFEST" $CARGO_FLAGS --message-format=short >"$BUILD_LOG" 2>&1 < /dev/null &
    BUILD_PID=$!
    ELAPSED=0
    while kill -0 "$BUILD_PID" 2>/dev/null; do
        sleep 3
        ELAPSED=$((ELAPSED + 3))
        echo -n "."
        if [ "$ELAPSED" -ge "$TIMEOUT_SEC" ]; then
            kill -9 "$BUILD_PID" 2>/dev/null || true
            echo ""
            echo "[ERROR] 编译超时（超过 ${TIMEOUT_SEC}s），已强制终止！"
            exit 1
        fi
    done
    if ! wait "$BUILD_PID"; then
        echo ""
        echo "[ERROR] 构建失败，关键报错如下："
        grep -E "^error|-->" -A 3 "$BUILD_LOG" | head -n 40 || tail -n 30 "$BUILD_LOG"
        exit 1
    fi
    echo " 完成 (${ELAPSED}s)"

    echo "[2/2] 原子部署 Rust cpc-stage0 ($MODE)..."
    atomic_install "$TARGET_BIN" "$STAGE0_BIN"
    ln -sf "$STAGE0_BIN" /root/.cap/bin/cpc-stage0
    if [ "$ARG1" = "rust-default" ]; then
        atomic_install "$TARGET_BIN" "$CAP_BIN"
        if [ "$MODE" = "debug" ]; then
            atomic_install "$TARGET_BIN" "$REL_BIN"
        fi
        if [ -d "$SHM_DIR" ]; then
            atomic_install "$TARGET_BIN" "$SHM_DIR/cpc"
        fi
        echo "[CPC_SYNC_OK] Rust cpc ($MODE) 已紧急回切至默认 $CAP_BIN！"
    else
        echo "[CPC_SYNC_OK] Rust cpc-stage0 ($MODE) 冷备已更新至 $STAGE0_BIN（默认仍为 Pure-CP cpc）！"
    fi
    exit 0
fi

# === Default Path: Pure-CP Self-Hosted `cpc_cp` Build ===
MODE="$ARG1"
if [ "$MODE" = "release" ]; then
    ZIG_OPT="-O ReleaseFast -fstrip"
    OUT_BIN="$ROOT/cpc_cp/bin/cpc_cp"
elif [ "$MODE" = "small" ]; then
    ZIG_OPT="-O ReleaseSmall -fstrip"
    OUT_BIN="$ROOT/cpc_cp/bin/cpc_cp_small"
else
    ZIG_OPT="-O Debug"
    OUT_BIN="$ROOT/cpc_cp/bin/cpc_cp_debug"
fi

ZIG="${ZIG_BIN:-$ROOT/vendor/zig/zig}"
if [ ! -x "$ZIG" ]; then
    ZIG="$(command -v zig)"
fi

HOST_CPC="${CPC_HOST_BIN:-$CAP_BIN}"
if [ ! -x "$HOST_CPC" ] && [ -x "$STAGE0_BIN" ]; then
    HOST_CPC="$STAGE0_BIN"
fi

EMIT_DIR="$ROOT/cpc_cp/.cap/selfhost-$MODE"
ZIG_CACHE_DIR="$ROOT/cpc_cp/.cap/zig-cache"
mkdir -p "$ROOT/cpc_cp/bin" "$EMIT_DIR" "$ZIG_CACHE_DIR"
export ZIG_GLOBAL_CACHE_DIR="$ZIG_CACHE_DIR"
export ZIG_LOCAL_CACHE_DIR="$ZIG_CACHE_DIR"

echo "[1/3] 自举转译 cpc_cp ($MODE) -> $EMIT_DIR (host=$HOST_CPC)..."
T0=$(date +%s%3N)
if ! "$HOST_CPC" --emit-dir "$EMIT_DIR" "$CPC_CP_ENTRY" >"$BUILD_LOG" 2>&1; then
    echo "[ERROR] cpc_cp 自举转译失败："
    tail -n 30 "$BUILD_LOG"
    exit 1
fi
T1=$(date +%s%3N)
echo "      转译完成 ($((T1 - T0)) ms)"

echo "[2/3] Zig 编译 cpc_cp ($ZIG_OPT)..."
TZ0=$(date +%s%3N)
if [ "$MODE" != "debug" ] && [ "${CPC_SINGLE_CU:-0}" != "1" ] && [ -f "$ROOT/cpc_cp/scripts/cgu_build.py" ]; then
    OPT_MODE="ReleaseFast"
    if [ "$MODE" = "small" ]; then
        OPT_MODE="ReleaseSmall"
    fi
    if ! python3 "$ROOT/cpc_cp/scripts/cgu_build.py" "$ZIG" "$EMIT_DIR" "$OPT_MODE" "${OUT_BIN}.tmp.$$" "$ZIG_CACHE_DIR" 2>&1 | tee -a "$BUILD_LOG"; then
        echo "[ERROR] Zig 多-CGU 并行编译失败："
        tail -n 30 "$BUILD_LOG"
        rm -f "${OUT_BIN}.tmp.$$"
        exit 1
    fi
else
    if ! "$ZIG" build-exe $ZIG_OPT "$EMIT_DIR/__cp_entry.zig" -femit-bin="${OUT_BIN}.tmp.$$" -lc >>"$BUILD_LOG" 2>&1; then
        echo "[ERROR] Zig 编译失败："
        tail -n 30 "$BUILD_LOG"
        rm -f "${OUT_BIN}.tmp.$$"
        exit 1
    fi
fi
mv -f "${OUT_BIN}.tmp.$$" "$OUT_BIN"
TZ1=$(date +%s%3N)
echo "      编译完成 ($((TZ1 - TZ0)) ms)"

echo "[3/3] 原子部署 Pure-CP cpc ($MODE) 到默认路径..."
atomic_install "$OUT_BIN" "$CAP_BIN"
ln -sf "$CAP_BIN" "$CANARY_BIN"
ln -sf "$CAP_BIN" /root/.cap/bin/cpc
if [ -d "/dev/shm/cpc_target/release" ] && [ "$MODE" = "release" ]; then
    atomic_install "$OUT_BIN" "/dev/shm/cpc_target/release/cpc"
fi
if [ -d "/dev/shm/cpc_target/debug" ] && [ "$MODE" = "debug" ]; then
    atomic_install "$OUT_BIN" "/dev/shm/cpc_target/debug/cpc"
fi

echo "[CPC_SYNC_OK] Pure-CP 自举编译器 cpc ($MODE) 已原子部署生效！($("$CAP_BIN" version))"
