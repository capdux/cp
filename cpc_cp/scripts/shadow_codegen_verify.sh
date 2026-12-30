#!/usr/bin/env bash
# cpc_cp/scripts/shadow_codegen_verify.sh
# Verifies that the self-hosted Stage 2 compiler (`cpc_cp/bin/cpc_stage2`)
# cleanly transpiles real CP stdlib (`lib/`), test suites (`cap/test/`),
# and `cpc_cp` sources to valid Zig (`zig ast-check` PASS) and benchmarks speed vs Rust `cpc`.

set -eo pipefail

ROOT="/data/dev/cp"
CPC_S2="$ROOT/cpc_cp/bin/cpc_stage2"
CPC_RS="/root/.cap/bin/cpc"
ZIG="${ZIG_BIN:-$ROOT/vendor/zig/zig}"
[ -x "$ZIG" ] || ZIG="$(command -v zig)"

OUT_DIR="$ROOT/temp/s2_codegen_verify"
rm -rf "$OUT_DIR"
mkdir -p "$OUT_DIR"

if [ ! -x "$CPC_S2" ]; then
    echo "FAIL: $CPC_S2 not found!"
    exit 1
fi

echo "=== 1. Stage 2 batch-check across ALL cpc_cp/src/ ==="
T0=$(date +%s%3N)
"$CPC_S2" batch-check $(find "$ROOT/cpc_cp/src" -name "*.cp" | sort) | tail -n 5
T1=$(date +%s%3N)
echo "cpc_stage2 batch-check elapsed: $((T1 - T0)) ms"

echo "=== 2. Stage 2 --lib + zig ast-check on representative stdlib & cpc_cp files ==="
SAMPLES=(
    "cpc_cp/src/span.cp"
    "cpc_cp/src/token.cp"
    "cpc_cp/src/limits.cp"
    "cpc_cp/src/lexer.cp"
    "cpc_cp/src/formatter.cp"
    "cpc_cp/src/strict.cp"
    "cpc_cp/src/ast.cp"
    "cpc_cp/src/ast_pool.cp"
    "cpc_cp/src/diagnostic.cp"
    "cpc_cp/src/parser/pattern.cp"
    "cpc_cp/src/sema/mod.cp"
    "cpc_cp/src/codegen/zig_escape.cp"
    "cpc_cp/src/codegen/prelude.cp"
    "lib/col/raiiContainers.cp"
    "lib/col/bitSet.cp"
    "lib/col/hashMap.cp"
    "cap/test/testMatchIdentAndForBreak.cp"
)

PASS=0
FAIL=0
for rel in "${SAMPLES[@]}"; do
    src="$ROOT/$rel"
    if [ ! -f "$src" ]; then
        continue
    fi
    base=$(echo "$rel" | tr '/.' '__')
    out_zig="$OUT_DIR/${base}.zig"
    if "$CPC_S2" --lib "$src" -o "$out_zig" 2>"$OUT_DIR/${base}.err" && "$ZIG" ast-check "$out_zig" 2>>"$OUT_DIR/${base}.err"; then
        PASS=$((PASS + 1))
    else
        FAIL=$((FAIL + 1))
        echo "FAIL: $rel"
        head -n 8 "$OUT_DIR/${base}.err" || true
    fi
done
echo "=== Stage 2 --lib + zig ast-check: $PASS PASS, $FAIL FAIL ==="

echo "=== 3. Stage 2 vs Rust cpc --lib speed benchmark on diagnostic.cp ==="
TS0=$(date +%s%3N)
"$CPC_S2" --lib "$ROOT/cpc_cp/src/diagnostic.cp" -o "$OUT_DIR/bench_s2.zig"
TS1=$(date +%s%3N)
TR0=$(date +%s%3N)
"$CPC_RS" --lib "$ROOT/cpc_cp/src/diagnostic.cp" > "$OUT_DIR/bench_rs.zig"
TR1=$(date +%s%3N)
echo "diagnostic.cp --lib: cpc_stage2=$((TS1 - TS0))ms vs Rust cpc=$((TR1 - TR0))ms"

rm -rf "$OUT_DIR"
if [ "$FAIL" -ne 0 ]; then
    exit 1
fi
echo "=== [PASS] shadow_codegen_verify complete! ==="
