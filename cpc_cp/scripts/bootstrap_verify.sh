#!/usr/bin/env bash
# cpc_cp/scripts/bootstrap_verify.sh
# 3-Stage Self-Hosting Fixed-Point Verification:
#   Stage 0 (Rust cpc)  --compiles--> cpc_cp -> bin/cpc_stage1
#   Stage 1 (cpc_stage1) --emits-->   temp/bootstrap_s2/*.zig --zig--> bin/cpc_stage2
#   Stage 2 (cpc_stage2) --emits-->   temp/bootstrap_s3/*.zig
#   Asserts: ALL emitted .zig files in s2 vs s3 are 100% BYTE-IDENTICAL!

set -eo pipefail

ROOT="/data/dev/cp"
CPC_CP="$ROOT/cpc_cp"
ZIG="${ZIG_BIN:-$ROOT/vendor/zig/zig}"
if [ ! -x "$ZIG" ]; then
    ZIG="$(command -v zig)"
fi

S2_DIR="$ROOT/temp/bootstrap_s2"
S3_DIR="$ROOT/temp/bootstrap_s3"
BIN_S1="$CPC_CP/bin/cpc_stage1"
BIN_S2="$CPC_CP/bin/cpc_stage2"

mkdir -p "$CPC_CP/bin"
rm -rf "$S2_DIR" "$S3_DIR"

echo "=== [Stage 0 -> Stage 1] Building cpc_stage1 with Rust cpc ==="
(cd "$CPC_CP" && /root/.cap/bin/cap build -r -f)
cp "$CPC_CP/bin/cpc_cp" "$BIN_S1"
chmod +x "$BIN_S1"
ls -lh "$BIN_S1"

echo "=== [Stage 1 -> Stage 2] Transpiling cpc_cp with cpc_stage1 ==="
T1_START=$(date +%s%3N)
"$BIN_S1" --emit-dir "$S2_DIR" --force "$CPC_CP/src/main.cp"
T1_END=$(date +%s%3N)
echo "Stage 1 emit elapsed: $((T1_END - T1_START)) ms"

echo "=== [Stage 1 -> Stage 2] Compiling cpc_stage2 with Zig ($ZIG) ==="
"$ZIG" build-exe -O ReleaseFast "$S2_DIR/__cp_entry.zig" -femit-bin="$BIN_S2" -lc
chmod +x "$BIN_S2"
ls -lh "$BIN_S2"

echo "=== [Stage 2 -> Stage 3] Transpiling cpc_cp with cpc_stage2 ==="
T2_START=$(date +%s%3N)
"$BIN_S2" --emit-dir "$S3_DIR" --force "$CPC_CP/src/main.cp"
T2_END=$(date +%s%3N)
echo "Stage 2 emit elapsed: $((T2_END - T2_START)) ms"

echo "=== [Fixed-Point Check] Comparing ALL generated .zig files (Stage 2 vs Stage 3) ==="
S2_COUNT=$(find "$S2_DIR" -name "*.zig" | wc -l)
S3_COUNT=$(find "$S3_DIR" -name "*.zig" | wc -l)
echo "Emitted .zig files: Stage 2 = $S2_COUNT, Stage 3 = $S3_COUNT"
if [ "$S2_COUNT" -eq 0 ] || [ "$S2_COUNT" -ne "$S3_COUNT" ]; then
    echo "FAIL: .zig file count mismatch!"
    exit 1
fi

DIFF_COUNT=0
while IFS= read -r f2; do
    rel="${f2#$S2_DIR/}"
    f3="$S3_DIR/$rel"
    if [ ! -f "$f3" ]; then
        echo "MISSING in Stage 3: $rel"
        DIFF_COUNT=$((DIFF_COUNT + 1))
    elif ! cmp -s "$f2" "$f3"; then
        echo "DIFF in $rel:"
        diff -u "$f2" "$f3" | head -n 30 || true
        DIFF_COUNT=$((DIFF_COUNT + 1))
    fi
done < <(find "$S2_DIR" -name "*.zig" | sort)

if [ "$DIFF_COUNT" -ne 0 ]; then
    echo "FAIL: $DIFF_COUNT .zig file(s) differed between Stage 2 and Stage 3!"
    exit 1
fi

echo "=== [PASS] SELF-HOSTING FIXED POINT VERIFIED: Stage 2 == Stage 3 ($S2_COUNT/$S2_COUNT .zig files 100% byte-identical)! ==="
